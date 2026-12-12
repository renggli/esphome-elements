#pragma once

#include <algorithm>
#include <cstdint>

#include "element.h"
#include "esphome/components/time/real_time_clock.h"

namespace esphome::elements {

/// Options for the graphical markers and hands of the analog clock.
struct ClockOptions {
  float start = 0.0f;
  float end = 1.0f;
  float width = 0.05f;
  float tip_width = 0.05f;
  float tip_radius = 0.0f;
  Color color = Color::WHITE;
  bool visible = false;
  bool smooth = false;
  uint32_t pause_ms = 0;
};

/// Analog clock element rendered with anti-aliased signed-distance geometry.
class ClockElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "clock"; }

  void set_time(time::RealTimeClock* time) {
    auto guard = lock_component_();
    time_ = time;
  }

  void set_minute_markers(const ClockOptions& minute_markers) {
    auto guard = lock_component_();
    minute_markers_ = minute_markers;
    ++dial_version_;
  }
  void set_hour_markers(const ClockOptions& hour_markers) {
    auto guard = lock_component_();
    hour_markers_ = hour_markers;
    ++dial_version_;
  }
  void set_quarter_markers(const ClockOptions& quarter_markers) {
    auto guard = lock_component_();
    quarter_markers_ = quarter_markers;
    ++dial_version_;
  }
  void set_second_hand(const ClockOptions& second_hand) {
    auto guard = lock_component_();
    second_hand_ = second_hand;
  }
  void set_minute_hand(const ClockOptions& minute_hand) {
    auto guard = lock_component_();
    minute_hand_ = minute_hand;
  }
  void set_hour_hand(const ClockOptions& hour_hand) {
    auto guard = lock_component_();
    hour_hand_ = hour_hand;
  }

  void set_background_color(Color color) {
    auto guard = lock_component_();
    background_color_ = color;
    has_background_color_ = true;
    ++dial_version_;
  }
  void set_border_color(Color color) {
    auto guard = lock_component_();
    border_color_ = color;
    has_border_color_ = true;
    ++dial_version_;
  }
  void set_border_width(float width) {
    auto guard = lock_component_();
    border_width_ = std::clamp(width, 0.0f, 1.0f);
    ++dial_version_;
  }
  void set_center_color(Color color) {
    auto guard = lock_component_();
    center_color_ = color;
    has_center_color_ = true;
  }
  void set_center_radius(float radius) {
    auto guard = lock_component_();
    center_radius_ = std::clamp(radius, 0.0f, 1.0f);
  }

  /// Returns true when the backing clock has a valid synced time.
  bool is_active_self() override;
  void on_hide() override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  time::RealTimeClock* time_ = nullptr;
  ClockOptions minute_markers_;
  ClockOptions hour_markers_;
  ClockOptions quarter_markers_;
  ClockOptions second_hand_;
  ClockOptions minute_hand_;
  ClockOptions hour_hand_;
  Color background_color_ = Color::BLACK;
  bool has_background_color_ = false;
  Color border_color_ = Color::WHITE;
  bool has_border_color_ = false;
  float border_width_ = 0.04f;
  Color center_color_ = Color::WHITE;
  bool has_center_color_ = false;
  float center_radius_ = 0.055f;

  uint32_t dial_version_ = 1;
  Surface dial_cache_;
  int dial_cache_bounds_w_ = 0;
  int dial_cache_bounds_h_ = 0;
  int dial_cache_box_w_ = 0;
  int dial_cache_box_h_ = 0;
  uint32_t dial_cache_version_ = 0;
};

}  // namespace esphome::elements
