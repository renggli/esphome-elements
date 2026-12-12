#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "element.h"

namespace esphome::elements {

enum class ScrollMode : std::uint8_t {
  NONE,
  LEFT_TO_RIGHT,
  RIGHT_TO_LEFT,
  BOTTOM_TO_TOP,
  TOP_TO_BOTTOM,
};

/// Scrolling behavior applied when `ScrollMode != ScrollMode::NONE`.
enum class ScrollStyle : std::uint8_t {
  RESET,    ///< Exits viewport completely and restarts from opposite edge.
  MARQUEE,  ///< Continuous circular wrap separated by `scroll_gap`.
  BOUNCE,   ///< Ping-pongs between start and end overflow edges.
};

/// Text element that displays a static or dynamically computed string.
class TextElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "text"; }

  void set_text(std::string text) {
    auto guard = lock_component_();
    lambda_ = nullptr;
    text_fn_ = nullptr;
    if (text_ != text) {
      text_ = std::move(text);
      has_measured_extent_ = false;
      request_measurement_ = true;
    }
    invalidate_text_cache_();
  }
  void set_lambda(std::function<std::string(TextElement&)> lambda) {
    auto guard = lock_component_();
    text_fn_ = nullptr;
    lambda_ = std::move(lambda);
    if (!lambda_ && !text_.empty()) {
      text_.clear();
      has_measured_extent_ = false;
      request_measurement_ = true;
    }
    invalidate_text_cache_();
  }
  void set_text_fn(std::function<std::string()> fn) {
    auto guard = lock_component_();
    lambda_ = nullptr;
    text_fn_ = std::move(fn);
    if (!text_fn_ && !text_.empty()) {
      text_.clear();
      has_measured_extent_ = false;
      request_measurement_ = true;
    }
    invalidate_text_cache_();
  }

  /// Returns the current text to display.
  std::string get_text();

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
  void set_color_float_source(std::function<float()> fn) {
    auto guard = lock_component_();
    color_float_src_ = std::move(fn);
  }
  ColorBinding& color_binding() { return color_; }
  void set_color_direction(GradientDirection dir) {
    auto guard = lock_component_();
    color_direction_ = dir;
  }
  void set_background_color(Color color) {
    auto guard = lock_component_();
    background_color_ = color;
  }
  void clear_background_color() {
    auto guard = lock_component_();
    background_color_.reset();
  }
  void set_font_size(float size) {
    auto guard = lock_component_();
    font_size_ = size;
    invalidate_measurement_();
  }
  void set_weight(float weight) {
    auto guard = lock_component_();
    weight_ = weight;
  }
  void set_letter_spacing(float spacing) {
    auto guard = lock_component_();
    letter_spacing_ = spacing;
    invalidate_measurement_();
  }
  void set_wrap(WrapMode wrap) {
    auto guard = lock_component_();
    wrap_ = wrap;
    invalidate_measurement_();
  }
  void set_line_spacing(float spacing) {
    auto guard = lock_component_();
    line_spacing_ = spacing;
    invalidate_measurement_();
  }
  void set_max_lines(int max_lines) {
    auto guard = lock_component_();
    max_lines_ = std::max(0, max_lines);
    invalidate_measurement_();
  }
  void set_ellipsis(bool ellipsis) {
    auto guard = lock_component_();
    ellipsis_ = ellipsis;
    invalidate_measurement_();
  }
  void set_outline_color(Color color) {
    auto guard = lock_component_();
    outline_color_ = color;
  }
  void set_outline_width(float width) {
    auto guard = lock_component_();
    outline_width_ = width;
  }
  void set_glow_color(Color color) {
    auto guard = lock_component_();
    glow_color_ = color;
  }
  void set_glow_radius(float radius) {
    auto guard = lock_component_();
    glow_radius_ = radius;
  }
  void set_glow_alpha(float alpha) {
    auto guard = lock_component_();
    glow_alpha_ = alpha;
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
  void set_scroll_style(ScrollStyle scroll_style) {
    auto guard = lock_component_();
    scroll_style_ = scroll_style;
    scroll_offset_ = 0.0f;
    bounce_time_s_ = 0.0f;
    has_last_scroll_time_ = false;
    has_measured_overflow_ = false;
  }
  void set_scroll_gap(float gap) {
    auto guard = lock_component_();
    scroll_gap_ = std::isfinite(gap) ? std::max(0.0f, gap) : 0.0f;
  }
  void set_scroll_pause(uint32_t pause_ms) {
    auto guard = lock_component_();
    scroll_pause_ms_ = pause_ms;
  }
  void set_scroll_edge_fade(float fade_px) {
    auto guard = lock_component_();
    scroll_edge_fade_ = std::isfinite(fade_px) ? std::max(0.0f, fade_px) : 0.0f;
  }

  /// Property indicating whether this element has text to display.
  bool is_active_self() override;

  bool can_complete() const override;

  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

  /// Called when the element becomes visible; resets scroll position.
  void on_show() override;
  void on_hide() override;

 protected:
  bool is_dynamic_() const {
    return static_cast<bool>(lambda_) || static_cast<bool>(text_fn_);
  }
  void refresh_text_(uint32_t frame_time);
  void invalidate_measurement_() {
    has_measured_extent_ = false;
    has_measured_overflow_ = false;
    request_measurement_ = true;
  }
  void invalidate_text_cache_() {
    text_cached_ = false;
    has_measured_overflow_ = false;
  }

  BitmapFont bitmap_font_;
  const TextFont* font_ = nullptr;
  ColorBinding color_{[] {
    ColorBinding b;
    b.set_color(Color::WHITE);
    return b;
  }()};
  std::function<float()> color_float_src_;
  GradientDirection color_direction_ = GradientDirection::HORIZONTAL;
  std::optional<Color> background_color_{};
  float font_size_ = 0.0f;
  float weight_ = 0.0f;
  float letter_spacing_ = 0.0f;
  WrapMode wrap_ = WrapMode::NONE;
  float line_spacing_ = 0.0f;
  int max_lines_ = 0;
  bool ellipsis_ = false;
  Color outline_color_ = Color::BLACK;
  float outline_width_ = 0.0f;
  Color glow_color_ = Color::BLACK;
  float glow_radius_ = 0.0f;
  float glow_alpha_ = 0.0f;
  Anchor anchor_ = {};
  Align align_ = Align::CENTER;

  ScrollMode scroll_mode_ = ScrollMode::NONE;
  ScrollStyle scroll_style_ = ScrollStyle::RESET;
  float scroll_speed_ = 10.0f;  // pixels per second
  float scroll_offset_ = 0.0f;
  float scroll_gap_ = 8.0f;
  uint32_t scroll_pause_ms_ = 0;
  float scroll_edge_fade_ = 0.0f;
  float bounce_time_s_ = 0.0f;
  uint32_t last_scroll_time_ = 0;
  bool has_last_scroll_time_ = false;
  bool scroll_overflow_only_ = false;
  uint32_t scroll_overflow_pause_ms_ = 0;
  bool is_overflowing_ = false;
  bool has_measured_overflow_ = false;
  bool has_static_start_ = false;
  uint32_t static_start_time_ = 0;

  std::string text_;
  std::function<std::string(TextElement&)> lambda_;
  std::function<std::string()> text_fn_;
  bool text_cached_ = false;
  uint32_t text_cache_frame_ = 0;
  bool request_measurement_ = true;
  bool has_measured_extent_ = false;
  bool measured_multiline_ = false;
  float measured_max_width_ = -1.0f;
  Vec2 measured_point_{};
  Vec2 measured_position_{};
  Vec2 measured_extent_{};
  TextMetrics measured_metrics_{};
  std::vector<TextLine> measured_lines_;
  Align measured_align_ = Align::CENTER;
};

}  // namespace esphome::elements
