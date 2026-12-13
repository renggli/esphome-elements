#include "web_server.h"

#ifdef USE_WEBSERVER

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#ifdef USE_ESP32
#include <netinet/tcp.h>
#include <sys/socket.h>
#elif defined(ELEMENTS_TEST_ESP32_STREAM)
#include "esp_http_server_mock.h"
#endif

#include "element.h"
#include "esphome/components/display/display.h"

namespace esphome::elements {

namespace {

template <typename Request>
bool request_url_equals(const Request* request, const char* path) {
  if constexpr (requires { Request::URL_BUF_SIZE; }) {
    char url_buf[Request::URL_BUF_SIZE];
    return request->url_to(url_buf) == path;
  } else {
    return request->url() == path;
  }
}

template <typename Stream>
void write_bytes(Stream* stream, const uint8_t* data, size_t len) {
  if constexpr (requires { stream->write(data, len); }) {
    stream->write(data, len);
  } else if constexpr (requires {
                         stream->print(std::string(
                             reinterpret_cast<const char*>(data), len));
                       }) {
    stream->print(std::string(reinterpret_cast<const char*>(data), len));
  } else {
    for (size_t i = 0; i < len; ++i) {
      stream->write(data[i]);
    }
  }
}

template <typename Request>
bool parse_fps_param(Request* request, uint32_t& fps_out) {
  if (!request->hasParam("fps")) return true;
  auto parsed =
      parse_number<uint32_t>(request->getParam("fps")->value().c_str());
  if (!parsed.has_value() || *parsed == 0 ||
      *parsed > ElementComponentHandler::MAX_STREAM_FPS) {
    request->send(400, "text/plain", "Invalid fps parameter.");
    return false;
  }
  fps_out = *parsed;
  return true;
}

void write_frame_header(uint8_t* dst, uint8_t format, uint16_t width,
                        uint16_t height, uint32_t payload_len) {
  dst[0] = FRAME_MAGIC;
  dst[1] = format;
  dst[2] = static_cast<uint8_t>(width & 0xFF);
  dst[3] = static_cast<uint8_t>(width >> 8);
  dst[4] = static_cast<uint8_t>(height & 0xFF);
  dst[5] = static_cast<uint8_t>(height >> 8);
  dst[6] = static_cast<uint8_t>(payload_len & 0xFF);
  dst[7] = static_cast<uint8_t>((payload_len >> 8) & 0xFF);
  dst[8] = static_cast<uint8_t>((payload_len >> 16) & 0xFF);
  dst[9] = static_cast<uint8_t>((payload_len >> 24) & 0xFF);
}

constexpr char kPreviewHtml[] = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="dark">
<title>Elements Preview</title>
<style>
html,body{margin:0;height:100%;background:#0a0a0d;color-scheme:dark;overflow:hidden}
body{display:grid;place-items:center;height:100dvh}
.stage{width:100vw;height:100dvh;display:grid;place-items:center;content-visibility:auto;contain-intrinsic-size:256px 256px}
canvas{display:block;image-rendering:pixelated}
</style>
</head>
<body>
<div class="stage" id="stage"><canvas id="display" role="img" aria-label="Live display preview"></canvas></div>
<script>
const p = new URLSearchParams(location.search);
const clampInt = (v, lo, hi, d) => { const n = Number.parseInt(v, 10); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : d; };
const clampFloat = (v, lo, hi, d) => { const n = Number.parseFloat(v); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : d; };
const fps = clampInt(p.get("fps"), 1, 50, 25);
const pad = clampFloat(p.get("pad"), 0, 0.5, 0.2);
const shape = p.get("shape") === "square" ? "square" : "circle";
const streamUrl = "/stream?fps=" + fps;
const canvas = document.getElementById("display");
const ctx = canvas.getContext("2d", { alpha: false });
const stage = document.getElementById("stage");
let visible = !document.hidden;
let offscreen = false;
let ac = null;
let timer = 0;
let rafId = 0;
let pixels = new Uint16Array(0);
let frameW = 0;
let frameH = 0;
let dirty = false;

function renderFrame() {
  rafId = 0;
  if (!dirty || frameW <= 0 || frameH <= 0) return;
  dirty = false;
  const rect = stage.getBoundingClientRect();
  const dpr = Math.min(window.devicePixelRatio || 1, 3);
  const availW = Math.max(1, rect.width - 16);
  const availH = Math.max(1, rect.height - 16);
  const cell = Math.min((availW * dpr) / frameW, (availH * dpr) / frameH);
  const outW = Math.max(1, Math.round(cell * frameW));
  const outH = Math.max(1, Math.round(cell * frameH));
  if (canvas.width !== outW || canvas.height !== outH) {
    canvas.width = outW;
    canvas.height = outH;
    canvas.style.width = (outW / dpr) + "px";
    canvas.style.height = (outH / dpr) + "px";
  }
  ctx.fillStyle = "#0a0a0d";
  ctx.fillRect(0, 0, outW, outH);
  const dot = Math.max(1, cell * (1 - pad));
  const r = dot * 0.5;
  const inset = (cell - dot) * 0.5;
  const circle = shape === "circle" && dot >= 3;
  for (let y = 0; y < frameH; y++) {
    const row = y * frameW;
    const y0 = Math.round(y * cell);
    const y1 = Math.round((y + 1) * cell);
    for (let x = 0; x < frameW; x++) {
      const c = pixels[row + x];
      if (c === 0) {
        if (pad === 0) continue;
        ctx.fillStyle = "#17171c";
      } else {
        let cr = (c >> 8) & 0xF8; cr |= cr >> 5;
        let cg = (c >> 3) & 0xFC; cg |= cg >> 6;
        let cb = (c & 0x1F) << 3; cb |= cb >> 5;
        ctx.fillStyle = `rgb(${cr},${cg},${cb})`;
      }
      if (circle) {
        ctx.beginPath();
        ctx.arc((x + 0.5) * cell, (y + 0.5) * cell, r, 0, Math.PI * 2);
        ctx.fill();
      } else if (pad === 0) {
        const x0 = Math.round(x * cell);
        const x1 = Math.round((x + 1) * cell);
        ctx.fillRect(x0, y0, x1 - x0, y1 - y0);
      } else {
        ctx.fillRect(x * cell + inset, y * cell + inset, dot, dot);
      }
    }
  }
}

function scheduleDraw() {
  if (!rafId) rafId = requestAnimationFrame(renderFrame);
}

function decodePacket(fmt, w, h, data) {
  const total = w * h;
  if (total <= 0) return;
  if (pixels.length !== total) pixels = new Uint16Array(total);
  if (fmt === 1) {
    if (data.length < total * 2) return;
    for (let i = 0; i < total; i++) {
      pixels[i] = data[i * 2] | (data[i * 2 + 1] << 8);
    }
  } else if (fmt === 2) {
    let di = 0;
    let pi = 0;
    while (di < data.length && pi < total) {
      const ctrl = data[di++];
      if (ctrl < 128) {
        const count = ctrl + 1;
        for (let k = 0; k < count && di + 1 < data.length && pi < total; k++) {
          pixels[pi++] = data[di] | (data[di + 1] << 8);
          di += 2;
        }
      } else {
        const count = (ctrl - 128) + 2;
        if (di + 1 >= data.length) break;
        const val = data[di] | (data[di + 1] << 8);
        di += 2;
        const end = Math.min(total, pi + count);
        while (pi < end) pixels[pi++] = val;
      }
    }
  } else {
    return;
  }
  frameW = w;
  frameH = h;
  dirty = true;
  scheduleDraw();
}

function active() { return visible && !offscreen; }

async function connect() {
  if (!active() || ac) return;
  ac = new AbortController();
  try {
    const res = await fetch(streamUrl, { cache: "no-store", signal: ac.signal });
    if (!res.ok || !res.body) throw new Error("stream error");
    const reader = res.body.getReader();
    let buf = new Uint8Array(4096);
    let len = 0;
    while (active()) {
      const { value, done } = await reader.read();
      if (done) break;
      if (len + value.length > buf.length) {
        const next = new Uint8Array(Math.max(buf.length * 2, len + value.length));
        next.set(buf.subarray(0, len));
        buf = next;
      }
      buf.set(value, len);
      len += value.length;
      while (len >= 10) {
        if (buf[0] !== 0x45) throw new Error("bad magic");
        const fmt = buf[1];
        const w = buf[2] | (buf[3] << 8);
        const h = buf[4] | (buf[5] << 8);
        const plen = (buf[6] | (buf[7] << 8) | (buf[8] << 16) | (buf[9] << 24)) >>> 0;
        if (len < 10 + plen) break;
        if (fmt === 1 || fmt === 2) {
          decodePacket(fmt, w, h, buf.subarray(10, 10 + plen));
        }
        const rem = len - (10 + plen);
        if (rem > 0) buf.copyWithin(0, 10 + plen, len);
        len = rem;
      }
    }
  } catch (err) {
    if (err && err.name === "AbortError") return;
  } finally {
    ac = null;
  }
  if (active()) {
    clearTimeout(timer);
    timer = setTimeout(connect, 1000);
  }
}

function sync() {
  if (active()) {
    clearTimeout(timer);
    timer = 0;
    if (!ac) connect();
  } else {
    clearTimeout(timer);
    timer = 0;
    if (ac) { ac.abort(); ac = null; }
  }
}

document.addEventListener("visibilitychange", () => { visible = !document.hidden; sync(); });
const onResize = () => { if (frameW > 0 && frameH > 0) { dirty = true; scheduleDraw(); } };
if ("ResizeObserver" in window) {
  new ResizeObserver(onResize).observe(stage);
} else {
  window.addEventListener("resize", onResize);
}
if ("contentVisibility" in document.documentElement.style) {
  stage.addEventListener("contentvisibilityautostatechange", (e) => { offscreen = e.skipped; sync(); });
} else if ("IntersectionObserver" in window) {
  new IntersectionObserver((entries) => {
    offscreen = !entries.some((e) => e.isIntersecting);
    sync();
  }).observe(stage);
}
sync();
</script>
</body>
</html>)HTML";

size_t encode_frame_rgb565_into(const uint16_t* pixels, uint16_t width,
                                uint16_t height, uint8_t* dst,
                                size_t raw_size) {
  const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
  uint8_t* payload = dst + FRAME_HEADER_SIZE;
  auto get_pixel = [pixels](size_t idx) -> uint16_t {
    return pixels != nullptr ? pixels[idx] : 0;
  };

  size_t rle_pos = 0;
  bool rle_fits = true;
  size_t i = 0;
  while (i < total) {
    const uint16_t p = get_pixel(i);
    size_t run = 1;
    while (i + run < total && run < 129 && get_pixel(i + run) == p) {
      ++run;
    }
    if (run >= 2) {
      if (rle_pos + 3 >= raw_size) {
        rle_fits = false;
        break;
      }
      payload[rle_pos++] = static_cast<uint8_t>(128 + (run - 2));
      payload[rle_pos++] = static_cast<uint8_t>(p & 0xFF);
      payload[rle_pos++] = static_cast<uint8_t>(p >> 8);
      i += run;
    } else {
      size_t lit = 1;
      while (i + lit < total && lit < 128) {
        if (i + lit + 1 < total &&
            get_pixel(i + lit) == get_pixel(i + lit + 1)) {
          break;
        }
        ++lit;
      }
      const size_t needed = 1 + lit * 2;
      if (rle_pos + needed >= raw_size) {
        rle_fits = false;
        break;
      }
      payload[rle_pos++] = static_cast<uint8_t>(lit - 1);
      for (size_t k = 0; k < lit; ++k) {
        const uint16_t lp = get_pixel(i + k);
        payload[rle_pos++] = static_cast<uint8_t>(lp & 0xFF);
        payload[rle_pos++] = static_cast<uint8_t>(lp >> 8);
      }
      i += lit;
    }
  }

  if (rle_fits && rle_pos < raw_size) {
    write_frame_header(dst, FRAME_FORMAT_RGB565_RLE, width, height,
                       static_cast<uint32_t>(rle_pos));
    return FRAME_HEADER_SIZE + rle_pos;
  }

  for (size_t idx = 0; idx < total; ++idx) {
    const uint16_t p = get_pixel(idx);
    payload[idx * 2] = static_cast<uint8_t>(p & 0xFF);
    payload[idx * 2 + 1] = static_cast<uint8_t>(p >> 8);
  }
  write_frame_header(dst, FRAME_FORMAT_RGB565_RAW, width, height,
                     static_cast<uint32_t>(raw_size));
  return FRAME_HEADER_SIZE + raw_size;
}

}  // namespace

size_t encode_frame_rgb565(const uint16_t* pixels, uint16_t width,
                           uint16_t height, std::vector<uint8_t>& out) {
  const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
  if (total > (std::numeric_limits<size_t>::max() - FRAME_HEADER_SIZE) / 2) {
    out.clear();
    return 0;
  }
  const size_t raw_size = total * 2;
  out.resize(FRAME_HEADER_SIZE + raw_size);
  const size_t used =
      encode_frame_rgb565_into(pixels, width, height, out.data(), raw_size);
  out.resize(used);
  return used;
}

size_t encode_frame_rgb565(const uint16_t* pixels, uint16_t width,
                           uint16_t height, RAMBuffer<uint8_t>& out) {
  const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
  if (total > (std::numeric_limits<size_t>::max() - FRAME_HEADER_SIZE) / 2) {
    out.reset();
    return 0;
  }
  const size_t raw_size = total * 2;
  if (!out.resize(FRAME_HEADER_SIZE + raw_size)) return 0;
  const size_t used =
      encode_frame_rgb565_into(pixels, width, height, out.data(), raw_size);
  out.resize(used);
  return used;
}

struct ElementComponentHandler::StreamSession {
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  ElementComponentHandler* owner{nullptr};
  httpd_handle_t hd{nullptr};
  std::atomic<int> fd{0};
  std::atomic<bool> send_work_queued{false};
  std::atomic<bool> close_work_queued{false};
  std::atomic<bool> lru_work_queued{false};
  std::atomic<bool> has_pending_data{false};
  std::atomic<bool> close_requested{false};
  uint32_t min_interval_ms{40};
  uint32_t last_send_ms{0};
  uint32_t last_lru_refresh_ms{0};
  std::atomic<uint32_t> stall_started_ms{0};
  std::atomic<bool> stall_timer_active{false};
  bool has_sent_frame{false};
  uint32_t last_sent_seq{0};
  std::mutex send_mutex;
  std::vector<uint8_t> pending_chunk;
  size_t pending_offset{0};

