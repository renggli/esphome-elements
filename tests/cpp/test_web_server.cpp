#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "component.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"
#include "web_server.h"

namespace esphome::elements::test {

namespace {

std::vector<uint16_t> decode_frame_packet(const uint8_t* pkt_data,
                                          size_t pkt_size, uint16_t& width_out,
                                          uint16_t& height_out,
                                          uint8_t& format_out) {
  if (pkt_data == nullptr || pkt_size < FRAME_HEADER_SIZE ||
      pkt_data[0] != FRAME_MAGIC) {
    return {};
  }
  format_out = pkt_data[1];
  width_out = static_cast<uint16_t>(pkt_data[2] | (pkt_data[3] << 8));
  height_out = static_cast<uint16_t>(pkt_data[4] | (pkt_data[5] << 8));
  const uint32_t plen = static_cast<uint32_t>(pkt_data[6]) |
                        (static_cast<uint32_t>(pkt_data[7]) << 8) |
                        (static_cast<uint32_t>(pkt_data[8]) << 16) |
                        (static_cast<uint32_t>(pkt_data[9]) << 24);
  if (pkt_size != FRAME_HEADER_SIZE + plen) return {};

  const size_t total = static_cast<size_t>(width_out) * height_out;
  std::vector<uint16_t> out;
  out.reserve(total);

  const uint8_t* data = pkt_data + FRAME_HEADER_SIZE;
  if (format_out == FRAME_FORMAT_RGB565_RAW) {
    if (plen != total * 2) return {};
    for (size_t i = 0; i < total; ++i) {
      out.push_back(
          static_cast<uint16_t>(data[i * 2] | (data[i * 2 + 1] << 8)));
    }
    return out;
  }
  if (format_out == FRAME_FORMAT_RGB565_RLE) {
    size_t di = 0;
    while (di < plen && out.size() < total) {
      const uint8_t ctrl = data[di++];
      if (ctrl < 128) {
        const size_t count = static_cast<size_t>(ctrl) + 1;
        for (size_t k = 0; k < count && di + 1 < plen && out.size() < total;
             ++k) {
          out.push_back(static_cast<uint16_t>(data[di] | (data[di + 1] << 8)));
          di += 2;
        }
      } else {
        const size_t count = static_cast<size_t>(ctrl - 128) + 2;
        if (di + 1 >= plen) break;
        const uint16_t val =
            static_cast<uint16_t>(data[di] | (data[di + 1] << 8));
        di += 2;
        for (size_t k = 0; k < count && out.size() < total; ++k) {
          out.push_back(val);
        }
      }
    }
    return out;
  }
  return {};
}

std::vector<uint16_t> decode_frame_packet(const std::vector<uint8_t>& pkt,
                                          uint16_t& width_out,
                                          uint16_t& height_out,
                                          uint8_t& format_out) {
  return decode_frame_packet(pkt.data(), pkt.size(), width_out, height_out,
                             format_out);
}

std::vector<uint16_t> decode_frame_packet(const RAMBuffer<uint8_t>& pkt,
                                          uint16_t& width_out,
                                          uint16_t& height_out,
                                          uint8_t& format_out) {
  return decode_frame_packet(pkt.data(), pkt.size(), width_out, height_out,
                             format_out);
}

}  // namespace

TEST(WebServer, EncodeFrameRgb565AndRleRoundTrip) {
  // 1. All-black 32x32 frame compresses heavily with RLE
  RAMBuffer<uint8_t> out;
  const size_t black_bytes = encode_frame_rgb565(nullptr, 32, 32, out);
  EXPECT_EQ(black_bytes, out.size());
  EXPECT_LT(black_bytes, size_t(64));
  uint16_t w = 0, h = 0;
  uint8_t fmt = 0;
  auto decoded = decode_frame_packet(out, w, h, fmt);
  EXPECT_EQ(fmt, FRAME_FORMAT_RGB565_RLE);
  EXPECT_EQ(w, uint16_t(32));
  EXPECT_EQ(h, uint16_t(32));
  ASSERT_TRUE(decoded.size() == 1024);
  for (uint16_t p : decoded) {
    EXPECT_EQ(p, uint16_t(0));
  }

  // 2. Mixed literal + long repeat runs round-trip identically
  std::vector<uint16_t> mixed(200, 0);
  mixed[0] = color_to_rgb565(Color(255, 0, 0));
  mixed[1] = color_to_rgb565(Color(0, 255, 0));
  mixed[2] = color_to_rgb565(Color(0, 0, 255));
  for (int i = 10; i < 150; ++i) {
    mixed[i] = 0x1234;
  }
  mixed[199] = 0xFFFF;
  encode_frame_rgb565(mixed.data(), 20, 10, out);
  decoded = decode_frame_packet(out, w, h, fmt);
  EXPECT_EQ(fmt, FRAME_FORMAT_RGB565_RLE);
  ASSERT_TRUE(decoded.size() == mixed.size());
  for (size_t i = 0; i < mixed.size(); ++i) {
    EXPECT_EQ(decoded[i], mixed[i]);
  }

  // 3. Incompressible noisy frame falls back to RAW RGB565
  std::vector<uint16_t> noisy(16);
  for (size_t i = 0; i < noisy.size(); ++i) {
    noisy[i] = static_cast<uint16_t>(0x1001 + i * 137);
  }
  encode_frame_rgb565(noisy.data(), 4, 4, out);
  decoded = decode_frame_packet(out, w, h, fmt);
  EXPECT_EQ(fmt, FRAME_FORMAT_RGB565_RAW);
  EXPECT_EQ(out.size(), FRAME_HEADER_SIZE + noisy.size() * 2);
  ASSERT_TRUE(decoded.size() == noisy.size());
  for (size_t i = 0; i < noisy.size(); ++i) {
    EXPECT_EQ(decoded[i], noisy[i]);
  }
}

TEST(WebServer, SurfaceCaptureCopiesRgb565AndRespectsClip) {
  Surface surface;
  ASSERT_TRUE(surface.resize(4, 3, Surface::Format::RGB888));
  surface.clear();
  Canvas canvas(surface);

  const Color red(248, 0, 0);
  const Color green(0, 252, 0);
  {
    auto clip = canvas.push_clip(Rect<float>{1, 0, 2, 2});
    canvas.set_pixel(0, 0, red);    // clipped out
    canvas.set_pixel(1, 0, red);    // inside
    canvas.set_pixel(2, 1, green);  // inside
    canvas.set_pixel(3, 1, red);    // clipped out
  }

  std::vector<uint16_t> buf(12, 0);
  surface.copy_rgb565_to(buf.data());

  EXPECT_EQ(buf[0], uint16_t(0));
  EXPECT_EQ(buf[1], color_to_rgb565(red));
  EXPECT_EQ(buf[2 + 1 * 4], color_to_rgb565(green));
  EXPECT_EQ(buf[3 + 1 * 4], uint16_t(0));
}

TEST(WebServer, HandlerRoutesStreamFrameAndPreviewHtml) {
  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(4, 3);
  MockElement root;
  root.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.set_pixel(static_cast<int>(b.x), static_cast<int>(b.y), Color(248, 0, 0));
    c.set_pixel(static_cast<int>(b.x) + 3, static_cast<int>(b.y) + 2,
                Color(0, 252, 0));
  };

  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

