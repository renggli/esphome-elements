#include "graph_element.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace esphome::elements {

GraphElement::GraphElement(ElementComponent* component, Element* parent)
    : Element(component, parent), alive_(std::make_shared<bool>(true)) {
  if (component != nullptr) {
    std::weak_ptr<bool> weak = alive_;
    component->add_background_updater([this, weak](uint32_t now) {
      if (auto guard = weak.lock()) {
        sample_if_due_(now);
      }
    });
  }
}

GraphElement::~GraphElement() {
  auto guard = lock_component_();
  alive_.reset();
}

void GraphElement::dump_config(int level) {
  Element::dump_config(level);
  ESP_LOGCONFIG("elements.graph",
                "%*sGraph Element (samples=%zu/%zu interval=%ums)", level * 2,
                "", count_, max_samples_,
                static_cast<unsigned>(sample_interval_ms_));
}

void GraphElement::on_show() {
  value_.on_show();
  Element::on_show();
}

void GraphElement::on_hide() {
  Element::on_hide();
  pts_scratch_.reset();
}

void GraphElement::set_max_samples(size_t max_samples) {
  auto guard = lock_component_();
  const size_t clamped = std::clamp<size_t>(max_samples, 2, 256);
  if (clamped == max_samples_) return;
  max_samples_ = clamped;
  head_ = 0;
  count_ = 0;
  samples_.reset();
}

void GraphElement::push_sample(float value) {
  if (!std::isfinite(value)) return;
  auto guard = lock_component_();
  if (samples_.size() != max_samples_) {
    if (!samples_.resize(max_samples_)) return;
    head_ = 0;
    count_ = 0;
  }
  samples_[head_] = value;
  head_ = (head_ + 1) % max_samples_;
  if (count_ < max_samples_) {
    ++count_;
  }
}

void GraphElement::clear_samples() {
  auto guard = lock_component_();
  head_ = 0;
  count_ = 0;
}

float GraphElement::sample_at(size_t index) const {
  auto guard = lock_component_();
  return sample_at_locked_(index);
}

float GraphElement::sample_at_locked_(size_t index) const {
  if (index >= count_ || samples_.data() == nullptr || max_samples_ == 0) {
    return NAN;
  }
  const size_t oldest = count_ < max_samples_ ? 0u : head_;
  return samples_[(oldest + index) % max_samples_];
}

void GraphElement::sample_if_due_(uint32_t now) {
  auto guard = lock_component_();
  if (has_sampled_ &&
      elapsed_ms(now, last_sample_time_) < sample_interval_ms_) {
    return;
  }
  last_sample_time_ = now;
  has_sampled_ = true;
  value_.advance_wave(now);
  const float raw = value_.eval_raw_at(now);
  if (std::isfinite(raw)) {
    push_sample(raw);
  }
}

