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
    with_lock_([&] {
      value_binding_.set_static(value);
      has_cached_frame_ = false;
    });
  }
  void set_lambda(std::function<float(BarElement&)> fn) {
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
  void set_min(float min) {
    with_lock_([&] {
      min_ = min;
      update_smoother_span_();
    });
  }
  void set_max(float max) {
    with_lock_([&] {
      max_ = max;
      update_smoother_span_();
    });
  }
  void set_direction(BarDirection direction) {
    set_locked_(direction_, direction);
  }
  void set_reverse(bool reverse) { set_locked_(reverse_, reverse); }

  void set_fill_color(Color color) {
    with_lock_([&] { fill_.set_color(color); });
  }
  LockedRef<ColorBinding> fill_binding() { return lock_ref_(fill_); }
  void clear_fill() {
    with_lock_([&] { fill_.clear(); });
  }
  void set_fill_direction(GradientDirection direction) {
    set_locked_(fill_direction_, direction);
  }

  void set_background_color(Color color) {
    with_lock_([&] { background_.set_color(color); });
  }
  LockedRef<ColorBinding> background_binding() {
    return lock_ref_(background_);
  }
  void clear_background() {
    with_lock_([&] { background_.clear(); });
  }

  void set_segments(int segments) {
    set_locked_(segments_, std::clamp(segments, 0, 64));
  }
  void set_gap(int gap) { set_locked_(gap_, std::max(0, gap)); }
  void set_tip_color(Color color) { set_locked_(tip_color_, color); }
  void clear_tip_color() {
    with_lock_([&] { tip_color_.reset(); });
  }
  void set_tip_width(float width) {
    set_locked_(tip_width_, min_finite(width, 0.0f, 0.0f));
  }
  void set_border_radius(int radius) {
    set_locked_(border_radius_, std::max(0, radius));
  }

  bool is_active_self() override;
  void on_show() override;
  void on_hide() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  void update_smoother_span_() {
    if (std::isfinite(min_) && std::isfinite(max_) && max_ > min_) {
      const float span = max_ - min_;
      value_binding_.set_range_span(
          std::isfinite(span) ? span : (0.5f * max_ - 0.5f * min_));
    }
  }
  float eval_value_(const FrameContext& ctx);

  FloatBinding value_binding_{};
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
