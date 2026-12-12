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

  void set_fill_color(Color color) {
    with_lock_([&] { fill_.set_color(color); });
  }
  LockedRef<ColorBinding> fill_binding() { return lock_ref_(fill_); }
  void clear_fill() {
    with_lock_([&] { fill_.clear(); });
  }
  void set_border_color(Color color) {
    with_lock_([&] { border_.set_color(color); });
  }
  LockedRef<ColorBinding> border_binding() { return lock_ref_(border_); }
  void clear_border() {
    with_lock_([&] { border_.clear(); });
  }
  void set_fill_direction(GradientDirection direction) {
    set_locked_(fill_direction_, direction);
  }
  void set_border_direction(GradientDirection direction) {
    set_locked_(border_direction_, direction);
  }
  void set_border_width(int width) {
    set_locked_(border_width_, std::max(0, width));
  }
  void set_border_radius(int radius) {
    set_locked_(border_radius_, std::max(0, radius));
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
