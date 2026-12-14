#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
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

namespace {

// Builds an analytic signed-distance disk bitmap using FreeType's SDF encoding
// (128 = contour, >128 = interior, <128 = exterior, +/-128 maps to -/+spread).
std::vector<uint8_t> make_disk_sdf_bitmap(int size, float radius,
                                          float spread) {
  std::vector<uint8_t> out(static_cast<size_t>(size * size), 0);
  const float center = (static_cast<float>(size) - 1.0f) * 0.5f;
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      const float dx = static_cast<float>(x) - center;
      const float dy = static_cast<float>(y) - center;
      const float sd = std::sqrt(dx * dx + dy * dy) - radius;
      const float raw = 128.0f - (sd / spread) * 128.0f;
      out[static_cast<size_t>(y * size + x)] =
          static_cast<uint8_t>(std::lround(std::clamp(raw, 0.0f, 255.0f)));
    }
  }
  return out;
}

}  // namespace

TEST(Font, SdfFontLookupScalingOutlineGlowGradientAndClip) {
  constexpr float kAtlasSize = 20.0f;
  constexpr float kSpread = 4.0f;
  constexpr int kBmpSize = 20;
  std::vector<uint8_t> disk_a = make_disk_sdf_bitmap(kBmpSize, 5.0f, kSpread);
  std::vector<uint8_t> disk_b = make_disk_sdf_bitmap(kBmpSize, 5.0f, kSpread);
  std::vector<uint8_t> atlas_bytes;
  atlas_bytes.insert(atlas_bytes.end(), disk_a.begin(), disk_a.end());
  const uint32_t offset_b = static_cast<uint32_t>(atlas_bytes.size());
  atlas_bytes.insert(atlas_bytes.end(), disk_b.begin(), disk_b.end());

  // Sorted glyphs: 'A' (65), 'B' (66), '°' (0x00B0 = 176).
  const SdfGlyph glyphs[] = {
      {'A', 0u, 16 << 6, -2, 16, kBmpSize, kBmpSize},
      {'B', offset_b, 16 << 6, -2, 16, kBmpSize, kBmpSize},
      {0x00B0u, 0u, 14 << 6, -2, 16, kBmpSize, kBmpSize},
  };
  SdfFont sdf(glyphs, 3, atlas_bytes.data(), kAtlasSize, kSpread, 16.0f, 4.0f,
              20.0f);

  // Binary search find_glyph.
  EXPECT_EQ(sdf.find_glyph('A'), &glyphs[0]);
  EXPECT_EQ(sdf.find_glyph('B'), &glyphs[1]);
  EXPECT_EQ(sdf.find_glyph(0x00B0u), &glyphs[2]);
  EXPECT_EQ(sdf.find_glyph('C'), nullptr);

  // Measure: native vs scaled vs letter spacing.
  const TextMetrics m_native = sdf.measure("AB");
  EXPECT_GT(m_native.width, 20.0f);
  EXPECT_NEAR(m_native.height, 20.0f, 0.01f);
  const TextMetrics m_half = sdf.measure("AB", {.size = 10.0f});
  EXPECT_NEAR(m_half.width, m_native.width * 0.5f, 0.05f);
  EXPECT_NEAR(m_half.height, 10.0f, 0.01f);
  const TextMetrics m_spaced = sdf.measure("AB", {.letter_spacing = 2.0f});
  EXPECT_NEAR(m_spaced.width, m_native.width + 2.0f, 0.05f);

  // Downscaled RGSS path (scale = 10/20 = 0.5 < 0.75) + UTF-8 '°'.
  TestCanvas c_down(24, 16);
  c_down->draw_text({2.0f, 2.0f}, "\xC2\xB0", sdf, Align::TOP_LEFT,
                    {.fill = Paint::solid(Color::WHITE), .size = 10.0f});
  EXPECT_GT(c_down.pixel_count_in(Rect<int>{2, 2, 10, 10}), 0);

  // Upscaled 1-tap path + outline + glow + horizontal gradient fill + clip.
  static constexpr Color kStops[] = {Color(255, 0, 0), Color(0, 0, 255)};
  const ColorScheme scheme(kStops, 2);
  TestCanvas c_fx(56, 36);
  c_fx.fill(Color(0, 0, 0));
  {
    auto clip = c_fx->push_clip(Rect<float>{2, 2, 50, 32});
    c_fx->draw_text(
        {6.0f, 4.0f}, "AB", sdf, Align::TOP_LEFT,
        {
            .fill = Paint::gradient(&scheme, GradientDirection::HORIZONTAL,
                                    Rect<float>{}),
            .outline_paint = Paint::solid(Color(0, 255, 0)),
            .outline_width = 1.5f,
            .glow_color = Color(255, 255, 0),
            .glow_radius = 2.0f,
            .glow_alpha = 0.75f,
            .size = 24.0f,
        });
  }
  EXPECT_FALSE(c_fx.has_pixels_outside(Rect<int>{2, 2, 50, 32}));
  // Left disk 'A' is red-dominant inside, right disk 'B' is blue-dominant
  // inside.
  const Color left_core = c_fx.get_pixel(15, 13);
  const Color right_core = c_fx.get_pixel(35, 13);
  EXPECT_GT(left_core.r, left_core.b);
  EXPECT_GT(right_core.b, right_core.r);

  // Missing glyph renders fallback box cleanly.
  TestCanvas c_miss(16, 16);
  c_miss->draw_text({2.0f, 2.0f}, "?", sdf, Align::TOP_LEFT,
                    {.fill = Paint::solid(Color(0, 200, 255)), .size = 10.0f});
  EXPECT_GT(c_miss.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(Font, StrokeFontCoverageEffectsGradientAndClip) {
  const StrokeFont& stroke = StrokeFont::instance();

  // Every printable ASCII character (0x20..0x7E) + UTF-8 degree '°' has valid
  // positive width, and all non-space glyphs draw visible pixels.
  for (int cp = 0x20; cp <= 0x7E; ++cp) {
    const std::string ch(1, static_cast<char>(cp));
    const TextMetrics m = stroke.measure(ch, {.size = 8.0f});
    EXPECT_GT(m.width, 0.0f);
    EXPECT_GT(m.height, 0.0f);

    TestCanvas c(16, 16);
    c->draw_text({2.0f, 2.0f}, ch, stroke, Align::TOP_LEFT,
                 {.fill = Paint::solid(Color::WHITE), .size = 8.0f});
    if (cp == ' ') {
      EXPECT_EQ(c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
    } else {
      EXPECT_GT(c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
    }
  }

  // UTF-8 degree symbol U+00B0 renders cleanly.
  TestCanvas c_deg(16, 16);
  c_deg->draw_text({2.0f, 2.0f}, "\xC2\xB0", stroke, Align::TOP_LEFT,
                   {.fill = Paint::solid(Color(255, 128, 0)), .size = 8.0f});
  EXPECT_GT(c_deg.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);

  // Scaling + weight + outline + glow + horizontal gradient + clipping.
  static constexpr Color kStops[] = {Color(255, 0, 0), Color(0, 255, 0)};
  const ColorScheme scheme(kStops, 2);
  TestCanvas c_fx(40, 20);
  {
    auto clip = c_fx->push_clip(Rect<float>{2, 2, 34, 16});
    c_fx->draw_text(
        {4.0f, 4.0f}, "12:34", stroke, Align::TOP_LEFT,
        {
            .fill = Paint::gradient(&scheme, GradientDirection::HORIZONTAL,
                                    Rect<float>{}),
            .outline_paint = Paint::solid(Color(0, 0, 255)),
            .outline_width = 1.0f,
            .glow_color = Color(0, 128, 255),
            .glow_radius = 1.5f,
            .glow_alpha = 0.5f,
            .size = 10.0f,
            .weight = 0.25f,
            .letter_spacing = 0.5f,
        });
  }
  EXPECT_FALSE(c_fx.has_pixels_outside(Rect<int>{2, 2, 34, 16}));
  EXPECT_GT(c_fx.pixel_count_in(Rect<int>{2, 2, 34, 16}), 20);
}

TEST(Font, SdfAndStrokeFontHonorFractionalVerticalOrigin) {
  auto differs = [](const TestCanvas& a, const TestCanvas& b) {
    for (int y = 0; y < a.height(); ++y) {
      for (int x = 0; x < a.width(); ++x) {
        if (a.get_pixel(x, y) != b.get_pixel(x, y)) return true;
      }
    }
    return false;
  };

  TestCanvas s0(16, 16), s1(16, 16);
  s0->draw_text({2.0f, 2.0f}, "2", StrokeFont::instance(), Align::TOP_LEFT,
                {.fill = Paint::solid(Color::WHITE), .size = 10.0f});
  {
    auto tr = s1->push_translate(0.0f, 0.4f);
    s1->draw_text({2.0f, 2.0f}, "2", StrokeFont::instance(), Align::TOP_LEFT,
                  {.fill = Paint::solid(Color::WHITE), .size = 10.0f});
  }
  EXPECT_TRUE(differs(s0, s1));

  const std::vector<uint8_t> disk = make_disk_sdf_bitmap(16, 4.0f, 3.0f);
  const SdfGlyph glyphs[] = {{'A', 0u, 12 << 6, -1, 12, 16, 16}};
  SdfFont sdf(glyphs, 1, disk.data(), 16.0f, 3.0f, 12.0f, 4.0f, 16.0f);

  TestCanvas a0(16, 16), a1(16, 16);
  a0->draw_text({2.0f, 2.0f}, "A", sdf, Align::TOP_LEFT,
                {.fill = Paint::solid(Color::WHITE), .size = 10.0f});
  {
    auto tr = a1->push_translate(0.0f, 0.4f);
    a1->draw_text({2.0f, 2.0f}, "A", sdf, Align::TOP_LEFT,
                  {.fill = Paint::solid(Color::WHITE), .size = 10.0f});
  }
  EXPECT_TRUE(differs(a0, a1));
}

TEST(Font, BitmapFontMeasureLeadingMissingGlyph) {
  const uint8_t box[] = {255, 255, 255, 255, 255, 255};
  const font::Glyph glyphs[] = {{'X', box, 6, 3, 0, 2, 3}};
  font::Font font(glyphs, 1, 3, 4, 1, 0, 0, 8);
  BitmapFont bf(&font);

  const TextMetrics m = bf.measure("?X");
  EXPECT_NEAR(m.x_offset, 0.0f, 1e-4f);
  EXPECT_NEAR(m.width, 12.0f, 1e-4f);

  TestCanvas c(20, 10);
  c->draw_text({4.0f, 2.0f}, "?X", bf, Align::TOP_LEFT,
               {.fill = Paint::solid(Color::WHITE)});
  EXPECT_EQ(c.pixel_count_in(Rect<int>{0, 0, 3, 10}), 0);
  EXPECT_GT(c.pixel_count_in(Rect<int>{4, 2, 12, 4}), 0);
}

TEST(Font, BitmapFontHonorsFractionalVerticalOrigin) {
  const uint8_t full_block[] = {255, 255, 255, 255, 255, 255};
  const font::Glyph glyphs[] = {{'X', full_block, 4, 0, 0, 2, 3}};
  font::Font font(glyphs, 1, 3, 4, 1, 0, 0, 8);
  BitmapFont bf(&font);

  TestCanvas c0(10, 10), c1(10, 10);
  c0->draw_text({2.0f, 2.0f}, "X", bf, Align::TOP_LEFT,
                {.fill = Paint::solid(Color::WHITE)});
  {
    auto tr = c1->push_translate(0.0f, 0.4f);
    c1->draw_text({2.0f, 2.0f}, "X", bf, Align::TOP_LEFT,
                  {.fill = Paint::solid(Color::WHITE)});
  }

  bool differs = false;
  for (int y = 0; y < 10 && !differs; ++y) {
    for (int x = 0; x < 10; ++x) {
      if (c0.get_pixel(x, y) != c1.get_pixel(x, y)) {
        differs = true;
        break;
      }
    }
  }
  EXPECT_TRUE(differs);
}

TEST(Font, SdfFontSmallSizeOpticalThinningKeepsCoreBrightAndReducesSpread) {
  constexpr int kBmpSize = 20;
  const std::vector<uint8_t> disk = make_disk_sdf_bitmap(kBmpSize, 5.0f, 4.0f);
  const SdfGlyph glyphs[] = {{'A', 0u, 16 << 6, 0, 18, kBmpSize, kBmpSize}};
  SdfFont sdf(glyphs, 1, disk.data(), 20.0f, 4.0f, 18.0f, 2.0f, 20.0f);

  auto total_luma = [](const TestCanvas& tc, int w, int h) {
    uint32_t sum = 0;
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        sum += tc.get_pixel(x, y).r;
      }
    }
    return sum;
  };
  auto max_luma = [](const TestCanvas& tc, int w, int h) {
    uint8_t mx = 0;
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        mx = std::max(mx, tc.get_pixel(x, y).r);
      }
    }
    return mx;
  };

  TestCanvas small_default(16, 16), small_bold(16, 16), large_default(24, 24);
  small_default->draw_text({2.0f, 2.0f}, "A", sdf, Align::TOP_LEFT,
                           {.fill = Paint::solid(Color::WHITE), .size = 8.0f});
  small_bold->draw_text(
      {2.0f, 2.0f}, "A", sdf, Align::TOP_LEFT,
      {.fill = Paint::solid(Color::WHITE), .size = 8.0f, .weight = 0.15f});
  large_default->draw_text({2.0f, 2.0f}, "A", sdf, Align::TOP_LEFT,
                           {.fill = Paint::solid(Color::WHITE), .size = 16.0f});

  EXPECT_EQ(max_luma(small_default, 16, 16), 255u);
  EXPECT_LT(total_luma(small_default, 16, 16), total_luma(small_bold, 16, 16));
  EXPECT_EQ(max_luma(large_default, 24, 24), 255u);
}

