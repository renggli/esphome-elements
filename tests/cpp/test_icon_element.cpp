#include <cmath>
#include <cstdint>
#include <vector>

#include "icon_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

// Builds a synthetic 8-bit SDF circle bitmap matching FreeType SDF polarity
// (> 128 inside, 128 at radius, < 128 outside).
std::vector<uint8_t> make_circle_sdf(int size, float radius, float spread) {
  std::vector<uint8_t> data(static_cast<size_t>(size) * size, 0);
  const float c = 0.5f * static_cast<float>(size);
  const float scale = 128.0f / spread;
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      const float dx = static_cast<float>(x) + 0.5f - c;
      const float dy = static_cast<float>(y) + 0.5f - c;
      const float sd_in = radius - std::hypot(dx, dy);
      const int raw = static_cast<int>(std::lround(128.0f + sd_in * scale));
      data[static_cast<size_t>(y) * size + x] =
          static_cast<uint8_t>(std::clamp(raw, 0, 255));
    }
  }
  return data;
}

}  // namespace

TEST(IconElementTests, ActivenessAndSolidRendering) {
  ElementComponent comp;
  IconElement icon(&comp, nullptr);
  EXPECT_FALSE(icon.is_active());

  const auto bmp = make_circle_sdf(24, 8.0f, 4.0f);
  const SdfIcon sdf_icon(bmp.data(), 24, 24, 16.0f, 4.0f);
  icon.set_icon(&sdf_icon);
  icon.set_color(Color(0, 200, 100));
  EXPECT_TRUE(icon.is_active());

  TestCanvas tc(16, 16);
  FrameContext ctx{.frame_time = 0, .dt = 0.0f, .read_only = false};
  icon.draw(tc.canvas, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, ctx);

  // Center is solid green/teal; outer corner remains black.
  const Color center = tc.get_pixel(8, 8);
  EXPECT_GT(center.g, 180);
  EXPECT_GT(center.b, 80);
  EXPECT_EQ(center.r, 0);
  EXPECT_EQ(tc.get_pixel(0, 0), Color::BLACK);
}

TEST(IconElementTests, GradientOutlineGlowColorMapAndNaNSafety) {
  ElementComponent comp;
  const auto bmp = make_circle_sdf(24, 6.0f, 4.0f);
  const SdfIcon sdf_icon(bmp.data(), 24, 24, 16.0f, 4.0f);

  IconElement icon(&comp, nullptr);
  icon.set_icon(&sdf_icon);
  icon.set_size(12.0f);
  icon.set_align(Align::CENTER);
  icon.set_outline_color(Color(255, 0, 0));
  icon.set_outline_width(1.5f);
  icon.set_glow_color(Color(0, 0, 255));
  icon.set_glow_radius(3.0f);
  icon.set_glow_alpha(0.6f);

  // ColorMap driven icon changes color based on live numeric value.
  static constexpr ColorMapStop kStops[] = {
      {10.0f, Color(0, 255, 0)},
      {30.0f, Color(255, 255, 0)},
  };
  ColorMap cmap(kStops, 2);
  float val = 5.0f;
  icon.color_binding()->set_map(&cmap);
  icon.color_binding()->set_float_source([&val]() { return val; });

  TestCanvas tc(16, 16);
  FrameContext ctx{.frame_time = 0, .dt = 0.0f, .read_only = false};
  icon.draw(tc.canvas, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, ctx);
  EXPECT_GT(tc.get_pixel(8, 8).g, 200);
  EXPECT_LT(tc.get_pixel(8, 8).r, 30);
  // Blue glow halo exists well outside the core circle radius.
  EXPECT_GT(tc.get_pixel(1, 8).b, 0);

  val = 25.0f;
  TestCanvas tc_warm(16, 16);
  icon.draw(tc_warm.canvas, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, ctx);
  EXPECT_GT(tc_warm.get_pixel(8, 8).r, 200);
  EXPECT_GT(tc_warm.get_pixel(8, 8).g, 200);

  // Gradient scheme across icon bounding box.
  static const Color kGrad[] = {Color(255, 0, 0), Color(0, 0, 255)};
  ColorScheme scheme(kGrad, 2);
  icon.color_binding()->set_scheme(&scheme);
  icon.set_gradient_direction(GradientDirection::HORIZONTAL);
  icon.set_outline_width(0.0f);
  icon.set_glow_radius(0.0f);
  TestCanvas tc_grad(16, 16);
  icon.draw(tc_grad.canvas, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, ctx);
  EXPECT_GT(tc_grad.get_pixel(5, 8).r, tc_grad.get_pixel(10, 8).r);
  EXPECT_GT(tc_grad.get_pixel(10, 8).b, tc_grad.get_pixel(5, 8).b);

  // NaN setters must not crash or inject non-finite pixels.
  icon.set_size(NAN);
  icon.set_weight(NAN);
  icon.set_outline_width(NAN);
  icon.set_glow_radius(NAN);
  icon.set_glow_alpha(NAN);
  TestCanvas tc_nan(16, 16);
  icon.draw(tc_nan.canvas, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, ctx);
  EXPECT_GT(tc_nan.get_pixel(8, 8).r + tc_nan.get_pixel(8, 8).b, 100);
}

}  // namespace esphome::elements::test
