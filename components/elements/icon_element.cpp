#include "icon_element.h"

#include <algorithm>
#include <cmath>

namespace esphome::elements {

void IconElement::dump_config(int level) {
  Element::dump_config(level);
  ESP_LOGCONFIG("elements.icon", "%*sIcon Element (size=%.1f)", level * 2, "",
                size_);
}

bool IconElement::is_active_self() {
  return icon_ != nullptr && icon_->data != nullptr && icon_->width > 0 &&
         icon_->height > 0;
}

void IconElement::set_icon(const SdfIcon* icon) {
  auto guard = lock_component_();
  icon_ = icon;
}

void IconElement::set_color(Color color) {
  auto guard = lock_component_();
  color_.set_color(color);
}

void IconElement::set_color_scheme(const ColorScheme* scheme) {
  auto guard = lock_component_();
  color_.set_scheme(scheme);
}

void IconElement::set_color_map(const ColorMap* map) {
  auto guard = lock_component_();
  color_.set_map(map);
}

void IconElement::set_gradient_direction(GradientDirection dir) {
  auto guard = lock_component_();
  gradient_dir_ = dir;
}

void IconElement::set_anchor(Anchor anchor) {
  auto guard = lock_component_();
  anchor_ = anchor;
}

void IconElement::set_align(Align align) {
  auto guard = lock_component_();
  align_ = align;
}

void IconElement::set_size(float size) {
  auto guard = lock_component_();
  size_ = (std::isfinite(size) && size >= 0.0f) ? size : 0.0f;
}

void IconElement::set_weight(float weight) {
  auto guard = lock_component_();
  weight_ = std::isfinite(weight) ? std::clamp(weight, -4.0f, 4.0f) : 0.0f;
}

void IconElement::set_outline_color(Color color) {
  auto guard = lock_component_();
  outline_color_ = color;
}

void IconElement::set_outline_width(float width) {
  auto guard = lock_component_();
  outline_width_ = (std::isfinite(width) && width >= 0.0f) ? width : 0.0f;
}

void IconElement::set_glow_color(Color color) {
  auto guard = lock_component_();
  glow_color_ = color;
}

void IconElement::set_glow_radius(float radius) {
  auto guard = lock_component_();
  glow_radius_ = (std::isfinite(radius) && radius >= 0.0f) ? radius : 0.0f;
}

void IconElement::set_glow_alpha(float alpha) {
  auto guard = lock_component_();
  glow_alpha_ = std::isfinite(alpha) ? std::clamp(alpha, 0.0f, 1.0f) : 0.0f;
}

void IconElement::draw(Canvas& canvas, const Rect<float>& bounds,
                       const FrameContext& ctx) {
  (void)ctx;
  if (!is_active_self() || bounds.empty() || !canvas.is_visible(bounds)) {
    return;
  }

  const float target_size = (std::isfinite(size_) && size_ > 0.0f)
                                ? size_
                                : std::min(bounds.w, bounds.h);
  if (!(target_size > 0.0f) || !std::isfinite(target_size)) return;

  const Point<float> anchor_pt = anchor_.get_float(bounds);
  const Point<float> origin =
      align_origin(anchor_pt, align_, target_size, target_size);
  const Rect<float> dst{origin.x, origin.y, target_size, target_size};

  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  TextStyle style{};
  style.fill = color_.resolve_paint(gradient_dir_, dst);
  style.size = target_size;
  style.weight = weight_;
  style.outline_paint = Paint::solid(outline_color_);
  style.outline_width = outline_width_;
  style.glow_color = glow_color_;
  style.glow_radius = glow_radius_;
  style.glow_alpha = glow_alpha_;

  draw_sdf_bitmap(canvas, icon_->data, icon_->width, icon_->height, dst,
                  icon_->spread, style, icon_->content_size);
}

}  // namespace esphome::elements
