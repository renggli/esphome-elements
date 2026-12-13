#include <algorithm>
#include <atomic>
#include <ctime>
#include <thread>

#include "clock_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

bool color_matches(Color c, uint8_t tr, uint8_t tg, uint8_t tb, int tol) {
  return std::abs(static_cast<int>(c.r) - tr) <= tol &&
         std::abs(static_cast<int>(c.g) - tg) <= tol &&
         std::abs(static_cast<int>(c.b) - tb) <= tol;
}

bool box_has_color(const TestCanvas& canvas, int cx, int cy, int half_span,
                   uint8_t tr, uint8_t tg, uint8_t tb, int tol = 45) {
  for (int y = cy - half_span; y <= cy + half_span; ++y) {
    for (int x = cx - half_span; x <= cx + half_span; ++x) {
      if (color_matches(canvas.get_pixel(x, y), tr, tg, tb, tol)) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace

TEST(ClockElement, MarkersHandsAndInsetBounds) {
  time::RealTimeClock rtc;
  ESPTime now;
  now.valid = true;
  now.hour = 3;
  now.minute = 30;
  now.second = 0;
  rtc.set_time(now);

  ClockElement clock(nullptr, nullptr);
  clock.set_time(&rtc);
  clock.set_minute_markers({.start = 0.88f,
                            .end = 0.96f,
                            .width = 0.04f,
                            .tip_width = 0.04f,
                            .color = Color(0, 0, 255),
                            .visible = true});
  clock.set_hour_markers({.start = 0.72f,
                          .end = 0.96f,
                          .width = 0.08f,
                          .tip_width = 0.08f,
                          .color = Color(0, 255, 255),
                          .visible = true});
  clock.set_quarter_markers({.start = 0.72f,
                             .end = 0.96f,
                             .width = 0.10f,
                             .tip_width = 0.10f,
                             .color = Color(255, 255, 0),
                             .visible = true});
  clock.set_hour_hand({.start = -0.22f,
                       .end = 0.62f,
                       .width = 0.12f,
                       .tip_width = 0.10f,
                       .color = Color(255, 0, 0),
                       .visible = true,
                       .smooth = false});
  clock.set_minute_hand({.start = -0.24f,
                         .end = 0.90f,
                         .width = 0.10f,
                         .tip_width = 0.08f,
                         .color = Color(0, 255, 0),
                         .visible = true,
                         .smooth = false});
  clock.set_second_hand({.start = -0.30f,
                         .end = 0.65f,
                         .width = 0.08f,
                         .tip_width = 0.08f,
                         .tip_radius = 0.11f,
                         .color = Color(229, 25, 25),
                         .visible = true,
                         .smooth = false});

  TestCanvas canvas(49, 49);
  Rect<float> bounds{4, 2, 41, 45};  // center=(24.5, 24.5), radius=20.5
  clock.draw(canvas, bounds, make_ctx());

  EXPECT_FALSE(canvas.has_pixels_outside(bounds));

  // Quarter marker at 9 o'clock (x=7, y=24) in yellow.
  EXPECT_TRUE(box_has_color(canvas, 7, 24, 1, 255, 255, 0));
  // Hour marker at 1 o'clock (30 deg from top: x=33, y=10) in cyan.
  EXPECT_TRUE(box_has_color(canvas, 33, 10, 1, 0, 255, 255));
  // Minute marker at 1 minute (6 deg from top: r=19 -> x=26, y=6) in blue.
  EXPECT_TRUE(box_has_color(canvas, 26, 6, 1, 0, 0, 255, 80));

  // 3:00 hour hand pointing right at (32, 24).
  EXPECT_TRUE(box_has_color(canvas, 32, 24, 1, 255, 0, 0));
  // 30m minute hand pointing down at (24, 38).
  EXPECT_TRUE(box_has_color(canvas, 24, 38, 1, 0, 255, 0));
  // 0s second hand tip disc at 12 o'clock (24, 11) and counterweight tail at
  // (24, 29).
  EXPECT_TRUE(box_has_color(canvas, 24, 11, 1, 229, 25, 25));
  EXPECT_TRUE(box_has_color(canvas, 24, 29, 1, 229, 25, 25));

  // Smooth hour hand at 3:30 advances halfway toward 4 o'clock (15 deg).
  canvas.clear();
  clock.set_minute_markers({.visible = false});
  clock.set_hour_markers({.visible = false});
  clock.set_quarter_markers({.visible = false});
  clock.set_second_hand({.visible = false});
  clock.set_minute_hand({.visible = false});
  clock.set_hour_hand({.start = 0.0f,
                       .end = 0.8f,
                       .width = 0.10f,
                       .tip_width = 0.10f,
                       .color = Color(255, 0, 0),
                       .visible = true,
                       .smooth = true});
  clock.draw(canvas, Rect<float>{0, 0, 41, 41}, make_ctx());
  // At 15 deg below horizontal, r=12 -> (20.5 + 11.6, 20.5 + 3.1) -> (32, 23).
  EXPECT_TRUE(box_has_color(canvas, 32, 23, 1, 255, 0, 0));
}

TEST(ClockElement, DialBackgroundBorderCenterAndPauseTiming) {
  time::RealTimeClock rtc;
  ESPTime now;
  now.valid = true;
  now.hour = 12;
  now.minute = 0;
  now.second = 59;
  rtc.set_time(now);

  ClockElement clock(nullptr, nullptr);
  clock.set_time(&rtc);
  clock.set_background_color(Color(240, 240, 240));
  clock.set_border_color(Color(40, 40, 40));
  clock.set_border_width(0.05f);
  clock.set_center_color(Color(10, 20, 200));
  clock.set_center_radius(0.08f);
  clock.set_second_hand({.start = -0.30f,
                         .end = 0.65f,
                         .width = 0.04f,
                         .tip_width = 0.03f,
                         .tip_radius = 0.11f,
                         .color = Color(220, 20, 20),
                         .visible = true,
                         .smooth = false,
                         .pause_ms = 1500});

  // At second = 59 with pause_ms = 1500 (sweep completes at 58.5s), hand holds
  // cleanly at 12 o'clock.
  TestCanvas canvas_pause(64, 64);
  clock.draw(canvas_pause, Rect<float>{0, 0, 64, 64}, make_ctx());
  // Dial background at (20, 32), border at (0, 32), center cap at (32, 32).
  EXPECT_TRUE(box_has_color(canvas_pause, 20, 32, 0, 240, 240, 240, 20));
  EXPECT_TRUE(box_has_color(canvas_pause, 0, 32, 0, 40, 40, 40, 45));
  EXPECT_TRUE(box_has_color(canvas_pause, 32, 32, 0, 10, 20, 200, 20));
  // Red second disc at 12 o'clock (32, 11).
  EXPECT_TRUE(box_has_color(canvas_pause, 32, 11, 1, 220, 20, 20, 25));

  // Verify exact match with second = 0.
  now.second = 0;
  rtc.set_time(now);
  TestCanvas canvas_zero(64, 64);
  clock.draw(canvas_zero, Rect<float>{0, 0, 64, 64}, make_ctx());
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      EXPECT_EQ(canvas_pause.get_pixel(x, y), canvas_zero.get_pixel(x, y));
    }
  }
}

TEST(ClockElement, TimeSyncAwareness) {
  ClockElement clock(nullptr, nullptr);
  clock.set_hour_hand({.width = 0.1f, .tip_width = 0.1f, .visible = true});
  TestCanvas canvas(32, 32);
  Rect<float> bounds{0, 0, 32, 32};

  // Without a clock reference
  EXPECT_FALSE(clock.is_active());
  clock.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 0);

  // Unsynced clock (valid == false)
  time::RealTimeClock rtc;
  ESPTime unsynced;
  unsynced.valid = false;
  rtc.set_time(unsynced);
  clock.set_time(&rtc);
  EXPECT_FALSE(clock.is_active());
  clock.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 0);

  // Synced clock (valid == true)
  ESPTime synced;
  synced.valid = true;
  synced.hour = 12;
  rtc.set_time(synced);
  EXPECT_TRUE(clock.is_active());
  clock.draw(canvas, bounds, make_ctx());
  EXPECT_GT(canvas.pixel_count_in(bounds), 0);
}

