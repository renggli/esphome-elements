#include "text_element.h"

#include <cmath>

namespace esphome::elements {

namespace {

inline Align replace_h_align(Align align, Align h) {
  return (align & Align::VERTICAL_MASK) | h;
}

inline Align replace_v_align(Align align, Align v) {
  return (align & Align::HORIZONTAL_MASK) | v;
}

void apply_scroll_placement(ScrollMode mode, Anchor& anchor, Align& align) {
  switch (mode) {
    case ScrollMode::NONE:
      break;
    case ScrollMode::LEFT_TO_RIGHT:
      anchor.fraction.x = 1.0f;
      align = replace_h_align(align, Align::LEFT);
      break;
    case ScrollMode::RIGHT_TO_LEFT:
      anchor.fraction.x = 0.0f;
      align = replace_h_align(align, Align::RIGHT);
      break;
    case ScrollMode::BOTTOM_TO_TOP:
      anchor.fraction.y = 1.0f;
      align = replace_v_align(align, Align::TOP);
      break;
    case ScrollMode::TOP_TO_BOTTOM:
      anchor.fraction.y = 0.0f;
      align = replace_v_align(align, Align::BOTTOM);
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

void TextElement::draw(Canvas& canvas, const Rect<float>& bounds,
                       const FrameContext& ctx) {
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

  if (font_ == nullptr || active_text.empty() || bounds.empty() ||
      !canvas.is_visible(bounds)) {
    return;
  }

  TextStyle style;
  style.fill = color_scheme_ != nullptr
                   ? Paint::gradient(color_scheme_, color_direction_, {})
                   : Paint::solid(color_);
  style.background = background_color_;
  style.outline_paint = Paint::solid(outline_color_);
  style.outline_width = outline_width_;
  style.glow_color = glow_color_;
  style.glow_radius = glow_radius_;
  style.glow_alpha = glow_alpha_;
  style.size = font_size_;
  style.weight = weight_;
  style.letter_spacing = letter_spacing_;

  TextMetrics metrics = measured_metrics_;
  bool have_frame_metrics =
      has_measured_extent_ && (!ctx.read_only || text_cached_);
  Vec2 extent = measured_extent_;
  const uint32_t now = ctx.frame_time;
  bool current_overflow = is_overflowing_;
  if (scroll_mode_ != ScrollMode::NONE && scroll_overflow_only_) {
    if (!have_frame_metrics) {
      metrics = canvas.measure_text(active_text, *font_, style);
      have_frame_metrics = true;
      extent = Vec2{metrics.width, metrics.height};
      if (!ctx.read_only) {
        measured_metrics_ = metrics;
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

  const bool should_scroll = scroll_mode_ != ScrollMode::NONE &&
                             (!scroll_overflow_only_ || current_overflow);

  Anchor draw_anchor = anchor_;
  Align draw_align = align_;
  if (should_scroll) {
    apply_scroll_placement(scroll_mode_, draw_anchor, draw_align);
  }

  Vec2 point = draw_anchor.get_float(bounds);

  Vec2 position = measured_position_;
  if (should_scroll &&
      ((ctx.read_only && !text_cached_) || request_measurement_ ||
       point != measured_point_ || draw_align != measured_align_)) {
    if (!have_frame_metrics) {
      metrics = canvas.measure_text(active_text, *font_, style);
      have_frame_metrics = true;
    }
    extent = Vec2{metrics.width, metrics.height};
    position = Canvas::resolve_text_origin(point, metrics, draw_align);
    if (!ctx.read_only) {
      measured_metrics_ = metrics;
      measured_position_ = position;
      measured_extent_ = extent;
      measured_point_ = point;
      measured_align_ = draw_align;
      has_measured_extent_ = true;
      request_measurement_ = false;
    }
  }

  if (should_scroll) {
    if (!ctx.read_only) {
      if (has_last_scroll_time_) {
        scroll_offset_ +=
            elapsed_ms(now, last_scroll_time_) * scroll_speed_ / 1000.0f;
      }
      last_scroll_time_ = now;
      has_last_scroll_time_ = true;
    }
    const float dist = scroll_offset_;
    const Vec2 delta{
        .x = (scroll_mode_ == ScrollMode::RIGHT_TO_LEFT ? 1.0f : 0.0f) -
             (scroll_mode_ == ScrollMode::LEFT_TO_RIGHT ? 1.0f : 0.0f),
        .y = (scroll_mode_ == ScrollMode::TOP_TO_BOTTOM ? 1.0f : 0.0f) -
             (scroll_mode_ == ScrollMode::BOTTOM_TO_TOP ? 1.0f : 0.0f),
    };
    point.x += delta.x * dist;
    point.y += delta.y * dist;
    const Vec2 current{
        .x = position.x + delta.x * dist,
        .y = position.y + delta.y * dist,
    };
    const float fx_pad =
        std::max(0.0f, weight_) +
        std::max(std::max(0.0f, outline_width_),
                 glow_alpha_ > 0.0f ? std::max(0.0f, glow_radius_) : 0.0f);
    bool exited = false;
    switch (scroll_mode_) {
      case ScrollMode::LEFT_TO_RIGHT:
        exited = current.x + extent.x + fx_pad < bounds.x;
        break;
      case ScrollMode::RIGHT_TO_LEFT:
        exited = current.x - fx_pad > bounds.x2();
        break;
      case ScrollMode::BOTTOM_TO_TOP:
        exited = current.y + extent.y + fx_pad < bounds.y;
        break;
      case ScrollMode::TOP_TO_BOTTOM:
        exited = current.y - fx_pad > bounds.y2();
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

  {
    auto clip = canvas.push_clip(bounds);
    if (!clip.is_empty()) {
      if (have_frame_metrics) {
        canvas.draw_text(point, active_text, *font_, metrics, draw_align,
                         style);
      } else {
        canvas.draw_text(point, active_text, *font_, draw_align, style);
      }
    }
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
