#include <cmath>
#include <string>

#include "binding.h"
#include "esphome/components/time/real_time_clock.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(Binding, CurveAndFloatBinding) {
  static constexpr CurvePoint kCurve[] = {
      {0.0f, 0.1f},
      {50.0f, 0.3f},
      {200.0f, 0.5f},
  };
  EXPECT_NEAR(eval_curve(kCurve, 3, -10.0f), 0.1f, 1e-4f);
  EXPECT_NEAR(eval_curve(kCurve, 3, 25.0f), 0.2f, 1e-4f);
  EXPECT_NEAR(eval_curve(kCurve, 3, 125.0f), 0.4f, 1e-4f);
  EXPECT_NEAR(eval_curve(kCurve, 3, 500.0f), 0.5f, 1e-4f);
  EXPECT_TRUE(std::isnan(eval_curve(kCurve, 3, NAN)));

  float sensor_val = 0.0f;
  FloatBinding fb;
  fb.set_fn([&]() { return sensor_val; });
  fb.set_curve(kCurve, 3);
  EXPECT_NEAR(fb.eval_raw(), 0.1f, 1e-4f);
  sensor_val = 50.0f;
  EXPECT_NEAR(fb.eval(0.05f, 50u, false), 0.3f, 1e-4f);

  EXPECT_EQ(format_sensor_value("%.1f°", 21.36f), "21.4°");
  EXPECT_EQ(format_sensor_value("%.1f°", NAN), "");
}

TEST(Binding, ColorMapsAndColorBinding) {
  static constexpr ColorMapStop kStops[] = {
      {5.0f, Color(0, 0, 255)},
      {20.0f, Color(0, 255, 0)},
      {35.0f, Color(255, 0, 0)},
  };
  const ColorMap stepped(kStops, 3);
  EXPECT_EQ(stepped.eval(2.0f), Color(0, 0, 255));
  EXPECT_EQ(stepped.eval(5.0f), Color(0, 0, 255));
  EXPECT_EQ(stepped.eval(15.0f), Color(0, 255, 0));
  EXPECT_EQ(stepped.eval(40.0f), Color(255, 0, 0));

  static constexpr Color kRamp[] = {Color(0, 255, 0), Color(255, 0, 0)};
  const ColorScheme scheme(kRamp, 2);
  const ColorMap interp(&scheme, 400.0f, 1600.0f);
  EXPECT_EQ(interp.eval(400.0f), Color(0, 255, 0));
  EXPECT_EQ(interp.eval(1600.0f), Color(255, 0, 0));

  static constexpr ColorMapCase kCases[] = {
      {"AIR", Color(0, 200, 255)},
      {"CO2", Color(255, 128, 0)},
  };
  const ColorMap cases(kCases, 2, Color(255, 0, 0));
  EXPECT_EQ(cases.eval("AIR"), Color(0, 200, 255));
  EXPECT_EQ(cases.eval("CO2"), Color(255, 128, 0));
  EXPECT_EQ(cases.eval("OTHER"), Color(255, 0, 0));

  ColorBinding cb;
  cb.set_map(&stepped);
  EXPECT_EQ(cb.resolve_color(12.0f), Color(0, 255, 0));

  cb.set_float_source([]() { return 30.0f; });
  EXPECT_EQ(cb.resolve_color(12.0f), Color(255, 0, 0));

  cb.set_map(&cases);
  EXPECT_EQ(cb.resolve_color(NAN, "AIR"), Color(0, 200, 255));

  TextBinding tb;
  tb.set_static(std::string(128, 'X'));
  EXPECT_EQ(tb.static_text().size(), 128u);
  tb.set_fn([]() { return std::string("dyn"); });
  EXPECT_TRUE(tb.is_dynamic());
  EXPECT_TRUE(tb.static_text().empty());
  EXPECT_LT(tb.static_text().capacity(), 128u);
  EXPECT_EQ(tb.eval(), "dyn");
  tb.set_static("plain");
  EXPECT_FALSE(tb.is_dynamic());
  EXPECT_EQ(tb.eval(), "plain");
  tb.set_fn({});
  EXPECT_FALSE(tb.is_dynamic());
  EXPECT_EQ(tb.eval(), "");
}

