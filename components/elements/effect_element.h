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
    with_lock_([&] {
      effect_ = effect;
      has_start_time_ = false;
      completed_ = false;
    });
  }
  void set_period(uint32_t period_ms) {
    set_locked_(period_ms_, std::max<uint32_t>(1u, period_ms));
  }
  void set_min_alpha(float alpha) {
    set_locked_(min_alpha_, clamp_finite(alpha, 0.0f, 1.0f, 0.0f));
  }
  void set_max_alpha(float alpha) {
    set_locked_(max_alpha_, clamp_finite(alpha, 0.0f, 1.0f, 1.0f));
  }
  void set_duty_cycle(float duty_cycle) {
    set_locked_(duty_cycle_, clamp_finite(duty_cycle, 0.0f, 1.0f, 0.5f));
  }
  void set_duration(uint32_t duration_ms) {
    set_locked_(duration_ms_, duration_ms);
  }
  void set_easing(TransitionEasing easing) { set_locked_(easing_, easing); }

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

  void set_pivot(Anchor pivot) { set_locked_(pivot_, pivot); }
  void set_filter(FilterMode filter) { set_locked_(filter_, filter); }
  void set_scale(float v) {
    with_lock_([&] {
      uniform_scale_ = false;
      scale_x_.set_static(v);
      scale_y_.set_static(v);
    });
  }
  void set_uniform_scale(bool uniform) { set_locked_(uniform_scale_, uniform); }

  LockedRef<FloatBinding> offset_x() { return lock_ref_(offset_x_); }
  LockedRef<FloatBinding> offset_y() { return lock_ref_(offset_y_); }
  LockedRef<FloatBinding> scale_x() { return lock_ref_(scale_x_); }
  LockedRef<FloatBinding> scale_y() { return lock_ref_(scale_y_); }
  LockedRef<FloatBinding> angle() { return lock_ref_(angle_); }

  void on_show() override;
  void on_hide() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  void update_bindings_(float dt_s, uint32_t frame_time, bool read_only);

  Anchor pivot_{};
  FloatBinding offset_x_{};
  FloatBinding offset_y_{};
  FloatBinding scale_x_{};
  FloatBinding scale_y_{};
  FloatBinding angle_{};
  FilterMode filter_ = FilterMode::BILINEAR;
  bool uniform_scale_ = false;
  uint32_t last_frame_time_ = 0;
  bool has_last_frame_time_ = false;
};

}  // namespace esphome::elements
