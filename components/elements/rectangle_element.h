#pragma once

#include <algorithm>
#include <cstdint>

#include "color.h"
#include "element.h"

namespace esphome::elements {

/// Gradient axis used when a RectangleElement renders a ColorScheme.
enum class GradientDirection : std::uint8_t {
  HORIZONTAL,
  VERTICAL,
  DIAGONAL,
  RADIAL,
  CONIC,
};

/// Element that draws a rectangle with optional solid or gradient fill,
/// optional solid or gradient inset border, and optional rounded corners.
class RectangleElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "rectangle"; }

  void set_fill_scheme(const ColorScheme* fill_scheme) {
    auto guard = lock_component_();
    fill_scheme_ = fill_scheme;
  }
  void set_border_scheme(const ColorScheme* border_scheme) {
    auto guard = lock_component_();
    border_scheme_ = border_scheme;
  }
  void set_fill_direction(GradientDirection direction) {
    auto guard = lock_component_();
    fill_direction_ = direction;
  }
  void set_border_direction(GradientDirection direction) {
    auto guard = lock_component_();
    border_direction_ = direction;
  }
  void set_border_width(int width) {
    auto guard = lock_component_();
    border_width_ = std::max(0, width);
  }
  void set_border_radius(int radius) {
    auto guard = lock_component_();
    border_radius_ = std::max(0, radius);
  }

  void draw(display::Display& display, const display::Rect& bounds,
            const FrameContext& ctx) override;

 protected:
  const ColorScheme* fill_scheme_{nullptr};
  const ColorScheme* border_scheme_{nullptr};
  GradientDirection fill_direction_{GradientDirection::HORIZONTAL};
  GradientDirection border_direction_{GradientDirection::HORIZONTAL};
  int border_width_{1};
  int border_radius_{0};
};

}  // namespace esphome::elements
