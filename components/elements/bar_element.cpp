#include "bar_element.h"

#include <algorithm>
#include <cmath>

namespace esphome::elements {

namespace {

Rect<float> make_axis_slice(const Rect<float>& bounds, bool horizontal,
                            float start, float length) {
  if (horizontal) {
    return Rect<float>{bounds.x + start, bounds.y, length, bounds.h};
  }
  return Rect<float>{bounds.x, bounds.y + start, bounds.w, length};
}

void draw_clipped_rounded(Canvas& canvas, const Rect<float>& outer,
                          float radius, const Rect<float>& sub,
                          const Paint& paint) {
  if (sub.empty()) return;
  if (radius <= 0.0f) {
    canvas.fill_rect(sub, paint);
    return;
  }
  const float ocx = outer.x + 0.5f * outer.w;
  const float ocy = outer.y + 0.5f * outer.h;
  const float ohx = 0.5f * outer.w;
  const float ohy = 0.5f * outer.h;
  const float scx = sub.x + 0.5f * sub.w;
  const float scy = sub.y + 0.5f * sub.h;
  const float shx = 0.5f * sub.w;
  const float shy = 0.5f * sub.h;
  canvas.fill_sdf(
      sub,
      [ocx, ocy, ohx, ohy, radius, scx, scy, shx, shy](float px, float py) {
        const float d_outer =
            sd_rounded_box(px, py, ocx, ocy, ohx, ohy, radius);
        const float d_sub = sd_box(px, py, scx, scy, shx, shy);
        return std::max(d_outer, d_sub);
      },
      paint, 1.0f);
}

}  // namespace

void BarElement::on_show() {
  has_cached_frame_ = false;
  value_binding_.on_show(min_);
  Element::on_show();
}

void BarElement::on_hide() {
  has_cached_frame_ = false;
  value_binding_.reset_smoothing();
  Element::on_hide();
}

void BarElement::update_state(const FrameContext& ctx) {
  if (ctx.read_only) return;
  Element::update_state(ctx);
  if (value_binding_.has_smoothing()) {
    cached_value_ = value_binding_.eval(ctx.dt, ctx.frame_time, ctx.read_only);
    cached_frame_time_ = ctx.frame_time;
    has_cached_frame_ = true;
  } else if (value_binding_.has_wave()) {
    value_binding_.advance_wave(ctx.frame_time);
  }
}

float BarElement::eval_value_(const FrameContext& ctx) {
  if (!value_binding_.has_smoothing()) {
    if (!ctx.read_only && value_binding_.has_wave()) {
      value_binding_.advance_wave(ctx.frame_time);
    }
    return value_binding_.eval_raw_at(ctx.frame_time);
  }
  if (ctx.read_only) {
    return has_cached_frame_
               ? cached_value_
               : value_binding_.current_smoothed_at(ctx.frame_time);
  }
  if (has_cached_frame_ && cached_frame_time_ == ctx.frame_time) {
    return cached_value_;
  }
  cached_value_ = value_binding_.eval(ctx.dt, ctx.frame_time, false);
  cached_frame_time_ = ctx.frame_time;
  has_cached_frame_ = true;
  return cached_value_;
}

bool BarElement::is_active_self() {
  if (!std::isfinite(min_) || !std::isfinite(max_) || !(max_ > min_)) {
    return false;
  }
  return std::isfinite(value_binding_.eval_raw());
}

void BarElement::draw(Canvas& canvas, const Rect<float>& bounds,
                      const FrameContext& ctx) {
  if (bounds.empty() || !canvas.is_visible(bounds)) {
    return;
  }
  if (!std::isfinite(min_) || !std::isfinite(max_) || !(max_ > min_)) {
    return;
  }
  const float val = eval_value_(ctx);
  if (!std::isfinite(val)) {
    return;
  }

  const float t = normalize_unit_range(val, min_, max_);
  const bool has_fill = fill_.has_value();
  const bool has_bg = background_.has_value();
  const bool has_tip = tip_color_.has_value() && tip_width_ > 0.0f;
  if (!has_fill && !has_bg && !has_tip) {
    return;
  }

  const Paint fill_paint = fill_.resolve_paint(fill_direction_, bounds, val);
  const Paint bg_paint =
      background_.resolve_paint(fill_direction_, bounds, val);
  const bool horizontal = direction_ == BarDirection::HORIZONTAL;
  const float axis_len = horizontal ? bounds.w : bounds.h;
  const float r = border_radius_ > 0
                      ? std::min(static_cast<float>(border_radius_),
                                 0.5f * std::min(bounds.w, bounds.h))
                      : 0.0f;

  if (segments_ > 0) {
    const float raw_gap = static_cast<float>(gap_);
    const float total_gap = static_cast<float>(segments_ - 1) * raw_gap;
    const float g = (segments_ > 1 && total_gap < axis_len) ? raw_gap : 0.0f;
    const float seg_len = (axis_len - g * static_cast<float>(segments_ - 1)) /
                          static_cast<float>(segments_);
    if (!(seg_len > 0.0f)) {
      return;
    }

    const int lit = std::clamp(
        static_cast<int>(std::floor(t * static_cast<float>(segments_) + 1e-4f)),
        0, segments_);
    const bool from_end = horizontal ? reverse_ : !reverse_;

    for (int i = 0; i < segments_; ++i) {
      const bool is_lit = i < lit;
      if (!is_lit && !has_bg) {
        continue;
      }
      if (is_lit && !has_fill) {
        continue;
      }
      const int pos_idx = from_end ? (segments_ - 1 - i) : i;
      const float start = static_cast<float>(pos_idx) * (seg_len + g);
      const Rect<float> seg =
          make_axis_slice(bounds, horizontal, start, seg_len);
      const Paint& p = is_lit ? fill_paint : bg_paint;
      if (r > 0.0f) {
        const float sr = std::min(r, 0.5f * std::min(seg.w, seg.h));
        canvas.fill_rounded_rect(seg, sr, p);
      } else {
        canvas.fill_rect(seg, p);
      }
    }
    return;
  }

  if (has_bg) {
    if (r > 0.0f) {
      canvas.fill_rounded_rect(bounds, r, bg_paint);
    } else {
      canvas.fill_rect(bounds, bg_paint);
    }
  }

  const float filled_len = axis_len * t;
  if (!(filled_len > 0.0f)) {
    return;
  }

  const bool from_end = horizontal ? reverse_ : !reverse_;
  const float fill_start = from_end ? (axis_len - filled_len) : 0.0f;
  const Rect<float> fill_rect =
      make_axis_slice(bounds, horizontal, fill_start, filled_len);
  if (has_fill) {
    draw_clipped_rounded(canvas, bounds, r, fill_rect, fill_paint);
  }

  if (has_tip) {
    const float tw = std::min(filled_len, tip_width_);
    const float tip_start =
        from_end ? fill_start : (fill_start + filled_len - tw);
    const Rect<float> tip_rect =
        make_axis_slice(bounds, horizontal, tip_start, tw);
    draw_clipped_rounded(canvas, bounds, r, tip_rect,
                         Paint::solid(*tip_color_));
  }
}

}  // namespace esphome::elements
