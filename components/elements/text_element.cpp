#include "text_element.h"

#include <cmath>

#include "display.h"

namespace esphome::elements {

using display::TextAlign;

const int TEXT_ALIGN_X = (int)TextAlign::LEFT |
                         (int)TextAlign::CENTER_HORIZONTAL |
                         (int)TextAlign::RIGHT;
const int TEXT_ALIGN_Y = (int)TextAlign::TOP | (int)TextAlign::CENTER_VERTICAL |
                         (int)TextAlign::BASELINE | (int)TextAlign::BOTTOM;

namespace {

void apply_scroll_placement(ScrollMode mode, Anchor& anchor, TextAlign& align) {
  switch (mode) {
    case ScrollMode::NONE:
      break;
    case ScrollMode::LEFT_TO_RIGHT:
      anchor.fraction.x = 1.0f;
      align = TextAlign((int(align) & ~TEXT_ALIGN_X) | int(TextAlign::LEFT));
      break;
    case ScrollMode::RIGHT_TO_LEFT:
      anchor.fraction.x = 0.0f;
      align = TextAlign((int(align) & ~TEXT_ALIGN_X) | int(TextAlign::RIGHT));
      break;
    case ScrollMode::BOTTOM_TO_TOP:
      anchor.fraction.y = 1.0f;
      align = TextAlign((int(align) & ~TEXT_ALIGN_Y) | int(TextAlign::TOP));
      break;
    case ScrollMode::TOP_TO_BOTTOM:
      anchor.fraction.y = 0.0f;
      align = TextAlign((int(align) & ~TEXT_ALIGN_Y) | int(TextAlign::BOTTOM));
      break;
  }
}

}  // namespace

bool TextElement::can_complete() const {
  if (scroll_mode_ == ScrollMode::NONE) return false;
  if (scroll_overflow_only_) {
    if (!has_measured_overflow_) {
      return scroll_speed_ > 0.0f || scroll_overflow_pause_ms_ > 0;
    }
    return is_overflowing_ ? (scroll_speed_ > 0.0f)
                           : (scroll_overflow_pause_ms_ > 0);
  }
  return scroll_speed_ > 0.0f;
}

void TextElement::refresh_text_(uint32_t frame_time, bool cache_result) {
  std::string new_text = get_text();
  if (text_ != new_text) {
    text_ = std::move(new_text);
    has_measured_extent_ = false;
    has_measured_overflow_ = false;
    request_measurement_ = true;
  }
  if (cache_result) {
    text_cache_frame_ = frame_time;
    text_cached_ = true;
  }
}

void TextElement::update_state(const FrameContext& ctx) {
  Element::update_state(ctx);
  if (!text_cached_ || is_text_dynamic_()) {
    refresh_text_(ctx.frame_time, true);
  }
}

void TextElement::draw(display::Display& display, const display::Rect& bounds,
                       const FrameContext& ctx) {
  // Update the text if not cached for this frame (read-only uses existing
  // cached text or evaluates into a local string without mutating state).
  std::string local_text;
  const std::string* active_text_ptr = &text_;
  if (ctx.read_only) {
    if (!text_cached_) {
      local_text = get_text();
      active_text_ptr = &local_text;
    }
  } else if (!text_cached_ ||
             (is_text_dynamic_() && text_cache_frame_ != ctx.frame_time)) {
    refresh_text_(ctx.frame_time, true);
  }
  const std::string& active_text = *active_text_ptr;

  // If there is no font or text or the bounds are empty, skip drawing.
  if (font_ == nullptr || active_text.empty() || bounds.w <= 0 ||
      bounds.h <= 0) {
    return;
  }

  Point<int> extent = measured_extent_;
  const bool have_cached_extent =
      has_measured_extent_ && (!ctx.read_only || text_cached_);
  const uint32_t now = ctx.frame_time;
  bool current_overflow = is_overflowing_;
  if (scroll_mode_ != ScrollMode::NONE && scroll_overflow_only_) {
    if (!have_cached_extent) {
      int dummy_x = 0;
      int dummy_y = 0;
      display.get_text_bounds(0, 0, active_text.c_str(), font_,
                              display::TextAlign::TOP_LEFT, &dummy_x, &dummy_y,
                              &extent.x, &extent.y);
      if (!ctx.read_only) {
        measured_extent_ = extent;
        has_measured_extent_ = true;
        request_measurement_ = true;
      }
    }
    current_overflow = (scroll_mode_ == ScrollMode::LEFT_TO_RIGHT ||
                        scroll_mode_ == ScrollMode::RIGHT_TO_LEFT)
                           ? (extent.x > bounds.w)
                           : (extent.y > bounds.h);
    if (!ctx.read_only) {
      has_measured_overflow_ = true;
      if (current_overflow != is_overflowing_) {
        is_overflowing_ = current_overflow;
        scroll_offset_ = 0.0f;
        last_scroll_time_ = now;
        has_last_scroll_time_ = true;
        static_start_time_ = now;
        has_static_start_ = true;
      }
    }
  }

  bool should_scroll = scroll_mode_ != ScrollMode::NONE &&
                       (!scroll_overflow_only_ || current_overflow);

  Anchor draw_anchor = anchor_;
  TextAlign draw_align = align_;
  if (should_scroll) {
    apply_scroll_placement(scroll_mode_, draw_anchor, draw_align);
  }

  // Compute the placement of the text.
  Point<int> point = draw_anchor.get(bounds);

  // Measure the scrolling origin once whenever text, font, point, or align
  // changes.
  Point<int> position = measured_position_;
  if (should_scroll &&
      ((ctx.read_only && !text_cached_) || request_measurement_ ||
       point != measured_point_ || draw_align != measured_align_)) {
    display.get_text_bounds(point.x, point.y, active_text.c_str(), font_,
                            draw_align, &position.x, &position.y, &extent.x,
                            &extent.y);
    if (!ctx.read_only) {
      measured_position_ = position;
      measured_extent_ = extent;
      measured_point_ = point;
      measured_align_ = draw_align;
      has_measured_extent_ = true;
      request_measurement_ = false;
    }
  }

  // Update the placement, if we scroll.
  if (should_scroll) {
    if (!ctx.read_only) {
      if (has_last_scroll_time_) {
        scroll_offset_ +=
            elapsed_ms(now, last_scroll_time_) * scroll_speed_ / 1000.0f;
      }
      last_scroll_time_ = now;
      has_last_scroll_time_ = true;
    }
    int dist = static_cast<int>(scroll_offset_);
    Point<int> delta = {
        .x = (scroll_mode_ == ScrollMode::RIGHT_TO_LEFT ? 1 : 0) -
             (scroll_mode_ == ScrollMode::LEFT_TO_RIGHT ? 1 : 0),
        .y = (scroll_mode_ == ScrollMode::TOP_TO_BOTTOM ? 1 : 0) -
             (scroll_mode_ == ScrollMode::BOTTOM_TO_TOP ? 1 : 0),
    };
    point.x += delta.x * dist;
    point.y += delta.y * dist;
    Point<int> current = {
        .x = position.x + delta.x * dist,
        .y = position.y + delta.y * dist,
    };
    bool exited = false;
    switch (scroll_mode_) {
      case ScrollMode::LEFT_TO_RIGHT:
        exited = current.x + extent.x < bounds.x;
        break;
      case ScrollMode::RIGHT_TO_LEFT:
        exited = current.x > bounds.x2();
        break;
      case ScrollMode::BOTTOM_TO_TOP:
        exited = current.y + extent.y < bounds.y;
        break;
      case ScrollMode::TOP_TO_BOTTOM:
        exited = current.y > bounds.y2();
        break;
      case ScrollMode::NONE:
        break;
    }
    if (exited) {
      if (!ctx.read_only) {
        const float frac = scroll_offset_ - std::floor(scroll_offset_);
        scroll_offset_ = (frac >= 0.0f && frac < 1.0f) ? frac : 0.0f;
        on_complete();
      }
      return;
    }
  }

  // Draw the text.
  {
    ScopedDisplayClip clip(display, bounds);
    display.print(point.x, point.y, font_, color_, draw_align,
                  active_text.c_str(), background_color_);
  }

  if (!ctx.read_only && !should_scroll && scroll_mode_ != ScrollMode::NONE &&
      scroll_overflow_only_ && scroll_overflow_pause_ms_ > 0) {
    if (!has_static_start_) {
      static_start_time_ = now;
      has_static_start_ = true;
    } else if (elapsed_ms(now, static_start_time_) >=
               scroll_overflow_pause_ms_) {
      static_start_time_ = now;
      on_complete();
    }
  }
}

void TextElement::on_show() {
  scroll_offset_ = 0.0f;
  has_last_scroll_time_ = false;
  has_static_start_ = false;
  Element::on_show();
}

void TextElement::on_hide() {
  has_last_scroll_time_ = false;
  has_static_start_ = false;
  is_overflowing_ = false;
  invalidate_text_cache_();
  Element::on_hide();
}

bool TextElement::is_active() {
  if (text_cached_) return !text_.empty();
  return !get_text().empty();
}

std::string StaticTextElement::get_text() { return text_; }

std::string DynamicTextElement::get_text() {
  if (!lambda_) return "";
  return lambda_(*this);
}

std::string TimeTextElement::get_text() {
  if (time_ == nullptr) return "";
  auto now = time_->now();
  if (!now.is_valid()) return "";
  return now.strftime(format_);
}

}  // namespace esphome::elements
