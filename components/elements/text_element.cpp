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

void apply_scroll_placement(ScrollMode mode, bool outside_viewport,
                            Anchor& anchor, Align& align) {
  switch (mode) {
    case ScrollMode::NONE:
      break;
    case ScrollMode::LEFT_TO_RIGHT:
      anchor.fraction.x = outside_viewport ? 1.0f : 0.0f;
      align = replace_h_align(align, Align::LEFT);
      break;
    case ScrollMode::RIGHT_TO_LEFT:
      anchor.fraction.x = outside_viewport ? 0.0f : 1.0f;
      align = replace_h_align(align, Align::RIGHT);
      break;
    case ScrollMode::BOTTOM_TO_TOP:
      anchor.fraction.y = outside_viewport ? 1.0f : 0.0f;
      align = replace_v_align(align, Align::TOP);
      break;
    case ScrollMode::TOP_TO_BOTTOM:
      anchor.fraction.y = outside_viewport ? 0.0f : 1.0f;
      align = replace_v_align(align, Align::BOTTOM);
      break;
  }
}

float eval_bounce_dist(float t_s, float pause_s, float move_s, float travel,
                       float speed) {
  if (travel <= 0.0f) return 0.0f;
  if (t_s < pause_s) return 0.0f;
  if (t_s < pause_s + move_s) return (t_s - pause_s) * speed;
  if (t_s < 2.0f * pause_s + move_s) return travel;
  return std::max(0.0f, travel - (t_s - (2.0f * pause_s + move_s)) * speed);
}

}  // namespace

bool TextElement::can_complete() const {
  if (scroll_mode_ == ScrollMode::NONE) return false;
  const bool scroll_can = scroll_style_ == ScrollStyle::BOUNCE
                              ? (scroll_speed_ > 0.0f || scroll_pause_ms_ > 0)
                              : (scroll_speed_ > 0.0f);
  if (scroll_overflow_only_) {
    if (!has_measured_overflow_) {
      return scroll_can || scroll_overflow_pause_ms_ > 0;
    }
    return is_overflowing_ ? scroll_can : (scroll_overflow_pause_ms_ > 0);
  }
  return scroll_can;
}

std::string TextElement::get_text() {
  auto guard = lock_component_();
  return text_fn_ ? text_fn_() : text_;
}

void TextElement::refresh_text_(uint32_t frame_time) {
  std::string new_text = get_text();
  if (text_ != new_text) {
    text_ = std::move(new_text);
    has_measured_extent_ = false;
    has_measured_overflow_ = false;
    request_measurement_ = true;
  }
  text_cache_frame_ = frame_time;
  text_cached_ = true;
}

void TextElement::update_state(const FrameContext& ctx) {
  if (ctx.read_only) return;
  Element::update_state(ctx);
  if (is_dynamic_()) {
    refresh_text_(ctx.frame_time);
  }
}

