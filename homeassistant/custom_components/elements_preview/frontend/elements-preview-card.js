const FRAME_MAGIC = 0x45;
const FRAME_FORMAT_KEEPALIVE = 0;
const FRAME_FORMAT_RGB565_RAW = 1;
const FRAME_FORMAT_RGB565_RLE = 2;
const FRAME_HEADER_SIZE = 10;
const MAX_PAYLOAD_BYTES = 4 * 1024 * 1024;
const INITIAL_BACKOFF_MS = 1000;
const MAX_BACKOFF_MS = 5000;
const DEVICE_SLUG_RE = /^[A-Za-z0-9_:-]+$/;

const CSS_TEXT = `
  :host {
    display: block;
    height: 100%;
  }
  ha-card {
    display: flex;
    flex-direction: column;
    width: 100%;
    height: 100%;
    box-sizing: border-box;
    overflow: hidden;
    background: var(--elements-bg, #0a0a0d);
    border-radius: var(--ha-card-border-radius, 12px);
  }
  ha-card.frameless {
    border-width: var(--ha-card-border-width, 1px);
  }
  .stage {
    position: relative;
    flex: 1 1 auto;
    min-height: 0;
    width: 100%;
    aspect-ratio: var(--elements-aspect, 1);
    display: grid;
    place-items: center;
    background: var(--elements-bg, #0a0a0d);
    overflow: hidden;
    content-visibility: auto;
    contain-intrinsic-size: auto none auto 256px;
  }
  canvas {
    display: block;
    image-rendering: pixelated;
  }
  .status {
    position: absolute;
    inset: auto 12px 12px 12px;
    justify-self: center;
    padding: 4px 10px;
    border-radius: 999px;
    background: rgba(16, 16, 22, 0.84);
    color: rgba(240, 242, 248, 0.88);
    font: 500 12px/1.4 system-ui, -apple-system, sans-serif;
    letter-spacing: 0.01em;
    pointer-events: none;
    text-align: center;
    backdrop-filter: blur(4px);
    transition: opacity 150ms ease;
  }
  .status[hidden] {
    display: none;
  }
`;

const TEMPLATE = document.createElement("template");
TEMPLATE.innerHTML = `
  <ha-card>
    <div class="stage">
      <canvas role="img" aria-label="Live Elements display preview"></canvas>
      <div class="status" role="status" aria-live="polite">Connecting...</div>
    </div>
  </ha-card>
`;

let SHARED_SHEET = null;
if (
  typeof CSSStyleSheet !== "undefined" &&
  "replaceSync" in CSSStyleSheet.prototype
) {
  SHARED_SHEET = new CSSStyleSheet();
  SHARED_SHEET.replaceSync(CSS_TEXT);
}

function clampInt(value, lo, hi, fallback) {
  const n = Number.parseInt(value, 10);
  return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : fallback;
}

function clampFloat(value, lo, hi, fallback) {
  const n = Number.parseFloat(value);
  return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : fallback;
}

function validateDeviceConfig(device) {
  if (device === undefined || device === null || device === "") {
    return null;
  }
  if (typeof device !== "string" || !DEVICE_SLUG_RE.test(device)) {
    throw new Error(
      "Invalid 'device' ID (expected letters, digits, '_', '-', or ':')."
    );
  }
  return device;
}

const FORM_LABELS = {
  device: "Device",
  title: "Title",
  shape: "LED shape",
  fps: "Frame rate",
  pad: "LED spacing",
  aspect_ratio: "Aspect ratio",
  background: "Background color",
  off_color: "Off-LED color",
};

const FORM_HELPERS = {
  device: "ESPHome device name (leave blank to auto-select).",
  pad: "Gap ratio between LEDs (0 for seamless pixels).",
  aspect_ratio: "Optional CSS aspect ratio (e.g. 1, 16 / 9).",
  background: "CSS color behind the display (default #0a0a0d).",
  off_color: "CSS color for unlit LEDs (default #17171c).",
};

export function decodePacket(fmt, width, height, data, targetPixels) {
  const total = width * height;
  if (width <= 0 || height <= 0 || total <= 0) {
    return null;
  }
  const pixels =
    targetPixels && targetPixels.length === total
      ? targetPixels
      : new Uint16Array(total);

  if (fmt === FRAME_FORMAT_RGB565_RAW) {
    if (data.length < total * 2) return null;
    for (let i = 0; i < total; i++) {
      pixels[i] = data[i * 2] | (data[i * 2 + 1] << 8);
    }
    return pixels;
  }

  if (fmt === FRAME_FORMAT_RGB565_RLE) {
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
        const count = ctrl - 128 + 2;
        if (di + 1 >= data.length) break;
        const val = data[di] | (data[di + 1] << 8);
        di += 2;
        const end = Math.min(total, pi + count);
        while (pi < end) {
          pixels[pi++] = val;
        }
      }
    }
    return pixels;
  }

  return null;
}

