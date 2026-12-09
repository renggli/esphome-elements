#include "font.h"

#include <algorithm>
#include <cmath>

#include "canvas.h"
#if __has_include("esphome/components/font/font.h")
#define ELEMENTS_HAS_FONT 1
#include "esphome/components/font/font.h"
#include "esphome/core/helpers.h"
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

}  // namespace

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

  int min_x = 0;
  bool has_char = false;
  int pen_x = 0;
  int glyph_count = 0;

  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const font::Glyph* glyph = font_->find_glyph(cp);
    if (glyph == nullptr) {
      if (!font_->get_glyphs().empty()) {
        pen_x += font_->get_glyphs()[0].advance;
        glyph_count++;
      }
      continue;
    }
    if (!has_char) {
      min_x = glyph->offset_x;
      has_char = true;
    } else {
      min_x = std::min(min_x, pen_x + glyph->offset_x);
    }
    pen_x += glyph->advance;
    glyph_count++;
  }

  const float spacing =
      glyph_count > 1
          ? style.letter_spacing * static_cast<float>(glyph_count - 1)
          : 0.0f;
  m.x_offset = static_cast<float>(min_x);
  m.width = std::max(0.0f, static_cast<float>(pen_x - min_x) + spacing);
#else
  (void)text;
  (void)style;
#endif
  return m;
}

void BitmapFont::draw(Canvas& canvas, float x, float y, std::string_view text,
                      const TextStyle& style) const {
#ifdef ELEMENTS_HAS_FONT
  if (font_ == nullptr || text.empty() || canvas.is_empty() ||
      style.fill.is_invisible()) {
    return;
  }

  const TextMetrics metrics = measure(text, style);
  const PreparedPaint pp =
      PreparedPaint::prepare(style.fill, canvas.origin().x, canvas.origin().y);
  if (pp.is_invisible) return;

  const int base_sy = static_cast<int>(std::lround(y + canvas.origin().y));
  const uint8_t bpp_max = static_cast<uint8_t>((1u << bpp_) - 1u);
  const float inv_bpp_max =
      bpp_max > 0 ? 1.0f / static_cast<float>(bpp_max) : 1.0f;
  const Rect<int> clip = canvas.clip_rect();

  float pen_x = x + canvas.origin().x - metrics.x_offset;
  std::string_view cursor = text;
  while (!cursor.empty()) {
    const uint32_t cp = decode_utf8(cursor);
    const font::Glyph* glyph = font_->find_glyph(cp);
    if (glyph == nullptr) {
      if (!font_->get_glyphs().empty()) {
        const int gw = font_->get_glyphs()[0].advance;
        const float lx = pen_x - canvas.origin().x;
        const float ly = static_cast<float>(base_sy) - canvas.origin().y;
        const float h = static_cast<float>(height_);
        const float cx = lx + 0.5f * gw;
        const float cy = ly + 0.5f * h;
        const float hx = std::max(0.0f, 0.5f * gw - 0.5f);
        const float hy = std::max(0.0f, 0.5f * h - 0.5f);
        canvas.stroke_sdf(
            Rect<float>{lx, ly, static_cast<float>(gw), h},
            [cx, cy, hx, hy](float px, float py) {
              return sd_box(px, py, cx, cy, hx, hy);
            },
            Stroke(1.0f), style.fill);
        pen_x += static_cast<float>(gw) + style.letter_spacing;
      }
      continue;
    }

    const float gx_start = pen_x + static_cast<float>(glyph->offset_x);
    const int ix0 = static_cast<int>(std::floor(gx_start));
    const float fx = gx_start - static_cast<float>(ix0);
    const bool subpixel_x = fx > 1e-3f && fx < 1.0f - 1e-3f;
    const int x_shift = fx >= 1.0f - 1e-3f ? 1 : 0;

    const int gy0 = base_sy + glyph->offset_y;
    const uint8_t* data = glyph->data;
    uint8_t bitmask = 0;
    uint8_t pixel_data = 0;

    for (int gy = 0; gy < glyph->height; ++gy) {
      const int sy = gy0 + gy;
      const bool row_visible = sy >= clip.y && sy < clip.y2();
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
        if (!row_visible || pixel == 0) continue;
        const float cov = static_cast<float>(pixel) * inv_bpp_max;
        if (subpixel_x) {
          canvas.blend_surface_paint(ix0 + gx, sy, pp, cov * (1.0f - fx));
          canvas.blend_surface_paint(ix0 + gx + 1, sy, pp, cov * fx);
        } else {
          canvas.blend_surface_paint(ix0 + gx + x_shift, sy, pp, cov);
        }
      }
    }

    pen_x += static_cast<float>(glyph->advance) + style.letter_spacing;
  }
#else
  (void)canvas;
  (void)x;
  (void)y;
  (void)text;
  (void)style;
#endif
}

}  // namespace esphome::elements
