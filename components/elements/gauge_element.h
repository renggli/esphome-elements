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
  using Element::Element;

  const char* get_type_name() const override { return "gauge"; }
  void dump_config(int level) override;
  void on_show() override;
  void on_hide() override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

  void set_value(float value) {
    auto guard = lock_component_();
    lambda_ = nullptr;
    value_binding_.set_static(value);
  }
  void set_lambda(std::function<float(GaugeElement&)> lambda) {
    auto guard = lock_component_();
    lambda_ = std::move(lambda);
    if (lambda_) {
      value_binding_.set_fn([this]() { return lambda_(*this); });
    } else {
      value_binding_.set_static(0.0f);
    }
  }
  void set_value_fn(std::function<float()> fn) {
    auto guard = lock_component_();
    lambda_ = nullptr;
    value_binding_.set_fn(std::move(fn));
  }
  void set_value_curve(const CurvePoint* pts, size_t count) {
    auto guard = lock_component_();
    value_binding_.set_curve(pts, count);
  }
  void set_smoothing(const SmoothingConfig& cfg) {
    auto guard = lock_component_();
    value_binding_.set_smoothing(cfg);
    update_smoother_span_();
  }

  void set_min(float min_val) {
    auto guard = lock_component_();
    min_ = min_val;
    update_smoother_span_();
  }
  void set_max(float max_val) {
    auto guard = lock_component_();
    max_ = max_val;
    update_smoother_span_();
  }
  void set_start_angle(float deg) {
    auto guard = lock_component_();
    start_angle_deg_ = std::isfinite(deg) ? deg : 135.0f;
  }
  void set_sweep_angle(float deg) {
    auto guard = lock_component_();
    sweep_angle_deg_ =
        std::isfinite(deg) ? std::clamp(deg, 1.0f, 360.0f) : 270.0f;
  }
  void set_thickness(float thickness) {
    auto guard = lock_component_();
    thickness_ =
        (std::isfinite(thickness) && thickness > 0.0f) ? thickness : 3.0f;
  }

  void set_color(Color color) {
    auto guard = lock_component_();
    color_.set_color(color);
  }
  void set_color_scheme(const ColorScheme* scheme) {
    auto guard = lock_component_();
    color_.set_scheme(scheme);
  }
  void set_color_map(const ColorMap* map) {
    auto guard = lock_component_();
    color_.set_map(map);
  }
  ColorBinding& color_binding() { return color_; }
  void set_color_direction(GradientDirection dir) {
    auto guard = lock_component_();
    color_dir_ = dir;
  }

  void set_track_color(std::optional<Color> color) {
    auto guard = lock_component_();
    track_color_ = color;
  }
  void set_cap(LineCap cap) {
    auto guard = lock_component_();
    cap_ = cap;
  }
  void set_needle(bool enabled) {
    auto guard = lock_component_();
    show_needle_ = enabled;
  }
  void set_needle_color(Color color) {
    auto guard = lock_component_();
    needle_color_ = color;
  }
  void set_ticks(int ticks) {
    auto guard = lock_component_();
    ticks_ = std::clamp(ticks, 0, 24);
  }
  void set_tick_color(Color color) {
    auto guard = lock_component_();
    tick_color_ = color;
  }

 protected:
  void update_smoother_span_() {
    if (std::isfinite(min_) && std::isfinite(max_) && max_ > min_) {
      value_binding_.set_range_span(max_ - min_);
    }
  }

  std::function<float(GaugeElement&)> lambda_;
  FloatBinding value_binding_;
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
