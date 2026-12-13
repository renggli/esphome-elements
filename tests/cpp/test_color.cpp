#include <limits>

#include "color.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(ColorScheme, LookupAndClamping) {
  static const Color colors[] = {
      {10, 0, 0, 0},
      {0, 20, 0, 0},
      {0, 0, 30, 0},
  };
  ColorScheme scheme(colors, 3);
  EXPECT_EQ(scheme.size(), 3u);
  EXPECT_FALSE(scheme.is_solid());

  EXPECT_EQ(scheme.get_color(0.0f), colors[0]);
  EXPECT_EQ(scheme.get_color(-0.5f), colors[0]);
  EXPECT_EQ(scheme.get_color(-100.0f), colors[0]);
  EXPECT_EQ(scheme.get_color(0.24f), colors[0]);
  EXPECT_EQ(scheme.get_color(0.26f), colors[1]);
  EXPECT_EQ(scheme.get_color(0.5f), colors[1]);
  EXPECT_EQ(scheme.get_color(1.0f), colors[2]);
  EXPECT_EQ(scheme.get_color(1.5f), colors[2]);
  EXPECT_EQ(scheme.get_color(2.0f), colors[2]);
  EXPECT_EQ(scheme.get_color(-0.0f), colors[0]);
  EXPECT_EQ(scheme.get_color(std::numeric_limits<float>::quiet_NaN()),
            colors[0]);
  EXPECT_EQ(scheme.get_color(-std::numeric_limits<float>::infinity()),
            colors[0]);
  EXPECT_EQ(scheme.get_color(std::numeric_limits<float>::infinity()),
            colors[2]);

  ColorScheme empty(nullptr, 0);
  EXPECT_EQ(empty.size(), 0u);
  EXPECT_TRUE(empty.is_solid());
  EXPECT_EQ(empty.get_color(0.5f), Color::BLACK);
}

TEST(ColorScheme, SingleColor) {
  static const Color only[] = {{1, 2, 3, 4}};
  ColorScheme scheme(only, 1);
  EXPECT_EQ(scheme.size(), 1u);
  EXPECT_TRUE(scheme.is_solid());

  EXPECT_EQ(scheme.get_color(0.0f), only[0]);
  EXPECT_EQ(scheme.get_color(0.5f), only[0]);
  EXPECT_EQ(scheme.get_color(1.0f), only[0]);
}

TEST(ColorBlend, AllModesAndOpacities) {
  Color dst(100, 200, 50, 40);
  Color src(200, 100, 250, 20);

  // Opacity 0 preserves destination
  EXPECT_EQ(blend_color(dst, src, BlendMode::NORMAL, 0), dst);
  EXPECT_EQ(blend_color(dst, src, BlendMode::ADD, 0), dst);

  // Full alpha (255)
  EXPECT_EQ(blend_color(dst, src, BlendMode::NORMAL, 255), src);
  EXPECT_EQ(blend_color(dst, src, BlendMode::ADD, 255),
            Color(255, 255, 255, 60));
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::ADD, 255), dst);
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::SCREEN, 255), dst);
  EXPECT_EQ(blend_color(dst, Color::WHITE, BlendMode::MULTIPLY, 255),
            Color(100, 200, 50, 0));
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::MULTIPLY, 255),
            Color::BLACK);
  EXPECT_EQ(blend_color(dst, src, BlendMode::LIGHTEN, 255),
            Color(200, 200, 250, 40));
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::LIGHTEN, 255), dst);
  EXPECT_EQ(blend_color(dst, src, BlendMode::DARKEN, 255),
            Color(100, 100, 50, 20));

  // SCREEN: 255 - round((155 * 55) / 255) = 255 - 33 = 222 for r
  Color screened = blend_color(Color(100, 0, 255), Color(200, 255, 0),
                               BlendMode::SCREEN, 255);
  EXPECT_EQ(screened, Color(222, 255, 255));

  // Partial alpha (~50%, alpha=128)
  Color half = blend_color(Color(0, 200, 100), Color(200, 0, 100),
                           BlendMode::NORMAL, 128);
  EXPECT_EQ(half, Color(100, 100, 100));
}

TEST(Color, ColorFRgb565AndLinearLut) {
  const ColorF cf = ColorF::from_color(Color(255, 128, 0), 0.5f);
  EXPECT_NEAR(cf.r, 1.0f, 1e-5f);
  EXPECT_NEAR(cf.g, 128.0f / 255.0f, 1e-5f);
  EXPECT_NEAR(cf.b, 0.0f, 1e-5f);
  EXPECT_NEAR(cf.a, 0.5f, 1e-5f);
  EXPECT_EQ(cf.to_color(), Color(255, 128, 0));

  const Color src(248, 252, 248);
  const uint16_t packed = color_to_rgb565(src);
  EXPECT_EQ(rgb565_to_color(packed), Color(255, 255, 255));
  EXPECT_EQ(rgb565_to_color(color_to_rgb565(Color::BLACK)), Color::BLACK);

  const LinearLut& lut = LinearLut::srgb_2_2();
  EXPECT_EQ(lut.to_linear[0], 0u);
  EXPECT_EQ(lut.to_linear[255], 65535u);
  EXPECT_EQ(lut.to_srgb_low[0], 0u);
  EXPECT_EQ(lut.to_srgb_high[1023], 255u);
  // 50% linear blend between 0 and 255 encodes near ~186 in sRGB (not 128).
  const uint8_t half_lin = lut.blend_u8(0, 255, 128);
  EXPECT_GT(half_lin, 175u);
  EXPECT_LT(half_lin, 195u);

  const LinearLut lut28 = LinearLut::build(2.8f);
  EXPECT_GT(lut28.blend_u8(0, 255, 128), half_lin);
}

