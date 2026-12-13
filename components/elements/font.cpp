#include "font.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "canvas.h"
#include "esphome/core/helpers.h"

#if __has_include("esphome/components/font/font.h")
#define ELEMENTS_HAS_FONT 1
#include "esphome/components/font/font.h"
#endif

namespace esphome::elements {

namespace {

/// Decodes one UTF-8 codepoint from `sv`, advancing `sv` past the consumed
/// bytes. Invalid byte sequences consume one byte and return U+FFFD.
uint32_t decode_utf8(std::string_view& sv) {
  if (sv.empty()) return 0;
  const uint8_t b0 = static_cast<uint8_t>(sv[0]);
  if (b0 < 0x80u) {
    sv.remove_prefix(1);
    return b0;
  }
  if ((b0 & 0xE0u) == 0xC0u && sv.size() >= 2) {
    const uint8_t b1 = static_cast<uint8_t>(sv[1]);
    if ((b1 & 0xC0u) == 0x80u) {
      sv.remove_prefix(2);
      return ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
    }
  } else if ((b0 & 0xF0u) == 0xE0u && sv.size() >= 3) {
    const uint8_t b1 = static_cast<uint8_t>(sv[1]);
    const uint8_t b2 = static_cast<uint8_t>(sv[2]);
    if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
      sv.remove_prefix(3);
      return ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
    }
  } else if ((b0 & 0xF8u) == 0xF0u && sv.size() >= 4) {
    const uint8_t b1 = static_cast<uint8_t>(sv[1]);
    const uint8_t b2 = static_cast<uint8_t>(sv[2]);
    const uint8_t b3 = static_cast<uint8_t>(sv[3]);
    if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u &&
        (b3 & 0xC0u) == 0x80u) {
      sv.remove_prefix(4);
      return ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) |
             (b3 & 0x3Fu);
    }
  }
  sv.remove_prefix(1);
  return 0xFFFDu;
}

void draw_missing_glyph_box(Canvas& canvas, float lx, float ly, float gw,
                            float gh, const TextStyle& style) {
  if (gw <= 0.0f || gh <= 0.0f) return;
  const float cx = lx + 0.5f * gw;
  const float cy = ly + 0.5f * gh;
  const float hx = std::max(0.0f, 0.5f * gw - 0.5f);
  const float hy = std::max(0.0f, 0.5f * gh - 0.5f);
  canvas.stroke_sdf(
      Rect<float>{lx, ly, gw, gh},
      [cx, cy, hx, hy](float px, float py) {
        return sd_box(px, py, cx, cy, hx, hy);
      },
      Stroke(1.0f), style.fill);
}

struct PreparedTextEffects {
  PreparedPaint fill_pp;
  PreparedPaint outline_pp;
  PreparedPaint glow_pp;
  bool has_fill = false;
  bool has_outline = false;
  bool has_glow = false;
  float outline_width = 0.0f;
  float glow_radius = 0.0f;
  float glow_alpha = 0.0f;
  float glow_inv_radius = 0.0f;

  static PreparedTextEffects prepare(const TextStyle& style, float ox,
                                     float oy) {
    PreparedTextEffects fx;
    fx.fill_pp = PreparedPaint::prepare(style.fill, ox, oy);
    fx.has_fill = !fx.fill_pp.is_invisible;
    fx.outline_width = min_finite(style.outline_width, 0.0f, 0.0f);
    if (fx.outline_width > 0.0f) {
      fx.outline_pp = PreparedPaint::prepare(style.outline_paint, ox, oy);
      fx.has_outline = !fx.outline_pp.is_invisible;
    }
    fx.glow_radius = min_finite(style.glow_radius, 0.0f, 0.0f);
    fx.glow_alpha = clamp_finite(style.glow_alpha, 0.0f, 1.0f, 0.0f);
    if (fx.glow_radius > 0.0f && fx.glow_alpha > 0.0f) {
      fx.glow_pp =
          PreparedPaint::prepare(Paint::solid(style.glow_color), ox, oy);
      fx.has_glow = !fx.glow_pp.is_invisible;
      fx.glow_inv_radius = 1.0f / fx.glow_radius;
    }
    return fx;
  }

  bool any_visible() const { return has_fill || has_outline || has_glow; }

  float max_pad(float aa_px) const {
    float p = 0.5f * aa_px;
    if (has_outline) p = std::max(p, outline_width + 0.5f * aa_px);
    if (has_glow) p = std::max(p, glow_radius);
    return p;
  }
};

struct CoverageTriple {
  float fill = 0.0f;
  float outline = 0.0f;
  float glow = 0.0f;
};

inline void accumulate_cov(CoverageTriple& acc, float d_px, float aa_px,
                           const PreparedTextEffects& fx) {
  if (fx.has_fill) {
    acc.fill += sdf_aa_coverage(d_px, aa_px);
  }
  if (fx.has_outline) {
    acc.outline += sdf_aa_coverage(d_px - fx.outline_width, aa_px);
  }
  if (fx.has_glow && d_px < fx.glow_radius) {
    const float u = 1.0f - std::max(0.0f, d_px) * fx.glow_inv_radius;
    acc.glow += fx.glow_alpha * (u * u);
  }
}

inline void composite_cov(Canvas& canvas, int sx, int sy,
                          const CoverageTriple& cov,
                          const PreparedTextEffects& fx) {
  if (fx.has_glow && cov.glow > 0.0f) {
    canvas.blend_surface_paint(sx, sy, fx.glow_pp, cov.glow);
  }
  if (fx.has_outline && cov.outline > 0.0f) {
    canvas.blend_surface_paint(sx, sy, fx.outline_pp, cov.outline);
  }
  if (fx.has_fill && cov.fill > 0.0f) {
    canvas.blend_surface_paint(sx, sy, fx.fill_pp, cov.fill);
  }
}

inline float sample_sdf_bilinear(const uint8_t* bmp, int w, int h, float u,
                                 float v) {
  const int x0 = static_cast<int>(std::floor(u));
  const int y0 = static_cast<int>(std::floor(v));
  if (x0 + 1 < 0 || x0 >= w || y0 + 1 < 0 || y0 >= h) return 0.0f;

  const float tx = u - static_cast<float>(x0);
  const float ty = v - static_cast<float>(y0);

  float c00, c10, c01, c11;
  if (x0 >= 0 && x0 + 1 < w && y0 >= 0 && y0 + 1 < h) {
    const uint8_t* row0 = bmp +
                          static_cast<size_t>(y0) * static_cast<size_t>(w) +
                          static_cast<size_t>(x0);
    const uint8_t* row1 = row0 + w;
    c00 = static_cast<float>(progmem_read_byte(row0));
    c10 = static_cast<float>(progmem_read_byte(row0 + 1));
    c01 = static_cast<float>(progmem_read_byte(row1));
    c11 = static_cast<float>(progmem_read_byte(row1 + 1));
  } else {
    auto fetch = [bmp, w, h](int x, int y) -> float {
      if (x < 0 || x >= w || y < 0 || y >= h) return 0.0f;
      return static_cast<float>(progmem_read_byte(
          bmp + static_cast<size_t>(y) * static_cast<size_t>(w) +
          static_cast<size_t>(x)));
    };
    c00 = fetch(x0, y0);
    c10 = fetch(x0 + 1, y0);
    c01 = fetch(x0, y0 + 1);
    c11 = fetch(x0 + 1, y0 + 1);
  }
  const float top = c00 + (c10 - c00) * tx;
  const float bot = c01 + (c11 - c01) * tx;
  return top + (bot - top) * ty;
}

