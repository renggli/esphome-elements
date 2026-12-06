#pragma once

#include <cstdint>
#include <limits>
#include <ostream>

namespace esphome::display {

static constexpr int16_t VALUE_NO_SET = 32766;

struct Rect {
  int16_t x = VALUE_NO_SET;
  int16_t y = VALUE_NO_SET;
  int16_t w = VALUE_NO_SET;
  int16_t h = VALUE_NO_SET;

  constexpr Rect() = default;
  constexpr Rect(int16_t x, int16_t y, int16_t w, int16_t h)
      : x(x), y(y), w(w), h(h) {}

  int16_t x2() const { return static_cast<int16_t>(x + w); }
  int16_t y2() const { return static_cast<int16_t>(y + h); }
  bool is_set() const { return h != VALUE_NO_SET && w != VALUE_NO_SET; }
  bool inside(int px, int py) const {
    if (!is_set()) return true;
    return px >= x && px < x2() && py >= y && py < y2();
  }
  bool inside(const Rect& rect) const {
    if (!is_set() || !rect.is_set()) return true;
    return x2() >= rect.x && x <= rect.x2() && y2() >= rect.y && y <= rect.y2();
  }

  bool operator==(const Rect& other) const = default;
};

inline std::ostream& operator<<(std::ostream& os, const Rect& r) {
  return os << "Rect(" << r.x << "," << r.y << "," << r.w << "," << r.h << ")";
}

}  // namespace esphome::display
