#include <cmath>
#include <limits>
#include <string>

#include "bar_element.h"
#include "color.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

constexpr Color kFillCol(0, 200, 255);
const ColorScheme kFillScheme(&kFillCol, 1);

constexpr Color kBgCol(20, 30, 40);
const ColorScheme kBgScheme(&kBgCol, 1);

constexpr Color kTipCol(255, 255, 255);

constexpr Color kGradStops[] = {
    Color(0, 0, 100),
    Color(0, 128, 200),
    Color(0, 255, 255),
};
const ColorScheme kGradScheme(kGradStops, 3);

}  // namespace

TEST(BarElement, TypeNameDefaultsAndNanSafety) {
  BarElement bar(nullptr, nullptr);
  EXPECT_EQ(std::string(bar.get_type_name()), "bar");
  EXPECT_TRUE(bar.is_active());

  TestCanvas canvas(10, 4);
  bar.draw(canvas, Rect<float>{0, 0, 10, 4}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 10, 4}), 0);

  bar.set_value(std::numeric_limits<float>::quiet_NaN());
  EXPECT_FALSE(bar.is_active());
  bar.draw(canvas, Rect<float>{0, 0, 10, 4}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 10, 4}), 0);

  bar.set_value(std::numeric_limits<float>::infinity());
  EXPECT_FALSE(bar.is_active());

  bar.set_value(0.5f);
  bar.set_min(5.0f);
  bar.set_max(5.0f);
  EXPECT_FALSE(bar.is_active());
  bar.draw(canvas, Rect<float>{0, 0, 10, 4}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 10, 4}), 0);
}

TEST(BarElement, ContinuousHorizontalAndTip) {
  BarElement bar(nullptr, nullptr);
  bar.set_fill_color(kFillCol);
  bar.set_background_color(kBgCol);
  bar.set_min(0.0f);
  bar.set_max(60.0f);
  bar.set_value(30.0f);  // 50% -> 5 of 10 px
  bar.set_tip_color(kTipCol);
  bar.set_tip_width(2.0f);

  TestCanvas canvas(10, 2);
  bar.draw(canvas, Rect<float>{0, 0, 10, 2}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(0, 0), kFillCol);
  EXPECT_EQ(canvas.get_pixel(2, 1), kFillCol);
  EXPECT_EQ(canvas.get_pixel(3, 0), kTipCol);
  EXPECT_EQ(canvas.get_pixel(4, 1), kTipCol);
  EXPECT_EQ(canvas.get_pixel(5, 0), kBgCol);
  EXPECT_EQ(canvas.get_pixel(9, 1), kBgCol);

  // Tip width clamps to filled length when fill is smaller than tip_width.
  canvas.clear();
  bar.set_value(6.0f);  // 10% -> 1 px
  bar.draw(canvas, Rect<float>{0, 0, 10, 2}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(0, 0), kTipCol);
  EXPECT_EQ(canvas.get_pixel(1, 0), kBgCol);

  // Clamping above max and below min.
  canvas.clear();
  bar.set_value(999.0f);
  bar.draw(canvas, Rect<float>{0, 0, 10, 2}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(7, 0), kFillCol);
  EXPECT_EQ(canvas.get_pixel(8, 0), kTipCol);
  EXPECT_EQ(canvas.get_pixel(9, 1), kTipCol);

  canvas.clear();
  bar.set_value(-10.0f);
  bar.draw(canvas, Rect<float>{0, 0, 10, 2}, make_ctx());
  for (int x = 0; x < 10; ++x) {
    EXPECT_EQ(canvas.get_pixel(x, 0), kBgCol);
  }
}