TEST(Binding, BindColorSourceAndResolvePaintVariants) {
  struct FloatSrc {
    float state = 0.0f;
    bool present = true;
    bool has_state() const { return present; }
  };
  struct TextSrc {
    std::string state;
    bool present = true;
    bool has_state() const { return present; }
  };

  static constexpr ColorMapStop kStops[] = {
      {10.0f, Color(0, 0, 255)},
      {20.0f, Color(255, 0, 0)},
  };
  const ColorMap stop_map(kStops, 2);

  static constexpr ColorMapCase kCases[] = {
      {"OK", Color(0, 255, 0)},
      {"ERR", Color(255, 0, 0)},
  };
  const ColorMap case_map(kCases, 2, Color(64, 64, 64));

  static constexpr Color kGrad[] = {Color(255, 0, 0), Color(0, 0, 255)};
  const ColorScheme scheme(kGrad, 2);

  ColorBinding cb;
  EXPECT_FALSE(cb.has_value());
  EXPECT_EQ(cb.resolve_color(), Color::BLACK);
  EXPECT_TRUE(
      cb.resolve_paint(GradientDirection::HORIZONTAL, {0, 0, 8, 8}).is_solid());

  cb.set_scheme(&scheme);
  EXPECT_EQ(cb.kind(), ColorBinding::Kind::SCHEME);
  const Paint grad_paint =
      cb.resolve_paint(GradientDirection::HORIZONTAL, {0, 0, 8, 8});
  EXPECT_FALSE(grad_paint.is_solid());
  EXPECT_EQ(grad_paint.scheme, &scheme);

  FloatSrc fsrc{15.0f, true};
  cb.set_map(&stop_map);
  bind_color_source(cb, &fsrc);
  EXPECT_EQ(cb.resolve_color(), Color(255, 0, 0));
  fsrc.present = false;
  EXPECT_EQ(cb.resolve_color(), Color(0, 0, 255));  // NaN falls back to first
  EXPECT_EQ(cb.resolve_paint(GradientDirection::HORIZONTAL, {0, 0, 8, 8}).color,
            Color(0, 0, 255));

  TextSrc tsrc{"OK", true};
  cb.set_map(&case_map);
  bind_color_source(cb, &tsrc);
  EXPECT_EQ(cb.resolve_color(), Color(0, 255, 0));
  tsrc.present = false;
  EXPECT_EQ(cb.resolve_color(), Color(64, 64, 64));  // empty -> default

  cb.clear();
  EXPECT_EQ(cb.kind(), ColorBinding::Kind::NONE);
  EXPECT_FALSE(cb.has_value());
}

