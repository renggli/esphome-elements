#include "image_element.h"

#include <algorithm>
#include <cmath>

#include "display.h"

namespace esphome::elements {

bool ImageElement::is_active() { return image_ != nullptr; }

void ImageElement::on_hide() {
  scaled_cache_.reset();
  invalidate_cache_();
  Element::on_hide();
}

void ImageElement::draw(display::Display& display, const display::Rect& bounds,
                        const FrameContext& ctx) {
  if (image_ == nullptr) {
    return;
  }
  ScopedDisplayClip clip(display, bounds);
  if (clip.is_empty()) return;
  Point<int> point = anchor_.get(bounds);
  if (scale_ == 1.0f) {
    display.image(point.x, point.y, image_, align_);
    return;
  }
  const int src_w = image_->get_width();
  const int src_h = image_->get_height();
  if (src_w <= 0 || src_h <= 0) return;
  const int dst_w = std::lround(src_w * scale_);
  const int dst_h = std::lround(src_h * scale_);
  if (dst_w <= 0 || dst_h <= 0) return;
  Point<int> aligned = calculate_alignment_(point.x, point.y, dst_w, dst_h);
  draw_scaled_(display, aligned.x, aligned.y, src_w, src_h, dst_w, dst_h,
               ctx.read_only);
}

Point<int> ImageElement::calculate_alignment_(int x, int y, int dst_w,
                                              int dst_h) const {
  const auto x_align = display::ImageAlign(
      int(align_) & int(display::ImageAlign::HORIZONTAL_ALIGNMENT));
  switch (x_align) {
    case display::ImageAlign::RIGHT:
      x -= dst_w;
      break;
    case display::ImageAlign::CENTER_HORIZONTAL:
      x -= dst_w / 2;
      break;
    default:
      break;
  }
  const auto y_align = display::ImageAlign(
      int(align_) & int(display::ImageAlign::VERTICAL_ALIGNMENT));
  switch (y_align) {
    case display::ImageAlign::BOTTOM:
      y -= dst_h;
      break;
    case display::ImageAlign::CENTER_VERTICAL:
      y -= dst_h / 2;
      break;
    default:
      break;
  }
  return Point<int>(x, y);
}

void ImageElement::draw_scaled_(display::Display& display, int x, int y,
                                int src_w, int src_h, int dst_w, int dst_h,
                                bool read_only) {
  const size_t expected_size =
      static_cast<size_t>(dst_w) * static_cast<size_t>(dst_h);
  const bool cache_valid = cached_image_ == image_ && cached_dst_w_ == dst_w &&
                           cached_dst_h_ == dst_h &&
                           scaled_cache_.size() == expected_size;
  if (!cache_valid) {
    const bool use_cache = !read_only && scaled_cache_.resize(expected_size);
    for (int dst_y = 0; dst_y < dst_h; dst_y++) {
      int src_y_start = dst_y * src_h / dst_h;
      int src_y_end = std::min(src_h, (dst_y + 1) * src_h / dst_h);
      if (src_y_end <= src_y_start)
        src_y_end = std::min(src_h, src_y_start + 1);
      const size_t row = static_cast<size_t>(dst_y) * dst_w;
      for (int dst_x = 0; dst_x < dst_w; dst_x++) {
        int src_x_start = dst_x * src_w / dst_w;
        int src_x_end = std::min(src_w, (dst_x + 1) * src_w / dst_w);
        if (src_x_end <= src_x_start)
          src_x_end = std::min(src_w, src_x_start + 1);
        const Color color =
            sample_box_(src_x_start, src_x_end, src_y_start, src_y_end);
        if (use_cache) {
          scaled_cache_[row + dst_x] = color;
        } else if (color.w != 0) {
          display.draw_pixel_at(x + dst_x, y + dst_y,
                                Color(color.r, color.g, color.b, 0));
        }
      }
    }
    if (!use_cache) {
      if (!read_only) invalidate_cache_();
      return;
    }
    cached_image_ = image_;
    cached_dst_w_ = dst_w;
    cached_dst_h_ = dst_h;
  }

  for (int dst_y = 0; dst_y < dst_h; dst_y++) {
    const size_t row = static_cast<size_t>(dst_y) * dst_w;
    for (int dst_x = 0; dst_x < dst_w; dst_x++) {
      const Color color = scaled_cache_[row + dst_x];
      if (color.w != 0) {
        display.draw_pixel_at(x + dst_x, y + dst_y,
                              Color(color.r, color.g, color.b, 0));
      }
    }
  }
}

Color ImageElement::sample_box_(int x_start, int x_end, int y_start,
                                int y_end) const {
  const bool has_transparency = image_->has_transparency();
  int count = 0;
  uint32_t r = 0, g = 0, b = 0;
  for (int sy = y_start; sy < y_end; sy++) {
    for (int sx = x_start; sx < x_end; sx++) {
      const Color color = image_->get_pixel(sx, sy);
      if (has_transparency && color.w < 0x80) {
        continue;
      }
      r += color.r;
      g += color.g;
      b += color.b;
      count++;
    }
  }
  if (count > 0) {
    return {
        static_cast<uint8_t>(r / count),
        static_cast<uint8_t>(g / count),
        static_cast<uint8_t>(b / count),
        0xFF,
    };
  }
  return Color(0, 0, 0, 0);
}

}  // namespace esphome::elements
