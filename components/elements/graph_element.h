#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include "element.h"
#include "ram_buffer.h"

namespace esphome::elements {

/// Plotting style for `GraphElement`.
enum class GraphStyle : std::uint8_t {
  LINE,
  AREA,
  BARS,
};

/// Sparkline, area, or bar history graph element with PSRAM-aware ring buffer
/// sampled periodically in the background.
class GraphElement : public Element {
 public:
  GraphElement(ElementComponent* component, Element* parent);
  ~GraphElement() override;

  const char* get_type_name() const override { return "graph"; }
  void dump_config(int level) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;
  void on_show() override;
  void on_hide() override;

  void set_value(float value) {
    with_lock_([&] { value_.set_static(value); });
  }
  void set_lambda(std::function<float(GraphElement&)> fn) {
    with_lock_([&] {
      if (fn) {
        value_.set_fn([this, fn = std::move(fn)]() { return fn(*this); });
      } else {
        value_.set_static(0.0f);
      }
    });
  }
  LockedRef<FloatBinding> value_binding() { return lock_ref_(value_); }

  void set_sample_interval(uint32_t interval_ms) {
    set_locked_(sample_interval_ms_, std::max<uint32_t>(10, interval_ms));
  }
  void set_max_samples(size_t max_samples);
  void set_min(float min_val) { set_locked_(min_, min_val); }
  void set_max(float max_val) { set_locked_(max_, max_val); }
  void set_min_span(float min_span) {
    set_locked_(min_span_, positive_finite(min_span, 1.0f));
  }
  void set_style(GraphStyle style) { set_locked_(style_, style); }
  void set_line_width(float width) {
    set_locked_(line_width_, positive_finite(width, 1.25f));
  }
  void set_fill_alpha(float alpha) {
    set_locked_(fill_alpha_, clamp_finite(alpha, 0.0f, 1.0f, 0.35f));
  }
  void set_show_current_dot(bool show) { set_locked_(show_current_dot_, show); }
  void set_background_color(Color color) {
    set_locked_(background_color_, color);
  }
  void set_background_color(std::optional<Color> color) {
    set_locked_(background_color_, color);
  }
  void set_grid_color(Color color) { set_locked_(grid_color_, color); }
  void set_grid_color(std::optional<Color> color) {
    set_locked_(grid_color_, color);
  }

  void set_color(Color color) {
    with_lock_([&] { color_.set_color(color); });
  }
  LockedRef<ColorBinding> color_binding() { return lock_ref_(color_); }
  void set_color_direction(GradientDirection dir) {
    set_locked_(color_dir_, dir);
  }

  /// Appends a finite sample directly into the history ring buffer.
  void push_sample(float value);
  void clear_samples();
  size_t sample_count() const { return get_locked_(count_); }
  float sample_at(size_t index) const;

 protected:
  void sample_if_due_(uint32_t now);
  float sample_at_locked_(size_t index) const;

  FloatBinding value_;
  RAMBuffer<float> samples_;
  RAMBuffer<Vec2> pts_scratch_;
  size_t max_samples_ = 32;
  size_t head_ = 0;
  size_t count_ = 0;
  uint32_t sample_interval_ms_ = 60000;
  uint32_t last_sample_time_ = 0;
  bool has_sampled_ = false;
  float min_ = NAN;
  float max_ = NAN;
  float min_span_ = 1.0f;
  GraphStyle style_ = GraphStyle::LINE;
  float line_width_ = 1.25f;
  float fill_alpha_ = 0.35f;
  bool show_current_dot_ = true;
  std::optional<Color> background_color_;
  std::optional<Color> grid_color_;
  ColorBinding color_;
  GradientDirection color_dir_ = GradientDirection::VERTICAL;
  std::shared_ptr<bool> alive_;
};

}  // namespace esphome::elements
