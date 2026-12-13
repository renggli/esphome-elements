#include "image_element.h"

#include <cmath>

namespace esphome::elements {

bool ImageElement::is_active_self() { return image_ != nullptr; }

void ImageElement::on_hide() {
  scaled_cache_.reset();
  invalidate_cache_();
  Element::on_hide();
}

void ImageElement::draw(Canvas& canvas, const Rect<float>& bounds,
                        const FrameContext& ctx) {
  if (image_ == nullptr || bounds.empty() || !canvas.is_visible(bounds)) {
    return;
  }
  const int src_w = image_->get_width();
  const int src_h = image_->get_height();
  if (src_w <= 0 || src_h <= 0) return;

  const float scaled_w = static_cast<float>(src_w) * scale_;
  const float scaled_h = static_cast<float>(src_h) * scale_;
  if (!std::isfinite(scaled_w) || !std::isfinite(scaled_h) ||
      scaled_w > 32768.0f || scaled_h > 32768.0f) {
    return;
  }

  const int dst_w =
      scale_ == 1.0f ? src_w : static_cast<int>(std::lround(scaled_w));
  const int dst_h =
      scale_ == 1.0f ? src_h : static_cast<int>(std::lround(scaled_h));
  if (dst_w <= 0 || dst_h <= 0) return;

  const Vec2 point = anchor_.get_float(bounds);
  const Vec2 top_left = calculate_alignment_(
      point.x, point.y, static_cast<float>(dst_w), static_cast<float>(dst_h));
  const Rect<float> dst{top_left.x, top_left.y, static_cast<float>(dst_w),
                        static_cast<float>(dst_h)};
  if (!canvas.is_visible(dst)) return;

  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  if (scale_ == 1.0f) {
    if (!ctx.read_only && scaled_cache_.valid()) {
      scaled_cache_.reset();
      invalidate_cache_();
    }
    canvas.draw_image(*image_, dst, FilterMode::NEAREST);
    return;
  }
  if (scale_ > 1.0f) {
    if (!ctx.read_only && scaled_cache_.valid()) {
      scaled_cache_.reset();
      invalidate_cache_();
    }
    canvas.draw_image(*image_, dst, FilterMode::BILINEAR);
    return;
  }

  const bool cache_valid = cached_image_ == image_ && cached_dst_w_ == dst_w &&
                           cached_dst_h_ == dst_h && scaled_cache_.valid();
  if (!cache_valid) {
    if (!ctx.read_only &&
        scaled_cache_.resize(dst_w, dst_h, Surface::Format::RGBA8888_PREMUL)) {
      scaled_cache_.clear({0, 0, 0, 0});
      Canvas cache_canvas(scaled_cache_);
      cache_canvas.draw_image(*image_,
                              Rect<float>{0.0f, 0.0f, static_cast<float>(dst_w),
                                          static_cast<float>(dst_h)},
                              FilterMode::BOX);
      cached_image_ = image_;
      cached_dst_w_ = dst_w;
      cached_dst_h_ = dst_h;
    } else {
      if (!ctx.read_only) invalidate_cache_();
      canvas.draw_image(*image_, dst, FilterMode::BOX);
      return;
    }
  }

  canvas.draw_surface(scaled_cache_, dst, FilterMode::BILINEAR);
}

Vec2 ImageElement::calculate_alignment_(float x, float y, float dst_w,
                                        float dst_h) const {
  const Align x_align = align_ & Align::HORIZONTAL_MASK;
  if (x_align == Align::RIGHT) {
    x -= dst_w;
  } else if (x_align == Align::CENTER_HORIZONTAL) {
    x -= std::floor(0.5f * dst_w);
  }
  const Align y_align = align_ & Align::VERTICAL_MASK;
  if (y_align == Align::BOTTOM) {
    y -= dst_h;
  } else if (y_align == Align::CENTER_VERTICAL) {
    y -= std::floor(0.5f * dst_h);
  }
  return Vec2{x, y};
}

}  // namespace esphome::elements
