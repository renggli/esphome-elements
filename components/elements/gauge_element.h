#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>

#include "element.h"

namespace esphome::elements {

/// Radial arc gauge element with optional needle, ticks, smoothing, and
/// `ColorScheme` / `ColorMap` fill.
class GaugeElement : public Element {
 public:
  GaugeElement(ElementComponent* component, Element* parent)
      : Element(component, parent) {
    value_binding_.set_range_span(100.0f);
  }

  const char* get_type_name() const override { return "gauge"; }
  void dump_config(int level) override;
  void on_show() override;
  void on_hide() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

  void set_value(float value) {
    with_lock_([&] {
      value_binding_.set_static(value);
      has_cached_frame_ = false;
    });
  }
  void set_lambda(std::function<float(GaugeElement&)> fn) {
    with_lock_([&] {
      if (fn) {
        value_binding_.set_fn(
            [this, fn = std::move(fn)]() { return fn(*this); });
      } else {
        value_binding_.set_static(0.0f);
      }
      has_cached_frame_ = false;
    });
  }
  LockedRef<FloatBinding> value_binding() { return lock_ref_(value_binding_); }

  void set_min(float min_val) {
    with_lock_([&] {
      min_ = min_val;
      update_smoother_span_();
    });
  }
  void set_max(float max_val) {
    with_lock_([&] {
      max_ = max_val;
      update_smoother_span_();
    });
  }
  void set_start_angle(float deg) {
    set_locked_(start_angle_deg_, finite_or(deg, 135.0f));
  }
  void set_sweep_angle(float deg) {
    set_locked_(sweep_angle_deg_, clamp_finite(deg, 1.0f, 360.0f, 270.0f));
  }
  void set_thickness(float thickness) {
    set_locked_(thickness_, positive_finite(thickness, 3.0f));
  }

  void set_color(Color color) {
    with_lock_([&] { color_.set_color(color); });
  }
  LockedRef<ColorBinding> color_binding() { return lock_ref_(color_); }
  void set_color_direction(GradientDirection dir) {
    set_locked_(color_dir_, dir);
  }

  void set_track_color(Color color) { set_locked_(track_color_, color); }
  void set_track_color(std::optional<Color> color) {
    set_locked_(track_color_, color);
  }
  void set_cap(LineCap cap) { set_locked_(cap_, cap); }
  void set_needle(bool enabled) { set_locked_(show_needle_, enabled); }
  void set_needle_color(Color color) { set_locked_(needle_color_, color); }
  void set_ticks(int ticks) { set_locked_(ticks_, std::clamp(ticks, 0, 24)); }
  void set_tick_color(Color color) { set_locked_(tick_color_, color); }

 protected:
  float eval_value_(const FrameContext& ctx);
  void update_smoother_span_() {
    if (std::isfinite(min_) && std::isfinite(max_) && max_ > min_) {
      value_binding_.set_range_span(max_ - min_);
    }
  }

  FloatBinding value_binding_;
  float cached_value_ = 0.0f;
  uint32_t cached_frame_time_ = 0;
  bool has_cached_frame_ = false;
  float min_ = 0.0f;
  float max_ = 100.0f;
  float start_angle_deg_ = 135.0f;
  float sweep_angle_deg_ = 270.0f;
  float thickness_ = 3.0f;
  ColorBinding color_;
  GradientDirection color_dir_ = GradientDirection::HORIZONTAL;
  std::optional<Color> track_color_{Color(26, 29, 36)};
  LineCap cap_ = LineCap::ROUND;
  bool show_needle_ = false;
  Color needle_color_ = Color::WHITE;
  int ticks_ = 0;
  Color tick_color_{102, 102, 119};
};

}  // namespace esphome::elements
