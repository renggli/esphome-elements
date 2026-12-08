#include "component.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "display.h"
#include "element.h"

namespace esphome::elements {

static const char* const ELEMENT_COMPONENT_TAG = "elements.component";

void ElementComponent::setup() {
  // If we have a display, setup automatic drawing. Otherwise users need to
  // manually call `Elements::draw(Display&)` with the desired display as
  // argument.
  if (display_ != nullptr) {
    display::display_writer_t writer = [this](display::Display& it) {
      it.clear();
      draw(it);
    };
    display_->show_page(new display::DisplayPage(writer));
  } else {
    ESP_LOGW(ELEMENT_COMPONENT_TAG,
             "No display setup, drawing needs to be manually called.");
  }

#ifdef USE_WEBSERVER
  // If we have a webserver, register the element display as an image.
  auto* web_server_base = web_server_base::global_web_server_base;
  if (web_server_base != nullptr) {
    web_server_base->add_handler(new ElementComponentHandler(this));
  }
#endif

  auto guard = lock();
  setup_done_ = true;
  if (!enabled_) {
    this->disable_loop();
  }
}

void ElementComponent::set_enabled(bool enabled) {
  auto guard = lock();
  if (enabled_ == enabled) return;
  enabled_ = enabled;
  if (!enabled_) {
    if (root_ != nullptr) {
      root_->update_visibility(false);
    }
    has_loop_time_ = false;
    has_draw_time_ = false;
    if (setup_done_) {
      this->disable_loop();
    }
  } else {
    if (setup_done_) {
      this->enable_loop();
    }
  }
}

void ElementComponent::dump_config() {
  auto guard = lock();
  ESP_LOGCONFIG(ELEMENT_COMPONENT_TAG, "Elements Component");
  if (root_ == nullptr) return;
  root_->dump_config(0);
}

void ElementComponent::loop() {
  auto guard = lock();
  if (!enabled_ || root_ == nullptr) return;
  const uint32_t now = millis();
  float dt = has_loop_time_
                 ? static_cast<float>(now - last_loop_time_) / 1000.0f
                 : 0.0f;
  dt = std::clamp(dt, 0.0f, 0.25f);
  last_loop_time_ = now;
  has_loop_time_ = true;

  FrameContext ctx{.frame_time = now, .dt = dt, .read_only = false};
  root_->update_visibility(true);
  if (!enabled_) return;
  root_->update_state(ctx);
  if (!enabled_) return;
  root_->update_visibility(true);
}

void ElementComponent::draw(display::Display& display, bool read_only) {
  auto guard = lock();
  if (!enabled_) return;
  if (read_only) {
    FrameContext ctx{
        .frame_time = has_draw_time_ ? last_draw_time_ : millis(),
        .dt = 0.0f,
        .read_only = true,
    };
    draw_locked_(display, ctx);
    return;
  }
  const uint32_t now = millis();
  float dt = has_draw_time_
                 ? static_cast<float>(now - last_draw_time_) / 1000.0f
                 : 0.0f;
  dt = std::clamp(dt, 0.0f, 0.25f);
  last_draw_time_ = now;
  has_draw_time_ = true;

  FrameContext ctx{.frame_time = now, .dt = dt, .read_only = false};
  draw_locked_(display, ctx);
}

void ElementComponent::draw(display::Display& display,
                            const FrameContext& ctx) {
  auto guard = lock();
  draw_locked_(display, ctx);
}

void ElementComponent::draw_locked_(display::Display& display,
                                    const FrameContext& ctx) {
  if (!enabled_ || root_ == nullptr) return;
  if (!ctx.read_only && !root_->is_visible()) {
    root_->update_visibility(true);
    if (!enabled_) return;
    root_->update_state(ctx);
    if (!enabled_) return;
    root_->update_visibility(true);
    if (!enabled_) return;
  }
  display::Rect bounds(0, 0, static_cast<int16_t>(display.get_width()),
                       static_cast<int16_t>(display.get_height()));
  root_->draw(display, bounds, ctx);
}

#ifdef USE_WEBSERVER
bool ElementComponentHandler::canHandle(AsyncWebServerRequest* request) const {
  if (request->method() == HTTP_GET) {
    if (request->url() == "/icon.bmp") {
      return true;
    }
  }
  return false;
}

// BMP File Header (14 bytes)
using BMPFileHeader = struct __attribute__((packed)) {
  uint8_t bfType[2];     // "BM"
  uint32_t bfSize;       // File size in bytes
  uint16_t bfReserved1;  // Reserved, should be 0
  uint16_t bfReserved2;  // Reserved, should be 0
  uint32_t bfOffBits;    // Offset to pixel data
};

// BMP Info Header (40 bytes for BITMAPINFOHEADER)
using BMPInfoHeader = struct __attribute__((packed)) {
  uint32_t biSize;          // Size of this header (40 bytes)
  int32_t biWidth;          // Image width in pixels
  int32_t biHeight;         // Image height in pixels
  uint16_t biPlanes;        // Number of color planes (always 1)
  uint16_t biBitCount;      // Bits per pixel (24 for true color)
  uint32_t biCompression;   // Compression method (0 for BI_RGB)
  uint32_t biSizeImage;     // Image size in bytes (can be 0 for uncompressed)
  int32_t biXPelsPerMeter;  // Horizontal resolution (pixels/meter)
  int32_t biYPelsPerMeter;  // Vertical resolution (pixels/meter)
  uint32_t biClrUsed;       // Number of colors in palette (0 for 24-bit)
  uint32_t biClrImportant;  // Number of important colors (0 for all)
};

namespace {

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

}  // namespace

void ElementComponentHandler::handleRequest(AsyncWebServerRequest* request) {
  // Fetch display dimensions of the component.
  int width = 0, height = 0;
  display::Display* display_component = component_->display_;
  if (display_component != nullptr) {
    width = display_component->get_width();
    height = display_component->get_height();
  }
  if (request->hasParam("width")) {
    auto parsed =
        parse_number<uint32_t>(request->getParam("width")->value().c_str());
    if (!parsed.has_value() || *parsed == 0 || *parsed > MAX_BMP_DIMENSION) {
      request->send(400, "text/plain", "Invalid display dimensions.");
      return;
    }
    width = static_cast<int>(*parsed);
  }
  if (request->hasParam("height")) {
    auto parsed =
        parse_number<uint32_t>(request->getParam("height")->value().c_str());
    if (!parsed.has_value() || *parsed == 0 || *parsed > MAX_BMP_DIMENSION) {
      request->send(400, "text/plain", "Invalid display dimensions.");
      return;
    }
    height = static_cast<int>(*parsed);
  }
  if (height <= 0 || width <= 0 || width > MAX_BMP_DIMENSION ||
      height > MAX_BMP_DIMENSION ||
      static_cast<int64_t>(width) * height > MAX_BMP_PIXELS) {
    request->send(400, "text/plain", "Invalid display dimensions.");
    return;
  }

  // Allocate the image buffer and draw the component.
  ImageDisplay display_buffer(width, height);
  if (!display_buffer.is_valid()) {
    request->send(500, "text/plain", "Unable to allocate display buffer.");
    return;
  }
  component_->draw(display_buffer, true);

  // Calculate BMP properties
  int bytes_per_pixel = 3;  // RGB (24-bit)
  int row_data_bytes = width * bytes_per_pixel;
  int row_padding_bytes = (4 - (row_data_bytes % 4)) % 4;
  int row_stride_bytes = row_data_bytes + row_padding_bytes;
  int image_data_size = row_stride_bytes * height;

  // Populate headers
  BMPFileHeader file_header = {
      .bfType = {'B', 'M'},
      .bfSize = static_cast<uint32_t>(sizeof(BMPFileHeader) +
                                      sizeof(BMPInfoHeader) + image_data_size),
      .bfReserved1 = 0,
      .bfReserved2 = 0,
      .bfOffBits = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader),
  };
  BMPInfoHeader info_header = {
      .biSize = sizeof(BMPInfoHeader),
      .biWidth = width,
      .biHeight = height,
      .biPlanes = 1,
      .biBitCount = 24,
      .biCompression = 0,
      .biSizeImage = static_cast<uint32_t>(image_data_size),
      .biXPelsPerMeter = 0,
      .biYPelsPerMeter = 0,
      .biClrUsed = 0,
      .biClrImportant = 0,
  };

  // Send the response using buffered header and row writes.
  AsyncResponseStream* stream = request->beginResponseStream("image/bmp");
  write_bytes(stream, reinterpret_cast<const uint8_t*>(&file_header),
              sizeof(file_header));
  write_bytes(stream, reinterpret_cast<const uint8_t*>(&info_header),
              sizeof(info_header));
  std::vector<uint8_t> row_buf(static_cast<size_t>(row_stride_bytes), 0);
  for (int y = height - 1; y >= 0; --y) {
    for (int x = 0; x < width; ++x) {
      Color color = display_buffer.get_pixel(x, y);
      const size_t offset = static_cast<size_t>(x) * 3;
      row_buf[offset] = color.b;
      row_buf[offset + 1] = color.g;
      row_buf[offset + 2] = color.r;
    }
    write_bytes(stream, row_buf.data(), row_buf.size());
  }

  // Serve the data.
  request->send(stream);
}
#endif

}  // namespace esphome::elements
