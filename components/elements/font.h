#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "color.h"

namespace esphome::font {
class Font;
}  // namespace esphome::font

namespace esphome::elements {

class Canvas;

/// Measured bounding metrics for a string rendered with a `TextFont`.
struct TextMetrics {
  float width = 0.0f;
  float height = 0.0f;
  float ascent = 0.0f;
  float descent = 0.0f;
  float x_offset = 0.0f;
};

/// Styling options passed to `Canvas::draw_text` and `TextFont::draw`.
struct TextStyle {
  Paint fill = Color::WHITE;
  std::optional<Color> background{};
  Paint outline_paint = Color::BLACK;
  float outline_width = 0.0f;
  Color glow_color = Color::BLACK;
  float glow_radius = 0.0f;
  float glow_alpha = 0.0f;
  float size = 0.0f;  ///< Target height in pixels (0 uses native font size).
  float weight = 0.0f;
  float letter_spacing = 0.0f;
};

/// Line wrapping mode for multi-line text layout.
enum class WrapMode : uint8_t {
  NONE,
  WORD,
  CHAR,
};

/// Multi-line text layout options passed to `measure_layout` and `draw_layout`.
struct TextLayout {
  WrapMode wrap = WrapMode::NONE;
  float max_width = 0.0f;
  float line_spacing = 0.0f;
  int max_lines = 0;
  bool ellipsis = false;
  Align align = Align::LEFT;
};

/// Single laid-out text line with premeasured metrics.
struct TextLine {
  std::string text;
  TextMetrics metrics{};
};

/// Abstract typography interface implemented by bitmap, SDF, and stroke fonts.
class TextFont {
 public:
  virtual ~TextFont() = default;

  virtual TextMetrics measure(std::string_view text,
                              const TextStyle& style = {}) const = 0;

  /// Draws `text` with its bounding box top-left at canvas coordinate `(x, y)`.
  virtual void draw(Canvas& canvas, float x, float y, std::string_view text,
                    const TextStyle& style) const = 0;

  /// Draws `text` reusing precomputed `metrics` to avoid duplicate measurement.
  virtual void draw_measured(Canvas& canvas, float x, float y,
                             std::string_view text, const TextStyle& style,
                             const TextMetrics& /*metrics*/) const {
    draw(canvas, x, y, text, style);
  }
};

/// `TextFont` adapter over ESPHome's compiled bitmap `esphome::font::Font`
/// (1/2/4/8 bpp) using linear-light compositing and sub-pixel X interpolation.
class BitmapFont final : public TextFont {
 public:
  explicit BitmapFont(font::Font* font = nullptr);

  void set_font(font::Font* font);
  const font::Font* get_font() const { return font_; }
  bool valid() const { return font_ != nullptr; }

  TextMetrics measure(std::string_view text,
                      const TextStyle& style = {}) const override;
  void draw(Canvas& canvas, float x, float y, std::string_view text,
            const TextStyle& style) const override;
  void draw_measured(Canvas& canvas, float x, float y, std::string_view text,
                     const TextStyle& style,
                     const TextMetrics& metrics) const override;

 private:
  const font::Font* font_ = nullptr;
  int baseline_ = 0;
  int height_ = 0;
  int descender_ = 0;
  uint8_t bpp_ = 1;
};

/// Binary SDF glyph descriptor referencing `SdfFont::data_`.
struct SdfGlyph {
  uint32_t code_point = 0;
  uint32_t data_offset = 0;
  int16_t advance_q6 = 0;  ///< Horizontal advance in 26.6 fixed-point atlas px.
  int16_t bearing_x = 0;   ///< Left bitmap offset from pen in atlas px.
  int16_t bearing_y = 0;   ///< Top bitmap offset above baseline in atlas px.
  uint8_t width = 0;
  uint8_t height = 0;
};

/// Scalable FreeType `FT_RENDER_MODE_SDF` font backed by a Flash SDF atlas.
class SdfFont final : public TextFont {
 public:
  SdfFont(const SdfGlyph* glyphs, size_t glyph_count, const uint8_t* data,
          float atlas_size, float spread, float ascent, float descent,
          float line_height)
      : glyphs_(glyphs),
        glyph_count_(glyph_count),
        data_(data),
        atlas_size_(atlas_size),
        spread_(spread),
        ascent_(ascent),
        descent_(descent),
        line_height_(line_height) {}

  const SdfGlyph* find_glyph(uint32_t code_point) const;

  float atlas_size() const { return atlas_size_; }
  float spread() const { return spread_; }
  float ascent() const { return ascent_; }
  float descent() const { return descent_; }
  float line_height() const { return line_height_; }
  size_t glyph_count() const { return glyph_count_; }

  TextMetrics measure(std::string_view text,
                      const TextStyle& style = {}) const override;
  void draw(Canvas& canvas, float x, float y, std::string_view text,
            const TextStyle& style) const override;

 private:
  const SdfGlyph* glyphs_ = nullptr;
  size_t glyph_count_ = 0;
  const uint8_t* data_ = nullptr;
  float atlas_size_ = 24.0f;
  float spread_ = 4.0f;
  float ascent_ = 18.0f;
  float descent_ = 5.0f;
  float line_height_ = 24.0f;
};

/// Renders a Flash-backed 8-bit SDF bitmap (`128` = zero contour, positive
/// inside) scaled into `dst` (canvas-local pixels) with `TextStyle` fill,
/// weight, outline, and glow effects. When `content_size > 0`, scales uniform
/// active content of `content_size` to fit `dst` while centering the `spread`
/// margin outside it.
void draw_sdf_bitmap(Canvas& canvas, const uint8_t* bitmap, int width,
                     int height, const Rect<float>& dst, float spread,
                     const TextStyle& style, float content_size = 0.0f);

/// Built-in analytic vector SDF font covering printable ASCII + `°` with zero
/// Flash bitmap atlas overhead.
class StrokeFont final : public TextFont {
 public:
  static const StrokeFont& instance();

  TextMetrics measure(std::string_view text,
                      const TextStyle& style = {}) const override;
  void draw(Canvas& canvas, float x, float y, std::string_view text,
            const TextStyle& style) const override;

 private:
  StrokeFont() = default;
};

/// Evaluates multi-line text layout (newline splitting, word/char wrapping,
/// `max_lines` clamping, and ellipsis truncation), returning aggregate bounds
/// metrics and optionally populating `lines_out`.
TextMetrics measure_layout(std::string_view text, const TextFont& font,
                           const TextStyle& style, const TextLayout& layout,
                           std::vector<TextLine>* lines_out = nullptr);

/// Draws laid-out multi-line text with top-left block origin `(x, y)`,
/// aligning individual lines within the block according to `layout.align`.
void draw_layout(Canvas& canvas, float x, float y, std::string_view text,
                 const TextFont& font, const TextStyle& style,
                 const TextLayout& layout,
                 const TextMetrics* premeasured_bounds = nullptr,
                 const std::vector<TextLine>* premeasured_lines = nullptr);

}  // namespace esphome::elements
