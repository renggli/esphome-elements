#pragma once

#include <cstdint>
#include <limits>
#include <ostream>

namespace esphome::display {

static constexpr int16_t RECT_UNSET = std::numeric_limits<int16_t>::min();

struct Rect {
  int16_t x = 0;
  int16_t y = 0;
  int16_t w = 0;
  int16_t h = 0;

  constexpr Rect() = default;
  constexpr Rect(int16_t x, int16_t y, int16_t w, int16_t h)
      : x(x), y(y), w(w), h(h) {}

  int16_t x2() const { return static_cast<int16_t>(x + w); }
  int16_t y2() const { return static_cast<int16_t>(y + h); }
  bool is_set() const { return w > 0 && h > 0; }
  bool inside(int px, int py) const {
    return px >= x && px < x2() && py >= y && py < y2();
  }

  bool operator==(const Rect& other) const = default;
};

inline std::ostream& operator<<(std::ostream& os, const Rect& r) {
  return os << "Rect(" << r.x << "," << r.y << "," << r.w << "," << r.h << ")";
}

}  // namespace esphome::display
