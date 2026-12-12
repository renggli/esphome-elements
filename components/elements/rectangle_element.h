#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>

#include "element.h"

namespace esphome::elements {

/// Element that draws a rectangle with optional solid or gradient fill,
/// optional solid or gradient inset border, and optional rounded corners.
class RectangleElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "rectangle"; }

  void set_fill_scheme(const ColorScheme* fill_scheme) {
    auto guard = lock_component_();
    fill_.set_scheme(fill_scheme);
  }
  void set_fill_color(Color color) {
    auto guard = lock_component_();
    fill_.set_color(color);
  }
  void set_fill_map(const ColorMap* map) {
    auto guard = lock_component_();
    fill_.set_map(map);
  }
  ColorBinding& fill_binding() { return fill_; }
  void clear_fill() {
    auto guard = lock_component_();
    fill_.clear();
  }
  void set_border_scheme(const ColorScheme* border_scheme) {
    auto guard = lock_component_();
    border_.set_scheme(border_scheme);
  }
  void set_border_color(Color color) {
    auto guard = lock_component_();
    border_.set_color(color);
  }
  void set_border_map(const ColorMap* map) {
    auto guard = lock_component_();
    border_.set_map(map);
  }
  ColorBinding& border_binding() { return border_; }
  void clear_border() {
    auto guard = lock_component_();
    border_.clear();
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

  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  ColorBinding fill_{};
  ColorBinding border_{};
  GradientDirection fill_direction_{GradientDirection::HORIZONTAL};
  GradientDirection border_direction_{GradientDirection::HORIZONTAL};
  int border_width_{1};
  int border_radius_{0};
};

}  // namespace esphome::elements