inline float sample_sdf_distance_px(const uint8_t* bmp, int w, int h, float u,
                                    float v, float scale, float dist_scale) {
  const float max_u = static_cast<float>(w - 1);
  const float max_v = static_cast<float>(h - 1);
  const float cu = std::clamp(u, 0.0f, max_u);
  const float cv = std::clamp(v, 0.0f, max_v);
  const float raw = sample_sdf_bilinear(bmp, w, h, cu, cv);
  const float du = u - cu;
  const float dv = v - cv;
  const float ext_px =
      (du != 0.0f || dv != 0.0f) ? std::hypot(du, dv) * scale : 0.0f;
  return (128.0f - raw) * dist_scale + ext_px;
}

void draw_sdf_bitmap_prepared(Canvas& canvas, const uint8_t* bmp, int bw,
                              int bh, float gx0, float gy0, float scale,
                              float spread, float weight_px, float aa_px,
                              float edge_pad, const PreparedTextEffects& fx) {
  if (bmp == nullptr || bw <= 0 || bh <= 0 || !std::isfinite(scale) ||
      !(scale > 0.0f) || !std::isfinite(gx0) || !std::isfinite(gy0) ||
      !std::isfinite(edge_pad)) {
    return;
  }
  const Rect<int> clip = canvas.clip_rect();
  const float inv_scale = 1.0f / scale;
  const float dist_scale = (spread / 128.0f) * scale;
  const bool use_rgss = scale < 0.75f;

  static constexpr float kRgssDx[4] = {+0.125f, -0.375f, +0.375f, -0.125f};
  static constexpr float kRgssDy[4] = {-0.375f, -0.125f, +0.125f, +0.375f};
  const float rgss_du[4] = {
      kRgssDx[0] * inv_scale,
      kRgssDx[1] * inv_scale,
      kRgssDx[2] * inv_scale,
      kRgssDx[3] * inv_scale,
  };
  const float rgss_dv[4] = {
      kRgssDy[0] * inv_scale,
      kRgssDy[1] * inv_scale,
      kRgssDy[2] * inv_scale,
      kRgssDy[3] * inv_scale,
  };

  const float gw_px = static_cast<float>(bw) * scale;
  const float gh_px = static_cast<float>(bh) * scale;
  const int sx0 = clamp_floor_int(gx0 - edge_pad, clip.x, clip.x2());
  const int sx1 = clamp_ceil_int(gx0 + gw_px + edge_pad, clip.x, clip.x2());
  const int sy0 = clamp_floor_int(gy0 - edge_pad, clip.y, clip.y2());
  const int sy1 = clamp_ceil_int(gy0 + gh_px + edge_pad, clip.y, clip.y2());
  if (sx1 <= sx0 || sy1 <= sy0) return;

  const float u_start =
      (static_cast<float>(sx0) + 0.5f - gx0) * inv_scale - 0.5f;
  for (int sy = sy0; sy < sy1; ++sy) {
    const float v_row =
        (static_cast<float>(sy) + 0.5f - gy0) * inv_scale - 0.5f;
    const float v_tap[4] = {
        v_row + rgss_dv[0],
        v_row + rgss_dv[1],
        v_row + rgss_dv[2],
        v_row + rgss_dv[3],
    };
    float u_base = u_start;
    for (int sx = sx0; sx < sx1; ++sx, u_base += inv_scale) {
      CoverageTriple cov{};
      if (use_rgss) {
        for (int tap = 0; tap < 4; ++tap) {
          const float d_px =
              sample_sdf_distance_px(bmp, bw, bh, u_base + rgss_du[tap],
                                     v_tap[tap], scale, dist_scale) -
              weight_px;
          accumulate_cov(cov, d_px, aa_px, fx);
        }
        cov.fill *= 0.25f;
        cov.outline *= 0.25f;
        cov.glow *= 0.25f;
      } else {
        const float d_px = sample_sdf_distance_px(bmp, bw, bh, u_base, v_row,
                                                  scale, dist_scale) -
                           weight_px;
        accumulate_cov(cov, d_px, aa_px, fx);
      }
      composite_cov(canvas, sx, sy, cov, fx);
    }
  }
}

inline float apply_letter_spacing(float pen_x, int glyph_count,
                                  float letter_spacing) {
  const float spacing =
      glyph_count > 1 ? letter_spacing * static_cast<float>(glyph_count - 1)
                      : 0.0f;
  return std::max(0.0f, pen_x + spacing);
}

// ---------------------------------------------------------------------------
// StrokeFont data (6x10 unit grid: x in 0..8, cap top y=1, baseline y=8)
// ---------------------------------------------------------------------------

constexpr uint8_t kStrokeBreak = 0xFEu;
constexpr uint8_t kStrokeEnd = 0xFFu;
constexpr float kStrokeEmUnits = 10.0f;
constexpr float kStrokeAscentUnits = 8.0f;
constexpr float kStrokeDescentUnits = 2.0f;
constexpr float kStrokeDefaultSize = 10.0f;

constexpr uint8_t pt(uint8_t x, uint8_t y) {
  return static_cast<uint8_t>(((x & 0x0Fu) << 4) | (y & 0x0Fu));
}

