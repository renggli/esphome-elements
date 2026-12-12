#pragma once

#include <cstdint>

#include "element.h"

namespace esphome::elements {

/// Flash-backed 8-bit Signed Distance Field icon bitmap (`128` = edge, `> 128`
/// inside) pre-rendered at build time from `mdi:<name>` or local `.svg`.
struct SdfIcon {
  SdfIcon(const uint8_t* data, uint8_t width, uint8_t height,
          float content_size, float spread)
      : data(data),
        width(width),
        height(height),
        content_size(content_size),
        spread(spread) {}

  const uint8_t* data = nullptr;
  uint8_t width = 0;
  uint8_t height = 0;
  float content_size = 32.0f;
  float spread = 4.0f;
};

/// Draws a scalable monochrome, gradient, or severity-mapped SDF vector icon.
class IconElement : public Element {
 public:
  IconElement(ElementComponent* component, Element* parent)
      : Element(component, parent) {}

  const char* get_type_name() const override { return "icon"; }
  void dump_config(int level) override;
  bool is_active_self() override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

  void set_icon(const SdfIcon* icon) { set_locked_(icon_, icon); }
  const SdfIcon* get_icon() const { return get_locked_(icon_); }

  void set_color(Color color) {
    with_lock_([&] { color_.set_color(color); });
  }
  LockedRef<ColorBinding> color_binding() { return lock_ref_(color_); }

  void set_gradient_direction(GradientDirection dir) {
    set_locked_(gradient_dir_, dir);
  }
  void set_anchor(Anchor anchor) { set_locked_(anchor_, anchor); }
  void set_align(Align align) { set_locked_(align_, align); }
  void set_size(float size) {
    set_locked_(size_, min_finite(size, 0.0f, 0.0f));
  }
  void set_weight(float weight) {
    set_locked_(weight_, clamp_finite(weight, -4.0f, 4.0f, 0.0f));
  }
  void set_outline_color(Color color) { set_locked_(outline_color_, color); }
  void set_outline_width(float width) {
    set_locked_(outline_width_, min_finite(width, 0.0f, 0.0f));
  }
  void set_glow_color(Color color) { set_locked_(glow_color_, color); }
  void set_glow_radius(float radius) {
    set_locked_(glow_radius_, min_finite(radius, 0.0f, 0.0f));
  }
  void set_glow_alpha(float alpha) {
    set_locked_(glow_alpha_, clamp_finite(alpha, 0.0f, 1.0f, 0.0f));
  }

 private:
  const SdfIcon* icon_ = nullptr;
  ColorBinding color_;
  GradientDirection gradient_dir_ = GradientDirection::VERTICAL;
  Anchor anchor_{};
  Align align_ = Align::CENTER;
  float size_ = 0.0f;
  float weight_ = 0.0f;
  Color outline_color_ = Color::BLACK;
  float outline_width_ = 0.0f;
  Color glow_color_ = Color::BLACK;
  float glow_radius_ = 0.0f;
  float glow_alpha_ = 0.0f;
};

}  // namespace esphome::elements