  std::atomic<uint32_t> ref_count{1};

  // Must only be called on the httpd task.
  bool owns_session(int current_fd) const {
    return current_fd != 0 && httpd_sess_get_ctx(hd, current_fd) == this;
  }

  void retain() { ref_count.fetch_add(1, std::memory_order_relaxed); }

  void release() {
    if (ref_count.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      delete this;
    }
  }

  void detach_and_release() {
    {
      std::lock_guard<std::mutex> lock(send_mutex);
      owner = nullptr;
    }
    close_requested.store(true, std::memory_order_release);
    release();
  }

  static void destroy(void* ptr) {
    auto* session = static_cast<StreamSession*>(ptr);
    {
      std::lock_guard<std::mutex> lock(session->send_mutex);
      if (session->fd.exchange(0, std::memory_order_acq_rel) != 0 &&
          session->owner != nullptr) {
        session->owner->active_socket_count_.fetch_sub(
            1, std::memory_order_relaxed);
      }
    }
    session->release();
  }
#endif
};

ElementComponentHandler::~ElementComponentHandler() {
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  std::vector<StreamSession*> active;
  active.swap(sessions_);
  std::vector<StreamSession*> pending;
  {
    std::lock_guard<std::mutex> lock(pending_mutex_);
    pending.swap(pending_sessions_);
    has_pending_sessions_.store(false, std::memory_order_relaxed);
  }
  for (StreamSession* session : active) {
    session->detach_and_release();
  }
  for (StreamSession* session : pending) {
    session->detach_and_release();
  }
#else
  for (StreamSession* session : sessions_) {
    delete session;
  }
  sessions_.clear();
  std::lock_guard<std::mutex> lock(pending_mutex_);
  for (StreamSession* session : pending_sessions_) {
    delete session;
  }
  pending_sessions_.clear();
#endif
}

ElementComponentHandler* register_web_server_handler(
    ElementComponent* component) {
  auto* web_server_base = web_server_base::global_web_server_base;
  if (web_server_base == nullptr) {
    return nullptr;
  }
  auto* handler = new ElementComponentHandler(component);
  web_server_base->add_handler(handler);
  return handler;
}

bool ElementComponentHandler::canHandle(AsyncWebServerRequest* request) const {
  if (request->method() == HTTP_GET) {
    if (request_url_equals(request, "/preview") ||
        request_url_equals(request, "/stream")) {
      return true;
    }
  }
  return false;
}

void ElementComponentHandler::handleRequest(AsyncWebServerRequest* request) {
  if (request_url_equals(request, "/stream")) {
    handle_stream_request_(request);
    return;
  }
  handle_preview_request_(request);
}

void ElementComponentHandler::handle_preview_request_(
    AsyncWebServerRequest* request) {
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  AsyncWebServerResponse* response = request->beginResponse(
      200, "text/html; charset=utf-8",
      reinterpret_cast<const uint8_t*>(kPreviewHtml), sizeof(kPreviewHtml) - 1);
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
#else
  AsyncResponseStream* stream =
      request->beginResponseStream("text/html; charset=utf-8");
  stream->addHeader("Cache-Control", "no-store");
  write_bytes(stream, reinterpret_cast<const uint8_t*>(kPreviewHtml),
              sizeof(kPreviewHtml) - 1);
  request->send(stream);
#endif
}

bool ElementComponentHandler::has_clients() const {
  return !sessions_.empty() ||
         has_pending_sessions_.load(std::memory_order_acquire);
}

bool ElementComponentHandler::wants_frame(uint32_t now) const {
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  for (const StreamSession* session : sessions_) {
    if (session->close_requested.load(std::memory_order_acquire) ||
        session->fd.load(std::memory_order_acquire) == 0) {
      continue;
    }
    if (session->has_pending_data.load(std::memory_order_acquire)) continue;
    if (!session->has_sent_frame ||
        elapsed_ms(now, session->last_send_ms) >= session->min_interval_ms) {
      return true;
    }
  }
#endif
  return false;
}

void ElementComponentHandler::publish_frame(const uint16_t* pixels, int width,
                                            int height, uint32_t now) {
  if (pixels == nullptr || width <= 0 || height <= 0) return;
  const size_t count = static_cast<size_t>(width) * static_cast<size_t>(height);
  const bool changed =
      !has_last_frame_ || last_width_ != width || last_height_ != height ||
      last_frame_.size() != count ||
      std::memcmp(last_frame_.data(), pixels, count * sizeof(uint16_t)) != 0;
  if (changed) {
    if (encode_frame_rgb565(pixels, static_cast<uint16_t>(width),
                            static_cast<uint16_t>(height), encoded_buf_) == 0) {
      has_last_frame_ = false;
      encoded_buf_.reset();
      return;
    }
    if (last_frame_.resize(count)) {
      std::memcpy(last_frame_.data(), pixels, count * sizeof(uint16_t));
      has_last_frame_ = true;
    } else {
      has_last_frame_ = false;
    }
    last_width_ = width;
    last_height_ = height;
    ++frame_seq_;
  }
  send_to_ready_sessions_(now, false);
}

void ElementComponentHandler::push_black_frame(int width, int height,
                                               uint32_t now) {
  adopt_pending_sessions_();
  if (width <= 0 || height <= 0) return;
  const size_t count = static_cast<size_t>(width) * static_cast<size_t>(height);
  if (encode_frame_rgb565(nullptr, static_cast<uint16_t>(width),
                          static_cast<uint16_t>(height), encoded_buf_) == 0) {
    has_last_frame_ = false;
    encoded_buf_.reset();
    return;
  }
  if (last_frame_.assign(count, 0)) {
    has_last_frame_ = true;
  } else {
    has_last_frame_ = false;
  }
  last_width_ = width;
  last_height_ = height;
  ++frame_seq_;
  send_to_ready_sessions_(now, true);
}

void ElementComponentHandler::adopt_pending_sessions_() {
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  if (!has_pending_sessions_.load(std::memory_order_acquire)) return;
  std::vector<StreamSession*> incoming;
  {
    std::lock_guard<std::mutex> lock(pending_mutex_);
    incoming.swap(pending_sessions_);
    has_pending_sessions_.store(false, std::memory_order_relaxed);
  }
  for (StreamSession* session : incoming) {
    if (session->fd.load(std::memory_order_acquire) == 0) {
      session->detach_and_release();
      continue;
    }
    sessions_.push_back(session);
  }
#endif
}

void ElementComponentHandler::send_to_ready_sessions_(uint32_t now,
                                                      bool force) {
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  if (encoded_buf_.empty()) return;
  for (StreamSession* session : sessions_) {
    if (session->close_requested.load(std::memory_order_acquire) ||
        session->fd.load(std::memory_order_acquire) == 0) {
      continue;
    }
    if (session->has_pending_data.load(std::memory_order_acquire)) continue;
    if (session->has_sent_frame && session->last_sent_seq == frame_seq_) {
      continue;
    }
    if (!force && session->has_sent_frame &&
        elapsed_ms(now, session->last_send_ms) < session->min_interval_ms) {
      continue;
    }
    if (send_chunk_(session, encoded_buf_.data(), encoded_buf_.size(), now)) {
      session->has_sent_frame = true;
      session->last_sent_seq = frame_seq_;
      session->last_send_ms = now;
    }
  }
#endif
}

void ElementComponentHandler::poll(uint32_t now) {
#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
  adopt_pending_sessions_();
  for (size_t i = 0; i < sessions_.size();) {
    StreamSession* session = sessions_[i];
    if (session->fd.load(std::memory_order_acquire) == 0) {
      session->detach_and_release();
      sessions_[i] = sessions_.back();
      sessions_.pop_back();
      continue;
    }
    if (session->has_pending_data.load(std::memory_order_acquire)) {
      drain_pending_(session, now);
    }
    if (!session->close_requested.load(std::memory_order_acquire) &&
        session->fd.load(std::memory_order_acquire) != 0) {
      refresh_lru_(session, now);
      if (!session->has_pending_data.load(std::memory_order_acquire) &&
          elapsed_ms(now, session->last_send_ms) >= KEEPALIVE_INTERVAL_MS) {
        uint8_t keepalive[FRAME_HEADER_SIZE];
        write_frame_header(keepalive, FRAME_FORMAT_KEEPALIVE,
                           static_cast<uint16_t>(last_width_),
                           static_cast<uint16_t>(last_height_), 0);
        if (send_chunk_(session, keepalive, sizeof(keepalive), now)) {
          session->last_send_ms = now;
        }
      }
    }
    ++i;
  }
#endif
}

#if defined(USE_ESP32) || defined(ELEMENTS_TEST_ESP32_STREAM)
int ElementComponentHandler::nonblocking_send_(httpd_handle_t /*hd*/,
                                               int sockfd, const char* buf,
                                               size_t buf_len, int flags) {
  if (buf == nullptr) return HTTPD_SOCK_ERR_INVALID;
  int ret = send(sockfd, buf, buf_len, flags | MSG_DONTWAIT);
  if (ret < 0) {
    if (errno == EAGAIN || errno == EWOULDBLOCK) return HTTPD_SOCK_ERR_TIMEOUT;
    return HTTPD_SOCK_ERR_FAIL;
  }
  return ret;
}

void ElementComponentHandler::refresh_lru_work_(void* arg) {
  auto* session = static_cast<StreamSession*>(arg);
  const int fd = session->fd.load(std::memory_order_acquire);
  if (session->owns_session(fd)) {
    httpd_sess_update_lru_counter(session->hd, fd);
  }
  session->lru_work_queued.store(false, std::memory_order_release);
  session->release();
}

void ElementComponentHandler::close_session_work_(void* arg) {
  auto* session = static_cast<StreamSession*>(arg);
  const int fd = session->fd.load(std::memory_order_acquire);
  if (session->owns_session(fd)) {
    shutdown(fd, SHUT_RDWR);
  }
  session->close_work_queued.store(false, std::memory_order_release);
  session->release();
}

void ElementComponentHandler::request_close_(StreamSession* session) {
  bool expected = false;
  if (!session->close_requested.compare_exchange_strong(
          expected, true, std::memory_order_acq_rel)) {
    return;
  }
  {
    std::lock_guard<std::mutex> lock(session->send_mutex);
    session->pending_chunk.clear();
    session->pending_offset = 0;
    session->stall_started_ms.store(0, std::memory_order_relaxed);
    session->stall_timer_active.store(false, std::memory_order_release);
    session->has_pending_data.store(false, std::memory_order_release);
  }
  if (session->fd.load(std::memory_order_acquire) == 0 ||
      session->close_work_queued.exchange(true, std::memory_order_acq_rel)) {
    return;
  }
  session->retain();
  if (httpd_queue_work(session->hd,
                       &ElementComponentHandler::close_session_work_,
                       session) != ESP_OK) {
    session->close_work_queued.store(false, std::memory_order_release);
    session->release();
  }
}

void ElementComponentHandler::refresh_lru_(StreamSession* session,
                                           uint32_t now) {
  if (session->has_pending_data.load(std::memory_order_acquire) ||
      session->fd.load(std::memory_order_acquire) == 0) {
    return;
  }
  if (elapsed_ms(now, session->last_lru_refresh_ms) < LRU_REFRESH_INTERVAL_MS ||
      session->lru_work_queued.load(std::memory_order_acquire)) {
    return;
  }
  session->last_lru_refresh_ms = now;
  session->lru_work_queued.store(true, std::memory_order_release);
  session->retain();
  if (httpd_queue_work(session->hd, &ElementComponentHandler::refresh_lru_work_,
                       session) != ESP_OK) {
    session->lru_work_queued.store(false, std::memory_order_release);
    session->release();
  }
}

void ElementComponentHandler::send_work_(void* arg) {
  auto* session = static_cast<StreamSession*>(arg);
  const int fd = session->fd.load(std::memory_order_acquire);
  if (!session->close_requested.load(std::memory_order_acquire) &&
      session->owns_session(fd)) {
    std::lock_guard<std::mutex> lock(session->send_mutex);
    while (session->pending_offset < session->pending_chunk.size()) {
      const size_t remaining =
          session->pending_chunk.size() - session->pending_offset;
      const ssize_t sent =
          send(fd, session->pending_chunk.data() + session->pending_offset,
               remaining, MSG_DONTWAIT);
      if (sent > 0) {
        session->pending_offset += static_cast<size_t>(sent);
        session->stall_started_ms.store(millis(), std::memory_order_relaxed);
      } else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        break;
      } else {
        session->pending_chunk.clear();
        session->pending_offset = 0;
        session->stall_started_ms.store(0, std::memory_order_relaxed);
        session->stall_timer_active.store(false, std::memory_order_release);
        session->has_pending_data.store(false, std::memory_order_release);
        session->close_requested.store(true, std::memory_order_release);
        shutdown(fd, SHUT_RDWR);
        break;
      }
    }
    if (session->pending_offset >= session->pending_chunk.size() &&
        session->has_pending_data.load(std::memory_order_relaxed)) {
      session->pending_chunk.clear();
      session->pending_offset = 0;
      session->stall_started_ms.store(0, std::memory_order_relaxed);
      session->stall_timer_active.store(false, std::memory_order_release);
      session->has_pending_data.store(false, std::memory_order_release);
    }
  } else {
    std::lock_guard<std::mutex> lock(session->send_mutex);
    session->pending_chunk.clear();
    session->pending_offset = 0;
    session->stall_started_ms.store(0, std::memory_order_relaxed);
    session->stall_timer_active.store(false, std::memory_order_release);
    session->has_pending_data.store(false, std::memory_order_release);
  }
  session->send_work_queued.store(false, std::memory_order_release);
  session->release();
}

