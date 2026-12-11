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
    value_ = value;
    lambda_ = nullptr;
  }
  void set_lambda(std::function<float(BarElement&)> lambda) {
    auto guard = lock_component_();
    lambda_ = std::move(lambda);
  }
  void set_min(float min) {
    auto guard = lock_component_();
    min_ = min;
  }
  void set_max(float max) {
    auto guard = lock_component_();
    max_ = max;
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
    fill_scheme_ = fill_scheme;
    fill_color_.reset();
  }
  void set_fill_color(Color color) {
    auto guard = lock_component_();
    fill_color_ = color;
    fill_scheme_ = nullptr;
  }
  void clear_fill() {
    auto guard = lock_component_();
    fill_color_.reset();
    fill_scheme_ = nullptr;
  }
  void set_fill_direction(GradientDirection direction) {
    auto guard = lock_component_();
    fill_direction_ = direction;
  }

  void set_background_scheme(const ColorScheme* background_scheme) {
    auto guard = lock_component_();
    background_scheme_ = background_scheme;
    background_color_.reset();
  }
  void set_background_color(Color color) {
    auto guard = lock_component_();
    background_color_ = color;
    background_scheme_ = nullptr;
  }
  void clear_background() {
    auto guard = lock_component_();
    background_color_.reset();
    background_scheme_ = nullptr;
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

  bool is_active() override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  float eval_value_();

  float value_{0.0f};
  std::function<float(BarElement&)> lambda_;
  float min_{0.0f};
  float max_{1.0f};
  BarDirection direction_{BarDirection::HORIZONTAL};
  bool reverse_{false};

  const ColorScheme* fill_scheme_{nullptr};
  std::optional<Color> fill_color_{Color::WHITE};
  GradientDirection fill_direction_{GradientDirection::HORIZONTAL};

  const ColorScheme* background_scheme_{nullptr};
  std::optional<Color> background_color_{};

  int segments_{0};
  int gap_{1};
  std::optional<Color> tip_color_{};
  float tip_width_{2.0f};
  int border_radius_{0};
};

}  // namespace esphome::elements
