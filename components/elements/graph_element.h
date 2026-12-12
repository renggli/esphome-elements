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

  const char* get_type_name() const override { return "graph"; }
  void dump_config(int level) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

  void set_value(float value);
  void set_lambda(std::function<float(GraphElement&)> lambda);
  void set_value_fn(std::function<float()> fn);
  void set_value_curve(const CurvePoint* pts, size_t count);

  void set_sample_interval(uint32_t interval_ms);
  void set_max_samples(size_t max_samples);
  void set_min(float min_val);
  void set_max(float max_val);
  void set_min_span(float min_span);
  void set_style(GraphStyle style);
  void set_line_width(float width);
  void set_fill_alpha(float alpha);
  void set_show_current_dot(bool show);
  void set_background_color(std::optional<Color> color);
  void set_grid_color(std::optional<Color> color);

  void set_color(Color color);
  void set_color_scheme(const ColorScheme* scheme);
  void set_color_map(const ColorMap* map);
  ColorBinding& color_binding() { return color_; }
  void set_color_direction(GradientDirection dir);

  /// Appends a finite sample directly into the history ring buffer.
  void push_sample(float value);
  void clear_samples();
  size_t sample_count() const;
  float sample_at(size_t index) const;

 protected:
  void sample_if_due_(uint32_t now);
  float sample_at_locked_(size_t index) const;

  std::shared_ptr<bool> alive_;
  std::function<float(GraphElement&)> lambda_;
  FloatBinding value_;
  RAMBuffer<float> samples_;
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
};

}  // namespace esphome::elements