// clang-format off
constexpr uint8_t kStrokeStream[] = {
    // 0x20 ' '
    kStrokeEnd,
    // 0x21 '!'
    pt(1,1), pt(1,5), kStrokeBreak, pt(1,8), kStrokeEnd,
    // 0x22 '"'
    pt(1,1), pt(1,3), kStrokeBreak, pt(3,1), pt(3,3), kStrokeEnd,
    // 0x23 '#'
    pt(2,1), pt(2,8), kStrokeBreak, pt(4,1), pt(4,8), kStrokeBreak, pt(1,3), pt(5,3), kStrokeBreak, pt(1,6), pt(5,6), kStrokeEnd,
    // 0x24 '$'
    pt(5,2), pt(4,1), pt(2,1), pt(1,2), pt(1,4), pt(4,5), pt(5,6), pt(5,7), pt(4,8), pt(2,8), pt(1,7), kStrokeBreak, pt(3,0), pt(3,9), kStrokeEnd,
    // 0x25 '%'
    pt(1,2), pt(2,1), pt(2,2), pt(1,3), pt(1,2), kStrokeBreak, pt(5,1), pt(1,8), kStrokeBreak, pt(4,7), pt(5,6), pt(5,7), pt(4,8), pt(4,7), kStrokeEnd,
    // 0x26 '&'
    pt(5,8), pt(1,4), pt(1,2), pt(2,1), pt(3,1), pt(4,2), pt(4,3), pt(1,6), pt(1,7), pt(2,8), pt(4,8), pt(5,6), kStrokeEnd,
    // 0x27 '\''
    pt(1,1), pt(1,3), kStrokeEnd,
    // 0x28 '('
    pt(3,1), pt(2,2), pt(1,4), pt(1,5), pt(2,7), pt(3,8), kStrokeEnd,
    // 0x29 ')'
    pt(1,1), pt(2,2), pt(3,4), pt(3,5), pt(2,7), pt(1,8), kStrokeEnd,
    // 0x2A '*'
    pt(3,2), pt(3,6), kStrokeBreak, pt(1,3), pt(5,5), kStrokeBreak, pt(5,3), pt(1,5), kStrokeEnd,
    // 0x2B '+'
    pt(3,3), pt(3,7), kStrokeBreak, pt(1,5), pt(5,5), kStrokeEnd,
    // 0x2C ','
    pt(2,8), pt(1,10), kStrokeEnd,
    // 0x2D '-'
    pt(1,5), pt(4,5), kStrokeEnd,
    // 0x2E '.'
    pt(1,8), kStrokeEnd,
    // 0x2F '/'
    pt(4,1), pt(1,8), kStrokeEnd,
    // 0x30 '0'
    pt(2,1), pt(4,1), pt(5,2), pt(5,7), pt(4,8), pt(2,8), pt(1,7), pt(1,2), pt(2,1), kStrokeBreak, pt(1,7), pt(5,2), kStrokeEnd,
    // 0x31 '1'
    pt(1,2), pt(3,1), pt(3,8), kStrokeBreak, pt(1,8), pt(4,8), kStrokeEnd,
    // 0x32 '2'
    pt(1,2), pt(2,1), pt(4,1), pt(5,2), pt(5,4), pt(1,8), pt(5,8), kStrokeEnd,
    // 0x33 '3'
    pt(1,2), pt(2,1), pt(4,1), pt(5,2), pt(5,3), pt(4,4), pt(2,4), kStrokeBreak, pt(4,4), pt(5,5), pt(5,7), pt(4,8), pt(2,8), pt(1,7), kStrokeEnd,
    // 0x34 '4'
    pt(4,8), pt(4,1), pt(1,6), pt(5,6), kStrokeEnd,
    // 0x35 '5'
    pt(5,1), pt(1,1), pt(1,4), pt(4,4), pt(5,5), pt(5,7), pt(4,8), pt(2,8), pt(1,7), kStrokeEnd,
    // 0x36 '6'
    pt(4,1), pt(2,1), pt(1,2), pt(1,7), pt(2,8), pt(4,8), pt(5,7), pt(5,5), pt(4,4), pt(1,4), kStrokeEnd,
    // 0x37 '7'
    pt(1,1), pt(5,1), pt(2,8), kStrokeEnd,
    // 0x38 '8'
    pt(2,4), pt(1,3), pt(1,2), pt(2,1), pt(4,1), pt(5,2), pt(5,3), pt(4,4), pt(2,4), pt(1,5), pt(1,7), pt(2,8), pt(4,8), pt(5,7), pt(5,5), pt(4,4), kStrokeEnd,
    // 0x39 '9'
    pt(2,8), pt(4,8), pt(5,7), pt(5,2), pt(4,1), pt(2,1), pt(1,2), pt(1,4), pt(2,5), pt(5,5), kStrokeEnd,
    // 0x3A ':'
    pt(1,4), kStrokeBreak, pt(1,8), kStrokeEnd,
    // 0x3B ';'
    pt(1,4), kStrokeBreak, pt(2,8), pt(1,10), kStrokeEnd,
    // 0x3C '<'
    pt(5,2), pt(1,5), pt(5,8), kStrokeEnd,
    // 0x3D '='
    pt(1,4), pt(5,4), kStrokeBreak, pt(1,6), pt(5,6), kStrokeEnd,
    // 0x3E '>'
    pt(1,2), pt(5,5), pt(1,8), kStrokeEnd,
    // 0x3F '?'
    pt(1,2), pt(2,1), pt(4,1), pt(5,2), pt(5,3), pt(3,5), pt(3,6), kStrokeBreak, pt(3,8), kStrokeEnd,
    // 0x40 '@'
    pt(5,5), pt(4,6), pt(2,6), pt(2,4), pt(4,4), pt(5,5), pt(5,2), pt(4,1), pt(2,1), pt(1,2), pt(1,7), pt(2,8), pt(5,8), kStrokeEnd,
    // 0x41 'A'
    pt(1,8), pt(3,1), pt(5,8), kStrokeBreak, pt(2,5), pt(4,5), kStrokeEnd,
    // 0x42 'B'
    pt(1,8), pt(1,1), pt(4,1), pt(5,2), pt(5,3), pt(4,4), pt(1,4), kStrokeBreak, pt(4,4), pt(5,5), pt(5,7), pt(4,8), pt(1,8), kStrokeEnd,
    // 0x43 'C'
    pt(5,2), pt(4,1), pt(2,1), pt(1,2), pt(1,7), pt(2,8), pt(4,8), pt(5,7), kStrokeEnd,
    // 0x44 'D'
    pt(1,8), pt(1,1), pt(4,1), pt(5,2), pt(5,7), pt(4,8), pt(1,8), kStrokeEnd,
    // 0x45 'E'
    pt(5,1), pt(1,1), pt(1,8), pt(5,8), kStrokeBreak, pt(1,4), pt(4,4), kStrokeEnd,
    // 0x46 'F'
    pt(5,1), pt(1,1), pt(1,8), kStrokeBreak, pt(1,4), pt(4,4), kStrokeEnd,
    // 0x47 'G'
    pt(5,2), pt(4,1), pt(2,1), pt(1,2), pt(1,7), pt(2,8), pt(4,8), pt(5,7), pt(5,5), pt(3,5), kStrokeEnd,
    // 0x48 'H'
    pt(1,1), pt(1,8), kStrokeBreak, pt(5,1), pt(5,8), kStrokeBreak, pt(1,4), pt(5,4), kStrokeEnd,
    // 0x49 'I'
    pt(1,1), pt(3,1), kStrokeBreak, pt(2,1), pt(2,8), kStrokeBreak, pt(1,8), pt(3,8), kStrokeEnd,
    // 0x4A 'J'
    pt(5,1), pt(5,7), pt(4,8), pt(2,8), pt(1,7), kStrokeEnd,
    // 0x4B 'K'
    pt(1,1), pt(1,8), kStrokeBreak, pt(5,1), pt(1,5), pt(5,8), kStrokeEnd,
    // 0x4C 'L'
    pt(1,1), pt(1,8), pt(5,8), kStrokeEnd,
    // 0x4D 'M'
    pt(1,8), pt(1,1), pt(3,5), pt(5,1), pt(5,8), kStrokeEnd,
    // 0x4E 'N'
    pt(1,8), pt(1,1), pt(5,8), pt(5,1), kStrokeEnd,
    // 0x4F 'O'
    pt(2,1), pt(4,1), pt(5,2), pt(5,7), pt(4,8), pt(2,8), pt(1,7), pt(1,2), pt(2,1), kStrokeEnd,
    // 0x50 'P'
    pt(1,8), pt(1,1), pt(4,1), pt(5,2), pt(5,4), pt(4,5), pt(1,5), kStrokeEnd,
    // 0x51 'Q'
    pt(2,1), pt(4,1), pt(5,2), pt(5,7), pt(4,8), pt(2,8), pt(1,7), pt(1,2), pt(2,1), kStrokeBreak, pt(3,6), pt(5,9), kStrokeEnd,
    // 0x52 'R'
    pt(1,8), pt(1,1), pt(4,1), pt(5,2), pt(5,4), pt(4,5), pt(1,5), kStrokeBreak, pt(3,5), pt(5,8), kStrokeEnd,
    // 0x53 'S'
    pt(5,2), pt(4,1), pt(2,1), pt(1,2), pt(1,3), pt(2,4), pt(4,5), pt(5,6), pt(5,7), pt(4,8), pt(2,8), pt(1,7), kStrokeEnd,
    // 0x54 'T'
    pt(1,1), pt(5,1), kStrokeBreak, pt(3,1), pt(3,8), kStrokeEnd,
    // 0x55 'U'
    pt(1,1), pt(1,7), pt(2,8), pt(4,8), pt(5,7), pt(5,1), kStrokeEnd,
    // 0x56 'V'
    pt(1,1), pt(3,8), pt(5,1), kStrokeEnd,
    // 0x57 'W'
    pt(1,1), pt(2,8), pt(3,4), pt(4,8), pt(5,1), kStrokeEnd,
    // 0x58 'X'
    pt(1,1), pt(5,8), kStrokeBreak, pt(5,1), pt(1,8), kStrokeEnd,
    // 0x59 'Y'
    pt(1,1), pt(3,4), pt(5,1), kStrokeBreak, pt(3,4), pt(3,8), kStrokeEnd,
    // 0x5A 'Z'
    pt(1,1), pt(5,1), pt(1,8), pt(5,8), kStrokeEnd,
    // 0x5B '['
    pt(3,1), pt(1,1), pt(1,8), pt(3,8), kStrokeEnd,
    // 0x5C '\'
    pt(1,1), pt(4,8), kStrokeEnd,
    // 0x5D ']'
    pt(1,1), pt(3,1), pt(3,8), pt(1,8), kStrokeEnd,
    // 0x5E '^'
    pt(1,3), pt(3,1), pt(5,3), kStrokeEnd,
    // 0x5F '_'
    pt(1,9), pt(5,9), kStrokeEnd,
    // 0x60 '`'
    pt(1,1), pt(2,2), kStrokeEnd,
    // 0x61 'a'
    pt(1,3), pt(4,3), pt(5,4), pt(5,8), kStrokeBreak, pt(5,5), pt(2,5), pt(1,6), pt(1,7), pt(2,8), pt(5,8), kStrokeEnd,
    // 0x62 'b'
    pt(1,1), pt(1,8), pt(4,8), pt(5,7), pt(5,4), pt(4,3), pt(1,3), kStrokeEnd,
    // 0x63 'c'
    pt(5,4), pt(4,3), pt(2,3), pt(1,4), pt(1,7), pt(2,8), pt(4,8), pt(5,7), kStrokeEnd,
    // 0x64 'd'
    pt(5,1), pt(5,8), pt(2,8), pt(1,7), pt(1,4), pt(2,3), pt(5,3), kStrokeEnd,
    // 0x65 'e'
    pt(1,5), pt(5,5), pt(5,4), pt(4,3), pt(2,3), pt(1,4), pt(1,7), pt(2,8), pt(5,8), kStrokeEnd,
    // 0x66 'f'
    pt(4,1), pt(3,1), pt(2,2), pt(2,8), kStrokeBreak, pt(1,4), pt(4,4), kStrokeEnd,
    // 0x67 'g'
    pt(5,3), pt(2,3), pt(1,4), pt(1,7), pt(2,8), pt(5,8), kStrokeBreak, pt(5,3), pt(5,9), pt(4,10), pt(2,10), pt(1,9), kStrokeEnd,
    // 0x68 'h'
    pt(1,1), pt(1,8), kStrokeBreak, pt(1,4), pt(2,3), pt(4,3), pt(5,4), pt(5,8), kStrokeEnd,
    // 0x69 'i'
    pt(1,1), kStrokeBreak, pt(1,3), pt(1,8), kStrokeEnd,
    // 0x6A 'j'
    pt(3,1), kStrokeBreak, pt(3,3), pt(3,9), pt(2,10), pt(1,9), kStrokeEnd,
    // 0x6B 'k'
    pt(1,1), pt(1,8), kStrokeBreak, pt(4,3), pt(1,6), pt(4,8), kStrokeEnd,
    // 0x6C 'l'
    pt(1,1), pt(1,7), pt(2,8), kStrokeEnd,
    // 0x6D 'm'
    pt(1,8), pt(1,3), kStrokeBreak, pt(1,4), pt(2,3), pt(3,4), pt(3,8), kStrokeBreak, pt(3,4), pt(4,3), pt(5,4), pt(5,8), kStrokeEnd,
    // 0x6E 'n'
    pt(1,8), pt(1,3), kStrokeBreak, pt(1,4), pt(2,3), pt(4,3), pt(5,4), pt(5,8), kStrokeEnd,
    // 0x6F 'o'
    pt(2,3), pt(4,3), pt(5,4), pt(5,7), pt(4,8), pt(2,8), pt(1,7), pt(1,4), pt(2,3), kStrokeEnd,
    // 0x70 'p'
    pt(1,10), pt(1,3), pt(4,3), pt(5,4), pt(5,7), pt(4,8), pt(1,8), kStrokeEnd,
    // 0x71 'q'
    pt(5,10), pt(5,3), pt(2,3), pt(1,4), pt(1,7), pt(2,8), pt(5,8), kStrokeEnd,
    // 0x72 'r'
    pt(1,8), pt(1,3), kStrokeBreak, pt(1,4), pt(2,3), pt(4,3), pt(5,4), kStrokeEnd,
    // 0x73 's'
    pt(5,3), pt(2,3), pt(1,4), pt(2,5), pt(4,5), pt(5,6), pt(5,7), pt(4,8), pt(1,8), kStrokeEnd,
    // 0x74 't'
    pt(2,1), pt(2,7), pt(3,8), pt(4,8), kStrokeBreak, pt(1,3), pt(4,3), kStrokeEnd,
    // 0x75 'u'
    pt(1,3), pt(1,7), pt(2,8), pt(4,8), pt(5,7), pt(5,3), kStrokeEnd,
    // 0x76 'v'
    pt(1,3), pt(3,8), pt(5,3), kStrokeEnd,
    // 0x77 'w'
    pt(1,3), pt(2,8), pt(3,5), pt(4,8), pt(5,3), kStrokeEnd,
    // 0x78 'x'
    pt(1,3), pt(5,8), kStrokeBreak, pt(5,3), pt(1,8), kStrokeEnd,
    // 0x79 'y'
    pt(1,3), pt(3,8), kStrokeBreak, pt(5,3), pt(2,10), pt(1,10), kStrokeEnd,
    // 0x7A 'z'
    pt(1,3), pt(5,3), pt(1,8), pt(5,8), kStrokeEnd,
    // 0x7B '{'
    pt(4,1), pt(3,1), pt(2,2), pt(2,4), pt(1,5), pt(2,6), pt(2,7), pt(3,8), pt(4,8), kStrokeEnd,
    // 0x7C '|'
    pt(1,1), pt(1,9), kStrokeEnd,
    // 0x7D '}'
    pt(1,1), pt(2,1), pt(3,2), pt(3,4), pt(4,5), pt(3,6), pt(3,7), pt(2,8), pt(1,8), kStrokeEnd,
    // 0x7E '~'
    pt(1,5), pt(2,4), pt(4,6), pt(5,5), kStrokeEnd,
    // index 95: 0x00B0 '°'
    pt(2,1), pt(3,1), pt(4,2), pt(3,3), pt(2,3), pt(1,2), pt(2,1), kStrokeEnd,
};