TEST(Color, PaintAndPreparedPaintGradients) {
  Paint implicit_paint = Color(10, 20, 30);
  EXPECT_TRUE(implicit_paint.is_solid());
  EXPECT_TRUE(implicit_paint.is_opaque_normal());
  EXPECT_FALSE(implicit_paint.is_invisible());
  EXPECT_EQ(implicit_paint.sample(0.0f, 0.0f), Color(10, 20, 30));

  const Paint faded =
      implicit_paint.with_alpha(0.0f).with_blend(BlendMode::ADD);
  EXPECT_TRUE(faded.is_invisible());
  EXPECT_FALSE(faded.is_opaque_normal());

  static const Color colors[] = {
      {255, 0, 0, 0},
      {0, 255, 0, 0},
      {0, 0, 255, 0},
  };
  ColorScheme scheme(colors, 3);
  const Rect<float> box{10.0f, 20.0f, 5.0f, 5.0f};

  const Paint horiz =
      Paint::gradient(&scheme, GradientDirection::HORIZONTAL, box);
  EXPECT_FALSE(horiz.is_solid());
  EXPECT_EQ(horiz.sample(10.5f, 22.5f), colors[0]);
  EXPECT_EQ(horiz.sample(12.5f, 22.5f), colors[1]);
  EXPECT_EQ(horiz.sample(14.5f, 22.5f), colors[2]);

  const Paint vert = Paint::gradient(&scheme, GradientDirection::VERTICAL, box);
  EXPECT_EQ(vert.sample(12.5f, 20.5f), colors[0]);
  EXPECT_EQ(vert.sample(12.5f, 24.5f), colors[2]);

  const Paint diag = Paint::gradient(&scheme, GradientDirection::DIAGONAL, box);
  EXPECT_EQ(diag.sample(10.5f, 20.5f), colors[0]);
  EXPECT_EQ(diag.sample(14.5f, 24.5f), colors[2]);

  const Paint rad = Paint::gradient(&scheme, GradientDirection::RADIAL, box);
  EXPECT_EQ(rad.sample(12.5f, 22.5f), colors[0]);
  EXPECT_EQ(rad.sample(14.5f, 24.5f), colors[2]);

  const Paint conic = Paint::gradient(&scheme, GradientDirection::CONIC, box);
  EXPECT_EQ(conic.sample(12.5f, 20.5f), colors[0]);  // 12 o'clock -> 0.0
  EXPECT_EQ(conic.sample(14.5f, 22.5f), colors[1]);  // 3 o'clock -> 0.25..0.5
}

TEST(Color, LinearLutDarkPrecisionAndIdentity) {
  const LinearLut& lut = LinearLut::srgb_2_2();
  for (int v = 0; v <= 255; ++v) {
    const uint8_t u = static_cast<uint8_t>(v);
    EXPECT_EQ(lut.blend_u8(u, u, 128), u);
    EXPECT_EQ(lut.blend_u8(0, u, 255), u);
    EXPECT_EQ(lut.blend_u8(u, 255, 0), u);
  }
  EXPECT_GT(lut.blend_u8(0, 10, 128), 0u);
  const uint8_t mid_dark = lut.blend_u8(4, 12, 128);
  EXPECT_GT(mid_dark, 4u);
  EXPECT_LT(mid_dark, 12u);

  const LinearLut built = LinearLut::build(2.2f);
  EXPECT_EQ(built.blend_u8(8, 8, 128), 8u);
  EXPECT_EQ(built.blend_u8(0, 8, 255), 8u);

  // Non-finite gamma, Paint alpha, and mix_color factor must not produce NaN or
  // UB.
  const LinearLut inf_lut = LinearLut::build(INFINITY);
  EXPECT_EQ(inf_lut.blend_u8(0, 255, 128),
            LinearLut::build(2.2f).blend_u8(0, 255, 128));
  const LinearLut nan_lut = LinearLut::build(NAN);
  EXPECT_EQ(nan_lut.blend_u8(0, 255, 128),
            LinearLut::build(2.2f).blend_u8(0, 255, 128));

  const PreparedPaint nan_pp =
      PreparedPaint::prepare(Paint::solid(Color::WHITE, NAN));
  EXPECT_TRUE(nan_pp.is_invisible);
  EXPECT_EQ(nan_pp.alpha_u8, 0u);

  const ColorF mixed = mix_color(ColorF{0.2f, 0.4f, 0.6f, 1.0f},
                                 ColorF{0.8f, 0.9f, 1.0f, 1.0f}, NAN);
  EXPECT_TRUE(std::isfinite(mixed.r));
  EXPECT_TRUE(std::isfinite(mixed.g));
  EXPECT_TRUE(std::isfinite(mixed.b));
  EXPECT_TRUE(std::isfinite(mixed.a));
  EXPECT_NEAR(mixed.r, 0.2f, 1e-6f);

  ColorScheme null_scheme(nullptr, 3);
  EXPECT_EQ(null_scheme.get_color(0.0f), Color::BLACK);
  EXPECT_EQ(null_scheme.get_color(0.5f), Color::BLACK);
  EXPECT_EQ(null_scheme.get_color(1.0f), Color::BLACK);
}

}  // namespace esphome::elements::test