TEST(ClockElement, EmptyBoundsAndSmoothSecondBoundary) {
  time::RealTimeClock rtc;
  ESPTime now;
  now.valid = true;
  now.hour = 12;
  now.minute = 0;
  now.second = 10;

  ClockElement clock(nullptr, nullptr);
  clock.set_time(&rtc);
  clock.set_second_hand({.start = 0.0f,
                         .end = 0.85f,
                         .width = 0.08f,
                         .tip_width = 0.08f,
                         .color = Color(255, 0, 0),
                         .visible = true,
                         .smooth = true});
  TestCanvas canvas(65, 65);

  // Empty or negative bounds skip drawing cleanly.
  rtc.set_time(now);
  clock.draw(canvas, Rect<float>{0, 0, 0, 16}, make_ctx());
  clock.draw(canvas, Rect<float>{0, 0, -4, 16}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 65, 65}), 0);

  // When wall clock has rolled past time.timestamp by >= 1s, fractional
  // microseconds clamp to ~1s (11s -> 66 deg from 12 -> r=20 at (50, 24)).
  now.timestamp = 100;
  rtc.set_time(now);
  clock.draw(canvas, Rect<float>{0, 0, 65, 65}, make_ctx());
  EXPECT_TRUE(box_has_color(canvas, 50, 24, 1, 255, 0, 0));

  // When wall clock is behind time.timestamp, fractional microseconds clamp to
  // 0 (10s -> 60 deg from 12 -> r=20 at (49, 22)).
  canvas.clear();
  now.timestamp = std::time(nullptr) + 100;
  rtc.set_time(now);
  clock.draw(canvas, Rect<float>{0, 0, 65, 65}, make_ctx());
  EXPECT_TRUE(box_has_color(canvas, 49, 22, 1, 255, 0, 0));
}