export class ElementsPreviewCard extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({ mode: "open" });
    if (SHARED_SHEET && "adoptedStyleSheets" in this.shadowRoot) {
      this.shadowRoot.adoptedStyleSheets = [SHARED_SHEET];
    } else {
      const style = document.createElement("style");
      style.textContent = CSS_TEXT;
      this.shadowRoot.append(style);
    }
    this.shadowRoot.append(TEMPLATE.content.cloneNode(true));

    this._card = this.shadowRoot.querySelector("ha-card");
    this._stage = this.shadowRoot.querySelector(".stage");
    this._canvas = this.shadowRoot.querySelector("canvas");
    this._statusEl = this.shadowRoot.querySelector(".status");
    this._ctx = this._canvas.getContext("2d", { alpha: false });

    this._hass = null;
    this._config = {
      device: null,
      title: "",
      fps: 25,
      pad: 0.2,
      shape: "circle",
      aspect_ratio: "",
      background: "#0a0a0d",
      off_color: "#17171c",
    };
    this._resolvedDevice = null;
    this._resolving = false;

    this._visible = typeof document !== "undefined" ? !document.hidden : true;
    this._offscreen = false;
    this._connected = false;
    this._ac = null;
    this._timer = 0;
    this._rafId = 0;
    this._backoffMs = INITIAL_BACKOFF_MS;

    this._pixels = new Uint16Array(0);
    this._frameW = 0;
    this._frameH = 0;
    this._hasFrame = false;
    this._dirty = false;

    this._resizeObserver = null;
    this._intersectionObserver = null;
    this._onVisibilityChange = () => {
      this._visible = !document.hidden;
      this._sync();
    };
    this._onWindowResize = () => {
      if (this._hasFrame) {
        this._dirty = true;
        this._scheduleDraw();
      }
    };
    this._onContentVisibilityChange = (e) => {
      this._offscreen = Boolean(e.skipped);
      this._sync();
    };
  }

  static getStubConfig() {
    return {
      device: "elements",
      fps: 25,
      pad: 0.2,
      shape: "circle",
    };
  }

  static getConfigForm() {
    return {
      schema: [
        { name: "device", selector: { text: {} } },
        { name: "title", selector: { text: {} } },
        {
          name: "shape",
          default: "circle",
          selector: {
            select: {
              mode: "dropdown",
              options: [
                { value: "circle", label: "Circle (LED dots)" },
                { value: "square", label: "Square (pixels)" },
              ],
            },
          },
        },
        {
          name: "fps",
          default: 25,
          selector: {
            number: {
              min: 1,
              max: 50,
              step: 1,
              mode: "slider",
              unit_of_measurement: "fps",
            },
          },
        },
        {
          name: "pad",
          default: 0.2,
          selector: {
            number: {
              min: 0,
              max: 0.5,
              step: 0.05,
              mode: "slider",
            },
          },
        },
        { name: "aspect_ratio", selector: { text: {} } },
        { name: "background", selector: { text: {} } },
        { name: "off_color", selector: { text: {} } },
      ],
      computeLabel: (schema) => FORM_LABELS[schema.name],
      computeHelper: (schema) => FORM_HELPERS[schema.name],
      assertConfig: (config) => {
        if (!config || typeof config !== "object") {
          throw new Error("Invalid card configuration.");
        }
        validateDeviceConfig(config.device);
      },
    };
  }

  getCardSize() {
    return 4;
  }

  getGridOptions() {
    return {
      columns: 6,
      rows: 4,
      min_columns: 2,
      min_rows: 2,
    };
  }

  setConfig(config) {
    if (!config || typeof config !== "object") {
      throw new Error("Invalid card configuration.");
    }

    const device = validateDeviceConfig(config.device);

    const title = typeof config.title === "string" ? config.title.trim() : "";
    const fps = clampInt(config.fps, 1, 50, 25);
    const pad = clampFloat(config.pad, 0, 0.5, 0.2);
    const shape = config.shape === "square" ? "square" : "circle";
    const aspectRatio =
      config.aspect_ratio !== undefined && config.aspect_ratio !== null
        ? String(config.aspect_ratio).trim()
        : "";
    const background =
      typeof config.background === "string" && config.background.trim()
        ? config.background.trim()
        : "#0a0a0d";
    const offColor =
      typeof config.off_color === "string" && config.off_color.trim()
        ? config.off_color.trim()
        : "#17171c";

    const deviceChanged =
      this._config.device !== device || this._config.fps !== fps;

    this._config = {
      device,
      title,
      fps,
      pad,
      shape,
      aspect_ratio: aspectRatio,
      background,
      off_color: offColor,
    };

    if (title) {
      this._card.setAttribute("header", title);
      this._card.classList.remove("frameless");
    } else {
      this._card.removeAttribute("header");
      this._card.classList.add("frameless");
    }

    this._card.style.setProperty("--elements-bg", background);
    this._stage.style.setProperty("--elements-bg", background);
    this._applyAspectRatio();

    if (deviceChanged) {
      this._resolvedDevice = device;
      this._backoffMs = INITIAL_BACKOFF_MS;
      this._abortStream();
      if (!this._hasFrame) {
        this._setStatus("Connecting...");
      }
    }

    if (this._hasFrame) {
      this._dirty = true;
      this._scheduleDraw();
    }
    this._sync();
  }

  set hass(hass) {
    const hadHass = Boolean(this._hass);
    this._hass = hass;
    if (!hadHass && this._connected) {
      this._sync();
    }
  }

  connectedCallback() {
    this._connected = true;
    this._visible = typeof document !== "undefined" ? !document.hidden : true;
    document.addEventListener("visibilitychange", this._onVisibilityChange);

    if (typeof ResizeObserver !== "undefined") {
      this._resizeObserver = new ResizeObserver(() => {
        if (this._hasFrame) {
          this._dirty = true;
          this._scheduleDraw();
        }
      });
      this._resizeObserver.observe(this._stage);
    } else {
      window.addEventListener("resize", this._onWindowResize);
    }

    if ("contentVisibility" in document.documentElement.style) {
      this._stage.addEventListener(
        "contentvisibilityautostatechange",
        this._onContentVisibilityChange
      );
    } else if (typeof IntersectionObserver !== "undefined") {
      this._intersectionObserver = new IntersectionObserver(
        (entries) => {
          this._offscreen = !entries.some((entry) => entry.isIntersecting);
          this._sync();
        },
        { rootMargin: "200px" }
      );
      this._intersectionObserver.observe(this._stage);
    }

    this._sync();
  }

  disconnectedCallback() {
    this._connected = false;
    document.removeEventListener("visibilitychange", this._onVisibilityChange);
    this._stage.removeEventListener(
      "contentvisibilityautostatechange",
      this._onContentVisibilityChange
    );

    if (this._resizeObserver) {
      this._resizeObserver.disconnect();
      this._resizeObserver = null;
    } else {
      window.removeEventListener("resize", this._onWindowResize);
    }

    if (this._intersectionObserver) {
      this._intersectionObserver.disconnect();
      this._intersectionObserver = null;
    }

    if (this._rafId) {
      cancelAnimationFrame(this._rafId);
      this._rafId = 0;
    }
    this._abortStream();
  }

  _active() {
    return this._connected && this._visible && !this._offscreen && Boolean(this._hass);
  }

  _applyAspectRatio() {
    if (this._config.aspect_ratio) {
      this._stage.style.setProperty("--elements-aspect", this._config.aspect_ratio);
    } else if (this._frameW > 0 && this._frameH > 0) {
      this._stage.style.setProperty(
        "--elements-aspect",
        `${this._frameW} / ${this._frameH}`
      );
    } else {
      this._stage.style.setProperty("--elements-aspect", "1");
    }
  }

  _setStatus(message) {
    if (!this._statusEl) return;
    if (!message) {
      this._statusEl.hidden = true;
      this._statusEl.textContent = "";
      return;
    }
    this._statusEl.textContent = message;
    this._statusEl.hidden = false;
  }

  _scheduleDraw() {
    if (!this._rafId) {
      this._rafId = requestAnimationFrame(() => this._renderFrame());
    }
  }

  _renderFrame() {
    this._rafId = 0;
    if (!this._dirty || this._frameW <= 0 || this._frameH <= 0 || !this._ctx) {
      return;
    }
    this._dirty = false;

    const rect = this._stage.getBoundingClientRect();
    if (rect.width <= 0 || rect.height <= 0) return;

    const dpr = Math.min(window.devicePixelRatio || 1, 3);
    const padPx = Math.min(16, Math.max(0, Math.min(rect.width, rect.height) * 0.08));
    const availW = Math.max(1, rect.width - padPx);
    const availH = Math.max(1, rect.height - padPx);
    const cell = Math.min(
      (availW * dpr) / this._frameW,
      (availH * dpr) / this._frameH
    );
    const outW = Math.max(1, Math.round(cell * this._frameW));
    const outH = Math.max(1, Math.round(cell * this._frameH));

    if (this._canvas.width !== outW || this._canvas.height !== outH) {
      this._canvas.width = outW;
      this._canvas.height = outH;
      this._canvas.style.width = `${outW / dpr}px`;
      this._canvas.style.height = `${outH / dpr}px`;
    }

    const ctx = this._ctx;
    ctx.fillStyle = this._config.background;
    ctx.fillRect(0, 0, outW, outH);

    const pad = this._config.pad;
    const dot = Math.max(1, cell * (1 - pad));
    const radius = dot * 0.5;
    const inset = (cell - dot) * 0.5;
    const circle = this._config.shape === "circle" && dot >= 3;

    for (let y = 0; y < this._frameH; y++) {
      const row = y * this._frameW;
      const y0 = Math.round(y * cell);
      const y1 = Math.round((y + 1) * cell);
      for (let x = 0; x < this._frameW; x++) {
        const c = this._pixels[row + x];
        if (c === 0) {
          if (pad === 0) continue;
          ctx.fillStyle = this._config.off_color;
        } else {
          let cr = (c >> 8) & 0xf8;
          cr |= cr >> 5;
          let cg = (c >> 3) & 0xfc;
          cg |= cg >> 6;
          let cb = (c & 0x1f) << 3;
          cb |= cb >> 5;
          ctx.fillStyle = `rgb(${cr},${cg},${cb})`;
        }

        if (circle) {
          ctx.beginPath();
          ctx.arc((x + 0.5) * cell, (y + 0.5) * cell, radius, 0, Math.PI * 2);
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

  async _fetchWithAuth(url, init) {
    if (this._hass && typeof this._hass.fetchWithAuth === "function") {
      return this._hass.fetchWithAuth(url, init);
    }
    const headers = new Headers(init && init.headers ? init.headers : undefined);
    const token =
      this._hass &&
      this._hass.auth &&
      this._hass.auth.data &&
      this._hass.auth.data.access_token;
    if (token) {
      headers.set("Authorization", `Bearer ${token}`);
    }
    return fetch(url, { ...init, headers });
  }

  async _resolveDevice(signal) {
    if (this._config.device) {
      this._resolvedDevice = this._config.device;
      return this._resolvedDevice;
    }
    if (this._resolvedDevice) {
      return this._resolvedDevice;
    }
    const res = await this._fetchWithAuth("/api/elements_preview/devices", {
      cache: "no-store",
      signal,
    });
    if (!res.ok) {
      throw new HttpStatusError(res.status, await safeReadText(res));
    }
    const payload = await res.json();
    const list =
      payload && Array.isArray(payload.devices)
        ? payload.devices.filter((d) => typeof d === "string" && d.length > 0)
        : [];
    if (list.length === 0) {
      throw new Error("No elements devices configured.");
    }
    if (list.length === 1) {
      this._resolvedDevice = list[0];
    } else if (list.includes("elements")) {
      this._resolvedDevice = "elements";
    } else {
      throw new Error("Set 'device' in card config.");
    }
    return this._resolvedDevice;
  }

  _abortStream() {
    clearTimeout(this._timer);
    this._timer = 0;
    if (this._ac) {
      this._ac.abort();
      this._ac = null;
    }
    this._resolving = false;
  }

  _sync() {
    if (this._active()) {
      clearTimeout(this._timer);
      this._timer = 0;
      if (!this._ac && !this._resolving) {
        this._connect();
      }
    } else {
      this._abortStream();
    }
  }

  async _connect() {
    if (!this._active() || this._ac || this._resolving) return;
    const ac = new AbortController();
    this._ac = ac;
    this._resolving = true;

    if (!this._hasFrame) {
      this._setStatus("Connecting...");
    }

    try {
      const device = await this._resolveDevice(ac.signal);
      this._resolving = false;
      if (!this._active() || this._ac !== ac) return;

      const streamUrl = `/api/elements_preview/stream/${encodeURIComponent(
        device
      )}?fps=${this._config.fps}`;
      const res = await this._fetchWithAuth(streamUrl, {
        cache: "no-store",
        signal: ac.signal,
      });
      if (!res.ok) {
        throw new HttpStatusError(res.status, await safeReadText(res));
      }
      if (!res.body) {
        throw new Error("Empty stream response.");
      }

      const reader = res.body.getReader();
      let buf = new Uint8Array(4096);
      let len = 0;

      while (this._active() && this._ac === ac) {
        const { value, done } = await reader.read();
        if (done) break;
        if (!value || value.length === 0) continue;

        if (len + value.length > buf.length) {
          const next = new Uint8Array(
            Math.max(buf.length * 2, len + value.length)
          );
          next.set(buf.subarray(0, len));
          buf = next;
        }
        buf.set(value, len);
        len += value.length;

        while (len >= FRAME_HEADER_SIZE) {
          if (buf[0] !== FRAME_MAGIC) {
            throw new Error("Invalid stream packet.");
          }
          const fmt = buf[1];
          const w = buf[2] | (buf[3] << 8);
          const h = buf[4] | (buf[5] << 8);
          const plen =
            (buf[6] | (buf[7] << 8) | (buf[8] << 16) | (buf[9] << 24)) >>> 0;
          if (plen > MAX_PAYLOAD_BYTES) {
            throw new Error("Packet payload too large.");
          }
          if (len < FRAME_HEADER_SIZE + plen) break;

          if (fmt === FRAME_FORMAT_KEEPALIVE) {
            this._backoffMs = INITIAL_BACKOFF_MS;
          } else if (
            fmt === FRAME_FORMAT_RGB565_RAW ||
            fmt === FRAME_FORMAT_RGB565_RLE
          ) {
            const decoded = decodePacket(
              fmt,
              w,
              h,
              buf.subarray(FRAME_HEADER_SIZE, FRAME_HEADER_SIZE + plen),
              this._pixels
            );
            if (decoded) {
              this._pixels = decoded;
              const sizeChanged = this._frameW !== w || this._frameH !== h;
              this._frameW = w;
              this._frameH = h;
              this._hasFrame = true;
              this._dirty = true;
              this._backoffMs = INITIAL_BACKOFF_MS;
              if (sizeChanged) {
                this._applyAspectRatio();
              }
              this._setStatus("");
              this._scheduleDraw();
            }
          }

          const rem = len - (FRAME_HEADER_SIZE + plen);
          if (rem > 0) {
            buf.copyWithin(0, FRAME_HEADER_SIZE + plen, len);
          }
          len = rem;
        }
      }
      if (this._active() && this._ac === ac) {
        this._setStatus("Stream disconnected");
      }
    } catch (err) {
      if (err && err.name === "AbortError") {
        return;
      }
      this._setStatus(formatErrorStatus(err));
    } finally {
      if (this._ac === ac) {
        this._resolving = false;
        this._ac = null;
      }
    }

    if (this._active()) {
      const delay = this._backoffMs;
      this._backoffMs = Math.min(MAX_BACKOFF_MS, this._backoffMs * 2);
      clearTimeout(this._timer);
      this._timer = setTimeout(() => {
        this._timer = 0;
        this._connect();
      }, delay);
    }
  }
}

class HttpStatusError extends Error {
  constructor(status, detail) {
    super(detail || `HTTP ${status}`);
    this.status = status;
    this.detail = detail || "";
  }
}

async function safeReadText(res) {
  try {
    return (await res.text()).trim();
  } catch {
    return "";
  }
}

function formatErrorStatus(err) {
  if (err && typeof err.status === "number") {
    if (err.status === 404) return "Preview not found (404)";
    if (err.status === 400) return "Invalid stream config (400)";
    if (err.status === 401 || err.status === 403) {
      return `Authentication failed (${err.status})`;
    }
    if (err.status === 502) return "Device unreachable (502)";
    if (err.status === 503) {
      if (err.detail && err.detail.includes("Too many preview streams")) {
        return "Too many preview streams (503)";
      }
      return "Preview unavailable (503)";
    }
    if (err.status === 504) return "Device timed out (504)";
    return `Stream error (${err.status})`;
  }
  if (
    err &&
    (err.message === "No elements devices configured." ||
      err.message === "Set 'device' in card config.")
  ) {
    return err.message;
  }
  return "Stream disconnected";
}

if (typeof customElements !== "undefined" && !customElements.get("elements-preview-card")) {
  customElements.define("elements-preview-card", ElementsPreviewCard);
}

if (typeof window !== "undefined") {
  window.customCards = window.customCards || [];
  if (
    !window.customCards.some(
      (card) => card && card.type === "elements-preview-card"
    )
  ) {
    window.customCards.push({
      type: "elements-preview-card",
      name: "Elements Preview",
      description: "Live LED matrix preview proxied through Home Assistant.",
      preview: true,
    });
  }
}
