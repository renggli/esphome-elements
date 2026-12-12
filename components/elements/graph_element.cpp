#include "graph_element.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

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

void GraphElement::dump_config(int level) {
  Element::dump_config(level);
  ESP_LOGCONFIG("elements.graph",
                "%*sGraph Element (samples=%zu/%zu interval=%ums)", level * 2,
                "", count_, max_samples_, sample_interval_ms_);
}

void GraphElement::set_value(float value) {
  auto guard = lock_component_();
  lambda_ = nullptr;
  value_.set_static(value);
}

void GraphElement::set_lambda(std::function<float(GraphElement&)> lambda) {
  auto guard = lock_component_();
  lambda_ = std::move(lambda);
  if (lambda_) {
    value_.set_fn([this]() { return lambda_(*this); });
  } else {
    value_.set_static(0.0f);
  }
}

void GraphElement::set_value_fn(std::function<float()> fn) {
  auto guard = lock_component_();
  lambda_ = nullptr;
  value_.set_fn(std::move(fn));
}

void GraphElement::set_value_curve(const CurvePoint* pts, size_t count) {
  auto guard = lock_component_();
  value_.set_curve(pts, count);
}

void GraphElement::set_sample_interval(uint32_t interval_ms) {
  auto guard = lock_component_();
  sample_interval_ms_ = std::max<uint32_t>(10, interval_ms);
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

void GraphElement::set_min(float min_val) {
  auto guard = lock_component_();
  min_ = min_val;
}

void GraphElement::set_max(float max_val) {
  auto guard = lock_component_();
  max_ = max_val;
}

void GraphElement::set_min_span(float min_span) {
  auto guard = lock_component_();
  min_span_ = (std::isfinite(min_span) && min_span > 0.0f) ? min_span : 1.0f;
}

void GraphElement::set_style(GraphStyle style) {
  auto guard = lock_component_();
  style_ = style;
}

void GraphElement::set_line_width(float width) {
  auto guard = lock_component_();
  line_width_ = (std::isfinite(width) && width > 0.0f) ? width : 1.25f;
}

void GraphElement::set_fill_alpha(float alpha) {
  auto guard = lock_component_();
  fill_alpha_ = std::isfinite(alpha) ? std::clamp(alpha, 0.0f, 1.0f) : 0.35f;
}

void GraphElement::set_show_current_dot(bool show) {
  auto guard = lock_component_();
  show_current_dot_ = show;
}

void GraphElement::set_background_color(std::optional<Color> color) {
  auto guard = lock_component_();
  background_color_ = color;
}

void GraphElement::set_grid_color(std::optional<Color> color) {
  auto guard = lock_component_();
  grid_color_ = color;
}

void GraphElement::set_color(Color color) {
  auto guard = lock_component_();
  color_.set_color(color);
}

void GraphElement::set_color_scheme(const ColorScheme* scheme) {
  auto guard = lock_component_();
  color_.set_scheme(scheme);
}

void GraphElement::set_color_map(const ColorMap* map) {
  auto guard = lock_component_();
  color_.set_map(map);
}

void GraphElement::set_color_direction(GradientDirection dir) {
  auto guard = lock_component_();
  color_dir_ = dir;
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

size_t GraphElement::sample_count() const {
  auto guard = lock_component_();
  return count_;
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
  if (has_sampled_ && (now - last_sample_time_) < sample_interval_ms_) {
    return;
  }
  last_sample_time_ = now;
  has_sampled_ = true;
  const float raw = value_.eval_raw();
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
    const float span = std::max(min_span_, hi - lo);
    const float mid = 0.5f * (lo + hi);
    y_min = mid - 0.5f * span;
    y_max = mid + 0.5f * span;
  }
  const float inv_span = 1.0f / (y_max - y_min);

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
    for (size_t i = 0; i < count_; ++i) {
      const float v = sample_at_locked_(i);
      const float t = std::clamp((v - y_min) * inv_span, 0.0f, 1.0f);
      const float top_y = bounds.y + (bounds.h - 1.0f) * (1.0f - t);
      const float bh = std::max(1.0f, bounds.y2() - top_y);
      const float bx = bounds.x + static_cast<float>(start_slot + i) * slot_w;
      const Paint bar_paint = color_.has_value()
                                  ? color_.resolve_paint(color_dir_, bounds, v)
                                  : stroke_paint;
      canvas.fill_rect(Rect<float>{bx, top_y, bar_w, bh}, bar_paint);
    }
    return;
  }

  Vec2 stack_pts[64];
  std::vector<Vec2> heap_pts;
  Vec2* pts = stack_pts;
  if (count_ > 64) {
    heap_pts.resize(count_);
    pts = heap_pts.data();
  }
  const float denom = static_cast<float>(std::max<size_t>(1, max_samples_ - 1));
  const size_t start_slot = max_samples_ - count_;
  for (size_t i = 0; i < count_; ++i) {
    const float v = sample_at_locked_(i);
    const float t = std::clamp((v - y_min) * inv_span, 0.0f, 1.0f);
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
        [pts, n, x_start, inv_step, y_bot](float px, float py) -> float {
          if (px < x_start) return x_start - px;
          const float fi = (px - x_start) * inv_step;
          const size_t i0 = std::min(static_cast<size_t>(fi), n - 2);
          const float seg_t =
              std::clamp(fi - static_cast<float>(i0), 0.0f, 1.0f);
          const float cy = pts[i0].y + (pts[i0 + 1].y - pts[i0].y) * seg_t;
          return std::max(cy - py, py - y_bot);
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
