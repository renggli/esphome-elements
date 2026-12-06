#pragma once

#include <cstdint>

#include "color.h"
#include "element.h"
#include "esphome/core/color.h"

namespace esphome::elements {

/// Gradient axis used when a RectangleElement renders a ColorScheme.
enum class GradientDirection : std::uint8_t {
  HORIZONTAL,
  VERTICAL,
  DIAGONAL,
  RADIAL,
};

/// Element that draws a solid or gradient-filled rectangle within its bounds.
class RectangleElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "rectangle"; }

  void set_color(Color color) { color_ = color; }
  void set_color_scheme(const ColorScheme* color_scheme) {
    color_scheme_ = color_scheme;
  }
  void set_direction(GradientDirection direction) { direction_ = direction; }

  void draw(display::Display& display, const display::Rect& bounds,
            const FrameContext& ctx) override;

 protected:
  Color color_{Color::WHITE};
  const ColorScheme* color_scheme_{nullptr};
  GradientDirection direction_{GradientDirection::HORIZONTAL};
};

}  // namespace esphome::elements