TEST(ClockElement, DialCacheInvalidationSlideTransitionAndReadOnly) {
  time::RealTimeClock rtc;
  ESPTime now;
  now.valid = true;
  now.hour = 9;
  now.minute = 15;
  now.second = 0;
  rtc.set_time(now);

  ClockElement clock(nullptr, nullptr);
  clock.set_time(&rtc);
  clock.set_background_color(Color(20, 30, 40));
  clock.set_border_color(Color(200, 200, 200));
  clock.set_border_width(0.06f);
  clock.set_quarter_markers({.start = 0.75f,
                             .end = 0.95f,
                             .width = 0.08f,
                             .color = Color(0, 200, 255),
                             .visible = true});
  clock.set_hour_hand({.start = 0.0f,
                       .end = 0.6f,
                       .width = 0.1f,
                       .color = Color(255, 255, 255),
                       .visible = true});

  clock.update_visibility(true);
  TestCanvas d1(32, 32);
  clock.draw(d1, Rect<float>{0, 0, 32, 32}, make_ctx(100));

  // Second draw hits dial cache and renders identically.
  TestCanvas d2(32, 32);
  clock.draw(d2, Rect<float>{0, 0, 32, 32}, make_ctx(120));
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      EXPECT_EQ(d1.get_pixel(x, y), d2.get_pixel(x, y));
    }
  }

  // Shifted bounds.x (e.g. slide transition) shifts pixels cleanly by +8.
  TestCanvas d_shifted(48, 32);
  clock.draw(d_shifted, Rect<float>{8, 0, 32, 32}, make_ctx(140));
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      EXPECT_EQ(d_shifted.get_pixel(x + 8, y), d1.get_pixel(x, y));
    }
  }

  // Changing dial/marker color invalidates cache immediately.
  clock.set_background_color(Color(200, 10, 10));
  TestCanvas d_changed(32, 32);
  clock.draw(d_changed, Rect<float>{0, 0, 32, 32}, make_ctx(160));
  EXPECT_TRUE(box_has_color(d_changed, 16, 10, 0, 200, 10, 10, 10));

  // on_hide() releases cache and re-show + read_only draw still matches.
  clock.update_visibility(false);
  clock.update_visibility(true);
  TestCanvas d_ro(32, 32);
  clock.draw(d_ro, Rect<float>{0, 0, 32, 32}, make_ctx(180, 0.0f, true));
  TestCanvas d_normal(32, 32);
  clock.draw(d_normal, Rect<float>{0, 0, 32, 32}, make_ctx(200, 0.0f, false));
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      Color ro = d_ro.get_pixel(x, y);
      Color norm = d_normal.get_pixel(x, y);
      EXPECT_LE(std::abs(static_cast<int>(ro.r) - static_cast<int>(norm.r)), 3);
      EXPECT_LE(std::abs(static_cast<int>(ro.g) - static_cast<int>(norm.g)), 3);
      EXPECT_LE(std::abs(static_cast<int>(ro.b) - static_cast<int>(norm.b)), 3);
    }
  }
}

TEST(ClockElement, ConcurrentSetterAndDrawSafe) {
  MockDisplay disp(24, 24);
  ElementComponent comp;
  ClockElement clock(&comp, nullptr);
  time::RealTimeClock rtc;
  ESPTime t;
  t.hour = 10;
  t.minute = 15;
  t.second = 30;
  rtc.set_time(t);
  clock.set_time(&rtc);
  comp.set_display(&disp);
  comp.set_root(&clock);
  comp.setup();

  std::atomic<bool> stop{false};
  std::thread mutator([&]() {
    for (int i = 0; i < 150; ++i) {
      clock.set_minute_markers({.start = 0.85f,
                                .end = 0.95f,
                                .width = 0.04f,
                                .color = Color((i * 17) & 0xFF, 100, 200),
                                .visible = (i & 1) == 0});
      clock.set_background_color(Color(10, (i * 13) & 0xFF, 40));
      clock.set_border_width(0.03f + 0.01f * static_cast<float>(i % 4));
    }
    stop.store(true);
  });

  while (!stop.load()) {
    comp.draw(disp, false);
  }
  mutator.join();
}

