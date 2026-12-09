#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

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

/// Abstract typography interface implemented by bitmap, SDF, and stroke fonts.
class TextFont {
 public:
  virtual ~TextFont() = default;

  virtual TextMetrics measure(std::string_view text,
                              const TextStyle& style = {}) const = 0;

  /// Draws `text` with its bounding box top-left at canvas coordinate `(x, y)`.
  virtual void draw(Canvas& canvas, float x, float y, std::string_view text,
                    const TextStyle& style) const = 0;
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

 private:
  const font::Font* font_ = nullptr;
  int baseline_ = 0;
  int height_ = 0;
  int descender_ = 0;
  uint8_t bpp_ = 1;
};

}  // namespace esphome::elements
