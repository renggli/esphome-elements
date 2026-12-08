#pragma once

#include <algorithm>
#include <cstdint>

#include "esphome/core/color.h"

namespace esphome::elements {

// Precomputed color lookup table.
class ColorScheme {
 public:
  ColorScheme(const Color* colors, const size_t size)
      : colors_(colors), size_(size) {}

  size_t size() const { return size_; }
  bool is_solid() const { return size_ <= 1; }

  Color get_color(float p) const {
    if (size_ == 0) return Color::BLACK;
    if (!(p > 0.0f)) return colors_[0];
    if (p >= 1.0f) return colors_[size_ - 1];
    const size_t index =
        static_cast<size_t>(p * static_cast<float>(size_ - 1) + 0.5f);
    return colors_[std::min(index, size_ - 1)];
  }

 private:
  const Color* colors_;
  const size_t size_;
};

/// Pixel compositing modes used by layer blending.
enum class BlendMode : uint8_t {
  NORMAL,
  ADD,
  SCREEN,
  MULTIPLY,
  LIGHTEN,
  DARKEN,
};

/// Blends a single channel of `src` over `dst` using integer math.
inline uint8_t blend_channel(uint8_t dst, uint8_t src, BlendMode mode,
                             uint8_t opacity) {
  if (opacity == 0) return dst;
  uint16_t blended = src;
  switch (mode) {
    case BlendMode::NORMAL:
      blended = src;
      break;
    case BlendMode::ADD:
      blended = std::min<uint16_t>(255, static_cast<uint16_t>(dst) + src);
      break;
    case BlendMode::SCREEN:
      blended = 255 - ((255 - dst) * (255 - src) + 127) / 255;
      break;
    case BlendMode::MULTIPLY:
      blended = (static_cast<uint16_t>(dst) * src + 127) / 255;
      break;
    case BlendMode::LIGHTEN:
      blended = std::max(dst, src);
      break;
    case BlendMode::DARKEN:
      blended = std::min(dst, src);
      break;
  }
  if (opacity == 255) return static_cast<uint8_t>(blended);
  return static_cast<uint8_t>(
      (static_cast<uint16_t>(dst) * (255 - opacity) + blended * opacity + 127) /
      255);
}

/// Blends `src` over `dst` using `mode` and `opacity` (0..255).
inline Color blend_color(Color dst, Color src, BlendMode mode,
                         uint8_t opacity) {
  if (opacity == 0) return dst;
  return Color(blend_channel(dst.r, src.r, mode, opacity),
               blend_channel(dst.g, src.g, mode, opacity),
               blend_channel(dst.b, src.b, mode, opacity),
               blend_channel(dst.w, src.w, mode, opacity));
}

}  // namespace esphome::elements