TEST(Font, MeasureAndDrawLayoutHandlesNewlinesWrappingAndEllipsis) {
  MockFont font(5, 8);
  TextStyle style{.fill = Paint::solid(Color::WHITE)};

  // 1. Explicit \r\n and \n newlines + line_spacing.
  std::vector<TextLine> nl_lines;
  const TextMetrics nl_m = measure_layout("AB\r\nCD\nE", font, style,
                                          {.line_spacing = 2.0f}, &nl_lines);
  EXPECT_EQ(nl_lines.size(), 3u);
  EXPECT_EQ(nl_lines[0].text, "AB");
  EXPECT_EQ(nl_lines[1].text, "CD");
  EXPECT_EQ(nl_lines[2].text, "E");
  EXPECT_NEAR(nl_m.width, 10.0f, 1e-4f);
  EXPECT_NEAR(nl_m.height, 28.0f, 1e-4f);

  // 2. Word wrap with single-word char fallback.
  std::vector<TextLine> word_lines;
  measure_layout("Hi Bob FooBar", font, style,
                 {.wrap = WrapMode::WORD, .max_width = 16.0f}, &word_lines);
  EXPECT_EQ(word_lines.size(), 4u);
  EXPECT_EQ(word_lines[0].text, "Hi");
  EXPECT_EQ(word_lines[1].text, "Bob");
  EXPECT_EQ(word_lines[2].text, "Foo");
  EXPECT_EQ(word_lines[3].text, "Bar");

  // 3. UTF-8 char wrap never splits multibyte codepoints (each UTF-8
  // codepoint occupies 5px in MockFont, so 2 fit in 12px).
  std::vector<TextLine> utf8_lines;
  measure_layout("\xC3\xA4\xC3\xB6\xC3\xBC", font, style,
                 {.wrap = WrapMode::CHAR, .max_width = 12.0f}, &utf8_lines);
  EXPECT_EQ(utf8_lines.size(), 2u);
  EXPECT_EQ(utf8_lines[0].text, "\xC3\xA4\xC3\xB6");
  EXPECT_EQ(utf8_lines[1].text, "\xC3\xBC");

  // 4. max_lines clamping + ellipsis truncation within max_width.
  std::vector<TextLine> ell_lines;
  measure_layout("Hi Bob Charlie", font, style,
                 {.wrap = WrapMode::WORD,
                  .max_width = 25.0f,
                  .max_lines = 2,
                  .ellipsis = true},
                 &ell_lines);
  EXPECT_EQ(ell_lines.size(), 2u);
  EXPECT_TRUE(ell_lines[1].text.size() >= 3u &&
              ell_lines[1].text.substr(ell_lines[1].text.size() - 3u) == "...");
  EXPECT_LE(ell_lines[1].metrics.width, 25.0f + 1e-4f);

  // 5. Right-aligned lines inside draw_layout block.
  TestCanvas tc(26, 18);
  draw_layout(tc, 0.0f, 0.0f, "Hi\nWorld", font, style,
              {.line_spacing = 1.0f, .align = Align::RIGHT});
  // "Hi" (10px wide) sits at x in [15..24] against "World" (25px wide).
  EXPECT_EQ(tc.pixel_count_in(Rect<int>{0, 0, 15, 8}), 0);
  EXPECT_GT(tc.pixel_count_in(Rect<int>{15, 0, 10, 8}), 0);
  EXPECT_GT(tc.pixel_count_in(Rect<int>{0, 9, 25, 8}), 0);
}