TEST(Binding, TextCaseAndTimeFormatPortableSpecifiers) {
  EXPECT_EQ(apply_text_case("Thu 7 Äöü", TextCase::NONE), "Thu 7 Äöü");
  EXPECT_EQ(apply_text_case("Thu 7 Äöü", TextCase::UPPER), "THU 7 Äöü");
  EXPECT_EQ(apply_text_case("THU 7 Äöü", TextCase::LOWER), "thu 7 Äöü");

  ESPTime invalid{};
  invalid.valid = false;
  EXPECT_EQ(format_time_value(invalid, "%H:%M"), "");
  EXPECT_EQ(format_time_value(invalid, "CAL %-d", "CAL"), "CAL");
  EXPECT_EQ(format_time_value(invalid, nullptr, "FB"), "FB");

  // 2026-12-07 09:05:04 (Monday: day_of_week = 2 in ESPTime where Sun=1)
  ESPTime t{};
  t.year = 2026;
  t.month = 12;
  t.day_of_month = 7;
  t.day_of_week = 2;
  t.hour = 9;
  t.minute = 5;
  t.second = 4;
  t.valid = true;

  EXPECT_EQ(format_time_value(t, "%H:%M"), "09:05");
  const ESPTime const_t = t;
  EXPECT_EQ(format_time_value(const_t, "%H:%M"), "09:05");
  EXPECT_EQ(format_time_value(t, "%a %-d", "", TextCase::UPPER), "MON 7");
  EXPECT_EQ(format_time_value(t, "%b %y", "", TextCase::UPPER), "DEC 26");
  EXPECT_EQ(format_time_value(t, "%b %y", "", TextCase::LOWER), "dec 26");
  EXPECT_EQ(format_time_value(t, "CAL %-d", "CAL"), "CAL 7");
  EXPECT_EQ(format_time_value(t, "%-m/%-d %-H:%-M:%-S"), "12/7 9:5:4");
  EXPECT_EQ(format_time_value(t, "%-I"), "9");
  // Escaped %% must remain literal and not trigger unpadded expansion.
  EXPECT_EQ(format_time_value(t, "%%-d %-d"), "%-d 7");
  EXPECT_EQ(format_time_value(t, "100%%"), "100%");
  EXPECT_EQ(format_time_value(t, "%%%-d"), "%7");
  EXPECT_EQ(format_time_value(t, ""), "");
  EXPECT_EQ(format_time_value(t, nullptr), "");
  // Trailing % or %- must never read out of bounds.
  (void)format_time_value(t, "50%");
  (void)format_time_value(t, "%-");

  // 12-hour boundary cases for %-I: 0 -> 12, 12 -> 12, 15 -> 3.
  t.hour = 0;
  EXPECT_EQ(format_time_value(t, "%-H/%-I"), "0/12");
  t.hour = 12;
  EXPECT_EQ(format_time_value(t, "%-H/%-I"), "12/12");
  t.hour = 15;
  EXPECT_EQ(format_time_value(t, "%-H/%-I"), "15/3");
}

TEST(Binding, TimePartExtractionAndSmoothSeconds) {
  ESPTime invalid{};
  invalid.valid = false;
  timeval tv{};
  EXPECT_TRUE(
      std::isnan(resolve_time_part(invalid, tv, TimePart::SECOND, false)));
  EXPECT_TRUE(std::isnan(read_time_part(nullptr, TimePart::SECOND, false)));
  EXPECT_TRUE(std::isnan(read_time_part(
      static_cast<time::RealTimeClock*>(nullptr), TimePart::SECOND, false)));

  ESPTime t{};
  t.year = 2026;
  t.month = 3;
  t.day_of_month = 14;
  t.day_of_week = 7;
  t.hour = 15;
  t.minute = 30;
  t.second = 45;
  t.timestamp = 1000;
  t.valid = true;
  tv.tv_sec = 1000;
  tv.tv_usec = 500000;

  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::SECOND, false), 45.0f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::SECOND, true), 45.5f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::MINUTE, false), 30.0f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::MINUTE, true),
              30.0f + 45.5f / 60.0f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::HOUR, false), 15.0f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::HOUR, true),
              15.0f + (30.0f + 45.5f / 60.0f) / 60.0f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::HOUR_12, false), 3.0f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::HOUR_12, true),
              3.0f + (30.0f + 45.5f / 60.0f) / 60.0f, 1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::DAY_OF_MONTH, false), 14.0f,
              1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::DAY_OF_WEEK, false), 7.0f,
              1e-4f);
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::MONTH, false), 3.0f, 1e-4f);
  const float expected_day =
      (15.0f * 3600.0f + 30.0f * 60.0f + 45.5f) / 86400.0f;
  EXPECT_NEAR(resolve_time_part(t, tv, TimePart::DAY_PROGRESS, true),
              expected_day, 1e-5f);

  // Clamp smooth seconds when tv_sec drifts ahead or behind time.timestamp,
  // and guarantee IEEE-754 float rounding stays strictly below `second + 1`
  // (and strictly below 60.0f at second == 59).
  tv.tv_sec = 1001;
  tv.tv_usec = 100;
  const float drifted_sec = resolve_smooth_seconds(t, tv);
  EXPECT_NEAR(drifted_sec, 45.999996f, 1e-4f);
  EXPECT_LT(drifted_sec, 46.0f);
  ESPTime t59 = t;
  t59.second = 59;
  const float drifted_59 = resolve_smooth_seconds(t59, tv);
  EXPECT_NEAR(drifted_59, 59.999996f, 1e-4f);
  EXPECT_LT(drifted_59, 60.0f);
  tv.tv_sec = 999;
  tv.tv_usec = 900000;
  EXPECT_NEAR(resolve_smooth_seconds(t, tv), 45.0f, 1e-4f);

  // read_time_part through RealTimeClock
  time::RealTimeClock clk;
  clk.set_time(t);
  EXPECT_NEAR(read_time_part(&clk, TimePart::MINUTE, false), 30.0f, 1e-4f);
  const float smooth_sec = read_time_part(&clk, TimePart::SECOND, true);
  EXPECT_GE(smooth_sec, 45.0f);
  EXPECT_LT(smooth_sec, 46.0f);
  clk.set_time(invalid);
  EXPECT_TRUE(std::isnan(read_time_part(&clk, TimePart::MINUTE, false)));
}

