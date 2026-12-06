#include "clock_element.h"

#include <sys/time.h>

#include <algorithm>

#include "display.h"

namespace esphome::elements {

namespace {

float resolve_smooth_seconds(const ESPTime& time, const timeval& tv) {
  long usec = tv.tv_usec;
  if (time.timestamp > 0) {
    if (tv.tv_sec > time.timestamp) {
      usec = 999999L;
    } else if (tv.tv_sec < time.timestamp) {
      usec = 0L;
    }
  }
  usec = std::clamp(usec, 0L, 999999L);
  return static_cast<float>(time.second) +
         static_cast<float>(usec) / 1000000.0f;
}

}  // namespace

bool ClockElement::is_active() {
  return time_ != nullptr && time_->now().is_valid();
}

void ClockElement::draw(display::Display& display, const display::Rect& bounds,
                        const FrameContext& /*ctx*/) {
  if (time_ == nullptr || bounds.w <= 0 || bounds.h <= 0) return;
  const auto time = time_->now();
  if (!time.is_valid()) return;

  ScopedDisplayClip clip(display, bounds);

  // Center the clock in the middle of the bounds.
  const int center_x = bounds.x + bounds.w / 2;
  const int center_y = bounds.y + bounds.h / 2;
  const int radius = std::min(bounds.w, bounds.h) / 2;

  // Draw the markers.
  for (int i = 0; i < 60; i++) {
    if (quarter_markers_.visible && i % 15 == 0) {
      display.line_at_angle(
          center_x, center_y, 6 * i, radius * quarter_markers_.start,
          radius * quarter_markers_.end, quarter_markers_.color);
    } else if (hour_markers_.visible && i % 5 == 0) {
      display.line_at_angle(center_x, center_y, 6 * i,
                            radius * hour_markers_.start,
                            radius * hour_markers_.end, hour_markers_.color);
    } else if (minute_markers_.visible) {
      display.line_at_angle(
          center_x, center_y, 6 * i, radius * minute_markers_.start,
          radius * minute_markers_.end, minute_markers_.color);
    }
  }

  // Compute fractional times.
  float seconds = time.second;
  if (second_hand_.smooth) {
    struct timeval tv;
    if (gettimeofday(&tv, nullptr) == 0) {
      seconds = resolve_smooth_seconds(time, tv);
    }
  }
  float minutes = time.minute;
  if (minute_hand_.smooth) {
    minutes += seconds / 60.0f;
  }
  float hours = time.hour % 12;
  if (hour_hand_.smooth) {
    hours += minutes / 60.0f;
  }

  // Draw the hands.
  if (hour_hand_.visible) {
    display.line_at_angle(center_x, center_y, (360.0f * hours / 12.0f) - 90.0f,
                          radius * hour_hand_.start, radius * hour_hand_.end,
                          hour_hand_.color);
  }
  if (minute_hand_.visible) {
    display.line_at_angle(center_x, center_y,
                          (360.0f * minutes / 60.0f) - 90.0f,
                          radius * minute_hand_.start,
                          radius * minute_hand_.end, minute_hand_.color);
  }
  if (second_hand_.visible) {
    display.line_at_angle(center_x, center_y,
                          (360.0f * seconds / 60.0f) - 90.0f,
                          radius * second_hand_.start,
                          radius * second_hand_.end, second_hand_.color);
  }
}

}  // namespace esphome::elements
