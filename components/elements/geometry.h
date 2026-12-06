#pragma once

namespace esphome::elements {

/// A point in the x-y-plane.
template <typename T>
struct Point {
  T x = 0;
  T y = 0;

  bool operator==(const Point& other) const = default;

  /// Constructs an extent from the width and height of another object.
  template <typename C>
  static Point<T> from_extent(C& object) {
    return {.x = object.get_width(), .y = object.get_height()};
  }
};

/// Edge insets in CSS box-model order.
struct Insets {
  int top = 0;
  int right = 0;
  int bottom = 0;
  int left = 0;
};

/// An anchor with both absolute relative offsets.
struct Anchor {
  Point<int> offset = {.x = 0, .y = 0};
  Point<float> fraction = {.x = 0.5f, .y = 0.5f};

  Point<int> get(const Point<int>& extent) const {
    return {
        .x = offset.x + (int)(fraction.x * extent.x),
        .y = offset.y + (int)(fraction.y * extent.y),
    };
  }
};

}  // namespace esphome::elements
