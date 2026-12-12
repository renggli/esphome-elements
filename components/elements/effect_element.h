#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>

#include "delegate_element.h"
#include "transition.h"

namespace esphome::elements {

/// Temporal alpha effect mode applied by `EffectElement`.
enum class EffectType : std::uint8_t {
  PULSE,
  BLINK,
  FADE_IN,
  FADE_OUT,
};

/// Delegate element that modulates its child's opacity over time (`pulse`,
/// `blink`, `fade_in`, `fade_out`) using pooled `Canvas::push_layer` isolation.
class EffectElement final : public DelegateElement {
 public:
  using DelegateElement::DelegateElement;

  const char* get_type_name() const override { return "effect"; }

  void set_effect(EffectType effect) {
    auto guard = lock_component_();
    effect_ = effect;
    has_start_time_ = false;
    completed_ = false;
  }
  void set_period(uint32_t period_ms) {
    auto guard = lock_component_();
    period_ms_ = std::max<uint32_t>(1u, period_ms);
  }
  void set_min_alpha(float alpha) {
    auto guard = lock_component_();
    min_alpha_ = std::isfinite(alpha) ? std::clamp(alpha, 0.0f, 1.0f) : 0.0f;
  }
  void set_max_alpha(float alpha) {
    auto guard = lock_component_();
    max_alpha_ = std::isfinite(alpha) ? std::clamp(alpha, 0.0f, 1.0f) : 1.0f;
  }
  void set_duty_cycle(float duty_cycle) {
    auto guard = lock_component_();
    duty_cycle_ =
        std::isfinite(duty_cycle) ? std::clamp(duty_cycle, 0.0f, 1.0f) : 0.5f;
  }
  void set_duration(uint32_t duration_ms) {
    auto guard = lock_component_();
    duration_ms_ = duration_ms;
  }
  void set_easing(TransitionEasing easing) {
    auto guard = lock_component_();
    easing_ = easing;
  }

  bool can_complete() const override;
  void on_show() override;
  void on_hide() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  float compute_alpha_(uint32_t now) const;

  EffectType effect_ = EffectType::PULSE;
  uint32_t period_ms_ = 2000;
  float min_alpha_ = 0.0f;
  float max_alpha_ = 1.0f;
  float duty_cycle_ = 0.5f;
  uint32_t duration_ms_ = 500;
  TransitionEasing easing_ = TransitionEasing::EASE_IN_OUT;
  uint32_t start_time_ = 0;
  bool has_start_time_ = false;
  bool completed_ = false;
};

/// Delegate element that applies 2D affine transforms (`offset_x`, `offset_y`,
/// `scale_x`, `scale_y`, `angle`) around a `pivot` anchor to its child element.
class TransformElement final : public DelegateElement {
 public:
  explicit TransformElement(ElementComponent* component, Element* parent)
      : DelegateElement(component, parent) {
    scale_x_.set_static(1.0f);
    scale_y_.set_static(1.0f);
  }

  const char* get_type_name() const override { return "transform"; }

  void set_pivot(Anchor pivot) {
    auto guard = lock_component_();
    pivot_ = pivot;
  }
  void set_filter(FilterMode filter) {
    auto guard = lock_component_();
    filter_ = filter;
  }

  void set_offset_x(float v) {
    auto guard = lock_component_();
    offset_x_.set_static(v);
  }
  void set_offset_x_fn(std::function<float()> fn) {
    auto guard = lock_component_();
    offset_x_.set_fn(std::move(fn));
  }
  void set_offset_x_curve(const CurvePoint* pts, size_t count) {
    auto guard = lock_component_();
    offset_x_.set_curve(pts, count);
  }
  void set_offset_x_smoothing(const SmoothingConfig& cfg) {
    auto guard = lock_component_();
    offset_x_.set_smoothing(cfg);
  }

  void set_offset_y(float v) {
    auto guard = lock_component_();
    offset_y_.set_static(v);
  }
  void set_offset_y_fn(std::function<float()> fn) {
    auto guard = lock_component_();
    offset_y_.set_fn(std::move(fn));
  }
  void set_offset_y_curve(const CurvePoint* pts, size_t count) {
    auto guard = lock_component_();
    offset_y_.set_curve(pts, count);
  }
  void set_offset_y_smoothing(const SmoothingConfig& cfg) {
    auto guard = lock_component_();
    offset_y_.set_smoothing(cfg);
  }

  void set_scale(float v) {
    auto guard = lock_component_();
    scale_x_.set_static(v);
    scale_y_.set_static(v);
  }
  void set_scale_fn(std::function<float()> fn) {
    auto guard = lock_component_();
    scale_x_.set_fn(fn);
    scale_y_.set_fn(std::move(fn));
  }
  void set_scale_curve(const CurvePoint* pts, size_t count) {
    auto guard = lock_component_();
    scale_x_.set_curve(pts, count);
    scale_y_.set_curve(pts, count);
  }
  void set_scale_smoothing(const SmoothingConfig& cfg) {
    auto guard = lock_component_();
    scale_x_.set_smoothing(cfg);
    scale_y_.set_smoothing(cfg);
  }

  void set_scale_x(float v) {
    auto guard = lock_component_();
    scale_x_.set_static(v);
  }
  void set_scale_x_fn(std::function<float()> fn) {
    auto guard = lock_component_();
    scale_x_.set_fn(std::move(fn));
  }
  void set_scale_x_curve(const CurvePoint* pts, size_t count) {
    auto guard = lock_component_();
    scale_x_.set_curve(pts, count);
  }
  void set_scale_x_smoothing(const SmoothingConfig& cfg) {
    auto guard = lock_component_();
    scale_x_.set_smoothing(cfg);
  }

  void set_scale_y(float v) {
    auto guard = lock_component_();
    scale_y_.set_static(v);
  }
  void set_scale_y_fn(std::function<float()> fn) {
    auto guard = lock_component_();
    scale_y_.set_fn(std::move(fn));
  }
  void set_scale_y_curve(const CurvePoint* pts, size_t count) {
    auto guard = lock_component_();
    scale_y_.set_curve(pts, count);
  }
  void set_scale_y_smoothing(const SmoothingConfig& cfg) {
    auto guard = lock_component_();
    scale_y_.set_smoothing(cfg);
  }

  void set_angle(float deg) {
    auto guard = lock_component_();
    angle_.set_static(deg);
  }
  void set_angle_fn(std::function<float()> fn) {
    auto guard = lock_component_();
    angle_.set_fn(std::move(fn));
  }
  void set_angle_curve(const CurvePoint* pts, size_t count) {
    auto guard = lock_component_();
    angle_.set_curve(pts, count);
  }
  void set_angle_smoothing(const SmoothingConfig& cfg) {
    auto guard = lock_component_();
    angle_.set_smoothing(cfg);
  }

  void on_show() override;
  void on_hide() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  void update_bindings_(float dt_s, bool read_only);

  Anchor pivot_{};
  FloatBinding offset_x_{};
  FloatBinding offset_y_{};
  FloatBinding scale_x_{};
  FloatBinding scale_y_{};
  FloatBinding angle_{};
  FilterMode filter_ = FilterMode::BILINEAR;
  uint32_t last_frame_time_ = 0;
  bool has_last_frame_time_ = false;
};

}  // namespace esphome::elements
