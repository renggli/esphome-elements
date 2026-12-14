#include <array>
#include <cmath>

#include "gauge_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(GaugeElementTests, ArcSweepTrackNeedleTicksAndColorMap) {
  ElementComponent comp;
  GaugeElement gauge(&comp, nullptr);
  gauge.set_min(0.0f);
  gauge.set_max(100.0f);
  gauge.set_start_angle(180.0f);  // 9 o'clock
  gauge.set_sweep_angle(180.0f);  // top half clockwise -> 3 o'clock
  gauge.set_thickness(3.0f);
  gauge.set_track_color({20, 20, 30, 0});
  gauge.set_needle(true);
  gauge.set_needle_color(Color::WHITE);
  gauge.set_ticks(5);
  gauge.set_tick_color(Color(120, 120, 120));

  static constexpr ColorMapStop kStops[] = {
      {50.0f, Color(0, 255, 0)},
      {100.0f, Color(255, 0, 0)},
  };
  ColorMap cmap(kStops, 2);
  float val = 25.0f;
  gauge.color_binding()->set_map(&cmap);
  gauge.color_binding()->set_float_source([&val]() { return val; });
  gauge.value_binding()->set_fn([&val]() { return val; });

  const Rect<float> bounds{0.0f, 0.0f, 32.0f, 32.0f};
  FrameContext ctx{.frame_time = 0, .dt = 0.0f, .read_only = false};

  // At 25% of top semicircle (45 deg from left = upper-left), active pixel is
  // green, while upper-right track stays dark track color.
  TestCanvas tc_low(32, 32);
  gauge.draw(tc_low.canvas, bounds, ctx);
  EXPECT_GT(tc_low.get_pixel(5, 5).g, 150);
  EXPECT_LT(tc_low.get_pixel(26, 5).g, 50);
  EXPECT_GT(tc_low.get_pixel(26, 5).b, 10);

  // Center needle hub is lit white.
  EXPECT_EQ(tc_low.get_pixel(16, 16), Color::WHITE);

  // At 90% value, upper-right arc turns red.
  val = 90.0f;
  TestCanvas tc_high(32, 32);
  gauge.draw(tc_high.canvas, bounds, ctx);
  EXPECT_GT(tc_high.get_pixel(26, 5).r, 150);
}

TEST(GaugeElementTests, SmoothingReadOnlyAndNaNSafety) {
  ElementComponent comp;
  GaugeElement gauge(&comp, nullptr);
  float target = 0.0f;
  gauge.value_binding()->set_fn([&target]() { return target; });
  gauge.value_binding()->set_smoothing({.mode = SmoothingMode::LINEAR,
                                        .duration_s = 1.0f,
                                        .snap_on_show = true});
  gauge.update_visibility(true);

  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};
  TestCanvas tc0(16, 16);
  gauge.draw(tc0.canvas, bounds,
             {.frame_time = 0, .dt = 0.0f, .read_only = false});

  target = 100.0f;
  TestCanvas tc_ro(16, 16);
  gauge.draw(tc_ro.canvas, bounds,
             {.frame_time = 500, .dt = 0.5f, .read_only = true});
  // read_only must not advance smoother from 0 to 50 (only track_color drawn).
  EXPECT_LT(tc_ro.get_pixel(1, 8).g, 50);

  // NaN input renders track cleanly without corrupting surface.
  target = NAN;
  gauge.set_start_angle(NAN);
  gauge.set_sweep_angle(NAN);
  gauge.set_thickness(NAN);
  TestCanvas tc_nan(16, 16);
  gauge.draw(tc_nan.canvas, bounds,
             {.frame_time = 600, .dt = 0.1f, .read_only = false});
  EXPECT_EQ(tc_nan.get_pixel(8, 8), Color::BLACK);
  EXPECT_GT(tc_nan.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(GaugeElementTests, SubPixelBoundsSnapOnShowFalseAndFrameTimeDedup) {
  // 1. Sub-1px bounds must not violate std::clamp preconditions or overflow.
  GaugeElement tiny(nullptr, nullptr);
  tiny.set_value(50.0f);
  TestCanvas tiny_c(8, 8);
  tiny.draw(tiny_c.canvas, Rect<float>{0.0f, 0.0f, 0.5f, 0.5f},
            {.frame_time = 0, .dt = 0.016f, .read_only = false});

  // 2. snap_on_show = false must sweep from min_ (0) rather than snapping to
  // 100.
  GaugeElement sweep(nullptr, nullptr);
  sweep.set_min(0.0f);
  sweep.set_max(100.0f);
  sweep.set_value(100.0f);
  sweep.set_track_color(std::nullopt);
  sweep.set_color(Color::WHITE);
  sweep.value_binding()->set_smoothing({.mode = SmoothingMode::LINEAR,
                                        .duration_s = 1.0f,
                                        .snap_on_show = false});
  sweep.update_visibility(true);
  TestCanvas tc_sweep(32, 32);
  sweep.draw(tc_sweep.canvas, Rect<float>{0.0f, 0.0f, 32.0f, 32.0f},
             {.frame_time = 100, .dt = 0.016f, .read_only = false});
  // At 1.6% of arc (start=135 deg), top center (16, 1) must still be dark.
  EXPECT_EQ(tc_sweep.get_pixel(16, 1), Color::BLACK);

  // 3. Multiple draw passes with identical ctx.frame_time must only step once.
  auto init_gauge = [](GaugeElement& g) {
    g.set_min(0.0f);
    g.set_max(100.0f);
    g.set_value(0.0f);
    g.set_track_color(std::nullopt);
    g.set_color(Color::WHITE);
    g.value_binding()->set_smoothing({.mode = SmoothingMode::LINEAR,
                                      .duration_s = 1.0f,
                                      .snap_on_show = false});
    g.update_visibility(true);
  };
  GaugeElement g_single(nullptr, nullptr);
  GaugeElement g_multi(nullptr, nullptr);
  init_gauge(g_single);
  init_gauge(g_multi);
  const Rect<float> bounds{0.0f, 0.0f, 32.0f, 32.0f};
  TestCanvas cs(32, 32), cm(32, 32);

  const FrameContext f0{.frame_time = 50, .dt = 0.0f, .read_only = false};
  g_single.draw(cs.canvas, bounds, f0);
  g_multi.draw(cm.canvas, bounds, f0);
  cs.fill(Color::BLACK);
  cm.fill(Color::BLACK);
  g_single.set_value(100.0f);
  g_multi.set_value(100.0f);

  const FrameContext f1{.frame_time = 100, .dt = 0.4f, .read_only = false};
  g_single.draw(cs.canvas, bounds, f1);

  g_multi.draw(cm.canvas, bounds, f1);
  cm.fill(Color::BLACK);
  g_multi.draw(cm.canvas, bounds, f1);
  cm.fill(Color::BLACK);
  g_multi.draw(cm.canvas, bounds, f1);

  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      EXPECT_EQ(cm.get_pixel(x, y), cs.get_pixel(x, y));
    }
  }
}