constexpr uint8_t kStrokeAdvances[96] = {
    4, 3, 5, 7, 6, 7, 7, 3, 4, 4, 6, 6, 3, 5, 3, 5,  // 0x20..0x2F
    6, 5, 6, 6, 6, 6, 6, 6, 6, 6, 3, 3, 6, 6, 6, 6,  // 0x30..0x3F
    7, 6, 6, 6, 6, 6, 6, 6, 6, 4, 6, 6, 6, 7, 6, 6,  // 0x40..0x4F
    6, 6, 6, 6, 6, 6, 6, 7, 6, 6, 6, 4, 5, 4, 6, 6,  // 0x50..0x5F
    4, 6, 6, 6, 6, 6, 5, 6, 6, 3, 5, 5, 3, 7, 6, 6,  // 0x60..0x6F
    6, 6, 5, 6, 5, 6, 6, 7, 6, 6, 6, 5, 3, 5, 6, 5,  // 0x70..0x7E, 0x00B0
};
// clang-format on

struct StrokeTable {
  uint16_t offsets[96]{};
};

consteval StrokeTable build_stroke_offsets() {
  StrokeTable t{};
  size_t pos = 0;
  for (size_t i = 0; i < 96; ++i) {
    t.offsets[i] = static_cast<uint16_t>(pos);
    while (pos < sizeof(kStrokeStream) && kStrokeStream[pos] != kStrokeEnd) {
      ++pos;
    }
    ++pos;
  }
  return t;
}

constexpr StrokeTable kStrokeOffsets = build_stroke_offsets();

int stroke_index(uint32_t cp) {
  if (cp >= 0x20u && cp <= 0x7Eu) return static_cast<int>(cp - 0x20u);
  if (cp == 0x00B0u) return 95;
  return -1;
}