TEST(Font, ExtremeAndNanCoordinatesDoNotOverflowFloatToIntCasts) {
  const uint8_t data_8bpp[] = {255, 255, 255, 255};
  const font::Glyph bmp_glyphs[] = {{'A', data_8bpp, 3, 0, 0, 2, 2}};
  font::Font f_bmp(bmp_glyphs, 1, 2, 3, 1, 0, 0, 8);
  BitmapFont bf(&f_bmp);

  const std::vector<uint8_t> sdf_bmp = make_disk_sdf_bitmap(8, 2.0f, 2.0f);
  const SdfGlyph sdf_glyphs[] = {{'A', 0u, 8 << 6, 0, 8, 8, 8}};
  SdfFont sdf(sdf_glyphs, 1, sdf_bmp.data(), 8.0f, 2.0f, 6.0f, 2.0f, 8.0f);

  TestCanvas tc(8, 8);
  const TextStyle style{.fill = Paint::solid(Color::WHITE)};
  for (float bad : {1e20f, -1e20f, NAN, INFINITY}) {
    tc->draw_text(Vec2{bad, 0.0f}, "A", bf, Align::TOP_LEFT, style);
    tc->draw_text(Vec2{bad, 0.0f}, "A", sdf, Align::TOP_LEFT, style);
    tc->draw_text(Vec2{bad, 0.0f}, "A", StrokeFont::instance(), Align::TOP_LEFT,
                  style);
    bf.draw_measured(tc.canvas, bad, 0.0f, "A", style, bf.measure("A", style));
    sdf.draw_measured(tc.canvas, bad, 0.0f, "A", style,
                      sdf.measure("A", style));
    StrokeFont::instance().draw_measured(
        tc.canvas, bad, 0.0f, "A", style,
        StrokeFont::instance().measure("A", style));
  }
  EXPECT_EQ(tc.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);
}