  // Route matching
  AsyncWebServerRequest bad_method(HTTP_POST, "/stream");
  EXPECT_FALSE(handler->canHandle(&bad_method));
  AsyncWebServerRequest bad_preview(HTTP_POST, "/preview");
  EXPECT_FALSE(handler->canHandle(&bad_preview));
  AsyncWebServerRequest old_bmp(HTTP_GET, "/icon.bmp");
  EXPECT_FALSE(handler->canHandle(&old_bmp));
  AsyncWebServerRequest ok_stream(HTTP_GET, "/stream");
  EXPECT_TRUE(handler->canHandle(&ok_stream));
  AsyncWebServerRequest ok_preview(HTTP_GET, "/preview");
  EXPECT_TRUE(handler->canHandle(&ok_preview));

  // Invalid fps returns 400
  AsyncWebServerRequest bad_fps(HTTP_GET, "/stream");
  bad_fps.set_param("fps", "0");
  handler->handleRequest(&bad_fps);
  EXPECT_EQ(bad_fps.response_code(), 400);

  // Valid /stream returns framed RGB565 packet with Cache-Control: no-store
  handler->handleRequest(&ok_stream);
  EXPECT_EQ(ok_stream.response_code(), 200);
  EXPECT_EQ(ok_stream.response_content_type(), "application/octet-stream");
  EXPECT_EQ(ok_stream.response_header("Cache-Control"), "no-store");
  EXPECT_TRUE(root.last_draw_ctx.read_only);