TEST(ClockElement, ThinHandsAndMarkersNotOverClampedOn32x32) {
  time::RealTimeClock rtc;
  ESPTime now;
  now.valid = true;
  now.hour = 10;
  now.minute = 10;
  now.second = 0;
  rtc.set_time(now);

  auto sum_luminance = [](const TestCanvas& c) {
    uint64_t total = 0;
    for (int y = 0; y < 32; ++y) {
      for (int x = 0; x < 32; ++x) {
        Color px = c.get_pixel(x, y);
        total += static_cast<uint64_t>(px.r) + px.g + px.b;
      }
    }
    return total;
  };

  ClockElement thin(nullptr, nullptr);
  thin.set_time(&rtc);
  thin.set_hour_markers({.start = 0.72f,
                         .end = 0.96f,
                         .width = 0.035f,
                         .tip_width = 0.035f,
                         .color = Color(0, 120, 255),
                         .visible = true});
  thin.set_minute_hand({.start = -0.24f,
                        .end = 0.90f,
                        .width = 0.050f,
                        .tip_width = 0.035f,
                        .color = Color(220, 220, 220),
                        .visible = true,
                        .smooth = false});

  ClockElement thick(nullptr, nullptr);
  thick.set_time(&rtc);
  thick.set_hour_markers({.start = 0.72f,
                          .end = 0.96f,
                          .width = 0.070f,
                          .tip_width = 0.070f,
                          .color = Color(0, 120, 255),
                          .visible = true});
  thick.set_minute_hand({.start = -0.24f,
                         .end = 0.90f,
                         .width = 0.095f,
                         .tip_width = 0.062f,
                         .color = Color(220, 220, 220),
                         .visible = true,
                         .smooth = false});

  TestCanvas c_thin(32, 32);
  TestCanvas c_thick(32, 32);
  const Rect<float> bounds{0, 0, 32, 32};
  thin.draw(c_thin, bounds, make_ctx());
  thick.draw(c_thick, bounds, make_ctx());

  const uint64_t thin_sum = sum_luminance(c_thin);
  const uint64_t thick_sum = sum_luminance(c_thick);
  EXPECT_GT(thin_sum, 0u);
  EXPECT_LT(thin_sum, thick_sum);
}

TEST(ClockElement, HugeAndNonFiniteBoundsDoNotOverflow) {
  time::RealTimeClock rtc;
  ESPTime now;
  now.valid = true;
  now.hour = 3;
  now.minute = 15;
  now.second = 0;
  rtc.set_time(now);

  ClockElement clock(nullptr, nullptr);
  clock.set_time(&rtc);

  TestCanvas c(32, 32);
  clock.draw(c, Rect<float>{0, 0, 1e12f, 1e12f}, make_ctx());
  clock.draw(c, Rect<float>{0, 0, NAN, 32.0f}, make_ctx());
  clock.draw(c, Rect<float>{0, 0, 32.0f, INFINITY}, make_ctx());
  EXPECT_EQ(c.pixel_count_in(Rect<int>{0, 0, 32, 32}), 0);
}

TEST(ClockElement, ReleasesDialCacheWhenBoundsBecomeIneligible) {
  struct InspectableClockElement : public ClockElement {
    using ClockElement::ClockElement;
    bool has_dial_cache() const { return dial_cache_.valid(); }
  };
  time::RealTimeClock rtc;
  ESPTime now;
  now.valid = true;
  now.hour = 6;
  now.minute = 0;
  now.second = 0;
  rtc.set_time(now);

  InspectableClockElement clock(nullptr, nullptr);
  clock.set_time(&rtc);

  TestCanvas small_c(32, 32);
  clock.draw(small_c, Rect<float>{0, 0, 32, 32}, make_ctx());
  EXPECT_TRUE(clock.has_dial_cache());

  // Exceeds 4096-pixel cache budget -> cache must be released cleanly.
  TestCanvas large_c(80, 80);
  clock.draw(large_c, Rect<float>{0, 0, 80, 80}, make_ctx());
  EXPECT_FALSE(clock.has_dial_cache());
}

}  // namespace esphome::elements::test
