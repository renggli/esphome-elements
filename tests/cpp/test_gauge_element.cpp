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
  gauge.set_track_color(Color(20, 20, 30));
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

}  // namespace esphome::elements::test
