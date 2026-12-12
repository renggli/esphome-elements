#include "gauge_element.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace esphome::elements {

namespace {
constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;
}  // namespace

void GaugeElement::dump_config(int level) {
  Element::dump_config(level);
  ESP_LOGCONFIG("elements.gauge",
                "%*sGauge Element (min=%.1f max=%.1f start=%.1f sweep=%.1f)",
                level * 2, "", min_, max_, start_angle_deg_, sweep_angle_deg_);
}

void GaugeElement::on_show() {
  Element::on_show();
  value_binding_.on_show();
}

void GaugeElement::on_hide() {
  value_binding_.reset_smoothing();
  Element::on_hide();
}

void GaugeElement::draw(Canvas& canvas, const Rect<float>& bounds,
                        const FrameContext& ctx) {
  if (bounds.empty() || !canvas.is_visible(bounds)) return;

  const float min_side = std::min(bounds.w, bounds.h);
  const float half_min = 0.5f * min_side;
  const float thick = std::clamp(thickness_, 0.5f, half_min);
  const float radius = half_min - 0.5f * thick;
  if (!(radius > 0.0f) || !std::isfinite(radius)) return;

  const float cx = bounds.x + 0.5f * bounds.w;
  const float cy = bounds.y + 0.5f * bounds.h;
  const Vec2 center{cx, cy};
  const float a0 = start_angle_deg_ * kDegToRad;
  const float sweep_rad =
      std::clamp(sweep_angle_deg_, 1.0f, 360.0f) * kDegToRad;

  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  if (track_color_.has_value()) {
    canvas.stroke_arc(center, radius, a0, a0 + sweep_rad, Stroke(thick, cap_),
                      Paint::solid(*track_color_));
  }

  if (ticks_ >= 2) {
    const float r_in = std::max(0.0f, radius - 0.5f * thick - 2.0f);
    const float r_out = std::max(0.0f, radius - 0.5f * thick);
    if (r_out > r_in + 0.25f) {
      const Stroke tick_stroke(1.0f, LineCap::BUTT);
      const Paint tick_paint = Paint::solid(tick_color_);
      const int denom = sweep_angle_deg_ >= 359.5f ? ticks_ : (ticks_ - 1);
      for (int i = 0; i < ticks_; ++i) {
        const float ang = a0 + sweep_rad * (static_cast<float>(i) /
                                            static_cast<float>(denom));
        const float cs = std::cos(ang);
        const float sn = std::sin(ang);
        canvas.stroke_line({cx + r_in * cs, cy + r_in * sn},
                           {cx + r_out * cs, cy + r_out * sn}, tick_stroke,
                           tick_paint);
      }
    }
  }

  const float dt = ctx.read_only ? 0.0f : ctx.dt;
  const float raw_v = value_binding_.eval(dt, ctx.read_only);
  const float span = (std::isfinite(min_) && std::isfinite(max_) && max_ > min_)
                         ? (max_ - min_)
                         : 0.0f;
  const float frac = (std::isfinite(raw_v) && span > 0.0f)
                         ? std::clamp((raw_v - min_) / span, 0.0f, 1.0f)
                         : 0.0f;

  if (frac > 0.001f) {
    Paint active_paint = color_.has_value()
                             ? color_.resolve_paint(color_dir_, bounds, raw_v)
                             : Paint::solid(Color(0, 229, 255));
    canvas.stroke_arc(center, radius, a0, a0 + sweep_rad * frac,
                      Stroke(thick, cap_), active_paint);
  }

  if (show_needle_) {
    const float val_ang = a0 + sweep_rad * frac;
    const float tip_r = std::max(1.0f, radius - 0.1f * thick);
    const Vec2 tip{cx + tip_r * std::cos(val_ang),
                   cy + tip_r * std::sin(val_ang)};
    const Paint np = Paint::solid(needle_color_);
    canvas.fill_capsule(center, tip, 1.2f, 0.5f, np);
    canvas.fill_circle(center, 1.5f, np);
  }
}

}  // namespace esphome::elements