void ElementComponentHandler::queue_send_work_(StreamSession* session) {
  bool expected = false;
  if (!session->send_work_queued.compare_exchange_strong(
          expected, true, std::memory_order_acq_rel)) {
    return;
  }
  session->retain();
  if (httpd_queue_work(session->hd, &ElementComponentHandler::send_work_,
                       session) != ESP_OK) {
    session->send_work_queued.store(false, std::memory_order_release);
    session->release();
  }
}

bool ElementComponentHandler::send_chunk_(StreamSession* session,
                                          const uint8_t* data, size_t len,
                                          uint32_t now) {
  if (session->close_requested.load(std::memory_order_acquire) ||
      session->fd.load(std::memory_order_acquire) == 0 ||
      session->has_pending_data.load(std::memory_order_acquire)) {
    return false;
  }

  char hdr[16];
  const int hdr_len = std::snprintf(hdr, sizeof(hdr), "%zx\r\n", len);
  if (hdr_len <= 0) return false;
  static constexpr char kCrlf[] = "\r\n";

  {
    std::lock_guard<std::mutex> lock(session->send_mutex);
    session->pending_chunk.clear();
    session->pending_chunk.reserve(static_cast<size_t>(hdr_len) + len + 2);
    session->pending_chunk.insert(
        session->pending_chunk.end(), reinterpret_cast<const uint8_t*>(hdr),
        reinterpret_cast<const uint8_t*>(hdr) + hdr_len);
    if (len > 0 && data != nullptr) {
      session->pending_chunk.insert(session->pending_chunk.end(), data,
                                    data + len);
    }
    session->pending_chunk.insert(session->pending_chunk.end(),
                                  reinterpret_cast<const uint8_t*>(kCrlf),
                                  reinterpret_cast<const uint8_t*>(kCrlf) + 2);
    session->pending_offset = 0;
    session->stall_started_ms.store(now, std::memory_order_relaxed);
    session->stall_timer_active.store(true, std::memory_order_release);
    session->has_pending_data.store(true, std::memory_order_release);
  }
  queue_send_work_(session);
  return true;
}