TEST(Font, SdfGlyphGlowAndOutlineDoNotPaintRectangularBox) {
  constexpr int kBmpSize = 8;
  constexpr float kSpread = 2.0f;
  const std::vector<uint8_t> disk =
      make_disk_sdf_bitmap(kBmpSize, 2.0f, kSpread);

  // 1. Scale = 1.0 (single-sample) with glow_radius = 12.0 > spread (2.0).
  TestCanvas glow_tc(32, 32);
  draw_sdf_bitmap(glow_tc.canvas, disk.data(), kBmpSize, kBmpSize,
                  Rect<float>{12.0f, 12.0f, 8.0f, 8.0f}, kSpread,
                  {.fill = Paint::solid(Color::WHITE),
                   .glow_color = Color(255, 0, 0),
                   .glow_radius = 12.0f,
                   .glow_alpha = 1.0f});
  EXPECT_EQ(glow_tc.get_pixel(0, 0), Color::BLACK);
  EXPECT_GT(glow_tc.get_pixel(10, 16).r, 10);

  // 2. Scale = 0.5 (RGSS) with outline_width = 8.0 > spread * scale (1.0).
  TestCanvas outline_tc(32, 32);
  draw_sdf_bitmap(outline_tc.canvas, disk.data(), kBmpSize, kBmpSize,
                  Rect<float>{14.0f, 14.0f, 4.0f, 4.0f}, kSpread,
                  {.fill = Paint::solid(Color::WHITE),
                   .outline_paint = Paint::solid(Color(0, 0, 255)),
                   .outline_width = 8.0f});
  EXPECT_EQ(outline_tc.get_pixel(6, 6), Color::BLACK);
  EXPECT_GT(outline_tc.get_pixel(13, 16).b, 100);
}

