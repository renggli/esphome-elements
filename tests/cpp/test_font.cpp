#include <cstdint>
#include <vector>

#include "canvas.h"
#include "esphome/components/font/font.h"
#include "esphome/components/image/image.h"
#include "font.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

// Helper to pack pixels [row * w + col] (values in 0..max_val) continuously
// MSB-first into bytes matching ESPHome's bitmap font format (no per-row
// padding).
std::vector<uint8_t> pack_glyph_bits(int w, int h, uint8_t bpp,
                                     const std::vector<uint8_t>& values) {
  const int total_bits = w * h * bpp;
  std::vector<uint8_t> out(static_cast<size_t>((total_bits + 7) / 8), 0);
  int bit_pos = 0;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      uint8_t v = values[static_cast<size_t>(y * w + x)];
      for (int bit = bpp - 1; bit >= 0; --bit) {
        if ((v & (1u << bit)) != 0) {
          out[static_cast<size_t>(bit_pos / 8)] |=
              static_cast<uint8_t>(1u << (7 - (bit_pos % 8)));
        }
        bit_pos++;
      }
    }
  }
  return out;
}

}  // namespace

TEST(Font, BitmapFontBppVariantsSubpixelUtf8AndMissingGlyph) {
  // 1bpp 'A' (3x4), 2bpp 'B' (2x2), 4bpp 'C' (2x2), 8bpp U+00B0 '°' (2x2)
  const auto data_1bpp =
      pack_glyph_bits(3, 4, 1, {0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 0, 1});
  const auto data_2bpp = pack_glyph_bits(2, 2, 2, {3, 1, 0, 2});
  const auto data_4bpp = pack_glyph_bits(2, 2, 4, {15, 7, 0, 10});
  const uint8_t data_8bpp[] = {255, 128, 0, 64};

  const font::Glyph g1[] = {{'A', data_1bpp.data(), 4, 0, 1, 3, 4}};
  const font::Glyph g2[] = {{'B', data_2bpp.data(), 3, 0, 0, 2, 2}};
  const font::Glyph g4[] = {{'C', data_4bpp.data(), 3, 0, 0, 2, 2}};
  const font::Glyph g8[] = {{0x00B0u, data_8bpp, 3, 0, 0, 2, 2}};

  font::Font f1(g1, 1, 5, 6, 1, 0, 0, 1);
  font::Font f2(g2, 1, 2, 3, 1, 0, 0, 2);
  font::Font f4(g4, 1, 2, 3, 1, 0, 0, 4);
  font::Font f8(g8, 1, 2, 3, 1, 0, 0, 8);

  // 1bpp measure & draw at integer and subpixel X positions.
  BitmapFont bf1(&f1);
  EXPECT_TRUE(bf1.valid());
  TextMetrics m1 = bf1.measure("A");
  EXPECT_NEAR(m1.width, 4.0f, 0.01f);
  EXPECT_NEAR(m1.height, 6.0f, 0.01f);
  EXPECT_NEAR(m1.ascent, 5.0f, 0.01f);

  TestCanvas c1(10, 10);
  c1->draw_text({2.0f, 1.0f}, "A", bf1, Align::TOP_LEFT,
                {.fill = Paint::solid(Color::WHITE)});
  // Row 0 of 'A' is offset_y=1 -> y=2, pixel x=2+1=3 is on, (2,2) is off.
  EXPECT_EQ(c1.get_pixel(3, 2), Color::WHITE);
  EXPECT_EQ(c1.get_pixel(2, 2), Color::BLACK);

  // Sub-pixel shift x = 2.5 splits column x=3 evenly between columns 3 and 4.
  TestCanvas c_sub(10, 10);
  c_sub->draw_text({2.5f, 1.0f}, "A", bf1, Align::TOP_LEFT,
                   {.fill = Paint::solid(Color::WHITE)});
  EXPECT_GT(c_sub.get_pixel(3, 2).r, 120);
  EXPECT_GT(c_sub.get_pixel(4, 2).r, 120);
  EXPECT_EQ(c_sub.get_pixel(3, 2), c_sub.get_pixel(4, 2));

  // 2bpp coverage levels: 3/3 = 255, 1/3 < 2/3.
  BitmapFont bf2(&f2);
  TestCanvas c2(8, 8);
  c2->draw_text({1.0f, 1.0f}, "B", bf2, Align::TOP_LEFT,
                {.fill = Paint::solid(Color(255, 0, 0))});
  EXPECT_EQ(c2.get_pixel(1, 1), Color(255, 0, 0));
  EXPECT_GT(c2.get_pixel(2, 1).r, 100);
  EXPECT_EQ(c2.get_pixel(1, 2), Color::BLACK);
  EXPECT_GT(c2.get_pixel(2, 2).r, c2.get_pixel(2, 1).r);

  // 4bpp coverage levels.
  BitmapFont bf4(&f4);
  TestCanvas c4(8, 8);
  c4->draw_text({1.0f, 1.0f}, "C", bf4, Align::TOP_LEFT,
                {.fill = Paint::solid(Color(0, 255, 0))});
  EXPECT_EQ(c4.get_pixel(1, 1), Color(0, 255, 0));
  EXPECT_LT(c4.get_pixel(2, 1).g, c4.get_pixel(2, 2).g);

  // 8bpp UTF-8 multi-byte '°' ("\xC2\xB0") + missing '?' stroke fallback.
  BitmapFont bf8(&f8);
  TestCanvas c8(16, 10);
  c8->draw_text({1.0f, 1.0f}, "\xC2\xB0?", bf8, Align::TOP_LEFT,
                {.fill = Paint::solid(Color(0, 0, 255))});
  EXPECT_EQ(c8.get_pixel(1, 1), Color(0, 0, 255));
  EXPECT_GT(c8.get_pixel(2, 1).b, c8.get_pixel(2, 2).b);
  // Missing glyph '?' renders a visible blue fallback box in x >= 4.
  EXPECT_GT(c8.pixel_count_in(Rect<int>{4, 1, 6, 4}), 0);
}

