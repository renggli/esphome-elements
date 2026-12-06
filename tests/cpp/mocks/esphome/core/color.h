#pragma once

#include <cstdint>
#include <ostream>

namespace esphome {

struct Color {
  union {
    struct {
      uint8_t r;
      uint8_t g;
      uint8_t b;
      uint8_t w;
    };
    uint32_t raw_32;
  };

  constexpr Color() : raw_32(0) {}
  constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t w = 0)
      : r(r), g(g), b(b), w(w) {}

  bool operator==(const Color& other) const {
    return r == other.r && g == other.g && b == other.b && w == other.w;
  }

  static const Color BLACK;
  static const Color WHITE;
};

inline constexpr Color Color::BLACK{0, 0, 0, 0};
inline constexpr Color Color::WHITE{255, 255, 255, 0};

inline std::ostream& operator<<(std::ostream& os, const Color& c) {
  return os << "Color(" << int(c.r) << "," << int(c.g) << "," << int(c.b) << ","
            << int(c.w) << ")";
}

}  // namespace esphome