float eval_stroke_sdf(const uint8_t* stream, uint16_t start, float gx,
                      float gy) {
  float min_d2 = 1e18f;
  size_t i = start;
  while (stream[i] != kStrokeEnd) {
    if (stream[i] == kStrokeBreak) {
      ++i;
      continue;
    }
    const uint8_t first = stream[i++];
    float px0 = static_cast<float>(first >> 4);
    float py0 = static_cast<float>(first & 0x0Fu);
    if (stream[i] == kStrokeBreak || stream[i] == kStrokeEnd) {
      const float dx = gx - px0;
      const float dy = gy - py0;
      min_d2 = std::min(min_d2, dx * dx + dy * dy);
      continue;
    }
    while (stream[i] != kStrokeBreak && stream[i] != kStrokeEnd) {
      const uint8_t next = stream[i++];
      const float px1 = static_cast<float>(next >> 4);
      const float py1 = static_cast<float>(next & 0x0Fu);
      min_d2 = std::min(min_d2, sd_segment_sq(gx, gy, px0, py0, px1, py1));
      px0 = px1;
      py0 = py1;
    }
  }
  return std::sqrt(min_d2);
}

}  // namespace

// ---------------------------------------------------------------------------
// BitmapFont
// ---------------------------------------------------------------------------

BitmapFont::BitmapFont(font::Font* font) { set_font(font); }

void BitmapFont::set_font(font::Font* font) {
  font_ = font;
#ifdef ELEMENTS_HAS_FONT
  if (font != nullptr) {
    baseline_ = font->get_baseline();
    height_ = font->get_height();
    descender_ = font->get_descender();
    bpp_ = static_cast<uint8_t>(std::clamp(font->get_bpp(), 1, 8));
  } else {
    baseline_ = 0;
    height_ = 0;
    descender_ = 0;
    bpp_ = 1;
  }
#else
  baseline_ = 0;
  height_ = 0;
  descender_ = 0;
  bpp_ = 1;
#endif
}

TextMetrics BitmapFont::measure(std::string_view text,
                                const TextStyle& style) const {
  TextMetrics m{};
#ifdef ELEMENTS_HAS_FONT
  if (font_ == nullptr) return m;
  m.height = static_cast<float>(height_);
  m.ascent = static_cast<float>(baseline_);
  m.descent = static_cast<float>(descender_);
  if (text.empty()) return m;

  float min_x = 0.0f;
  bool has_char = false;
  float pen_x = 0.0f;
  const float safe_spacing = finite_or(style.letter_spacing, 0.0f);

  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const font::Glyph* glyph = font_->find_glyph(cp);
    if (glyph == nullptr) {
      if (!font_->get_glyphs().empty()) {
        if (has_char) pen_x += safe_spacing;
        if (!has_char) {
          min_x = pen_x;
          has_char = true;
        } else {
          min_x = std::min(min_x, pen_x);
        }
        pen_x += static_cast<float>(font_->get_glyphs()[0].advance);
      }
      continue;
    }
    if (has_char) pen_x += safe_spacing;
    const float gx = pen_x + static_cast<float>(glyph->offset_x);
    if (!has_char) {
      min_x = gx;
      has_char = true;
    } else {
      min_x = std::min(min_x, gx);
    }
    pen_x += static_cast<float>(glyph->advance);
  }

  m.x_offset = min_x;
  m.width = std::max(0.0f, pen_x - min_x);
#else
  (void)text;
  (void)style;
#endif
  return m;
}

void BitmapFont::draw(Canvas& canvas, float x, float y, std::string_view text,
                      const TextStyle& style) const {
  draw_measured(canvas, x, y, text, style, measure(text, style));
}

void BitmapFont::draw_measured(Canvas& canvas, float x, float y,
                               std::string_view text, const TextStyle& style,
                               const TextMetrics& metrics) const {
#ifdef ELEMENTS_HAS_FONT
  if (font_ == nullptr || text.empty() || canvas.is_empty() ||
      style.fill.is_invisible()) {
    return;
  }

  const PreparedPaint pp =
      PreparedPaint::prepare(style.fill, canvas.origin().x, canvas.origin().y);
  if (pp.is_invisible) return;

  const float surf_y = y + canvas.origin().y;
  const uint8_t bpp_max = static_cast<uint8_t>((1u << bpp_) - 1u);
  const float inv_bpp_max =
      bpp_max > 0 ? 1.0f / static_cast<float>(bpp_max) : 1.0f;
  const Rect<int> clip = canvas.clip_rect();
  if (clip.empty() || !std::isfinite(x) || !std::isfinite(y) ||
      !std::isfinite(metrics.x_offset) || !std::isfinite(canvas.origin().x) ||
      !std::isfinite(canvas.origin().y)) {
    return;
  }
  const float safe_spacing = finite_or(style.letter_spacing, 0.0f);

  float pen_x = x + canvas.origin().x - metrics.x_offset;
  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const font::Glyph* glyph = font_->find_glyph(cp);
    if (glyph == nullptr) {
      if (!font_->get_glyphs().empty()) {
        const int gw = font_->get_glyphs()[0].advance;
        if (pen_x < static_cast<float>(clip.x2()) &&
            pen_x + static_cast<float>(gw) > static_cast<float>(clip.x) &&
            surf_y < static_cast<float>(clip.y2()) &&
            surf_y + static_cast<float>(height_) > static_cast<float>(clip.y)) {
          draw_missing_glyph_box(canvas, pen_x - canvas.origin().x, y,
                                 static_cast<float>(gw),
                                 static_cast<float>(height_), style);
        }
        pen_x += static_cast<float>(gw) + safe_spacing;
      }
      continue;
    }

    const float gx_start = pen_x + static_cast<float>(glyph->offset_x);
    const float gy_start = surf_y + static_cast<float>(glyph->offset_y);
    const float min_gx = static_cast<float>(clip.x - glyph->width - 1);
    const float max_gx = static_cast<float>(clip.x2() + 1);
    const float min_gy = static_cast<float>(clip.y - glyph->height - 1);
    const float max_gy = static_cast<float>(clip.y2() + 1);
    if (!std::isfinite(gx_start) || !std::isfinite(gy_start) ||
        gx_start < min_gx || gx_start > max_gx || gy_start < min_gy ||
        gy_start > max_gy) {
      pen_x += static_cast<float>(glyph->advance) + safe_spacing;
      continue;
    }

    const int ix0 = static_cast<int>(std::floor(gx_start));
    const float fx = gx_start - static_cast<float>(ix0);
    const bool subpixel_x = fx > 1e-3f && fx < 1.0f - 1e-3f;
    const int x_shift = fx >= 1.0f - 1e-3f ? 1 : 0;

    const int iy0 = static_cast<int>(std::floor(gy_start));
    const float fy = gy_start - static_cast<float>(iy0);
    const bool subpixel_y = fy > 1e-3f && fy < 1.0f - 1e-3f;
    const int y_shift = fy >= 1.0f - 1e-3f ? 1 : 0;

    const uint8_t* data = glyph->data;
    uint8_t bitmask = 0;
    uint8_t pixel_data = 0;

    for (int gy = 0; gy < glyph->height; ++gy) {
      const int sy = iy0 + gy;
      const bool row_vis =
          subpixel_y ? (sy >= clip.y - 1 && sy < clip.y2())
                     : (sy + y_shift >= clip.y && sy + y_shift < clip.y2());
      for (int gx = 0; gx < glyph->width; ++gx) {
        uint8_t pixel = 0;
        for (uint8_t bit = 0; bit < bpp_; ++bit) {
          if (bitmask == 0) {
            pixel_data = progmem_read_byte(data++);
            bitmask = 0x80;
          }
          pixel = static_cast<uint8_t>((pixel << 1) |
                                       ((pixel_data & bitmask) != 0 ? 1u : 0u));
          bitmask >>= 1;
        }
        if (!row_vis || pixel == 0) continue;
        const bool col_vis =
            subpixel_x ? (ix0 + gx >= clip.x - 1 && ix0 + gx < clip.x2())
                       : (ix0 + gx + x_shift >= clip.x &&
                          ix0 + gx + x_shift < clip.x2());
        if (!col_vis) continue;
        const float cov = static_cast<float>(pixel) * inv_bpp_max;
        if (subpixel_x && subpixel_y) {
          const float wx0 = 1.0f - fx;
          const float wy0 = 1.0f - fy;
          canvas.blend_surface_paint(ix0 + gx, sy, pp, cov * wx0 * wy0);
          canvas.blend_surface_paint(ix0 + gx + 1, sy, pp, cov * fx * wy0);
          canvas.blend_surface_paint(ix0 + gx, sy + 1, pp, cov * wx0 * fy);
          canvas.blend_surface_paint(ix0 + gx + 1, sy + 1, pp, cov * fx * fy);
        } else if (subpixel_x) {
          canvas.blend_surface_paint(ix0 + gx, sy + y_shift, pp,
                                     cov * (1.0f - fx));
          canvas.blend_surface_paint(ix0 + gx + 1, sy + y_shift, pp, cov * fx);
        } else if (subpixel_y) {
          canvas.blend_surface_paint(ix0 + gx + x_shift, sy, pp,
                                     cov * (1.0f - fy));
          canvas.blend_surface_paint(ix0 + gx + x_shift, sy + 1, pp, cov * fy);
        } else {
          canvas.blend_surface_paint(ix0 + gx + x_shift, sy + y_shift, pp, cov);
        }
      }
    }

    pen_x += static_cast<float>(glyph->advance) + safe_spacing;
  }