TEST(BarElement, ReverseHorizontalAndVerticalDirections) {
  BarElement bar(nullptr, nullptr);
  bar.set_fill_color(kFillCol);
  bar.set_background_color(kBgCol);
  bar.set_value(0.25f);  // 2 px of 8 px
  bar.set_reverse(true);
  bar.set_tip_color(kTipCol);
  bar.set_tip_width(1.0f);

  TestCanvas h_canvas(8, 2);
  bar.draw(h_canvas, Rect<float>{0, 0, 8, 2}, make_ctx());
  EXPECT_EQ(h_canvas.get_pixel(5, 0), kBgCol);
  EXPECT_EQ(h_canvas.get_pixel(6, 0), kTipCol);
  EXPECT_EQ(h_canvas.get_pixel(7, 0), kFillCol);

  // Vertical default grows bottom -> top.
  BarElement vbar(nullptr, nullptr);
  vbar.set_direction(BarDirection::VERTICAL);
  vbar.set_fill_color(kFillCol);
  vbar.set_background_color(kBgCol);
  vbar.set_value(0.25f);  // 2 px of 8 px at bottom (y=6,7)
  vbar.set_tip_color(kTipCol);
  vbar.set_tip_width(1.0f);

  TestCanvas v_canvas(2, 8);
  vbar.draw(v_canvas, Rect<float>{0, 0, 2, 8}, make_ctx());
  EXPECT_EQ(v_canvas.get_pixel(0, 0), kBgCol);
  EXPECT_EQ(v_canvas.get_pixel(0, 5), kBgCol);
  EXPECT_EQ(v_canvas.get_pixel(0, 6), kTipCol);
  EXPECT_EQ(v_canvas.get_pixel(0, 7), kFillCol);

  // Vertical reversed grows top -> bottom.
  v_canvas.clear();
  vbar.set_reverse(true);
  vbar.draw(v_canvas, Rect<float>{0, 0, 2, 8}, make_ctx());
  EXPECT_EQ(v_canvas.get_pixel(0, 0), kFillCol);
  EXPECT_EQ(v_canvas.get_pixel(0, 1), kTipCol);
  EXPECT_EQ(v_canvas.get_pixel(0, 2), kBgCol);
}

TEST(BarElement, SegmentedMeterAndGaps) {
  // 5 segments of 4px each with 1px gap = 5*4 + 4*1 = 24px wide.
  BarElement bar(nullptr, nullptr);
  bar.set_fill_color(kFillCol);
  bar.set_background_color(kBgCol);
  bar.set_min(0.0f);
  bar.set_max(5.0f);
  bar.set_segments(5);
  bar.set_gap(1);
  bar.set_value(3.0f);

  TestCanvas canvas(24, 3);
  bar.draw(canvas, Rect<float>{0, 0, 24, 3}, make_ctx());

  // Segments 0,1,2 lit; gaps untouched (BLACK); segments 3,4 background.
  EXPECT_EQ(canvas.get_pixel(0, 1), kFillCol);
  EXPECT_EQ(canvas.get_pixel(4, 1), Color::BLACK);
  EXPECT_EQ(canvas.get_pixel(5, 1), kFillCol);
  EXPECT_EQ(canvas.get_pixel(9, 1), Color::BLACK);
  EXPECT_EQ(canvas.get_pixel(10, 1), kFillCol);
  EXPECT_EQ(canvas.get_pixel(14, 1), Color::BLACK);
  EXPECT_EQ(canvas.get_pixel(15, 1), kBgCol);
  EXPECT_EQ(canvas.get_pixel(19, 1), Color::BLACK);
  EXPECT_EQ(canvas.get_pixel(20, 1), kBgCol);
}

TEST(BarElement, LambdaGradientAndRoundedCorners) {
  float current = 0.5f;
  BarElement bar(nullptr, nullptr);
  bar.set_lambda([&current](BarElement&) { return current; });
  bar.fill_binding()->set_scheme(&kGradScheme);
  bar.background_binding()->set_scheme(&kBgScheme);
  bar.set_border_radius(2);

  TestCanvas canvas(12, 6);
  FrameContext ro_ctx = make_ctx();
  ro_ctx.read_only = true;
  bar.draw(canvas, Rect<float>{0, 0, 12, 6}, ro_ctx);

  // Outer corners rounded off, interior left uses gradient start, right uses
  // bg.
  EXPECT_LT(canvas.get_pixel(0, 0).b, kGradStops[0].b);
  EXPECT_EQ(canvas.get_pixel(2, 3), kGradScheme.get_color(2.5f / 12.0f));
  EXPECT_EQ(canvas.get_pixel(9, 3), kBgCol);

  current = std::numeric_limits<float>::quiet_NaN();
  EXPECT_FALSE(bar.is_active());
}

