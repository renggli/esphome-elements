#pragma once

#include "element.h"
#include "esphome/components/image/image.h"

namespace esphome::elements {

/// Element that displays a static image, with optional scaling.
class ImageElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "image"; }

  void set_image(image::Image* image) {
    with_lock_([&] {
      image_ = image;
      invalidate_cache_();
    });
  }
  void clear_image() {
    with_lock_([&] {
      image_ = nullptr;
      invalidate_cache_();
      scaled_cache_.reset();
    });
  }

  void set_anchor(Anchor anchor) { set_locked_(anchor_, anchor); }
  void set_align(Align align) { set_locked_(align_, align); }
  void set_scale(float scale) {
    with_lock_([&] {
      scale_ = positive_finite(scale, 1.0f);
      invalidate_cache_();
      if (scale_ >= 1.0f) {
        scaled_cache_.reset();
      }
    });
  }

  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;
  bool is_active_self() override;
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