#else
  (void)canvas;
  (void)x;
  (void)y;
  (void)text;
  (void)style;
  (void)metrics;
#endif
}

// ---------------------------------------------------------------------------
// SdfFont
// ---------------------------------------------------------------------------

const SdfGlyph* SdfFont::find_glyph(uint32_t code_point) const {
  if (glyphs_ == nullptr || glyph_count_ == 0) return nullptr;
  size_t lo = 0;
  size_t hi = glyph_count_;
  while (lo < hi) {
    const size_t mid = lo + (hi - lo) / 2u;
    const uint32_t mid_cp = glyphs_[mid].code_point;
    if (mid_cp < code_point) {
      lo = mid + 1u;
    } else if (mid_cp > code_point) {
      hi = mid;
    } else {
      return &glyphs_[mid];
    }
  }
  return nullptr;
}

TextMetrics SdfFont::measure(std::string_view text,
                             const TextStyle& style) const {
  const float safe_size = positive_finite(style.size, 0.0f);
  const float safe_spacing = finite_or(style.letter_spacing, 0.0f);
  const float target_size = safe_size > 0.0f ? safe_size : atlas_size_;
  const float scale = atlas_size_ > 0.0f ? target_size / atlas_size_ : 1.0f;

  TextMetrics m{};
  m.ascent = ascent_ * scale;
  m.descent = descent_ * scale;
  m.height = line_height_ * scale;
  if (text.empty() || glyphs_ == nullptr || glyph_count_ == 0) return m;

  float pen_x = 0.0f;
  int glyph_count = 0;
  const float fallback_adv = static_cast<float>(glyphs_[0].advance_q6) / 64.0f;

  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const SdfGlyph* g = find_glyph(cp);
    const float adv_atlas =
        g != nullptr ? static_cast<float>(g->advance_q6) / 64.0f : fallback_adv;
    pen_x += adv_atlas * scale;
    glyph_count++;
  }

  m.width = apply_letter_spacing(pen_x, glyph_count, safe_spacing);
  return m;
}

void SdfFont::draw(Canvas& canvas, float x, float y, std::string_view text,
                   const TextStyle& style) const {
  if (glyphs_ == nullptr || glyph_count_ == 0 || data_ == nullptr ||
      text.empty() || canvas.is_empty() || canvas.clip_rect().empty() ||
      !std::isfinite(x) || !std::isfinite(y) ||
      !std::isfinite(canvas.origin().x) || !std::isfinite(canvas.origin().y)) {
    return;
  }

  const PreparedTextEffects fx =
      PreparedTextEffects::prepare(style, canvas.origin().x, canvas.origin().y);
  if (!fx.any_visible()) return;

  const float safe_size = positive_finite(style.size, 0.0f);
  const float safe_weight = finite_or(style.weight, 0.0f);
  const float safe_spacing = finite_or(style.letter_spacing, 0.0f);
  const float target_size = safe_size > 0.0f ? safe_size : atlas_size_;
  const float scale = atlas_size_ > 0.0f ? target_size / atlas_size_ : 1.0f;
  const float aa_px =
      std::clamp(0.35f + (target_size - 10.0f) * 0.025f, 0.35f, 0.75f);
  // Compensate for light-on-dark linear-light gamma thickening at small sizes
  // (<= 14px) where RGSS fringes inflate perceived stem width.
  const float small_t = std::clamp((14.0f - target_size) / 6.0f, 0.0f, 1.0f);
  const float weight_px = safe_weight - 0.08f * small_t;
  const float edge_pad = 0.5f;

  const float surf_y = y + canvas.origin().y;
  const float raw_baseline = surf_y + ascent_ * scale;
  if (!std::isfinite(raw_baseline)) return;
  const float y_frac = surf_y - std::floor(surf_y);
  const bool snap_y =
      target_size <= 16.0f && (y_frac < 1e-3f || y_frac > 1.0f - 1e-3f);
  const float baseline_y = snap_y ? std::round(raw_baseline) : raw_baseline;
  const float fallback_adv =
      (static_cast<float>(glyphs_[0].advance_q6) / 64.0f) * scale;

  float pen_x = x + canvas.origin().x;
  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const SdfGlyph* g = find_glyph(cp);
    if (g == nullptr) {
      draw_missing_glyph_box(canvas, pen_x - canvas.origin().x,
                             baseline_y - canvas.origin().y - ascent_ * scale,
                             fallback_adv, line_height_ * scale, style);
      pen_x += fallback_adv + safe_spacing;
      continue;
    }

    const float adv_px = (static_cast<float>(g->advance_q6) / 64.0f) * scale;
    if (g->width > 0 && g->height > 0) {
      const float gx0 = pen_x + static_cast<float>(g->bearing_x) * scale;
      const float gy0 = baseline_y - static_cast<float>(g->bearing_y) * scale;
      draw_sdf_bitmap_prepared(canvas, data_ + g->data_offset, g->width,
                               g->height, gx0, gy0, scale, spread_, weight_px,
                               aa_px, edge_pad, fx);
    }

    pen_x += adv_px + safe_spacing;
  }
}

void draw_sdf_bitmap(Canvas& canvas, const uint8_t* bitmap, int width,
                     int height, const Rect<float>& dst, float spread,
                     const TextStyle& style, float content_size) {
  if (bitmap == nullptr || width <= 0 || height <= 0 || !std::isfinite(dst.x) ||
      !std::isfinite(dst.y) || !std::isfinite(dst.w) || !std::isfinite(dst.h) ||
      dst.empty() || !std::isfinite(spread) || !(spread > 0.0f) ||
      canvas.is_empty()) {
    return;
  }

  const PreparedTextEffects fx =
      PreparedTextEffects::prepare(style, canvas.origin().x, canvas.origin().y);
  if (!fx.any_visible()) return;

  const float scale = (std::isfinite(content_size) && content_size > 0.0f)
                          ? std::min(dst.w, dst.h) / content_size
                          : std::min(dst.w / static_cast<float>(width),
                                     dst.h / static_cast<float>(height));
  if (!(scale > 0.0f) || !std::isfinite(scale)) return;

  const float target_size = std::min(dst.w, dst.h);
  const float aa_px =
      std::clamp(0.35f + (target_size - 10.0f) * 0.025f, 0.35f, 0.75f);
  const float edge_pad = std::max(0.5f, fx.max_pad(aa_px));
  const float weight_px = std::isfinite(style.weight) ? style.weight : 0.0f;

  // Clip against expanded destination bounds so glow/outline extend smoothly
  // without leaking past an outer clip.
  const float gw_px = static_cast<float>(width) * scale;
  const float gh_px = static_cast<float>(height) * scale;
  const float gx0 = canvas.origin().x + dst.x + 0.5f * (dst.w - gw_px);
  const float gy0 = canvas.origin().y + dst.y + 0.5f * (dst.h - gh_px);
  draw_sdf_bitmap_prepared(canvas, bitmap, width, height, gx0, gy0, scale,
                           spread, weight_px, aa_px, edge_pad, fx);
}