TEST(Binding, WaveFloatBindingAndCurveComposition) {
  // Sine: midpoint at 0, max at 0.25, midpoint at 0.5, min at 0.75.
  WaveConfig sine{
      .type = WaveType::SINE, .min = 10.0f, .max = 90.0f, .period_ms = 1000};
  EXPECT_NEAR(eval_wave(sine, 0), 50.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(sine, 250), 90.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(sine, 500), 50.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(sine, 750), 10.0f, 1e-3f);

  // Cosine: max at 0, min at 0.5.
  WaveConfig cosine{
      .type = WaveType::COSINE, .min = 5.0f, .max = 95.0f, .period_ms = 1000};
  EXPECT_NEAR(eval_wave(cosine, 0), 95.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(cosine, 250), 50.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(cosine, 500), 5.0f, 1e-3f);

  // Triangle: min -> max -> min.
  WaveConfig tri{.type = WaveType::TRIANGLE,
                 .min = 0.0f,
                 .max = 100.0f,
                 .period_ms = 1000};
  EXPECT_NEAR(eval_wave(tri, 0), 0.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(tri, 250), 50.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(tri, 500), 100.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(tri, 750), 50.0f, 1e-3f);

  // Ramp with negative phase wrap.
  WaveConfig ramp{.type = WaveType::RAMP,
                  .min = 0.0f,
                  .max = 360.0f,
                  .period_ms = 4000,
                  .phase = -0.25f};
  EXPECT_NEAR(eval_wave(ramp, 0), 270.0f, 1e-3f);
  EXPECT_NEAR(eval_wave(ramp, 1000), 0.0f, 1e-3f);

  // Square with custom duty cycle.
  WaveConfig sq{.type = WaveType::SQUARE,
                .min = 0.2f,
                .max = 0.8f,
                .period_ms = 1000,
                .duty_cycle = 0.25f};
  EXPECT_NEAR(eval_wave(sq, 0), 0.8f, 1e-4f);
  EXPECT_NEAR(eval_wave(sq, 249), 0.8f, 1e-4f);
  EXPECT_NEAR(eval_wave(sq, 250), 0.2f, 1e-4f);

  // Tiny negative phase must clamp u into [0, 1) (not round 1.0f + eps
  // to 1.0f).
  WaveConfig tiny_neg_ramp{.type = WaveType::RAMP,
                           .min = 0.0f,
                           .max = 100.0f,
                           .period_ms = 1000,
                           .phase = -1e-9f};
  EXPECT_NEAR(eval_wave(tiny_neg_ramp, 0), 0.0f, 1e-4f);
  WaveConfig tiny_neg_sq{.type = WaveType::SQUARE,
                         .min = 0.0f,
                         .max = 1.0f,
                         .period_ms = 1000,
                         .phase = -1e-9f,
                         .duty_cycle = 1.0f};
  EXPECT_NEAR(eval_wave(tiny_neg_sq, 0), 1.0f, 1e-4f);

  // reset_on_show + curve trapezoid (as used in example_blends.yaml).
  static constexpr CurvePoint kTrap[] = {
      {0.0f, 0.0f}, {0.1f, 0.0f}, {0.4f, 1.0f},
      {0.6f, 1.0f}, {0.9f, 0.0f}, {1.0f, 0.0f},
  };
  FloatBinding fb;
  fb.set_wave({.type = WaveType::RAMP,
               .min = 0.0f,
               .max = 1.0f,
               .period_ms = 10000,
               .reset_on_show = true});
  fb.set_curve(kTrap, 6);
  EXPECT_TRUE(fb.is_dynamic());

  // Before first live eval, reset_on_show wave evaluates at dt = 0.
  EXPECT_NEAR(fb.eval_raw_at(42000), 0.0f, 1e-4f);

  // First live eval anchors wave_start_ms_ to frame_time = 42000.
  fb.on_show();
  EXPECT_NEAR(fb.eval(0.0f, 42000, false), 0.0f, 1e-4f);
  EXPECT_NEAR(fb.eval(0.5f, 42500, false), 0.0f, 1e-4f);
  EXPECT_NEAR(fb.eval(2.0f, 44500, false), 0.5f, 1e-3f);
  EXPECT_NEAR(fb.eval(2.5f, 47000, false), 1.0f, 1e-4f);
  EXPECT_NEAR(fb.eval(2.5f, 49500, false), 0.5f, 1e-3f);
  EXPECT_NEAR(fb.eval(2.0f, 51500, false), 0.0f, 1e-4f);

  // Continuous multi-week uptime (> 2^31 ms) must not freeze reset_on_show.
  FloatBinding long_run;
  long_run.set_wave({.type = WaveType::RAMP,
                     .min = 0.0f,
                     .max = 100.0f,
                     .period_ms = 1000,
                     .reset_on_show = true});
  long_run.on_show();
  uint32_t t_ms = 0;
  EXPECT_NEAR(long_run.eval(0.0f, t_ms, false), 0.0f, 1e-4f);
  for (int step = 0; step < 6; ++step) {
    t_ms += 500000000u;  // +500M ms per step -> exceeds 2^31 ms total
    (void)long_run.eval(0.016f, t_ms, false);
  }
  EXPECT_NEAR(long_run.eval(0.016f, t_ms + 250u, false), 25.0f, 1e-2f);

  // 32-bit millis() rollover for reset_on_show = false must not phase-jump.
  FloatBinding rollover_fb;
  rollover_fb.set_wave({.type = WaveType::RAMP,
                        .min = 0.0f,
                        .max = 1000.0f,
                        .period_ms = 1000,
                        .reset_on_show = false});
  const uint32_t pre_wrap = 0xFFFFFF00u;  // 4294967040 -> 40ms into period
  EXPECT_NEAR(rollover_fb.eval(0.0f, pre_wrap, false), 40.0f, 1e-2f);
  // Advance +300ms across UINT32_MAX -> 44 -> must be 40 + 300 = 340ms!
  EXPECT_NEAR(rollover_fb.eval(0.3f, pre_wrap + 300u, false), 340.0f, 1e-2f);

  // Non-finite config fields and zero period must stay safe and finite.
  WaveConfig bad{.type = WaveType::SQUARE,
                 .min = NAN,
                 .max = INFINITY,
                 .period_ms = 0,
                 .phase = NAN,
                 .duty_cycle = NAN};
  EXPECT_TRUE(std::isfinite(eval_wave(bad, 100)));

  // set_static clears wave.
  fb.set_static(0.4f);
  EXPECT_FALSE(fb.is_dynamic());
  EXPECT_NEAR(fb.eval_raw(), 1.0f, 1e-4f);  // curve(0.4) == 1.0
}

}  // namespace esphome::elements::test
