#pragma once

#include "esphome/components/display/rect.h"

namespace esphome::elements {

/// A point in the x-y-plane.
template <typename T>
struct Point {
  T x = 0;
  T y = 0;

  bool operator==(const Point& other) const = default;
};

/// Edge insets in CSS box-model order.
struct Insets {
  int top = 0;
  int right = 0;
  int bottom = 0;
  int left = 0;
};

/// An anchor with both absolute and relative offsets.
struct Anchor {
  Point<int> offset = {.x = 0, .y = 0};
  Point<float> fraction = {.x = 0.5f, .y = 0.5f};

  Point<int> get(const display::Rect& bounds) const {
    return {
        .x = bounds.x + offset.x + static_cast<int>(fraction.x * bounds.w),
        .y = bounds.y + offset.y + static_cast<int>(fraction.y * bounds.h),
    };
  }
};

}  // namespace esphome::elements