// ---------------------------------------------------------------------------
// StrokeFont
// ---------------------------------------------------------------------------

const StrokeFont& StrokeFont::instance() {
  static const StrokeFont font;
  return font;
}

TextMetrics StrokeFont::measure(std::string_view text,
                                const TextStyle& style) const {
  const float safe_size = positive_finite(style.size, 0.0f);
  const float safe_spacing = finite_or(style.letter_spacing, 0.0f);
  const float target_size = safe_size > 0.0f ? safe_size : kStrokeDefaultSize;
  const float scale = target_size / kStrokeEmUnits;

  TextMetrics m{};
  m.ascent = kStrokeAscentUnits * scale;
  m.descent = kStrokeDescentUnits * scale;
  m.height = kStrokeEmUnits * scale;
  if (text.empty()) return m;

  float pen_x = 0.0f;
  int glyph_count = 0;
  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const int idx = stroke_index(cp);
    const float adv_u =
        idx >= 0 ? static_cast<float>(kStrokeAdvances[idx]) : 6.0f;
    pen_x += adv_u * scale;
    glyph_count++;
  }

  m.width = apply_letter_spacing(pen_x, glyph_count, safe_spacing);
  return m;
}

void StrokeFont::draw(Canvas& canvas, float x, float y, std::string_view text,
                      const TextStyle& style) const {
  const Rect<int> clip = canvas.clip_rect();
  if (text.empty() || canvas.is_empty() || clip.empty() || !std::isfinite(x) ||
      !std::isfinite(y) || !std::isfinite(canvas.origin().x) ||
      !std::isfinite(canvas.origin().y)) {
    return;
  }

  const PreparedTextEffects fx =
      PreparedTextEffects::prepare(style, canvas.origin().x, canvas.origin().y);
  if (!fx.any_visible()) return;

  const float safe_size = positive_finite(style.size, 0.0f);
  const float safe_weight = finite_or(style.weight, 0.0f);
  const float safe_spacing = finite_or(style.letter_spacing, 0.0f);
  const float target_size = safe_size > 0.0f ? safe_size : kStrokeDefaultSize;
  const float scale = target_size / kStrokeEmUnits;
  const float inv_scale = 1.0f / scale;
  const float stroke_half_w =
      std::max(0.32f, 0.06f * target_size) + safe_weight;
  const float aa_px =
      std::clamp(0.35f + (target_size - 10.0f) * 0.025f, 0.35f, 0.75f);
  const float pad = stroke_half_w + fx.max_pad(aa_px) + 0.5f;

  const float raw_top = y + canvas.origin().y;
  if (!std::isfinite(raw_top) || !std::isfinite(pad)) return;
  const float y_frac = raw_top - std::floor(raw_top);
  const bool snap_y =
      target_size <= 16.0f && (y_frac < 1e-3f || y_frac > 1.0f - 1e-3f);
  const float top_y = snap_y ? std::round(raw_top) : raw_top;

  float pen_x = x + canvas.origin().x;
  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const int idx = stroke_index(cp);
    if (idx < 0) {
      draw_missing_glyph_box(canvas, pen_x - canvas.origin().x,
                             top_y - canvas.origin().y, 5.0f * scale,
                             kStrokeEmUnits * scale, style);
      pen_x += 6.0f * scale + safe_spacing;
      continue;
    }

    const float adv_px = static_cast<float>(kStrokeAdvances[idx]) * scale;
    const uint16_t start = kStrokeOffsets.offsets[idx];
    if (kStrokeStream[start] != kStrokeEnd && std::isfinite(pen_x)) {
      const int sx0 = clamp_floor_int(pen_x - pad, clip.x, clip.x2());
      const int sx1 = clamp_ceil_int(pen_x + adv_px + pad, clip.x, clip.x2());
      const int sy0 = clamp_floor_int(top_y - pad, clip.y, clip.y2());
      const int sy1 = clamp_ceil_int(top_y + kStrokeEmUnits * scale + pad,
                                     clip.y, clip.y2());

      for (int sy = sy0; sy < sy1; ++sy) {
        const float gy = (static_cast<float>(sy) + 0.5f - top_y) * inv_scale;
        for (int sx = sx0; sx < sx1; ++sx) {
          const float gx = (static_cast<float>(sx) + 0.5f - pen_x) * inv_scale;
          const float d_u = eval_stroke_sdf(kStrokeStream, start, gx, gy);
          const float d_px = d_u * scale - stroke_half_w;
          CoverageTriple cov{};
          accumulate_cov(cov, d_px, aa_px, fx);
          composite_cov(canvas, sx, sy, cov, fx);
        }
      }
    }

    pen_x += adv_px + safe_spacing;
  }
}

namespace {

size_t utf8_char_end(std::string_view sv, size_t pos) {
  if (pos >= sv.size()) return sv.size();
  const uint8_t b0 = static_cast<uint8_t>(sv[pos]);
  size_t len = 1;
  if ((b0 & 0xE0u) == 0xC0u) {
    len = 2;
  } else if ((b0 & 0xF0u) == 0xE0u) {
    len = 3;
  } else if ((b0 & 0xF8u) == 0xF0u) {
    len = 4;
  }
  return std::min(sv.size(), pos + len);
}

void pop_utf8_char(std::string& s) {
  while (!s.empty()) {
    const uint8_t b = static_cast<uint8_t>(s.back());
    s.pop_back();
    if ((b & 0xC0u) != 0x80u) break;
  }
}

void trim_trailing_spaces(std::string& s) {
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
    s.pop_back();
  }
}

bool is_space_byte(char c) { return c == ' ' || c == '\t'; }

void append_char_wrapped(std::string_view sv, const TextFont& font,
                         const TextStyle& style, float max_width, int line_cap,
                         std::vector<TextLine>& out,
                         std::string_view* trailing_out = nullptr) {
  size_t pos = 0;
  while (pos < sv.size()) {
    if (line_cap > 0 && static_cast<int>(out.size()) >= line_cap) return;
    size_t line_end = utf8_char_end(sv, pos);
    while (line_end < sv.size()) {
      const size_t next_end = utf8_char_end(sv, line_end);
      if (font.measure(sv.substr(pos, next_end - pos), style).width >
          max_width) {
        break;
      }
      line_end = next_end;
    }
    const std::string_view piece = sv.substr(pos, line_end - pos);
    pos = line_end;
    if (pos == sv.size() && trailing_out != nullptr) {
      *trailing_out = piece;
      return;
    }
    const TextMetrics m = font.measure(piece, style);
    out.push_back(TextLine{std::string(piece), m});
  }
}

