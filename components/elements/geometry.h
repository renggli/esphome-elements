#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace esphome::elements {

/// Returns `value` if finite, otherwise `fallback`.
inline float finite_or(float value, float fallback) {
  return std::isfinite(value) ? value : fallback;
}

/// Returns `value` clamped to `[lo, hi]` if finite, otherwise `fallback`.
inline float clamp_finite(float value, float lo, float hi, float fallback) {
  return std::isfinite(value) ? std::clamp(value, lo, hi) : fallback;
}

/// Returns `std::max(lo, value)` if finite, otherwise `fallback`.
inline float min_finite(float value, float lo, float fallback) {
  return std::isfinite(value) ? std::max(lo, value) : fallback;
}

/// Returns `value` if finite and strictly positive, otherwise `fallback`.
inline float positive_finite(float value, float fallback) {
  return (std::isfinite(value) && value > 0.0f) ? value : fallback;
}

/// Normalizes `value` from `[min_v, max_v]` into `[0.0f, 1.0f]` without
/// overflowing to `Inf`/`NaN` when `max_v - min_v > FLT_MAX`.
inline float normalize_unit_range(float value, float min_v, float max_v) {
  if (!std::isfinite(value) || !std::isfinite(min_v) || !std::isfinite(max_v) ||
      !(max_v > min_v)) {
    return 0.0f;
  }
  const float span = max_v - min_v;
  const float num = value - min_v;
  if (std::isfinite(span) && std::isfinite(num)) {
    return std::clamp(num / span, 0.0f, 1.0f);
  }
  const float half_span = 0.5f * max_v - 0.5f * min_v;
  if (!(half_span > 0.0f) || !std::isfinite(half_span)) return 0.0f;
  return std::clamp((0.5f * value - 0.5f * min_v) / half_span, 0.0f, 1.0f);
}

/// Returns `floor(v)` clamped to `[lo, hi]` as `int`, or `lo` if non-finite.
inline int clamp_floor_int(float v, int lo, int hi) {
  if (lo > hi) std::swap(lo, hi);
  if (!std::isfinite(v) || v <= static_cast<float>(lo)) return lo;
  if (v >= static_cast<float>(hi)) return hi;
  return std::clamp(static_cast<int>(std::floor(v)), lo, hi);
}

/// Returns `ceil(v)` clamped to `[lo, hi]` as `int`, or `lo` if non-finite.
inline int clamp_ceil_int(float v, int lo, int hi) {
  if (lo > hi) std::swap(lo, hi);
  if (!std::isfinite(v) || v <= static_cast<float>(lo)) return lo;
  if (v >= static_cast<float>(hi)) return hi;
  return std::clamp(static_cast<int>(std::ceil(v)), lo, hi);
}

/// A 2D point or vector parameterized over scalar type (`int`, `float`, ...).
template <typename T>
struct Point {
  T x = T(0);
  T y = T(0);

  bool operator==(const Point& other) const = default;
};

/// 2D floating-point point or vector in logical canvas coordinates.
using Vec2 = Point<float>;

/// 2D axis-aligned rectangle `[x, x + w) x [y, y + h)`.
template <typename T>
struct Rect {
  T x = T(0);
  T y = T(0);
  T w = T(0);
  T h = T(0);

  T x2() const { return x + w; }
  T y2() const { return y + h; }
  bool empty() const {
    if constexpr (std::is_floating_point_v<T>) {
      return !std::isfinite(x) || !std::isfinite(y) || !(w > T(0)) ||
             !(h > T(0)) || !std::isfinite(x + w) || !std::isfinite(y + h);
    } else {
      return w <= T(0) || h <= T(0);
    }
  }

  bool contains(T px, T py) const {
    return !empty() && px >= x && px < x2() && py >= y && py < y2();
  }

  Point<float> center() const {
    return {
        .x = static_cast<float>(x) + 0.5f * static_cast<float>(w),
        .y = static_cast<float>(y) + 0.5f * static_cast<float>(h),
    };
  }

  /// Returns the intersection of `this` and `other` (empty if disjoint).
  Rect intersect(const Rect& other) const {
    if (empty() || other.empty()) return {};
    const T nx = std::max(x, other.x);
    const T ny = std::max(y, other.y);
    const T nx2 = std::min(x2(), other.x2());
    const T ny2 = std::min(y2(), other.y2());
    if (nx2 <= nx || ny2 <= ny) return {};
    return {.x = nx, .y = ny, .w = nx2 - nx, .h = ny2 - ny};
  }

