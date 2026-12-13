#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "esphome/core/color.h"
#include "geometry.h"

namespace esphome::elements {

// Precomputed color lookup table.
class ColorScheme {
 public:
  ColorScheme(const Color* colors, const size_t size)
      : colors_(colors), size_(size) {}

  size_t size() const { return size_; }
  bool is_solid() const { return size_ <= 1; }

  Color get_color(float p) const {
    if (colors_ == nullptr || size_ == 0) return Color::BLACK;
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

/// Pixel compositing modes used by Paint, Canvas::blit, and ScopedLayer.
enum class BlendMode : uint8_t {
  NORMAL,    ///< Standard source-over alpha compositing.
  ADD,       ///< Linear additive (clamped to 1.0); ideal for glows & light.
  SCREEN,    ///< Inverse multiply; brightens without hard clipping.
  MULTIPLY,  ///< Darkens destination by source color.
  LIGHTEN,   ///< Per-channel maximum.
  DARKEN,    ///< Per-channel minimum.
};

/// Gradient mapping axis used when a Paint or element samples a ColorScheme.
enum class GradientDirection : uint8_t {
  HORIZONTAL,
  VERTICAL,
  DIAGONAL,
  RADIAL,
  CONIC,
};

/// Stroke end-cap geometry for open lines and circular arcs.
enum class LineCap : uint8_t {
  ROUND,  ///< Semicircular caps extending `width / 2` past endpoints.
  BUTT,   ///< Flat caps flush with endpoints.
};

/// Texture resampling filter for continuous `draw_surface` / `draw_image`.
enum class FilterMode : uint8_t {
  NEAREST,   ///< Crisp pixel-art nearest neighbor.
  BILINEAR,  ///< Smooth 2x2 interpolation for upscaling & sub-pixel offsets.
  BOX,       ///< Area-averaged box filter for artifact-free downscaling.
};

/// Clamps finite `v` into `[0, 1]` and rounds to an 8-bit channel byte
/// (returns 0 cleanly for NaN or `v <= 0`).
inline uint8_t float_to_u8(float v) {
  if (!(v > 0.0f)) return 0;
  return static_cast<uint8_t>(std::min(v, 1.0f) * 255.0f + 0.5f);
}

/// Straight-alpha normalized floating-point color in `[0, 1]` per channel.
/// Remains an aggregate so both `{r, g, b}` and `{r, g, b, a}` work in C++20.
struct ColorF {
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 1.0f;

  static constexpr ColorF from_color(Color c, float alpha = 1.0f) {
    constexpr float kInv255 = 1.0f / 255.0f;
    return {
        .r = static_cast<float>(c.r) * kInv255,
        .g = static_cast<float>(c.g) * kInv255,
        .b = static_cast<float>(c.b) * kInv255,
        .a = alpha,
    };
  }

  Color to_color() const {
    return Color(float_to_u8(r), float_to_u8(g), float_to_u8(b), 0);
  }
};

/// Linearly interpolates RGB channels between `a` and `b` using `factor`
/// clamped to `[0, 1]`.
inline ColorF mix_color(ColorF a, ColorF b, float factor) {
  const float k = std::isfinite(factor) ? std::clamp(factor, 0.0f, 1.0f) : 0.0f;
  return {
      .r = a.r + (b.r - a.r) * k,
      .g = a.g + (b.g - a.g) * k,
      .b = a.b + (b.b - a.b) * k,
      .a = a.a + (b.a - a.a) * k,
  };
}

/// Source-over composites straight-RGB `src` with `alpha` onto premultiplied
/// accumulator `dst`.
inline void blend_over(ColorF& dst, ColorF src, float alpha) {
  if (!(alpha > 0.0f)) return;
  alpha = std::min(alpha, 1.0f);
  const float inv = 1.0f - alpha;
  dst.r = src.r * alpha + dst.r * inv;
  dst.g = src.g * alpha + dst.g * inv;
  dst.b = src.b * alpha + dst.b * inv;
  dst.a = alpha + dst.a * inv;
}

/// Compact premultiplied 8-bit RGBA pixel used by RGBA8888_PREMUL surfaces.
struct Rgba8 {
  uint8_t r = 0;
  uint8_t g = 0;
  uint8_t b = 0;
  uint8_t a = 0;

  bool operator==(const Rgba8& other) const = default;
};

/// Converts an 8-bit Color to little-endian RGB565.
inline constexpr uint16_t color_to_rgb565(Color color) {
  return static_cast<uint16_t>(((color.r & 0xF8) << 8) |
                               ((color.g & 0xFC) << 3) | (color.b >> 3));
}

/// Converts a little-endian RGB565 pixel to 8-bit RGB Color via exact bit
/// expansion (matching ESPHome's `expand_field`).
inline constexpr Color rgb565_to_color(uint16_t rgb565) {
  const uint8_t r5 = static_cast<uint8_t>((rgb565 >> 11) & 0x1Fu);
  const uint8_t g6 = static_cast<uint8_t>((rgb565 >> 5) & 0x3Fu);
  const uint8_t b5 = static_cast<uint8_t>(rgb565 & 0x1Fu);
  return Color(static_cast<uint8_t>((r5 * 1053u) >> 7),
               static_cast<uint8_t>((g6 * 4145u) >> 10),
               static_cast<uint8_t>((b5 * 1053u) >> 7), 0);
}

/// Blends a single channel of `src` over `dst` using integer math.
inline uint8_t blend_channel(uint8_t dst, uint8_t src, BlendMode mode,
                             uint8_t alpha) {
  if (alpha == 0) return dst;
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
  if (alpha == 255) return static_cast<uint8_t>(blended);
  return static_cast<uint8_t>(
      (static_cast<uint16_t>(dst) * (255 - alpha) + blended * alpha + 127) /
      255);
}

/// Blends `src` over `dst` using `mode` and `alpha` (0..255).
inline Color blend_color(Color dst, Color src, BlendMode mode, uint8_t alpha) {
  if (alpha == 0) return dst;
  return Color(blend_channel(dst.r, src.r, mode, alpha),
               blend_channel(dst.g, src.g, mode, alpha),
               blend_channel(dst.b, src.b, mode, alpha),
               blend_channel(dst.w, src.w, mode, alpha));
}

/// Flash-backed gamma lookup tables for linear-light alpha compositing.
/// Eliminates sub-pixel scrolling shimmer on gamma-corrected LEDs.
struct LinearLut {
  uint16_t to_linear[256];     ///< Maps sRGB byte `[0..255]` to `[0..65535]`.
  uint8_t to_srgb_low[256];    ///< Exact sRGB map for dark linear `[0..255]`.
  uint8_t to_srgb_high[1024];  ///< sRGB map for linear `lin >> 6` (`>= 256`).

  /// Default sRGB (gamma 2.2) LUT in Flash; custom gamma builds on demand.
  static const LinearLut& srgb_2_2();
  static LinearLut build(float gamma);

  /// Linear-light blend of `src` over `dst` with coverage `alpha` in
  /// `[0..255]`.
  inline uint8_t blend_u8(uint8_t dst, uint8_t src, uint8_t alpha) const {
    if (alpha == 0 || src == dst) return dst;
    if (alpha == 255) return src;
    const uint32_t lin =
        (static_cast<uint32_t>(to_linear[src]) * alpha +
         static_cast<uint32_t>(to_linear[dst]) * (255u - alpha) + 127u) /
        255u;
    return lin < 256u ? to_srgb_low[lin] : to_srgb_high[lin >> 6];
  }

  /// Linear-light intensity scaling of sRGB channel `srgb` by `factor` in
  /// `[0, 1]`.
  inline uint8_t scale_u8(uint8_t srgb, float factor) const {
    if (srgb == 0 || !(factor > 0.0f)) return 0;
    if (!(factor < 1.0f)) return srgb;
    const uint32_t lin = std::min<uint32_t>(
        65535u, static_cast<uint32_t>(
                    static_cast<float>(to_linear[srgb]) * factor + 0.5f));
    return lin < 256u ? to_srgb_low[lin] : to_srgb_high[lin >> 6];
  }
};

/// Shading and compositing specification passed to all vector & text draws.
/// Implicitly constructible from `Color` for concise solid-color calls.
struct Paint {
  Color color = Color::WHITE;           ///< Solid fill/stroke color.
  const ColorScheme* scheme = nullptr;  ///< Optional gradient palette.
  GradientDirection gradient_dir = GradientDirection::HORIZONTAL;
  Rect<float> gradient_bounds{};             ///< Domain mapped to `[0, 1]`.
  float alpha = 1.0f;                        ///< Alpha multiplier in `[0, 1]`.
  BlendMode blend_mode = BlendMode::NORMAL;  ///< Compositing operator.

  Paint() = default;
  Paint(Color c, float alpha = 1.0f, BlendMode mode = BlendMode::NORMAL)
      : color(c), alpha(alpha), blend_mode(mode) {}

  static Paint solid(Color c, float alpha = 1.0f,
                     BlendMode mode = BlendMode::NORMAL) {
    return Paint(c, alpha, mode);
  }

  static Paint gradient(const ColorScheme* scheme, GradientDirection dir,
                        const Rect<float>& bounds, float alpha = 1.0f,
                        BlendMode mode = BlendMode::NORMAL) {
    Paint p;
    p.scheme = scheme;
    p.gradient_dir = dir;
    p.gradient_bounds = bounds;
    p.alpha = alpha;
    p.blend_mode = mode;
    if (scheme != nullptr && scheme->is_solid()) {
      p.color = scheme->get_color(0.0f);
    }
    return p;
  }

  /// Fluent immutable modifiers.
  Paint with_alpha(float a) const {
    Paint copy = *this;
    copy.alpha = a;
    return copy;
  }
  Paint with_blend(BlendMode mode) const {
    Paint copy = *this;
    copy.blend_mode = mode;
    return copy;
  }

  bool is_invisible() const { return !(alpha > 0.0f); }
  bool is_solid() const { return scheme == nullptr || scheme->is_solid(); }
  bool is_opaque_normal() const {
    return alpha >= 1.0f && blend_mode == BlendMode::NORMAL;
  }

  /// Samples the paint's RGB color at continuous canvas coordinate `(x, y)`.
  Color sample(float x, float y) const;
};

/// Precomputed gradient/alpha parameters hoisted outside pixel loops.
struct PreparedPaint {
  Color solid_color = Color::WHITE;
  const ColorScheme* scheme = nullptr;
  GradientDirection dir = GradientDirection::HORIZONTAL;
  BlendMode blend_mode = BlendMode::NORMAL;
  float alpha = 1.0f;
  uint8_t alpha_u8 = 255;
  bool is_solid = true;
  bool is_invisible = false;
  bool is_opaque_normal = true;

  float ox = 0.0f;
  float oy = 0.0f;
  float inv_w = 0.0f;
  float inv_h = 0.0f;
  float cx = 0.0f;
  float cy = 0.0f;
  float inv_max_r = 0.0f;

  static PreparedPaint prepare(const Paint& paint, float origin_x = 0.0f,
                               float origin_y = 0.0f);

  /// Evaluates RGB color at surface-space pixel center `(sx, sy)`.
  Color sample_surface(float sx, float sy) const;
};

/// Stroke styling parameters. Implicitly constructible from `float width`.
struct Stroke {
  float width = 1.0f;            ///< Stroke thickness in pixels.
  LineCap cap = LineCap::ROUND;  ///< End-cap style for open lines/arcs.
  float aa = 1.0f;               ///< Anti-aliasing feather width in pixels.

  Stroke() = default;
  Stroke(float width, LineCap cap = LineCap::ROUND, float aa = 1.0f)
      : width(width), cap(cap), aa(aa) {}
};

}  // namespace esphome::elements