TEST(Font, NonFiniteStyleFieldsAreSanitizedWithoutUb) {
  const uint8_t data_8bpp[] = {255, 255, 255, 255};
  const font::Glyph bmp_glyphs[] = {{'A', data_8bpp, 3, 0, 0, 2, 2}};
  font::Font f_bmp(bmp_glyphs, 1, 2, 3, 1, 0, 0, 8);
  BitmapFont bf(&f_bmp);

  const std::vector<uint8_t> sdf_bmp = make_disk_sdf_bitmap(8, 2.0f, 2.0f);
  const SdfGlyph sdf_glyphs[] = {{'A', 0u, 8 << 6, 0, 8, 8, 8}};
  SdfFont sdf(sdf_glyphs, 1, sdf_bmp.data(), 8.0f, 2.0f, 6.0f, 2.0f, 8.0f);

  const TextStyle bad_style{
      .fill = Paint::solid(Color::WHITE),
      .outline_paint = Paint::solid(Color(255, 0, 0)),
      .outline_width = NAN,
      .glow_color = Color(0, 255, 0),
      .glow_radius = INFINITY,
      .glow_alpha = NAN,
      .size = NAN,
      .weight = INFINITY,
      .letter_spacing = NAN,
  };
  EXPECT_TRUE(std::isfinite(bf.measure("AA", bad_style).width));
  EXPECT_TRUE(std::isfinite(sdf.measure("AA", bad_style).width));
  EXPECT_TRUE(
      std::isfinite(StrokeFont::instance().measure("AA", bad_style).width));

  TestCanvas tc(16, 16);
  tc->draw_text({2.0f, 2.0f}, "A", bf, Align::TOP_LEFT, bad_style);
  tc->draw_text({2.0f, 2.0f}, "A", sdf, Align::TOP_LEFT, bad_style);
  tc->draw_text({2.0f, 2.0f}, "A", StrokeFont::instance(), Align::TOP_LEFT,
                bad_style);
  EXPECT_GT(tc.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(Font, WrapWordPreservesWhitespaceParagraphAfterFirstAndMaxLinesIntMax) {
  MockFont font;
  TextStyle style;
  TextLayout layout;
  layout.wrap = WrapMode::WORD;
  layout.max_width = 50.0f;
  layout.max_lines = std::numeric_limits<int>::max();

  std::vector<TextLine> lines;
  measure_layout("Hi\n   \nThere", font, style, layout, &lines);
  ASSERT_TRUE(lines.size() == 3u);
  EXPECT_EQ(lines[0].text, "Hi");
  EXPECT_EQ(lines[1].text, "");
  EXPECT_EQ(lines[2].text, "There");
}

TEST(Font, BitmapFontCullsGlyphsAndMissingBoxOutsideClip) {
  const uint8_t data_8bpp[] = {255, 255, 255, 255};
  const font::Glyph bmp_glyphs[] = {{'A', data_8bpp, 3, 0, 0, 2, 2}};
  font::Font f_bmp(bmp_glyphs, 1, 2, 3, 1, 0, 0, 8);
  BitmapFont bf(&f_bmp);

  TestCanvas tc(16, 16);
  {
    auto clip = tc->push_clip(Rect<float>{4.0f, 4.0f, 4.0f, 4.0f});
    tc->draw_text({0.0f, 0.0f}, "?A", bf, Align::TOP_LEFT,
                  {.fill = Paint::solid(Color::WHITE)});
  }
  EXPECT_EQ(tc.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(Font, MalformedAndTruncatedUtf8SequencesSafe) {
  const uint8_t data_8bpp[] = {255, 255, 255, 255};
  const font::Glyph bmp_glyphs[] = {{'A', data_8bpp, 3, 0, 0, 2, 2}};
  font::Font f_bmp(bmp_glyphs, 1, 2, 3, 1, 0, 0, 8);
  BitmapFont bf(&f_bmp);

  const std::vector<uint8_t> sdf_bmp = make_disk_sdf_bitmap(8, 2.0f, 2.0f);
  const SdfGlyph sdf_glyphs[] = {{'A', 0u, 8 << 6, 0, 8, 8, 8}};
  SdfFont sdf(sdf_glyphs, 1, sdf_bmp.data(), 8.0f, 2.0f, 6.0f, 2.0f, 8.0f);

  const std::string bad_inputs[] = {
      std::string("\x80\xBF", 2),      // lone continuation bytes
      std::string("A\xC2", 2),         // truncated 2-byte sequence
      std::string("\xE2\x82", 2),      // truncated 3-byte sequence
      std::string("\xF0\x9F\x98", 3),  // truncated 4-byte sequence
      std::string("\xFE\xFF", 2),      // invalid UTF-8 lead bytes
      std::string("\xC0\x80"
                  "A",
                  3),  // overlong + ASCII
  };

  TextLayout layout;
  layout.wrap = WrapMode::CHAR;
  layout.max_width = 12.0f;
  TestCanvas tc(24, 24);
  for (const std::string& bad : bad_inputs) {
    EXPECT_TRUE(std::isfinite(bf.measure(bad, {}).width));
    EXPECT_TRUE(std::isfinite(sdf.measure(bad, {}).width));
    EXPECT_TRUE(std::isfinite(StrokeFont::instance().measure(bad, {}).width));
    std::vector<TextLine> lines;
    measure_layout(bad, StrokeFont::instance(), {.size = 8.0f}, layout, &lines);
    tc->draw_text({2.0f, 2.0f}, bad, bf, Align::TOP_LEFT);
    tc->draw_text({2.0f, 8.0f}, bad, sdf, Align::TOP_LEFT, {.size = 8.0f});
    tc->draw_text({2.0f, 16.0f}, bad, StrokeFont::instance(), Align::TOP_LEFT,
                  {.size = 8.0f});
  }
}

}  // namespace esphome::elements::test