void TextElement::draw(Canvas& canvas, const Rect<float>& bounds,
                       const FrameContext& ctx) {
  std::string local_text;
  const std::string* active_text_ptr = &text_;
  const bool uncached_read_only =
      ctx.read_only && is_dynamic_() && !text_cached_;
  if (uncached_read_only) {
    local_text = get_text();
    active_text_ptr = &local_text;
  } else if (!ctx.read_only && is_dynamic_() &&
             (!text_cached_ || text_cache_frame_ != ctx.frame_time)) {
    refresh_text_(ctx.frame_time);
  }
  const std::string& active_text = *active_text_ptr;

  if (font_ == nullptr || active_text.empty() || bounds.empty() ||
      !canvas.is_visible(bounds)) {
    return;
  }

  TextStyle style;
  const float color_val = color_float_src_ ? color_float_src_() : NAN;
  style.fill =
      color_.resolve_paint(color_direction_, {}, color_val, active_text);
  style.background = background_color_;
  style.outline_paint = Paint::solid(outline_color_);
  style.outline_width = outline_width_;
  style.glow_color = glow_color_;
  style.glow_radius = glow_radius_;
  style.glow_alpha = glow_alpha_;
  style.size = font_size_;
  style.weight = weight_;
  style.letter_spacing = letter_spacing_;

  const bool use_multiline = wrap_ != WrapMode::NONE ||
                             active_text.find('\n') != std::string::npos ||
                             max_lines_ > 0;
  TextLayout layout;
  layout.wrap = wrap_;
  layout.max_width = wrap_ != WrapMode::NONE ? bounds.w : 0.0f;
  layout.line_spacing = line_spacing_;
  layout.max_lines = max_lines_;
  layout.ellipsis = ellipsis_;
  layout.align = align_;

  const bool layout_cache_mismatch =
      measured_multiline_ != use_multiline ||
      (wrap_ != WrapMode::NONE &&
       std::abs(layout.max_width - measured_max_width_) > 1e-3f);

  TextMetrics metrics = measured_metrics_;
  std::vector<TextLine> local_lines;
  const std::vector<TextLine>* lines_ptr = &measured_lines_;
  bool have_frame_metrics =
      has_measured_extent_ && !uncached_read_only && !layout_cache_mismatch;

  auto ensure_measured = [&]() {
    if (have_frame_metrics) return;
    if (use_multiline) {
      std::vector<TextLine>* out =
          ctx.read_only ? &local_lines : &measured_lines_;
      metrics = measure_layout(active_text, *font_, style, layout, out);
      lines_ptr = out;
    } else {
      metrics = canvas.measure_text(active_text, *font_, style);
      if (!ctx.read_only) measured_lines_.clear();
    }
    have_frame_metrics = true;
    if (!ctx.read_only) {
      measured_metrics_ = metrics;
      measured_extent_ = Vec2{metrics.width, metrics.height};
      measured_multiline_ = use_multiline;
      measured_max_width_ = layout.max_width;
      has_measured_extent_ = true;
      request_measurement_ = true;
    }
  };

  Vec2 extent = Vec2{metrics.width, metrics.height};
  const uint32_t now = ctx.frame_time;
  const bool horiz = scroll_mode_ == ScrollMode::LEFT_TO_RIGHT ||
                     scroll_mode_ == ScrollMode::RIGHT_TO_LEFT;
  bool current_overflow = is_overflowing_;
  if (scroll_mode_ != ScrollMode::NONE && scroll_overflow_only_) {
    ensure_measured();
    extent = Vec2{metrics.width, metrics.height};
    current_overflow = horiz ? (extent.x > bounds.w) : (extent.y > bounds.h);
    if (!ctx.read_only) {
      has_measured_overflow_ = true;
      if (current_overflow != is_overflowing_) {
        is_overflowing_ = current_overflow;
        scroll_offset_ = 0.0f;
        bounce_time_s_ = 0.0f;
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
    apply_scroll_placement(scroll_mode_, scroll_style_ == ScrollStyle::RESET,
                           draw_anchor, draw_align);
  }
  layout.align = draw_align;

  Vec2 point = draw_anchor.get_float(bounds);

  if (should_scroll || use_multiline) {
    ensure_measured();
    extent = Vec2{metrics.width, metrics.height};
  }

  Vec2 position = measured_position_;
  if (should_scroll &&
      (uncached_read_only || layout_cache_mismatch || request_measurement_ ||
       point != measured_point_ || draw_align != measured_align_)) {
    position = Canvas::resolve_text_origin(point, metrics, draw_align);
    if (!ctx.read_only) {
      measured_position_ = position;
      measured_point_ = point;
      measured_align_ = draw_align;
      request_measurement_ = false;
    }
  }

  Vec2 draw_point = point;
  bool has_second_copy = false;
  bool scroll_completed = false;
  Vec2 copy2_point{};
  float fade_l = 0.0f;
  float fade_r = 0.0f;
  float fade_t = 0.0f;
  float fade_b = 0.0f;

  if (should_scroll) {
    const Vec2 delta{
        .x = (scroll_mode_ == ScrollMode::RIGHT_TO_LEFT ? 1.0f : 0.0f) -
             (scroll_mode_ == ScrollMode::LEFT_TO_RIGHT ? 1.0f : 0.0f),
        .y = (scroll_mode_ == ScrollMode::TOP_TO_BOTTOM ? 1.0f : 0.0f) -
             (scroll_mode_ == ScrollMode::BOTTOM_TO_TOP ? 1.0f : 0.0f),
    };
    const float dt_s =
        (!ctx.read_only && has_last_scroll_time_)
            ? static_cast<float>(elapsed_ms(now, last_scroll_time_)) * 0.001f
            : 0.0f;
    if (!ctx.read_only) {
      last_scroll_time_ = now;
      has_last_scroll_time_ = true;
    }

    if (scroll_style_ == ScrollStyle::RESET) {
      if (!ctx.read_only) {
        scroll_offset_ += dt_s * scroll_speed_;
      }
      const float dist = scroll_offset_;
      draw_point.x += delta.x * dist;
      draw_point.y += delta.y * dist;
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
      if (horiz) {
        fade_l = scroll_edge_fade_;
        fade_r = scroll_edge_fade_;
      } else {
        fade_t = scroll_edge_fade_;
        fade_b = scroll_edge_fade_;
      }
    } else if (scroll_style_ == ScrollStyle::MARQUEE) {
      const float content_span = horiz ? extent.x : extent.y;
      const float period = std::max(1.0f, content_span + scroll_gap_);
      float dist = scroll_offset_;
      if (!ctx.read_only) {
        scroll_offset_ += dt_s * scroll_speed_;
        if (scroll_offset_ >= period) {
          scroll_offset_ = std::fmod(scroll_offset_, period);
          scroll_completed = true;
        }
        dist = scroll_offset_;
      } else if (dist >= period) {
        dist = std::fmod(dist, period);
      }
      draw_point.x += delta.x * dist;
      draw_point.y += delta.y * dist;
      copy2_point = Vec2{
          .x = point.x + delta.x * (dist - period),
          .y = point.y + delta.y * (dist - period),
      };
      has_second_copy = true;
      if (horiz) {
        fade_l = scroll_edge_fade_;
        fade_r = scroll_edge_fade_;
      } else {
        fade_t = scroll_edge_fade_;
        fade_b = scroll_edge_fade_;
      }
    } else {
      // ScrollStyle::BOUNCE
      const float content_span = horiz ? extent.x : extent.y;
      const float viewport_span = horiz ? bounds.w : bounds.h;
      const float travel = std::max(0.0f, content_span - viewport_span);
      const float pause_s = static_cast<float>(scroll_pause_ms_) * 0.001f;
      const float move_s = (travel > 0.0f && scroll_speed_ > 0.0f)
                               ? (travel / scroll_speed_)
                               : 0.0f;
      const float cycle_s = 2.0f * (pause_s + move_s);
      float t_s = bounce_time_s_;
      if (!ctx.read_only) {
        bounce_time_s_ += dt_s;
        if (cycle_s > 0.0f) {
          if (bounce_time_s_ >= cycle_s) {
            bounce_time_s_ = std::fmod(bounce_time_s_, cycle_s);
            scroll_completed = true;
          }
        } else if (bounce_time_s_ > 0.0f) {
          bounce_time_s_ = 0.0f;
          scroll_completed = true;
        }
        t_s = bounce_time_s_;
      } else if (cycle_s > 0.0f && t_s >= cycle_s) {
        t_s = std::fmod(t_s, cycle_s);
      }
      const float dist =
          eval_bounce_dist(t_s, pause_s, move_s, travel, scroll_speed_);
      draw_point.x += delta.x * dist;
      draw_point.y += delta.y * dist;

      const float fade_head = std::min(scroll_edge_fade_, dist);
      const float fade_tail =
          std::min(scroll_edge_fade_, std::max(0.0f, travel - dist));
      if (scroll_mode_ == ScrollMode::LEFT_TO_RIGHT) {
        fade_l = fade_head;
        fade_r = fade_tail;
      } else if (scroll_mode_ == ScrollMode::RIGHT_TO_LEFT) {
        fade_l = fade_tail;
        fade_r = fade_head;
      } else if (scroll_mode_ == ScrollMode::BOTTOM_TO_TOP) {
        fade_t = fade_head;
        fade_b = fade_tail;
      } else if (scroll_mode_ == ScrollMode::TOP_TO_BOTTOM) {
        fade_t = fade_tail;
        fade_b = fade_head;
      }
    }
  }

  auto render_copy = [&](Vec2 copy_pt) {
    if (use_multiline) {
      const Vec2 block_origin =
          Canvas::resolve_text_origin(copy_pt, metrics, draw_align);
      draw_layout(canvas, block_origin.x, block_origin.y, active_text, *font_,
                  style, layout, &metrics, lines_ptr);
    } else if (have_frame_metrics) {
      canvas.draw_text(copy_pt, active_text, *font_, metrics, draw_align,
                       style);
    } else {
      canvas.draw_text(copy_pt, active_text, *font_, draw_align, style);
    }
  };

  const bool use_edge_fade = should_scroll && scroll_edge_fade_ > 0.0f;
  if (use_edge_fade) {
    // Isolate into an RGBA8888 layer so edge fade attenuates the text
    // premultiplied alpha rather than darkening any underlying backdrop.
    auto layer = canvas.push_layer(bounds, 1.0f, BlendMode::NORMAL, true);
    if (!layer.is_empty()) {
      render_copy(draw_point);
      if (has_second_copy) {
        render_copy(copy2_point);
      }
      const float max_hx = 0.5f * bounds.w;
      const float max_hy = 0.5f * bounds.h;
      canvas.apply_edge_fade(bounds, std::min(fade_l, max_hx),
                             std::min(fade_r, max_hx), std::min(fade_t, max_hy),
                             std::min(fade_b, max_hy));
    }
  } else {
    auto clip = canvas.push_clip(bounds);
    if (!clip.is_empty()) {
      render_copy(draw_point);
      if (has_second_copy) {
        render_copy(copy2_point);
      }
    }
  }

  if (scroll_completed) {
    on_complete();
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
  bounce_time_s_ = 0.0f;
  has_last_scroll_time_ = false;
  has_static_start_ = false;
  Element::on_show();
}

void TextElement::on_hide() {
  has_last_scroll_time_ = false;
  has_static_start_ = false;
  is_overflowing_ = false;
  bounce_time_s_ = 0.0f;
  measured_lines_.clear();
  measured_lines_.shrink_to_fit();
  invalidate_measurement_();
  invalidate_text_cache_();
  Element::on_hide();
}

bool TextElement::is_active_self() {
  if (!is_dynamic_() || text_cached_) return !text_.empty();
  return !get_text().empty();
}

}  // namespace esphome::elements
