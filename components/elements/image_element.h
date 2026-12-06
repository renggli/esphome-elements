#pragma once

#include "element.h"
#include "esphome/components/display/display.h"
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
  void set_align(display::ImageAlign align) {
    auto guard = lock_component_();
    align_ = align;
  }
  void set_scale(float scale) {
    auto guard = lock_component_();
    scale_ = scale;
    invalidate_cache_();
  }

  void draw(display::Display& display, const display::Rect& bounds,
            const FrameContext& ctx) override;
  bool is_active() override;
  void on_hide() override;

 protected:
  Point<int> calculate_alignment_(int x, int y, int dst_w, int dst_h) const;
  void draw_scaled_(display::Display& display, int x, int y, int src_w,
                    int src_h, int dst_w, int dst_h, bool read_only);
  Color sample_box_(int x_start, int x_end, int y_start, int y_end) const;
  void invalidate_cache_() {
    cached_image_ = nullptr;
    cached_dst_w_ = 0;
    cached_dst_h_ = 0;
  }

  image::Image* image_ = nullptr;
  Anchor anchor_ = {};
  display::ImageAlign align_ = display::ImageAlign::CENTER;
  float scale_ = 1.0f;
  RAMBuffer<Color> scaled_cache_;
  image::Image* cached_image_ = nullptr;
  int cached_dst_w_ = 0;
  int cached_dst_h_ = 0;
};

}  // namespace esphome::elements
