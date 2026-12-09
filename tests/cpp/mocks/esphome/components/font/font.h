#pragma once

#include <cstdint>
#include <vector>

namespace esphome::font {

class Glyph {
 public:
  Glyph(uint32_t code_point, const uint8_t* data, int advance, int offset_x,
        int offset_y, int width, int height)
      : code_point(code_point),
        data(data),
        advance(advance),
        offset_x(offset_x),
        offset_y(offset_y),
        width(width),
        height(height) {}

  bool is_less_or_equal(uint32_t other) const {
    return this->code_point <= other;
  }

  uint32_t code_point;
  const uint8_t* data;
  int advance;
  int offset_x;
  int offset_y;
  int width;
  int height;
};

class Font {
 public:
  Font(const Glyph* data, int data_nr, int baseline, int height, int descender,
       int xheight = 0, int capheight = 0, uint8_t bpp = 1)
      : glyphs_(data, data + data_nr),
        baseline_(baseline),
        height_(height),
        descender_(descender),
        xheight_(xheight),
        capheight_(capheight),
        bpp_(bpp) {}

  const Glyph* find_glyph(uint32_t codepoint) const {
    if (glyphs_.empty()) return nullptr;
    int lo = 0;
    int hi = static_cast<int>(glyphs_.size()) - 1;
    while (lo != hi) {
      int mid = (lo + hi + 1) / 2;
      if (glyphs_[mid].is_less_or_equal(codepoint)) {
        lo = mid;
      } else {
        hi = mid - 1;
      }
    }
    const Glyph* result = &glyphs_[lo];
    return result->code_point == codepoint ? result : nullptr;
  }

  int get_baseline() { return baseline_; }
  int get_height() { return height_; }
  int get_ascender() { return baseline_; }
  int get_descender() { return descender_; }
  int get_xheight() { return xheight_; }
  int get_capheight() { return capheight_; }
  int get_bpp() { return bpp_; }

  const std::vector<Glyph>& get_glyphs() const { return glyphs_; }

 protected:
  std::vector<Glyph> glyphs_;
  int baseline_;
  int height_;
  int descender_;
  int xheight_;
  int capheight_;
  uint8_t bpp_;
};

}  // namespace esphome::font
