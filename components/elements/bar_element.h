#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>

#include "element.h"

namespace esphome::elements {

/// Main axis orientation for `BarElement`.
enum class BarDirection : std::uint8_t {
  HORIZONTAL,
  VERTICAL,
};

/// Continuous progress bar or segmented level meter element.
class BarElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "bar"; }

  void set_value(float value) {
    auto guard = lock_component_();
    lambda_ = nullptr;
    value_binding_.set_static(value);
  }
  void set_lambda(std::function<float(BarElement&)> lambda) {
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
  void set_min(float min) {
    auto guard = lock_component_();
    min_ = min;
    update_smoother_span_();
  }
  void set_max(float max) {
    auto guard = lock_component_();
    max_ = max;
    update_smoother_span_();
  }
  void set_direction(BarDirection direction) {
    auto guard = lock_component_();
    direction_ = direction;
  }
  void set_reverse(bool reverse) {
    auto guard = lock_component_();
    reverse_ = reverse;
  }

  void set_fill_scheme(const ColorScheme* fill_scheme) {
    auto guard = lock_component_();
    fill_.set_scheme(fill_scheme);
  }
  void set_fill_color(Color color) {
    auto guard = lock_component_();
    fill_.set_color(color);
  }
  void set_fill_map(const ColorMap* map) {
    auto guard = lock_component_();
    fill_.set_map(map);
  }
  ColorBinding& fill_binding() { return fill_; }
  void clear_fill() {
    auto guard = lock_component_();
    fill_.clear();
  }
  void set_fill_direction(GradientDirection direction) {
    auto guard = lock_component_();
    fill_direction_ = direction;
  }

  void set_background_scheme(const ColorScheme* background_scheme) {
    auto guard = lock_component_();
    background_.set_scheme(background_scheme);
  }
  void set_background_color(Color color) {
    auto guard = lock_component_();
    background_.set_color(color);
  }
  void set_background_map(const ColorMap* map) {
    auto guard = lock_component_();
    background_.set_map(map);
  }
  ColorBinding& background_binding() { return background_; }
  void clear_background() {
    auto guard = lock_component_();
    background_.clear();
  }

  void set_segments(int segments) {
    auto guard = lock_component_();
    segments_ = std::max(0, segments);
  }
  void set_gap(int gap) {
    auto guard = lock_component_();
    gap_ = std::max(0, gap);
  }
  void set_tip_color(Color color) {
    auto guard = lock_component_();
    tip_color_ = color;
  }
  void clear_tip_color() {
    auto guard = lock_component_();
    tip_color_.reset();
  }
  void set_tip_width(float width) {
    auto guard = lock_component_();
    tip_width_ = std::isfinite(width) ? std::max(0.0f, width) : 0.0f;
  }
  void set_border_radius(int radius) {
    auto guard = lock_component_();
    border_radius_ = std::max(0, radius);
  }

  bool is_active_self() override;
  void on_show() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  void update_smoother_span_() {
    if (std::isfinite(min_) && std::isfinite(max_) && max_ > min_) {
      value_binding_.set_range_span(max_ - min_);
    }
  }
  float eval_value_(const FrameContext& ctx);

  FloatBinding value_binding_{};
  std::function<float(BarElement&)> lambda_;
  float cached_value_{NAN};
  uint32_t cached_frame_time_{0};
  bool has_cached_frame_{false};
  float min_{0.0f};
  float max_{1.0f};
  BarDirection direction_{BarDirection::HORIZONTAL};
  bool reverse_{false};

  ColorBinding fill_{[] {
    ColorBinding b;
    b.set_color(Color::WHITE);
    return b;
  }()};
  GradientDirection fill_direction_{GradientDirection::HORIZONTAL};

  ColorBinding background_{};

  int segments_{0};
  int gap_{1};
  std::optional<Color> tip_color_{};
  float tip_width_{2.0f};
  int border_radius_{0};
};

}  // namespace esphome::elements
