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

  void set_icon(const SdfIcon* icon);
  const SdfIcon* get_icon() const {
    auto guard = lock_component_();
    return icon_;
  }

  void set_color(Color color);
  void set_color_scheme(const ColorScheme* scheme);
  void set_color_map(const ColorMap* map);
  ColorBinding& color_binding() { return color_; }

  void set_gradient_direction(GradientDirection dir);
  void set_anchor(Anchor anchor);
  void set_align(Align align);
  void set_size(float size);
  void set_weight(float weight);
  void set_outline_color(Color color);
  void set_outline_width(float width);
  void set_glow_color(Color color);
  void set_glow_radius(float radius);
  void set_glow_alpha(float alpha);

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
