#include "rectangle_element.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "display.h"
#include "fast_math.h"

namespace esphome::elements {

namespace {

struct GradientMetrics {
  float inv_w;
  float inv_h;
  float cx;
  float cy;
  float inv_max_r;
};

GradientMetrics make_gradient_metrics(bool needs_radial,
                                      const display::Rect& bounds) {
  GradientMetrics metrics{
      .inv_w = bounds.w > 1 ? 1.0f / static_cast<float>(bounds.w - 1) : 0.0f,
      .inv_h = bounds.h > 1 ? 1.0f / static_cast<float>(bounds.h - 1) : 0.0f,
      .cx = 0.5f * static_cast<float>(bounds.w - 1),
      .cy = 0.5f * static_cast<float>(bounds.h - 1),
      .inv_max_r = 0.0f,
  };
  if (needs_radial) {
    const float max_r =
        std::sqrt(metrics.cx * metrics.cx + metrics.cy * metrics.cy);
    metrics.inv_max_r = max_r > 0.0f ? 1.0f / max_r : 0.0f;
  }
  return metrics;
}

void draw_span(display::Display& display, const display::Rect& bounds, int ly,
               int x0, int x1, const ColorScheme* scheme,
               GradientDirection direction, const GradientMetrics& metrics) {
  if (scheme == nullptr || x1 <= x0) {
    return;
  }
  const int y = bounds.y + ly;
  if (scheme->is_solid()) {
    display.horizontal_line(bounds.x + x0, y, x1 - x0, scheme->get_color(0.0f));
    return;
  }
  if (direction == GradientDirection::VERTICAL) {
    display.horizontal_line(
        bounds.x + x0, y, x1 - x0,
        scheme->get_color(static_cast<float>(ly) * metrics.inv_h));
    return;
  }
  if (direction == GradientDirection::HORIZONTAL) {
    float p = static_cast<float>(x0) * metrics.inv_w;
    for (int lx = x0; lx < x1; ++lx, p += metrics.inv_w) {
      display.draw_pixel_at(bounds.x + lx, y, scheme->get_color(p));
    }
    return;
  }
  if (direction == GradientDirection::DIAGONAL) {
    const float step_x = 0.5f * metrics.inv_w;
    float p = 0.5f * (static_cast<float>(x0) * metrics.inv_w +
                      static_cast<float>(ly) * metrics.inv_h);
    for (int lx = x0; lx < x1; ++lx, p += step_x) {
      display.draw_pixel_at(bounds.x + lx, y, scheme->get_color(p));
    }
    return;
  }
  if (direction == GradientDirection::CONIC) {
    constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;
    constexpr float kInvTwoPi = 1.0f / kTwoPi;
    const float neg_dy = metrics.cy - static_cast<float>(ly);
    for (int lx = x0; lx < x1; ++lx) {
      const float dx = static_cast<float>(lx) - metrics.cx;
      float angle = fast_atan2(dx, neg_dy);
      if (angle < 0.0f) {
        angle += kTwoPi;
      }
      display.draw_pixel_at(bounds.x + lx, y,
                            scheme->get_color(angle * kInvTwoPi));
    }
    return;
  }
  const float dy = static_cast<float>(ly) - metrics.cy;
  const float dy_sq = dy * dy;
  for (int lx = x0; lx < x1; ++lx) {
    const float dx = static_cast<float>(lx) - metrics.cx;
    display.draw_pixel_at(
        bounds.x + lx, y,
        scheme->get_color(std::sqrt(dx * dx + dy_sq) * metrics.inv_max_r));
  }
}

void draw_rect(display::Display& display, const display::Rect& bounds, int x0,
               int y0, int w, int h, const ColorScheme* scheme,
               GradientDirection direction, const GradientMetrics& metrics) {
  if (scheme == nullptr || w <= 0 || h <= 0) {
    return;
  }
  if (scheme->is_solid()) {
    display.filled_rectangle(bounds.x + x0, bounds.y + y0, w, h,
                             scheme->get_color(0.0f));
    return;
  }
  if (direction == GradientDirection::HORIZONTAL) {
    float p = static_cast<float>(x0) * metrics.inv_w;
    for (int lx = x0; lx < x0 + w; ++lx, p += metrics.inv_w) {
      display.vertical_line(bounds.x + lx, bounds.y + y0, h,
                            scheme->get_color(p));
    }
    return;
  }
  if (direction == GradientDirection::VERTICAL) {
    float p = static_cast<float>(y0) * metrics.inv_h;
    for (int ly = y0; ly < y0 + h; ++ly, p += metrics.inv_h) {
      display.horizontal_line(bounds.x + x0, bounds.y + ly, w,
                              scheme->get_color(p));
    }
    return;
  }
  for (int ly = y0; ly < y0 + h; ++ly) {
    draw_span(display, bounds, ly, x0, x0 + w, scheme, direction, metrics);
  }
}

void emit_row_spans(display::Display& display, const display::Rect& bounds,
                    int ly, int out_l, int out_r, int in_l, int in_r,
                    const ColorScheme* border_scheme,
                    GradientDirection border_direction,
                    const ColorScheme* fill_scheme,
                    GradientDirection fill_direction,
                    const GradientMetrics& metrics) {
  if (in_l >= in_r) {
    draw_span(display, bounds, ly, out_l, out_r, border_scheme,
              border_direction, metrics);
    return;
  }
  draw_span(display, bounds, ly, out_l, in_l, border_scheme, border_direction,
            metrics);
  draw_span(display, bounds, ly, in_r, out_r, border_scheme, border_direction,
            metrics);
  draw_span(display, bounds, ly, in_l, in_r, fill_scheme, fill_direction,
            metrics);
}

}  // namespace

void RectangleElement::draw(display::Display& display,
                            const display::Rect& bounds,
                            const FrameContext& /*ctx*/) {
  if (bounds.w <= 0 || bounds.h <= 0) {
    return;
  }

  const ColorScheme* active_border =
      (border_scheme_ != nullptr && border_width_ > 0) ? border_scheme_
                                                       : nullptr;
  const ColorScheme* active_fill = fill_scheme_;
  if (active_fill == nullptr && active_border == nullptr) {
    return;
  }

  ScopedDisplayClip clip(display, bounds);
  if (clip.is_empty()) {
    return;
  }

  const int bw = active_border != nullptr ? border_width_ : 0;
  const bool needs_radial =
      (active_fill != nullptr && !active_fill->is_solid() &&
       fill_direction_ == GradientDirection::RADIAL) ||
      (active_border != nullptr && !active_border->is_solid() &&
       border_direction_ == GradientDirection::RADIAL);
  const GradientMetrics metrics = make_gradient_metrics(needs_radial, bounds);

  if (border_radius_ <= 0) {
    if (active_border != nullptr &&
        (2 * bw >= bounds.w || 2 * bw >= bounds.h)) {
      draw_rect(display, bounds, 0, 0, bounds.w, bounds.h, active_border,
                border_direction_, metrics);
      return;
    }
    if (active_border != nullptr) {
      draw_rect(display, bounds, 0, 0, bounds.w, bw, active_border,
                border_direction_, metrics);
      draw_rect(display, bounds, 0, bounds.h - bw, bounds.w, bw, active_border,
                border_direction_, metrics);
      draw_rect(display, bounds, 0, bw, bw, bounds.h - 2 * bw, active_border,
                border_direction_, metrics);
      draw_rect(display, bounds, bounds.w - bw, bw, bw, bounds.h - 2 * bw,
                active_border, border_direction_, metrics);
    }
    if (active_fill != nullptr) {
      draw_rect(display, bounds, bw, bw, bounds.w - 2 * bw, bounds.h - 2 * bw,
                active_fill, fill_direction_, metrics);
    }
    return;
  }

  const float hx = 0.5f * static_cast<float>(bounds.w);
  const float hy = 0.5f * static_cast<float>(bounds.h);
  const float r =
      std::min(static_cast<float>(border_radius_), std::min(hx, hy));
  const float bw_f = static_cast<float>(bw);
  const float r_in = std::max(0.0f, r - bw_f);
  const float r_sq = r * r;
  const float r_in_sq = r_in * r_in;
  const int half_w = (bounds.w + 1) / 2;

  const int straight_inset =
      std::max(bw, static_cast<int>(std::ceil(r - 0.5f)));
  const int top_rows = std::min<int>(straight_inset, (bounds.h + 1) / 2);

  for (int ly = 0; ly < top_rows; ++ly) {
    const float ay = hy - (static_cast<float>(ly) + 0.5f);
    float x_out = hx;
    if (ay > hy - r) {
      const float dy = ay - (hy - r);
      x_out = (hx - r) + std::sqrt(std::max(0.0f, r_sq - dy * dy));
    }
    const int m_out = std::clamp(
        static_cast<int>(std::ceil(hx - x_out - 0.5f - 1e-5f)), 0, half_w);
    const int out_l = m_out;
    const int out_r = bounds.w - m_out;
    if (out_l >= out_r) {
      continue;
    }

    int in_l = out_r;
    int in_r = out_r;
    if (bw_f < hx && bw_f < hy && ay <= hy - bw_f) {
      float x_in = hx - bw_f;
      if (r_in > 0.0f && ay > hy - r) {
        const float dy = ay - (hy - r);
        x_in = (hx - r) + std::sqrt(std::max(0.0f, r_in_sq - dy * dy));
      }
      const int m_in = std::clamp(
          static_cast<int>(std::ceil(hx - x_in - 0.5f - 1e-5f)), m_out, half_w);
      in_l = m_in;
      in_r = bounds.w - m_in;
    }

    emit_row_spans(display, bounds, ly, out_l, out_r, in_l, in_r, active_border,
                   border_direction_, active_fill, fill_direction_, metrics);
    const int mirror_ly = bounds.h - 1 - ly;
    if (mirror_ly != ly) {
      emit_row_spans(display, bounds, mirror_ly, out_l, out_r, in_l, in_r,
                     active_border, border_direction_, active_fill,
                     fill_direction_, metrics);
    }
  }

  const int mid_top = top_rows;
  const int mid_bottom = bounds.h - top_rows;
  if (mid_bottom > mid_top) {
    const int mid_h = mid_bottom - mid_top;
    if (active_border != nullptr && 2 * bw >= bounds.w) {
      draw_rect(display, bounds, 0, mid_top, bounds.w, mid_h, active_border,
                border_direction_, metrics);
    } else {
      if (active_border != nullptr) {
        draw_rect(display, bounds, 0, mid_top, bw, mid_h, active_border,
                  border_direction_, metrics);
        draw_rect(display, bounds, bounds.w - bw, mid_top, bw, mid_h,
                  active_border, border_direction_, metrics);
      }
      if (active_fill != nullptr) {
        draw_rect(display, bounds, bw, mid_top, bounds.w - 2 * bw, mid_h,
                  active_fill, fill_direction_, metrics);
      }
    }
  }
}

}  // namespace esphome::elements