  uint16_t w = 0, h = 0;
  uint8_t fmt = 0;
  auto pixels = decode_frame_packet(ok_stream.response_bytes(), w, h, fmt);
  EXPECT_EQ(w, uint16_t(4));
  EXPECT_EQ(h, uint16_t(3));
  ASSERT_TRUE(pixels.size() == 12);
  EXPECT_EQ(pixels[0], color_to_rgb565(Color(248, 0, 0)));
  EXPECT_EQ(pixels[3 + 2 * 4], color_to_rgb565(Color(0, 252, 0)));

  // Disabled component streams an all-black frame
  comp.set_enabled(false);
  AsyncWebServerRequest disabled_stream(HTTP_GET, "/stream");
  handler->handleRequest(&disabled_stream);
  EXPECT_EQ(disabled_stream.response_code(), 200);
  pixels = decode_frame_packet(disabled_stream.response_bytes(), w, h, fmt);
  ASSERT_TRUE(pixels.size() == 12);
  for (uint16_t p : pixels) {
    EXPECT_EQ(p, uint16_t(0));
  }

  // Re-enabling without connected stream clients still serves live pixels
  // (disable must not poison the cached frame on non-ESP32 targets).
  comp.set_enabled(true);
  AsyncWebServerRequest reenabled_stream(HTTP_GET, "/stream");
  handler->handleRequest(&reenabled_stream);
  EXPECT_EQ(reenabled_stream.response_code(), 200);
  pixels = decode_frame_packet(reenabled_stream.response_bytes(), w, h, fmt);
  ASSERT_TRUE(pixels.size() == 12);
  EXPECT_EQ(pixels[0], color_to_rgb565(Color(248, 0, 0)));
  EXPECT_EQ(pixels[3 + 2 * 4], color_to_rgb565(Color(0, 252, 0)));

  // /preview serves self-contained HTML referencing <canvas and /stream
  handler->handleRequest(&ok_preview);
  EXPECT_EQ(ok_preview.response_code(), 200);
  EXPECT_EQ(ok_preview.response_content_type(), "text/html; charset=utf-8");
  EXPECT_EQ(ok_preview.response_header("Cache-Control"), "no-store");
  std::string html(ok_preview.response_bytes().begin(),
                   ok_preview.response_bytes().end());
  EXPECT_TRUE(html.find("<canvas") != std::string::npos);
  EXPECT_TRUE(html.find("/stream") != std::string::npos);
}

TEST(WebServer, EncodeFrameLarge320x480RoundTrip) {
  constexpr uint16_t kW = 320;
  constexpr uint16_t kH = 480;
  std::vector<uint16_t> pixels(static_cast<size_t>(kW) * kH);
  for (size_t i = 0; i < pixels.size(); ++i) {
    pixels[i] = static_cast<uint16_t>((i * 2654435761u) >> 16);
  }
  RAMBuffer<uint8_t> out;
  const size_t encoded = encode_frame_rgb565(pixels.data(), kW, kH, out);
  EXPECT_EQ(encoded, out.size());
  EXPECT_EQ(out.size(), FRAME_HEADER_SIZE + pixels.size() * 2);

  uint16_t dw = 0, dh = 0;
  uint8_t fmt = 0;
  auto decoded = decode_frame_packet(out, dw, dh, fmt);
  EXPECT_EQ(dw, kW);
  EXPECT_EQ(dh, kH);
  EXPECT_EQ(fmt, FRAME_FORMAT_RGB565_RAW);
  ASSERT_TRUE(decoded.size() == pixels.size());
  EXPECT_EQ(decoded[0], pixels[0]);
  EXPECT_EQ(decoded.back(), pixels.back());
}

