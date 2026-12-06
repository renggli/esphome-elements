#include "rectangle_element.h"

#include <algorithm>
#include <cmath>

#include "display.h"

namespace esphome::elements {

void RectangleElement::draw(display::Display& display,
                            const display::Rect& bounds,
                            const FrameContext& /*ctx*/) {
  if (bounds.w <= 0 || bounds.h <= 0) {
    return;
  }

  ScopedDisplayClip clip(display, bounds);
  if (clip.is_empty()) {
    return;
  }

  if (color_scheme_ == nullptr) {
    display.filled_rectangle(bounds.x, bounds.y, bounds.w, bounds.h, color_);
    return;
  }

  const float inv_w =
      bounds.w > 1 ? 1.0f / static_cast<float>(bounds.w - 1) : 0.0f;
  const float inv_h =
      bounds.h > 1 ? 1.0f / static_cast<float>(bounds.h - 1) : 0.0f;

  if (direction_ == GradientDirection::HORIZONTAL) {
    for (int lx = 0; lx < bounds.w; ++lx) {
      const Color col_color =
          color_scheme_->get_color(static_cast<float>(lx) * inv_w);
      display.vertical_line(bounds.x + lx, bounds.y, bounds.h, col_color);
    }
    return;
  }

  if (direction_ == GradientDirection::VERTICAL) {
    for (int ly = 0; ly < bounds.h; ++ly) {
      const Color row_color =
          color_scheme_->get_color(static_cast<float>(ly) * inv_h);
      display.horizontal_line(bounds.x, bounds.y + ly, bounds.w, row_color);
    }
    return;
  }

  const float cx = 0.5f * static_cast<float>(bounds.w - 1);
  const float cy = 0.5f * static_cast<float>(bounds.h - 1);
  float inv_max_r = 0.0f;
  if (direction_ == GradientDirection::RADIAL) {
    const float max_r = std::sqrt(cx * cx + cy * cy);
    inv_max_r = max_r > 0.0f ? 1.0f / max_r : 0.0f;
  }

  for (int ly = 0; ly < bounds.h; ++ly) {
    const float ty = static_cast<float>(ly) * inv_h;
    const float dy = static_cast<float>(ly) - cy;
    for (int lx = 0; lx < bounds.w; ++lx) {
      float p = 0.0f;
      if (direction_ == GradientDirection::DIAGONAL) {
        p = 0.5f * (static_cast<float>(lx) * inv_w + ty);
      } else {
        const float dx = static_cast<float>(lx) - cx;
        p = std::sqrt(dx * dx + dy * dy) * inv_max_r;
      }
      display.draw_pixel_at(bounds.x + lx, bounds.y + ly,
                            color_scheme_->get_color(p));
    }
  }
}

}  // namespace esphome::elements
