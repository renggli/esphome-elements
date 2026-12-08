#include <cstdint>
#include <string>
#include <vector>

#include "component.h"
#include "display.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"
#include "web_server.h"

namespace esphome::elements::test {

namespace {

std::vector<uint16_t> decode_frame_packet(const std::vector<uint8_t>& pkt,
                                          uint16_t& width_out,
                                          uint16_t& height_out,
                                          uint8_t& format_out) {
  if (pkt.size() < FRAME_HEADER_SIZE || pkt[0] != FRAME_MAGIC) return {};
  format_out = pkt[1];
  width_out = static_cast<uint16_t>(pkt[2] | (pkt[3] << 8));
  height_out = static_cast<uint16_t>(pkt[4] | (pkt[5] << 8));
  const uint16_t plen = static_cast<uint16_t>(pkt[6] | (pkt[7] << 8));
  if (pkt.size() != FRAME_HEADER_SIZE + plen) return {};

  const size_t total = static_cast<size_t>(width_out) * height_out;
  std::vector<uint16_t> out;
  out.reserve(total);

  const uint8_t* data = pkt.data() + FRAME_HEADER_SIZE;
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

}  // namespace

TEST(WebServer, EncodeFrameRgb565AndRleRoundTrip) {
  // 1. All-black 32x32 frame compresses heavily with RLE
  std::vector<uint8_t> out;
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

TEST(WebServer, CaptureDisplayForwardsPixelsAndRespectsClip) {
  MockDisplay target(4, 3);
  std::vector<uint16_t> buf(12, 0);
  CaptureDisplay capture(target, buf.data(), 4, 3);
  EXPECT_EQ(capture.get_width(), 4);
  EXPECT_EQ(capture.get_height(), 3);

  const Color red(248, 0, 0);
  const Color green(0, 252, 0);
  {
    ScopedDisplayClip clip(capture, display::Rect(1, 0, 2, 2));
    capture.draw_pixel_at(0, 0, red);    // clipped out
    capture.draw_pixel_at(1, 0, red);    // inside
    capture.draw_pixel_at(2, 1, green);  // inside
    capture.draw_pixel_at(3, 1, red);    // clipped out
  }

  EXPECT_EQ(target.get_pixel(0, 0), Color(0, 0, 0));
  EXPECT_EQ(target.get_pixel(1, 0), red);
  EXPECT_EQ(target.get_pixel(2, 1), green);
  EXPECT_EQ(target.get_pixel(3, 1), Color(0, 0, 0));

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
  root.draw_callback = [](display::Display& d, const display::Rect& b) {
    d.draw_pixel_at(b.x, b.y, Color(248, 0, 0));
    d.draw_pixel_at(b.x + 3, b.y + 2, Color(0, 252, 0));
  };

  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = ws.handlers()[0].get();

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

}  // namespace esphome::elements::test
