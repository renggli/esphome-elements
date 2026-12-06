#include <ctime>

#include "clock_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(ClockElement, MarkersHandsAndInsetBounds) {
  time::RealTimeClock rtc;
  ESPTime now;
  now.hour = 3;
  now.minute = 30;
  now.second = 0;
  rtc.set_time(now);

  ClockElement clock(nullptr, nullptr);
  clock.set_time(&rtc);
  clock.set_minute_markers({.start = 0.9f, .end = 1.0f, .visible = true});
  clock.set_hour_markers({.start = 0.85f, .end = 1.0f, .visible = true});
  clock.set_quarter_markers({.start = 0.75f, .end = 1.0f, .visible = true});
  clock.set_hour_hand({.start = 0.0f,
                       .end = 0.6f,
                       .color = Color(255, 0, 0),
                       .visible = true,
                       .smooth = false});
  clock.set_minute_hand({.start = 0.0f,
                         .end = 0.9f,
                         .color = Color(0, 255, 0),
                         .visible = true,
                         .smooth = false});
  clock.set_second_hand({.start = 0.0f,
                         .end = 0.8f,
                         .color = Color(0, 0, 255),
                         .visible = true,
                         .smooth = false});

  MockDisplay disp(32, 32);
  display::Rect bounds(4, 2, 20, 24);  // center=(14, 14), radius=10
  clock.draw(disp, bounds, make_ctx());

  // 60 markers + 3 hands = 63 line_at_angle calls
  ASSERT_TRUE(disp.angle_calls.size() == 63);
  for (const auto& call : disp.angle_calls) {
    EXPECT_EQ(call.x, 14);
    EXPECT_EQ(call.y, 14);
  }
  EXPECT_NEAR(disp.angle_calls[60].angle, 0.0f, 0.01f);  // 3:00 hour -> 0 deg
  EXPECT_NEAR(disp.angle_calls[61].angle, 90.0f,
              0.01f);  // 30m minute -> 90 deg
  EXPECT_NEAR(disp.angle_calls[62].angle, -90.0f,
              0.01f);  // 0s second -> -90 deg
  EXPECT_FALSE(disp.has_pixels_outside(bounds));

  // Smooth minute & hour hand interpolation
  disp.clear_records();
  clock.set_minute_markers({.visible = false});
  clock.set_hour_markers({.visible = false});
  clock.set_quarter_markers({.visible = false});
  clock.set_second_hand({.visible = false});
  clock.set_minute_hand({.visible = true, .smooth = false});
  clock.set_hour_hand({.visible = true, .smooth = true});
  clock.draw(disp, bounds, make_ctx());

  ASSERT_TRUE(disp.angle_calls.size() == 2);
  EXPECT_NEAR(disp.angle_calls[0].angle, 15.0f, 0.01f);  // 3.5h -> 15 deg
}

TEST(ClockElement, TimeSyncAwareness) {
  ClockElement clock(nullptr, nullptr);
  clock.set_hour_hand({.visible = true});
  MockDisplay disp(32, 32);
  display::Rect bounds(0, 0, 32, 32);

  // Without a clock reference
  EXPECT_FALSE(clock.is_active());
  clock.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.angle_calls.size(), size_t(0));

  // Unsynced clock (valid == false)
  time::RealTimeClock rtc;
  ESPTime unsynced;
  unsynced.valid = false;
  rtc.set_time(unsynced);
  clock.set_time(&rtc);
  EXPECT_FALSE(clock.is_active());
  clock.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.angle_calls.size(), size_t(0));

  // Synced clock (valid == true)
  ESPTime synced;
  synced.valid = true;
  synced.hour = 12;
  rtc.set_time(synced);
  EXPECT_TRUE(clock.is_active());
  clock.draw(disp, bounds, make_ctx());
  EXPECT_GT(disp.angle_calls.size(), size_t(0));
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
  clock.set_second_hand({.visible = true, .smooth = true});
  MockDisplay disp(32, 32);

  // Empty or negative bounds skip drawing cleanly.
  rtc.set_time(now);
  clock.draw(disp, display::Rect(0, 0, 0, 16), make_ctx());
  clock.draw(disp, display::Rect(0, 0, -4, 16), make_ctx());
  EXPECT_EQ(disp.angle_calls.size(), size_t(0));

  // When wall clock has rolled past time.timestamp by >= 1s, fractional
  // microseconds clamp to ~1s instead of jumping backward by 1 second.
  now.timestamp = 100;
  rtc.set_time(now);
  clock.draw(disp, display::Rect(0, 0, 32, 32), make_ctx());
  ASSERT_TRUE(disp.angle_calls.size() == 1);
  EXPECT_NEAR(disp.angle_calls[0].angle, (360.0f * 11.0f / 60.0f) - 90.0f,
              0.01f);

  // When wall clock is behind time.timestamp, fractional microseconds clamp to
  // 0.
  disp.clear_records();
  now.timestamp = std::time(nullptr) + 100;
  rtc.set_time(now);
  clock.draw(disp, display::Rect(0, 0, 32, 32), make_ctx());
  ASSERT_TRUE(disp.angle_calls.size() == 1);
  EXPECT_NEAR(disp.angle_calls[0].angle, (360.0f * 10.0f / 60.0f) - 90.0f,
              0.01f);
}

}  // namespace esphome::elements::test