TEST(Font, AlignmentGradientBackgroundAndClipping) {
  static constexpr Color kStops[] = {Color(255, 0, 0), Color(0, 0, 255)};
  const ColorScheme scheme(kStops, 2);

  const uint8_t full_block[] = {255, 255, 255, 255, 255, 255};
  const font::Glyph glyphs[] = {{'X', full_block, 4, 0, 0, 2, 3}};
  font::Font font(glyphs, 1, 3, 4, 1, 0, 0, 8);
  BitmapFont bfont(&font);

  TestCanvas canvas(20, 12);
  TextStyle style{
      .fill = Paint::gradient(&scheme, GradientDirection::HORIZONTAL,
                              Rect<float>{10, 6, 8, 4}),
      .background = Color(20, 40, 20),
  };

  // Two glyphs "XX" -> width=8, height=4, ascent=3.
  // Align::BOTTOM_RIGHT at (18, 10) -> top-left at (10, 6).
  {
    auto clip = canvas->push_clip(Rect<float>{10, 6, 6, 4});
    canvas->draw_text({18.0f, 10.0f}, "XX", bfont, Align::BOTTOM_RIGHT, style);
  }

  // First glyph X at x=10..11 is mostly red; pixels at x >= 16 are clipped.
  EXPECT_GT(canvas.get_pixel(10, 6).r, 180);
  EXPECT_LT(canvas.get_pixel(10, 6).b, 80);
  // Gap column between glyphs shows the green background color.
  EXPECT_EQ(canvas.get_pixel(12, 6), Color(20, 40, 20));
  EXPECT_FALSE(canvas.has_pixels_outside(Rect<int>{10, 6, 6, 4}));

  // printf helper formats cleanly.
  TestCanvas pcnv(24, 10);
  pcnv->printf({2.0f, 5.0f}, &font, Align::BASELINE_LEFT,
               {.fill = Paint::solid(Color::WHITE)}, "%c", 'X');
  EXPECT_GT(pcnv.pixel_count_in(Rect<int>{2, 2, 2, 3}), 0);
}