TEST(BarElement, SmoothingAndColorMap) {
  static constexpr ColorMapStop kStops[] = {
      {50.0f, Color(0, 255, 0)},
      {100.0f, Color(255, 0, 0)},
  };
  const ColorMap cmap(kStops, 2);

  float live = 0.0f;
  BarElement bar(nullptr, nullptr);
  bar.set_min(0.0f);
  bar.set_max(100.0f);
  bar.value_binding()->set_fn([&]() { return live; });
  bar.value_binding()->set_smoothing({SmoothingMode::LINEAR, 1.0f, false});
  bar.fill_binding()->set_map(&cmap);

  bar.update_visibility(true);  // Seeds at min (0) since snap_on_show=false.
  live = 100.0f;

  TestCanvas c1(10, 2);
  bar.update_state(make_ctx(500, 0.5f));
  bar.draw(c1, Rect<float>{0, 0, 10, 2}, make_ctx(500, 0.5f));
  // At 50% (5 px), color is green from ColorMapStop(50.0f).
  EXPECT_EQ(c1.get_pixel(4, 0), Color(0, 255, 0));
  EXPECT_EQ(c1.get_pixel(5, 0), Color::BLACK);

  TestCanvas c2(10, 2);
  bar.update_state(make_ctx(1000, 0.5f));
  bar.draw(c2, Rect<float>{0, 0, 10, 2}, make_ctx(1000, 0.5f));
  EXPECT_EQ(c2.get_pixel(9, 0), Color(255, 0, 0));

  // read_only update_state must not advance smoother state.
  live = 0.0f;
  bar.update_state(make_ctx(1500, 0.5f, true));
  EXPECT_NEAR(bar.value_binding()->current_smoothed(), 100.0f, 1e-4f);
}

TEST(BarElementTests, SetValueClearsFrameCacheAndExtremeSpanAvoidsInf) {
  BarElement bar(nullptr, nullptr);
  bar.set_min(0.0f);
  bar.set_max(100.0f);
  bar.value_binding()->set_smoothing({.mode = SmoothingMode::LINEAR,
                                      .duration_s = 1.0f,
                                      .snap_on_show = false});
  bar.set_fill_color(Color(255, 0, 0));
  bar.set_value(0.0f);
  bar.update_visibility(true);

  TestCanvas c0(10, 2);
  bar.update_state(make_ctx(100, 0.0f));
  bar.set_value(100.0f);  // Must invalidate cached_value_ == 0 at frame 100.
  bar.draw(c0, Rect<float>{0, 0, 10, 2}, make_ctx(100, 0.0f));
  EXPECT_EQ(c0.get_pixel(9, 0), Color(255, 0, 0));

  // Extreme span max - min > FLT_MAX must not produce NaN or UB in segments.
  BarElement wide(nullptr, nullptr);
  wide.set_min(-3e38f);
  wide.set_max(3e38f);
  wide.set_value(3e38f);
  wide.set_segments(4);
  wide.set_fill_color(Color(0, 255, 0));
  wide.update_visibility(true);
  TestCanvas cw(8, 2);
  wide.draw(cw, Rect<float>{0, 0, 8, 2}, make_ctx(0));
  EXPECT_EQ(cw.get_pixel(7, 0), Color(0, 255, 0));

  bar.on_hide();

  // Huge runtime set_segments values are capped at 64.
  BarElement seg_bar(nullptr, nullptr);
  seg_bar.set_min(0.0f);
  seg_bar.set_max(100.0f);
  seg_bar.set_value(100.0f);
  seg_bar.set_segments(50000);
  seg_bar.set_gap(1);
  seg_bar.set_fill_color(Color::WHITE);
  TestCanvas cs(64, 2);
  seg_bar.draw(cs, Rect<float>{0, 0, 64, 2}, make_ctx(0));
  EXPECT_GT(cs.pixel_count_in(Rect<int>{0, 0, 64, 2}), 0);

  float s_val = 100.0f;
  BarElement hide_bar(nullptr, nullptr);
  hide_bar.set_min(0.0f);
  hide_bar.set_max(100.0f);
  hide_bar.set_fill_color(Color::WHITE);
  hide_bar.value_binding()->set_smoothing({.mode = SmoothingMode::LINEAR,
                                           .duration_s = 1.0f,
                                           .snap_on_show = false});
  hide_bar.set_lambda([&](BarElement&) { return s_val; });
  hide_bar.update_visibility(true);
  hide_bar.update_state(make_ctx(1000, 1.0f));
  EXPECT_NEAR(hide_bar.value_binding()->current_smoothed(), 100.0f, 1e-4f);
  s_val = 20.0f;
  hide_bar.on_hide();
  TestCanvas ch(10, 2);
  hide_bar.draw(ch, Rect<float>{0, 0, 10, 2}, make_ctx(1000, 0.0f, true));
  EXPECT_EQ(ch.get_pixel(5, 0), Color::BLACK);
}

}  // namespace esphome::elements::test