void ElementComponentHandler::drain_pending_(StreamSession* session,
                                             uint32_t now) {
  if (session->close_requested.load(std::memory_order_acquire) ||
      !session->has_pending_data.load(std::memory_order_acquire)) {
    return;
  }
  const uint32_t stall_ms =
      session->stall_started_ms.load(std::memory_order_relaxed);
  if (session->stall_timer_active.load(std::memory_order_acquire) &&
      elapsed_ms(now, stall_ms) >= SEND_STALL_TIMEOUT_MS) {
    request_close_(session);
    return;
  }
  queue_send_work_(session);
}

void ElementComponentHandler::handle_stream_request_(
    AsyncWebServerRequest* request) {
  uint32_t fps = DEFAULT_STREAM_FPS;
  if (!parse_fps_param(request, fps)) return;

  // Reap dead pending sessions here too in case ElementComponent::loop() is
  // disabled while the display is off.
  {
    std::vector<StreamSession*> dead_pending;
    {
      std::lock_guard<std::mutex> lock(pending_mutex_);
      for (size_t i = 0; i < pending_sessions_.size();) {
        if (pending_sessions_[i]->fd.load(std::memory_order_acquire) == 0) {
          dead_pending.push_back(pending_sessions_[i]);
          pending_sessions_[i] = pending_sessions_.back();
          pending_sessions_.pop_back();
        } else {
          ++i;
        }
      }
      if (pending_sessions_.empty()) {
        has_pending_sessions_.store(false, std::memory_order_relaxed);
      }
    }
    for (StreamSession* dead : dead_pending) {
      dead->detach_and_release();
    }
  }

  if (active_socket_count_.load(std::memory_order_relaxed) >=
      MAX_STREAM_CLIENTS) {
    request->send(503, "text/plain", "Too many preview streams.");
    return;
  }

  const int cw = component_->get_width();
  const int ch = component_->get_height();
  const uint16_t width = cw > 0 ? static_cast<uint16_t>(cw) : 0;
  const uint16_t height = ch > 0 ? static_cast<uint16_t>(ch) : 0;

  RAMBuffer<uint8_t> init_packet;
  bool sent_initial_frame = false;
  if (!component_->is_enabled() && width > 0 && height > 0) {
    if (encode_frame_rgb565(nullptr, width, height, init_packet) > 0) {
      sent_initial_frame = true;
    }
  }
  if (!sent_initial_frame) {
    if (!init_packet.resize(FRAME_HEADER_SIZE)) {
      request->send(500, "text/plain", "Out of memory.");
      return;
    }
    write_frame_header(init_packet.data(), FRAME_FORMAT_KEEPALIVE, width,
                       height, 0);
  }

  auto* session = new (std::nothrow) StreamSession();
  if (session == nullptr) {
    request->send(500, "text/plain", "Out of memory.");
    return;
  }

  httpd_req_t* req = *request;
  httpd_resp_set_status(req, HTTPD_200);
  httpd_resp_set_type(req, "application/octet-stream");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "Connection", "keep-alive");
  httpd_resp_set_hdr(req, "X-Accel-Buffering", "no");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  const int fd = httpd_req_to_sockfd(req);
  int nodelay = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

  if (httpd_resp_send_chunk(
          req, reinterpret_cast<const char*>(init_packet.data()),
          static_cast<ssize_t>(init_packet.size())) != ESP_OK) {
    httpd_resp_send_chunk(req, nullptr, 0);
    session->release();
    return;
  }

  if (req->sess_ctx != nullptr && req->free_ctx != nullptr) {
    req->free_ctx(req->sess_ctx);
  }
  session->owner = this;
  session->hd = req->handle;
  session->fd.store(fd);
  session->min_interval_ms = 1000 / fps;
  session->last_send_ms = millis();
  session->last_lru_refresh_ms = session->last_send_ms;
  session->has_sent_frame = sent_initial_frame;

  active_socket_count_.fetch_add(1, std::memory_order_relaxed);
  session->retain();
  req->sess_ctx = session;
  req->free_ctx = StreamSession::destroy;
  httpd_sess_set_send_override(session->hd, fd,
                               &ElementComponentHandler::nonblocking_send_);

  {
    std::lock_guard<std::mutex> lock(pending_mutex_);
    pending_sessions_.push_back(session);
    has_pending_sessions_.store(true, std::memory_order_release);
  }
  if (component_ != nullptr) {
    auto guard = component_->lock();
    component_->enable_loop();
  }
}
#else
void ElementComponentHandler::handle_stream_request_(
    AsyncWebServerRequest* request) {
  uint32_t fps = DEFAULT_STREAM_FPS;
  if (!parse_fps_param(request, fps)) return;

  const int width = component_->get_width();
  const int height = component_->get_height();
  if (width <= 0 || height <= 0) {
    request->send(400, "text/plain", "Invalid display dimensions.");
    return;
  }

  RAMBuffer<uint8_t> packet;
  bool alloc_failed = false;
  {
    auto guard = component_->lock();
    if (!component_->is_enabled()) {
      if (encode_frame_rgb565(nullptr, static_cast<uint16_t>(width),
                              static_cast<uint16_t>(height), packet) == 0) {
        alloc_failed = true;
      }
    } else if (has_last_frame_ && last_width_ == width &&
               last_height_ == height && !encoded_buf_.empty()) {
      if (!packet.resize(encoded_buf_.size())) {
        alloc_failed = true;
      } else {
        std::memcpy(packet.data(), encoded_buf_.data(), encoded_buf_.size());
      }
    } else {
      Surface surface;
      if (!surface.resize(width, height, Surface::Format::RGB565)) {
        alloc_failed = true;
      } else {
        surface.clear({0, 0, 0, 255});
        component_->draw(surface, true);
        if (encode_frame_rgb565(
                reinterpret_cast<const uint16_t*>(surface.row_ptr(0)),
                static_cast<uint16_t>(width), static_cast<uint16_t>(height),
                packet) == 0) {
          alloc_failed = true;
        }
      }
    }
  }
  if (alloc_failed) {
    request->send(500, "text/plain", "Unable to allocate display buffer.");
    return;
  }

  AsyncResponseStream* stream =
      request->beginResponseStream("application/octet-stream");
  stream->addHeader("Cache-Control", "no-store");
  write_bytes(stream, packet.data(), packet.size());
  request->send(stream);
}
#endif

}  // namespace esphome::elements

#endif