TEST(Canvas, DrawImageOpaqueAlphaFiltersAndCornerRadius) {
  // 1. Opaque 4x2 image preserves pure black over non-black background.
  image::Image opaque(4, 2);
  opaque.set_has_transparency(false);
  opaque.set_pixel_raw(0, 0, Color(0, 0, 0, 0));
  opaque.set_pixel_raw(1, 0, Color(255, 0, 0, 255));
  opaque.set_pixel_raw(2, 0, Color(0, 255, 0, 255));
  opaque.set_pixel_raw(3, 0, Color(0, 0, 255, 255));
  opaque.set_pixel_raw(0, 1, Color(255, 255, 255, 255));
  opaque.set_pixel_raw(1, 1, Color(255, 255, 0, 255));
  opaque.set_pixel_raw(2, 1, Color(0, 255, 255, 255));
  opaque.set_pixel_raw(3, 1, Color(255, 0, 255, 255));

  TestCanvas c_opaque(8, 6);
  c_opaque.fill(Color(40, 80, 120));
  c_opaque->draw_image(opaque, Rect<float>{2, 1, 4, 2});
  EXPECT_EQ(c_opaque.get_pixel(2, 1), Color(0, 0, 0));
  EXPECT_EQ(c_opaque.get_pixel(3, 1), Color(255, 0, 0));
  EXPECT_EQ(c_opaque.get_pixel(1, 1), Color(40, 80, 120));

  // 2. Transparent 2x2 image blends semi-transparent red over blue background.
  image::Image alpha_img(2, 2);
  alpha_img.set_has_transparency(true);
  alpha_img.set_pixel_raw(0, 0, Color(255, 0, 0, 128));
  alpha_img.set_pixel_raw(1, 0, Color(0, 255, 0, 0));

  TestCanvas c_alpha(6, 6);
  c_alpha.fill(Color(0, 0, 255));
  c_alpha->draw_image(alpha_img, Rect<float>{1, 1, 2, 2});
  Color blended = c_alpha.get_pixel(1, 1);
  EXPECT_GT(blended.r, 100);
  EXPECT_GT(blended.b, 100);
  EXPECT_EQ(c_alpha.get_pixel(2, 1), Color(0, 0, 255));

  // 3. FilterMode NEAREST vs BILINEAR when upscaling 2x1 -> 4x2.
  image::Image two_px(2, 1);
  two_px.set_has_transparency(false);
  two_px.set_pixel_raw(0, 0, Color(255, 0, 0, 255));
  two_px.set_pixel_raw(1, 0, Color(0, 0, 255, 255));

  TestCanvas c_nearest(6, 4);
  c_nearest->draw_image(two_px, Rect<float>{1, 1, 4, 2}, FilterMode::NEAREST);
  EXPECT_EQ(c_nearest.get_pixel(2, 1), Color(255, 0, 0));
  EXPECT_EQ(c_nearest.get_pixel(3, 1), Color(0, 0, 255));

  TestCanvas c_bilinear(6, 4);
  c_bilinear->draw_image(two_px, Rect<float>{1, 1, 4, 2}, FilterMode::BILINEAR);
  Color mid = c_bilinear.get_pixel(2, 1);
  EXPECT_GT(mid.r, 120);
  EXPECT_GT(mid.b, 40);

  // 4. Rounded corner_radius attenuates corners cleanly while keeping center
  // full.
  image::Image white_4x4(6, 6);
  white_4x4.set_has_transparency(false);
  for (int y = 0; y < 6; ++y) {
    for (int x = 0; x < 6; ++x) {
      white_4x4.set_pixel_raw(x, y, Color::WHITE);
    }
  }
  TestCanvas c_round(8, 8);
  c_round->draw_image(white_4x4, Rect<float>{1, 1, 6, 6}, FilterMode::BOX, 1.0f,
                      BlendMode::NORMAL, 3.0f);
  EXPECT_EQ(c_round.get_pixel(1, 1), Color::BLACK);
  EXPECT_EQ(c_round.get_pixel(3, 3), Color::WHITE);
}

}  // namespace esphome::elements::test
