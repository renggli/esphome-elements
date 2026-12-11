#include "rectangle_element.h"

#include <algorithm>

namespace esphome::elements {

namespace {

Paint resolve_paint(const ColorScheme* scheme, const std::optional<Color>& col,
                    GradientDirection dir, const Rect<float>& bounds) {
  if (scheme != nullptr) {
    return Paint::gradient(scheme, dir, bounds);
  }
  if (col.has_value()) {
    return Paint::solid(*col);
  }
  return Paint();
}

}  // namespace

void RectangleElement::draw(Canvas& canvas, const Rect<float>& bounds,
                            const FrameContext& /*ctx*/) {
  if (bounds.empty() || !canvas.is_visible(bounds)) {
    return;
  }

  const bool has_border = border_width_ > 0 && (border_scheme_ != nullptr ||
                                                border_color_.has_value());
  const bool has_fill = fill_scheme_ != nullptr || fill_color_.has_value();
  if (!has_fill && !has_border) {
    return;
  }

  const Paint fill_paint =
      resolve_paint(fill_scheme_, fill_color_, fill_direction_, bounds);
  const Paint border_paint =
      resolve_paint(border_scheme_, border_color_, border_direction_, bounds);
  const float bw = has_border ? static_cast<float>(border_width_) : 0.0f;

  if (border_radius_ <= 0) {
    if (has_border && (2.0f * bw >= bounds.w || 2.0f * bw >= bounds.h)) {
      canvas.fill_rect(bounds, border_paint);
      return;
    }
    if (has_border) {
      canvas.fill_rect({bounds.x, bounds.y, bounds.w, bw}, border_paint);
      canvas.fill_rect({bounds.x, bounds.y + bounds.h - bw, bounds.w, bw},
                       border_paint);
      canvas.fill_rect({bounds.x, bounds.y + bw, bw, bounds.h - 2.0f * bw},
                       border_paint);
      canvas.fill_rect(
          {bounds.x + bounds.w - bw, bounds.y + bw, bw, bounds.h - 2.0f * bw},
          border_paint);
    }
    if (has_fill) {
      canvas.fill_rect({bounds.x + bw, bounds.y + bw, bounds.w - 2.0f * bw,
                        bounds.h - 2.0f * bw},
                       fill_paint);
    }
    return;
  }

  const float r = std::min(static_cast<float>(border_radius_),
                           0.5f * std::min(bounds.w, bounds.h));
  if (!has_border) {
    canvas.fill_rounded_rect(bounds, r, fill_paint);
    return;
  }
  if (2.0f * bw >= bounds.w || 2.0f * bw >= bounds.h) {
    canvas.fill_rounded_rect(bounds, r, border_paint);
    return;
  }

  const float r_in = std::max(0.0f, r - bw);
  if (has_fill) {
    canvas.fill_rounded_rect(bounds, r, border_paint);
    canvas.fill_rounded_rect({bounds.x + bw, bounds.y + bw,
                              bounds.w - 2.0f * bw, bounds.h - 2.0f * bw},
                             r_in, fill_paint);
    return;
  }

  // Border-only rounded rect keeps interior transparent via annular SDF.
  const float cx = bounds.x + 0.5f * bounds.w;
  const float cy = bounds.y + 0.5f * bounds.h;
  const float hx = 0.5f * bounds.w;
  const float hy = 0.5f * bounds.h;
  const float ihx = hx - bw;
  const float ihy = hy - bw;
  canvas.fill_sdf(
      bounds,
      [cx, cy, hx, hy, r, ihx, ihy, r_in](float px, float py) {
        const float d_out = sd_rounded_box(px, py, cx, cy, hx, hy, r);
        const float d_in = sd_rounded_box(px, py, cx, cy, ihx, ihy, r_in);
        return std::max(d_out, -d_in);
      },
      border_paint, 1.0f);
}

}  // namespace esphome::elements
