#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "element.h"
#include "esphome/components/time/real_time_clock.h"
#include "font.h"
#include "geometry.h"

namespace esphome::elements {

enum class ScrollMode : std::uint8_t {
  NONE,
  LEFT_TO_RIGHT,
  RIGHT_TO_LEFT,
  BOTTOM_TO_TOP,
  TOP_TO_BOTTOM,
};

/// Abstract base class for all text-based elements.
class TextElement : public Element {
 public:
  using Element::Element;

  /// Returns the text to display. Subclasses provide the content.
  virtual std::string get_text() = 0;

  void set_font(const TextFont* font) {
    auto guard = lock_component_();
    font_ = font;
    has_measured_extent_ = false;
    has_measured_overflow_ = false;
    request_measurement_ = true;
  }
  void set_font(font::Font* font) {
    auto guard = lock_component_();
    bitmap_font_.set_font(font);
    font_ = font != nullptr ? &bitmap_font_ : nullptr;
    has_measured_extent_ = false;
    has_measured_overflow_ = false;
    request_measurement_ = true;
  }
  void set_color(Color color) {
    auto guard = lock_component_();
    color_ = color;
  }
  void set_background_color(Color color) {
    auto guard = lock_component_();
    background_color_ = color;
  }
  void clear_background_color() {
    auto guard = lock_component_();
    background_color_.reset();
  }
  void set_anchor(Anchor anchor) {
    auto guard = lock_component_();
    anchor_ = anchor;
  }
  void set_align(Align align) {
    auto guard = lock_component_();
    align_ = align;
  }

  void set_scroll_mode(ScrollMode scroll_mode) {
    auto guard = lock_component_();
    scroll_mode_ = scroll_mode;
    has_measured_overflow_ = false;
  }
  void set_scroll_speed(float scroll_speed) {
    auto guard = lock_component_();
    scroll_speed_ = scroll_speed;
  }
  /// Scroll only when the rendered text exceeds the element's bounds.
  void set_scroll_overflow_only(bool scroll_overflow_only) {
    auto guard = lock_component_();
    scroll_overflow_only_ = scroll_overflow_only;
    has_measured_overflow_ = false;
  }
  /// Pause duration in milliseconds before static overflowing-disabled text
  /// completes (0 disables completion when text fits).
  void set_scroll_overflow_pause(uint32_t pause_ms) {
    auto guard = lock_component_();
    scroll_overflow_pause_ms_ = pause_ms;
  }

  /// Property indicating whether this element has text to display.
  bool is_active() override;

  bool can_complete() const override;

  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

  /// Called when the element becomes visible; resets scroll position.
  void on_show() override;
  void on_hide() override;

 protected:
  virtual bool is_text_dynamic_() const { return true; }
  void refresh_text_(uint32_t frame_time, bool cache_result);
  void invalidate_text_cache_() {
    text_cached_ = false;
    has_measured_overflow_ = false;
  }

  BitmapFont bitmap_font_;
  const TextFont* font_ = nullptr;
  Color color_ = Color::WHITE;
  std::optional<Color> background_color_{};
  Anchor anchor_ = {};
  Align align_ = Align::CENTER;

  ScrollMode scroll_mode_ = ScrollMode::NONE;
  float scroll_speed_ = 10.0f;  // pixels per second
  float scroll_offset_ = 0.0f;
  uint32_t last_scroll_time_ = 0;
  bool has_last_scroll_time_ = false;
  bool scroll_overflow_only_ = false;
  uint32_t scroll_overflow_pause_ms_ = 0;
  bool is_overflowing_ = false;
  bool has_measured_overflow_ = false;
  bool has_static_start_ = false;
  uint32_t static_start_time_ = 0;

  std::string text_;
  bool text_cached_ = false;
  uint32_t text_cache_frame_ = 0;
  bool request_measurement_ = true;
  bool has_measured_extent_ = false;
  Vec2 measured_point_{};
  Vec2 measured_position_{};
  Vec2 measured_extent_{};
  Align measured_align_ = Align::CENTER;
};

/// Text element that displays a fixed string.
class StaticTextElement : public TextElement {
 public:
  using TextElement::TextElement;

  const char* get_type_name() const override { return "static_text"; }

  void set_text(std::string text) {
    auto guard = lock_component_();
    text_ = std::move(text);
    invalidate_text_cache_();
  }
  std::string get_text() override;

 protected:
  bool is_text_dynamic_() const override { return false; }
  std::string text_;
};

/// Text element that uses a lambda to generate text dynamically.
class DynamicTextElement : public TextElement {
 public:
  using TextElement::TextElement;

  const char* get_type_name() const override { return "dynamic_text"; }

  std::string get_text() override;

  void set_lambda(std::function<std::string(DynamicTextElement&)> lambda) {
    auto guard = lock_component_();
    lambda_ = std::move(lambda);
    invalidate_text_cache_();
  }

 protected:
  std::function<std::string(DynamicTextElement&)> lambda_;
};

/// Text element that displays the current time using a format string.
class TimeTextElement : public TextElement {
 public:
  using TextElement::TextElement;

  const char* get_type_name() const override { return "time_text"; }

  std::string get_text() override;

  void set_time(time::RealTimeClock* time) {
    auto guard = lock_component_();
    time_ = time;
    invalidate_text_cache_();
  }
  void set_format(std::string format) {
    auto guard = lock_component_();
    format_ = std::move(format);
    invalidate_text_cache_();
  }

 protected:
  time::RealTimeClock* time_ = nullptr;
  std::string format_;
};

}  // namespace esphome::elements