  /// Returns the smallest integer pixel rectangle covering this rectangle.
  Rect<int> round_out() const {
    if (empty()) return {};
    if constexpr (std::is_floating_point_v<T>) {
      constexpr float kMinCoord = -8388608.0f;
      constexpr float kMaxCoord = 8388608.0f;
      const int ix0 = static_cast<int>(
          std::clamp(std::floor(static_cast<float>(x)), kMinCoord, kMaxCoord));
      const int iy0 = static_cast<int>(
          std::clamp(std::floor(static_cast<float>(y)), kMinCoord, kMaxCoord));
      const int ix1 = static_cast<int>(std::clamp(
          std::ceil(static_cast<float>(x2())), kMinCoord, kMaxCoord));
      const int iy1 = static_cast<int>(std::clamp(
          std::ceil(static_cast<float>(y2())), kMinCoord, kMaxCoord));
      if (ix1 <= ix0 || iy1 <= iy0) return {};
      return {.x = ix0, .y = iy0, .w = ix1 - ix0, .h = iy1 - iy0};
    } else {
      const int ix0 = static_cast<int>(x);
      const int iy0 = static_cast<int>(y);
      const int ix1 = static_cast<int>(x2());
      const int iy1 = static_cast<int>(y2());
      if (ix1 <= ix0 || iy1 <= iy0) return {};
      return {.x = ix0, .y = iy0, .w = ix1 - ix0, .h = iy1 - iy0};
    }
  }

  bool operator==(const Rect& other) const = default;
};

/// Horizontal and vertical alignment flags for text and images.
enum class Align : uint8_t {
  TOP = 0x00,
  CENTER_VERTICAL = 0x01,
  BASELINE = 0x02,
  BOTTOM = 0x04,
  VERTICAL_MASK = TOP | CENTER_VERTICAL | BASELINE | BOTTOM,

  LEFT = 0x00,
  CENTER_HORIZONTAL = 0x08,
  RIGHT = 0x10,
  HORIZONTAL_MASK = LEFT | CENTER_HORIZONTAL | RIGHT,

  TOP_LEFT = TOP | LEFT,
  TOP_CENTER = TOP | CENTER_HORIZONTAL,
  TOP_RIGHT = TOP | RIGHT,

  CENTER_LEFT = CENTER_VERTICAL | LEFT,
  CENTER = CENTER_VERTICAL | CENTER_HORIZONTAL,
  CENTER_RIGHT = CENTER_VERTICAL | RIGHT,

  BASELINE_LEFT = BASELINE | LEFT,
  BASELINE_CENTER = BASELINE | CENTER_HORIZONTAL,
  BASELINE_RIGHT = BASELINE | RIGHT,

  BOTTOM_LEFT = BOTTOM | LEFT,
  BOTTOM_CENTER = BOTTOM | CENTER_HORIZONTAL,
  BOTTOM_RIGHT = BOTTOM | RIGHT,
};

inline constexpr Align operator&(Align a, Align b) {
  return static_cast<Align>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

inline constexpr Align operator|(Align a, Align b) {
  return static_cast<Align>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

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

  template <typename T>
  Point<float> get_float(const Rect<T>& bounds) const {
    return {
        .x = static_cast<float>(bounds.x) + static_cast<float>(offset.x) +
             fraction.x * static_cast<float>(bounds.w),
        .y = static_cast<float>(bounds.y) + static_cast<float>(offset.y) +
             fraction.y * static_cast<float>(bounds.h),
    };
  }

  template <typename T>
  Point<int> get(const Rect<T>& bounds) const {
    return {
        .x = static_cast<int>(bounds.x) + offset.x +
             static_cast<int>(fraction.x * static_cast<float>(bounds.w)),
        .y = static_cast<int>(bounds.y) + offset.y +
             static_cast<int>(fraction.y * static_cast<float>(bounds.h)),
    };
  }
};

/// Returns the top-left origin for a box of size `w x h` aligned around
/// `anchor`.
inline Point<float> align_origin(Point<float> anchor, Align align, float w,
                                 float h) {
  float x = anchor.x;
  if ((align & Align::CENTER_HORIZONTAL) == Align::CENTER_HORIZONTAL) {
    x -= 0.5f * w;
  } else if ((align & Align::RIGHT) == Align::RIGHT) {
    x -= w;
  }
  float y = anchor.y;
  if ((align & Align::CENTER_VERTICAL) == Align::CENTER_VERTICAL) {
    y -= 0.5f * h;
  } else if ((align & Align::BOTTOM) == Align::BOTTOM) {
    y -= h;
  }
  return {.x = x, .y = y};
}

}  // namespace esphome::elements
