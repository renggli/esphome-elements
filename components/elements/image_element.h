#pragma once

#include "element.h"
#include "esphome/components/image/image.h"
#include "geometry.h"

namespace esphome::elements {

/// Element that displays a static image, with optional scaling.
class ImageElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "image"; }

  void set_image(image::Image* image) {
    auto guard = lock_component_();
    image_ = image;
    invalidate_cache_();
  }
  void clear_image() {
    auto guard = lock_component_();
    image_ = nullptr;
    invalidate_cache_();
  }

  void set_anchor(Anchor anchor) {
    auto guard = lock_component_();
    anchor_ = anchor;
  }
  void set_align(Align align) {
    auto guard = lock_component_();
    align_ = align;
  }
  void set_scale(float scale) {
    auto guard = lock_component_();
    scale_ = scale;
    invalidate_cache_();
  }

  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;
  bool is_active() override;
  void on_hide() override;

 protected:
  Vec2 calculate_alignment_(float x, float y, float dst_w, float dst_h) const;
  void invalidate_cache_() {
    cached_image_ = nullptr;
    cached_dst_w_ = 0;
    cached_dst_h_ = 0;
  }

  image::Image* image_ = nullptr;
  Anchor anchor_ = {};
  Align align_ = Align::CENTER;
  float scale_ = 1.0f;
  Surface scaled_cache_;
  image::Image* cached_image_ = nullptr;
  int cached_dst_w_ = 0;
  int cached_dst_h_ = 0;
};

}  // namespace esphome::elements