void wrap_paragraph_word(std::string_view para, const TextFont& font,
                         const TextStyle& style, float max_width, int line_cap,
                         std::vector<TextLine>& out) {
  const size_t start_count = out.size();
  size_t cur_start = 0;
  size_t cur_end = 0;
  size_t i = 0;
  while (i < para.size()) {
    if (line_cap > 0 && static_cast<int>(out.size()) >= line_cap) return;
    const size_t ws_start = i;
    while (i < para.size() && is_space_byte(para[i])) ++i;
    if (i >= para.size()) {
      if (cur_start == cur_end && out.size() == start_count) {
        out.push_back(TextLine{std::string(), font.measure("", style)});
      }
      break;
    }
    const size_t word_start = i;
    while (i < para.size() && !is_space_byte(para[i])) ++i;

    if (cur_start == cur_end) {
      const size_t full_start = (ws_start == 0) ? 0 : word_start;
      const std::string_view initial = para.substr(full_start, i - full_start);
      if (font.measure(initial, style).width <= max_width) {
        cur_start = full_start;
        cur_end = i;
      } else {
        std::string_view trailing;
        append_char_wrapped(initial, font, style, max_width, line_cap, out,
                            &trailing);
        if (!trailing.empty()) {
          cur_start = static_cast<size_t>(trailing.data() - para.data());
          cur_end = cur_start + trailing.size();
        }
      }
      continue;
    }

    const std::string_view candidate = para.substr(cur_start, i - cur_start);
    if (font.measure(candidate, style).width <= max_width) {
      cur_end = i;
    } else {
      const std::string_view cur = para.substr(cur_start, cur_end - cur_start);
      out.push_back(TextLine{std::string(cur), font.measure(cur, style)});
      cur_start = 0;
      cur_end = 0;
      i = word_start;
    }
  }
  if (cur_start < cur_end &&
      (line_cap <= 0 || static_cast<int>(out.size()) < line_cap)) {
    const std::string_view cur = para.substr(cur_start, cur_end - cur_start);
    out.push_back(TextLine{std::string(cur), font.measure(cur, style)});
  }
}

float line_height_for(const TextMetrics& m, const TextMetrics& base_m) {
  return m.height > 0.0f ? m.height : base_m.height;
}

}  // namespace

TextMetrics measure_layout(std::string_view text, const TextFont& font,
                           const TextStyle& style, const TextLayout& layout,
                           std::vector<TextLine>* lines_out) {
  const TextMetrics base_m = font.measure("", style);
  std::vector<TextLine> local_lines;
  std::vector<TextLine>& lines =
      lines_out != nullptr ? *lines_out : local_lines;
  lines.clear();

  if (text.empty()) {
    return base_m;
  }

  const float max_w =
      (std::isfinite(layout.max_width) && layout.max_width > 0.0f)
          ? layout.max_width
          : 0.0f;
  const int max_lines = layout.max_lines > 0 ? layout.max_lines : 0;
  // Build at most `max_lines + 1` lines so we detect overflow without useless
  // work on long paragraphs.
  const int line_cap =
      max_lines > 0
          ? (max_lines == std::numeric_limits<int>::max() ? max_lines
                                                          : max_lines + 1)
          : 0;

  size_t pos = 0;
  while (pos <= text.size()) {
    if (line_cap > 0 && static_cast<int>(lines.size()) >= line_cap) break;
    const size_t nl = text.find('\n', pos);
    std::string_view para = nl == std::string_view::npos
                                ? text.substr(pos)
                                : text.substr(pos, nl - pos);
    if (!para.empty() && para.back() == '\r') para.remove_suffix(1);

    if (para.empty()) {
      lines.push_back(TextLine{std::string(), base_m});
    } else if (layout.wrap == WrapMode::NONE || max_w <= 0.0f) {
      lines.push_back(TextLine{std::string(para), font.measure(para, style)});
    } else if (layout.wrap == WrapMode::CHAR) {
      append_char_wrapped(para, font, style, max_w, line_cap, lines);
    } else {
      wrap_paragraph_word(para, font, style, max_w, line_cap, lines);
    }

    if (nl == std::string_view::npos) break;
    pos = nl + 1;
  }

  if (max_lines > 0 && static_cast<int>(lines.size()) > max_lines) {
    lines.resize(static_cast<size_t>(max_lines));
    if (layout.ellipsis && !lines.empty()) {
      static constexpr std::string_view kEllipsis = "...";
      std::string cand = std::move(lines.back().text);
      trim_trailing_spaces(cand);
      cand.reserve(cand.size() + kEllipsis.size());
      if (max_w > 0.0f) {
        while (!cand.empty()) {
          const size_t base_len = cand.size();
          cand.append(kEllipsis);
          const bool fits = font.measure(cand, style).width <= max_w;
          cand.resize(base_len);
          if (fits) break;
          pop_utf8_char(cand);
          trim_trailing_spaces(cand);
        }
      }
      cand.append(kEllipsis);
      lines.back().metrics = font.measure(cand, style);
      lines.back().text = std::move(cand);
    }
  }

  TextMetrics total{};
  if (lines.empty()) return base_m;

  const float spacing =
      std::isfinite(layout.line_spacing) ? layout.line_spacing : 0.0f;
  float total_h = 0.0f;
  float max_line_w = 0.0f;
  for (size_t i = 0; i < lines.size(); ++i) {
    max_line_w = std::max(max_line_w, lines[i].metrics.width);
    total_h += line_height_for(lines[i].metrics, base_m);
    if (i + 1 < lines.size()) total_h += spacing;
  }
  total.width = max_line_w;
  total.height = std::max(0.0f, total_h);
  total.ascent = lines.front().metrics.ascent;
  total.descent = lines.back().metrics.descent;
  total.x_offset = lines.front().metrics.x_offset;
  return total;
}

void draw_layout(Canvas& canvas, float x, float y, std::string_view text,
                 const TextFont& font, const TextStyle& style,
                 const TextLayout& layout,
                 const TextMetrics* premeasured_bounds,
                 const std::vector<TextLine>* premeasured_lines) {
  if (canvas.is_empty() || text.empty()) return;

  std::vector<TextLine> owned_lines;
  const std::vector<TextLine>* lines_ptr = premeasured_lines;
  TextMetrics total{};
  if (premeasured_bounds != nullptr && premeasured_lines != nullptr) {
    total = *premeasured_bounds;
  } else {
    total = measure_layout(text, font, style, layout, &owned_lines);
    lines_ptr = &owned_lines;
  }
  const std::vector<TextLine>& lines = *lines_ptr;
  if (lines.empty()) return;

  const float weight_pad = std::max(0.0f, style.weight);
  const float outline_pad = std::max(0.0f, style.outline_width);
  const float glow_pad =
      style.glow_alpha > 0.0f ? std::max(0.0f, style.glow_radius) : 0.0f;
  const float pad = weight_pad + std::max(outline_pad, glow_pad) + 1.0f;
  if (!canvas.is_visible(Rect<float>{x - pad, y - pad, total.width + 2.0f * pad,
                                     total.height + 2.0f * pad})) {
    return;
  }

  if (style.background.has_value()) {
    canvas.fill_rect(Rect<float>{x, y, total.width, total.height},
                     *style.background);
  }
  if (style.fill.is_invisible() && !(style.outline_width > 0.0f) &&
      !(style.glow_alpha > 0.0f && style.glow_radius > 0.0f)) {
    return;
  }

  TextStyle resolved = style;
  const Rect<float> block_bounds{x, y, total.width, total.height};
  if (resolved.fill.scheme != nullptr &&
      resolved.fill.gradient_bounds.empty()) {
    resolved.fill.gradient_bounds = block_bounds;
  }
  if (resolved.outline_paint.scheme != nullptr &&
      resolved.outline_paint.gradient_bounds.empty()) {
    resolved.outline_paint.gradient_bounds = block_bounds;
  }

  const Align h_align = layout.align & Align::HORIZONTAL_MASK;
  const TextMetrics base_m = font.measure("", resolved);
  const float spacing =
      std::isfinite(layout.line_spacing) ? layout.line_spacing : 0.0f;

  float cur_y = y;
  for (size_t i = 0; i < lines.size(); ++i) {
    const TextLine& line = lines[i];
    if (!line.text.empty()) {
      float lx = x;
      if (h_align == Align::CENTER_HORIZONTAL) {
        lx += 0.5f * (total.width - line.metrics.width);
      } else if (h_align == Align::RIGHT) {
        lx += total.width - line.metrics.width;
      }
      font.draw_measured(canvas, lx, cur_y, line.text, resolved, line.metrics);
    }
    cur_y += line_height_for(line.metrics, base_m) + spacing;
  }
}

}  // namespace esphome::elements