TEST(GaugeElementTests, ExtremeRangeSpanDoesNotOverflowToNan) {
  GaugeElement g(nullptr, nullptr);
  g.set_min(-3e38f);
  g.set_max(3e38f);
  g.set_value(3e38f);
  g.set_start_angle(0.0f);
  g.set_sweep_angle(360.0f);
  g.set_thickness(4.0f);
  g.set_color(Color(0, 255, 0));
  g.update_visibility(true);

  TestCanvas c(16, 16);
  g.draw(c.canvas, Rect<float>{0.0f, 0.0f, 16.0f, 16.0f}, make_ctx(0));
  EXPECT_GT(c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

TEST(GaugeElementTests, ConicGradientAlignedWithArcSweepNoSeamAt12) {
  std::array<Color, 32> grad{};
  for (size_t i = 0; i < grad.size(); ++i) {
    const float t = static_cast<float>(i) / 31.0f;
    grad[i] = Color(static_cast<uint8_t>(255.0f + (201.0f - 255.0f) * t),
                    static_cast<uint8_t>(224.0f + (42.0f - 224.0f) * t),
                    static_cast<uint8_t>(102.0f + (42.0f - 102.0f) * t));
  }
  ColorScheme scheme(grad.data(), grad.size());

  GaugeElement gauge(nullptr, nullptr);
  gauge.set_min(0.0f);
  gauge.set_max(100.0f);
  gauge.set_value(100.0f);
  gauge.set_start_angle(135.0f);
  gauge.set_sweep_angle(270.0f);
  gauge.set_thickness(3.5f);
  gauge.set_needle(false);
  gauge.color_binding()->set_scheme(&scheme);
  gauge.set_color_direction(GradientDirection::CONIC);
  gauge.update_visibility(true);

  TestCanvas tc(32, 32);
  gauge.draw(tc.canvas, Rect<float>{0.0f, 0.0f, 32.0f, 32.0f}, make_ctx(0));

  // Top arc at 12 o'clock (radius ~14.25 -> y ~2) must transition smoothly
  // around the 50% midpoint with no color jump between left and right pixels.
  const Color top_left = tc.get_pixel(15, 2);
  const Color top_right = tc.get_pixel(16, 2);
  EXPECT_GT(top_left.r, 150);
  EXPECT_GT(top_right.r, 150);
  EXPECT_LT(
      std::abs(static_cast<int>(top_left.g) - static_cast<int>(top_right.g)),
      25);

  // Start end (bottom-left, ~7:30) stays yellower (higher green) than finish
  // end (bottom-right, ~4:30, which is deeper red with lower green).
  const Color start_px = tc.get_pixel(6, 26);
  const Color end_px = tc.get_pixel(25, 26);
  EXPECT_GT(start_px.g, end_px.g + 80);
}

}  // namespace esphome::elements::test