void GraphElement::draw(Canvas& canvas, const Rect<float>& bounds,
                        const FrameContext& ctx) {
  (void)ctx;
  if (bounds.empty() || !canvas.is_visible(bounds)) return;

  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  if (background_color_.has_value()) {
    canvas.fill_rect(bounds, *background_color_);
  }

  if (grid_color_.has_value()) {
    const int x0 = static_cast<int>(std::floor(bounds.x));
    const int x1 = static_cast<int>(std::ceil(bounds.x2()));
    const int y_mid = static_cast<int>(std::floor(bounds.y + 0.5f * bounds.h));
    const int y_bot = static_cast<int>(std::ceil(bounds.y2())) - 1;
    canvas.fill_span(y_mid, x0, x1, *grid_color_);
    canvas.fill_span(y_bot, x0, x1, *grid_color_);
  }

  if (count_ == 0) return;

  float y_min = min_;
  float y_max = max_;
  if (!(std::isfinite(y_min) && std::isfinite(y_max) && y_max > y_min)) {
    float lo = std::numeric_limits<float>::max();
    float hi = std::numeric_limits<float>::lowest();
    for (size_t i = 0; i < count_; ++i) {
      const float v = sample_at_locked_(i);
      if (std::isfinite(v)) {
        lo = std::min(lo, v);
        hi = std::max(hi, v);
      }
    }
    if (!(hi >= lo)) return;
    const float raw_span = hi - lo;
    if (std::isfinite(raw_span)) {
      const float span = std::max(min_span_, raw_span);
      const float mid = 0.5f * lo + 0.5f * hi;
      y_min = mid - 0.5f * span;
      y_max = mid + 0.5f * span;
    } else {
      y_min = lo;
      y_max = hi;
    }
  }

  const float line_pad = std::min(
      0.25f * std::min(bounds.w, bounds.h),
      style_ == GraphStyle::BARS ? 0.5f : std::max(0.75f, 0.5f * line_width_));
  const float px0 = bounds.x + line_pad;
  const float py0 = bounds.y + line_pad;
  const float pw = std::max(1.0f, bounds.w - 2.0f * line_pad);
  const float ph = std::max(1.0f, bounds.h - 2.0f * line_pad);

  const float latest_val = sample_at_locked_(count_ - 1);
  Paint stroke_paint =
      color_.has_value() ? color_.resolve_paint(color_dir_, bounds, latest_val)
                         : Paint::solid(Color(0, 229, 255));

  if (style_ == GraphStyle::BARS) {
    const float slot_w = bounds.w / static_cast<float>(max_samples_);
    const float bar_w =
        slot_w >= 3.0f ? (slot_w - 1.0f) : std::max(1.0f, slot_w);
    const size_t start_slot = max_samples_ - count_;
    const float bar_base = std::max(0.0f, bounds.h - 1.0f);
    for (size_t i = 0; i < count_; ++i) {
      const float v = sample_at_locked_(i);
      const float t = normalize_unit_range(v, y_min, y_max);
      const float top_y = bounds.y + bar_base * (1.0f - t);
      const float bh = std::min(bounds.h, std::max(1.0f, bounds.y2() - top_y));
      const float bx = bounds.x + static_cast<float>(start_slot + i) * slot_w;
      const Paint bar_paint = color_.has_value()
                                  ? color_.resolve_paint(color_dir_, bounds, v)
                                  : stroke_paint;
      canvas.fill_rect(Rect<float>{bx, top_y, bar_w, bh}, bar_paint);
    }
    return;
  }

  Vec2 stack_pts[64];
  RAMBuffer<Vec2> ro_pts;
  Vec2* pts = stack_pts;
  if (count_ > 64) {
    if (ctx.read_only) {
      if (!ro_pts.resize(count_)) return;
      pts = ro_pts.data();
    } else {
      if (!pts_scratch_.resize(count_)) return;
      pts = pts_scratch_.data();
    }
  }
  const float denom = static_cast<float>(std::max<size_t>(1, max_samples_ - 1));
  const size_t start_slot = max_samples_ - count_;
  for (size_t i = 0; i < count_; ++i) {
    const float v = sample_at_locked_(i);
    const float t = normalize_unit_range(v, y_min, y_max);
    pts[i] = {
        px0 + pw * static_cast<float>(start_slot + i) / denom,
        py0 + ph * (1.0f - t),
    };
  }

  if (style_ == GraphStyle::AREA && count_ >= 2 && fill_alpha_ > 0.0f) {
    Paint area_paint = stroke_paint;
    area_paint.alpha *= fill_alpha_;
    const float x_start = pts[0].x;
    const float x_end = pts[count_ - 1].x;
    const float step_x = pw / denom;
    const float inv_step = step_x > 1e-4f ? 1.0f / step_x : 0.0f;
    const Rect<float> area_aabb{x_start, bounds.y,
                                std::max(1.0f, x_end - x_start), bounds.h};
    const size_t n = count_;
    const float y_bot = bounds.y2();
    canvas.fill_sdf(
        area_aabb,
        [pts, n, x_start, x_end, inv_step, y_bot](float px, float py) -> float {
          const float clamped_px = std::clamp(px, x_start, x_end);
          const float fi = (clamped_px - x_start) * inv_step;
          const size_t i0 = std::min(static_cast<size_t>(fi), n - 2);
          const float seg_t =
              std::clamp(fi - static_cast<float>(i0), 0.0f, 1.0f);
          const float cy = pts[i0].y + (pts[i0 + 1].y - pts[i0].y) * seg_t;
          return std::max({x_start - px, px - x_end, cy - py, py - y_bot});
        },
        area_paint, 1.0f);
  }

  if (count_ >= 2) {
    canvas.stroke_polyline(pts, count_, Stroke(line_width_, LineCap::ROUND),
                           stroke_paint, false);
  }
  if (show_current_dot_ || count_ == 1) {
    canvas.fill_circle(pts[count_ - 1], std::max(1.0f, line_width_ * 0.9f),
                       stroke_paint);
  }
}

}  // namespace esphome::elements