TEST(WebServer, ConcurrentPublishAndStreamRequestSafe) {
  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(32, 32);
  MockElement root;
  std::atomic<uint8_t> tint{10};
  root.draw_callback = [&](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(tint.load(), 100, 150));
  };

  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

  comp.loop();
  comp.draw(disp, false);

  std::atomic<bool> stop{false};
  std::thread drawer([&]() {
    std::vector<uint16_t> buf(32 * 32);
    for (int i = 0; i < 80; ++i) {
      const uint8_t t = static_cast<uint8_t>(20 + (i % 200));
      tint.store(t);
      comp.draw(disp, false);
      std::fill(buf.begin(), buf.end(), color_to_rgb565(Color(t, 100, 150)));
      {
        auto guard = comp.lock();
        handler->publish_frame(buf.data(), 32, 32,
                               static_cast<uint32_t>(i * 20));
      }
    }
    stop.store(true);
  });

  while (!stop.load()) {
    AsyncWebServerRequest req(HTTP_GET, "/stream");
    handler->handleRequest(&req);
    EXPECT_EQ(req.response_code(), 200);
    uint16_t dw = 0, dh = 0;
    uint8_t fmt = 0;
    auto pixels = decode_frame_packet(req.response_bytes(), dw, dh, fmt);
    EXPECT_EQ(pixels.size(), size_t(32 * 32));
  }
  drawer.join();
}

TEST(WebServer, StreamAndPublishHandleRamBufferOomCleanly) {
  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(8, 8);
  MockElement root;
  root.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(255, 0, 0));
  };

  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = static_cast<ElementComponentHandler*>(ws.handlers()[0].get());

  // When Surface::resize succeeds (alloc #1) and packet RAMBuffer fails (alloc
  // #2), /stream must fail gracefully with HTTP 500.
  esphome::test::g_mock_ram_alloc_fail_after = 1;
  AsyncWebServerRequest oom_req(HTTP_GET, "/stream");
  handler->handleRequest(&oom_req);
  esphome::test::g_mock_ram_alloc_fail_after = -1;
  EXPECT_EQ(oom_req.response_code(), 500);

  // RAMBuffer overload of encode_frame_rgb565 handles OOM cleanly and matches
  // noisy / RLE round-trips without growing past header + raw_size.
  RAMBuffer<uint8_t> rbuf;
  std::vector<uint16_t> noisy(64);
  for (size_t i = 0; i < noisy.size(); ++i) {
    noisy[i] = static_cast<uint16_t>(0x1001 + i * 137);
  }
  esphome::test::g_mock_ram_alloc_fail_after = 0;
  EXPECT_EQ(encode_frame_rgb565(noisy.data(), 8, 8, rbuf), size_t(0));
  esphome::test::g_mock_ram_alloc_fail_after = -1;

  const size_t nbytes = encode_frame_rgb565(noisy.data(), 8, 8, rbuf);
  EXPECT_EQ(nbytes, FRAME_HEADER_SIZE + noisy.size() * 2);
  std::vector<uint8_t> pkt(rbuf.data(), rbuf.data() + nbytes);
  uint16_t dw = 0, dh = 0;
  uint8_t fmt = 0;
  auto dec = decode_frame_packet(pkt, dw, dh, fmt);
  EXPECT_EQ(fmt, FRAME_FORMAT_RGB565_RAW);
  ASSERT_TRUE(dec.size() == noisy.size());
  EXPECT_EQ(dec[0], noisy[0]);

  // publish_frame under OOM skips gracefully without crashing or poisoning
  // deduplication state.
  esphome::test::g_mock_ram_alloc_fail_after = 0;
  handler->publish_frame(noisy.data(), 8, 8, 100);
  esphome::test::g_mock_ram_alloc_fail_after = -1;
  handler->publish_frame(noisy.data(), 8, 8, 200);

  // Snapshot /stream on an enabled component with root_ == nullptr must clear
  // the temporary surface rather than leaking uninitialized 0xCD heap bytes.
  ElementComponent empty_comp;
  empty_comp.set_enabled(true);
  MockDisplay empty_disp(8, 8);
  empty_comp.set_display(&empty_disp);
  empty_comp.setup();
  auto* empty_handler = register_web_server_handler(&empty_comp);
  ASSERT_TRUE(empty_handler != nullptr);
  AsyncWebServerRequest empty_req(HTTP_GET, "/stream");
  empty_handler->handleRequest(&empty_req);
  EXPECT_EQ(empty_req.response_code(), 200);
  uint16_t rw = 0, rh = 0;
  uint8_t rfmt = 0;
  auto rpx = decode_frame_packet(empty_req.response_bytes(), rw, rh, rfmt);
  ASSERT_TRUE(rpx.size() == 64);
  EXPECT_EQ(rpx[0], uint16_t(0));
}

}  // namespace esphome::elements::test
