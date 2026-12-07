#include "clock_element.h"

#include <sys/time.h>

#include <algorithm>
#include <cmath>
#include <numbers>

#include "display.h"
#include "sdf.h"

namespace esphome::elements {

namespace {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kHalfPi = 0.5f * kPi;
inline constexpr float kTwoPi = 2.0f * kPi;

inline RgbF rgb_from_color(Color c) {
  return {
      static_cast<float>(c.r) / 255.0f,
      static_cast<float>(c.g) / 255.0f,
      static_cast<float>(c.b) / 255.0f,
  };
}

float resolve_smooth_seconds(const ESPTime& time, const timeval& tv) {
  long usec = tv.tv_usec;
  if (time.timestamp > 0) {
    if (tv.tv_sec > time.timestamp) {
      usec = 999999L;
    } else if (tv.tv_sec < time.timestamp) {
      usec = 0L;
    }
  }
  usec = std::clamp(usec, 0L, 999999L);
  return static_cast<float>(time.second) +
         static_cast<float>(usec) / 1000000.0f;
}

float resolve_hand_seconds(float seconds, uint32_t pause_ms) {
  if (pause_ms == 0) return seconds;
  const float pause_s =
      std::clamp(static_cast<float>(pause_ms) / 1000.0f, 0.0f, 30.0f);
  const float sweep_s = 60.0f - pause_s;
  if (sweep_s <= 0.0f || seconds >= sweep_s) return 60.0f;
  return (seconds / sweep_s) * 60.0f;
}

struct PreparedHand {
  bool visible = false;
  float dir_x = 0.0f;
  float dir_y = -1.0f;
  float start = 0.0f;
  float end = 1.0f;
  float hw0 = 0.0f;
  float hw1 = 0.0f;
  float tip_radius = 0.0f;
  RgbF color{};
};

PreparedHand prepare_hand(const ClockOptions& opt, float fraction,
                          float min_hw) {
  PreparedHand h;
  h.visible = opt.visible;
  if (!h.visible) return h;
  const float angle = fraction * kTwoPi - kHalfPi;
  h.dir_x = std::cos(angle);
  h.dir_y = std::sin(angle);
  h.start = opt.start;
  h.end = opt.end;
  h.hw0 = opt.width > 0.0f ? std::max(0.5f * opt.width, min_hw) : 0.0f;
  h.hw1 = opt.tip_width > 0.0f ? std::max(0.5f * opt.tip_width, min_hw) : 0.0f;
  h.tip_radius =
      opt.tip_radius > 0.0f ? std::max(opt.tip_radius, min_hw) : 0.0f;
  h.color = rgb_from_color(opt.color);
  return h;
}

inline void eval_marker_sector(float theta, float dist, int count,
                               const ClockOptions& opt, float min_hw, float aa,
                               float& cr, float& cg, float& cb, float& ca,
                               int skip_mod = 0) {
  if (!opt.visible) return;
  const float step = kTwoPi / static_cast<float>(count);
  int idx = static_cast<int>(std::lround(theta / step)) % count;
  if (idx < 0) idx += count;
  if (skip_mod > 0 && idx % skip_mod == 0) return;

  float dtheta = theta - static_cast<float>(idx) * step;
  if (dtheta > kPi) {
    dtheta -= kTwoPi;
  } else if (dtheta < -kPi) {
    dtheta += kTwoPi;
  }
  const float along = dist * std::cos(dtheta);
  const float perp = dist * std::abs(std::sin(dtheta));
  const float hw0 =
      opt.width > 0.0f ? std::max(0.5f * opt.width, min_hw) : 0.0f;
  const float hw1 =
      opt.tip_width > 0.0f ? std::max(0.5f * opt.tip_width, min_hw) : 0.0f;
  float d = sd_tapered_bar(along, perp, opt.start, opt.end, hw0, hw1);
  if (opt.tip_radius > 0.0f) {
    d = std::min(d, sd_circle(along, perp, opt.end, 0.0f,
                              std::max(opt.tip_radius, min_hw)));
  }
  blend_over(cr, cg, cb, ca, rgb_from_color(opt.color), sdf_aa_coverage(d, aa));
}

inline void eval_hand(float nx, float ny, const PreparedHand& hand, float aa,
                      float& cr, float& cg, float& cb, float& ca) {
  if (!hand.visible) return;
  const float along = nx * hand.dir_x + ny * hand.dir_y;
  const float perp = std::abs(-nx * hand.dir_y + ny * hand.dir_x);
  float d =
      sd_tapered_bar(along, perp, hand.start, hand.end, hand.hw0, hand.hw1);
  if (hand.tip_radius > 0.0f) {
    d = std::min(d, sd_circle(along, perp, hand.end, 0.0f, hand.tip_radius));
  }
  blend_over(cr, cg, cb, ca, hand.color, sdf_aa_coverage(d, aa));
}

}  // namespace

bool ClockElement::is_active() {
  return time_ != nullptr && time_->now().is_valid();
}

void ClockElement::draw(display::Display& display, const display::Rect& bounds,
                        const FrameContext& /*ctx*/) {
  if (time_ == nullptr || bounds.w <= 0 || bounds.h <= 0) return;
  const auto time = time_->now();
  if (!time.is_valid()) return;

  ScopedDisplayClip clip(display, bounds);
  if (clip.is_empty()) return;

  const float cx =
      static_cast<float>(bounds.x) + static_cast<float>(bounds.w) * 0.5f;
  const float cy =
      static_cast<float>(bounds.y) + static_cast<float>(bounds.h) * 0.5f;
  const float radius = static_cast<float>(std::min(bounds.w, bounds.h)) * 0.5f;
  if (radius <= 0.0f) return;

  const float inv_radius = 1.0f / radius;
  const float aa = inv_radius;
  const float min_hw = 0.50f * aa;

  // Compute fractional times.
  float seconds = static_cast<float>(time.second);
  if (second_hand_.smooth) {
    struct timeval tv;
    if (gettimeofday(&tv, nullptr) == 0) {
      seconds = resolve_smooth_seconds(time, tv);
    }
  }
  const float second_hand_pos =
      resolve_hand_seconds(seconds, second_hand_.pause_ms);

  float minutes = static_cast<float>(time.minute);
  if (minute_hand_.smooth) {
    minutes += seconds / 60.0f;
  }
  float hours = static_cast<float>(time.hour % 12);
  if (hour_hand_.smooth) {
    hours += minutes / 60.0f;
  }

  const PreparedHand hour_h = prepare_hand(hour_hand_, hours / 12.0f, min_hw);
  const PreparedHand min_h =
      prepare_hand(minute_hand_, minutes / 60.0f, min_hw);
  const PreparedHand sec_h =
      prepare_hand(second_hand_, second_hand_pos / 60.0f, min_hw);

  // Radial band covering all visible markers for O(1) fast skip.
  bool has_markers = false;
  float min_marker_r = 1e9f;
  float max_marker_r = -1e9f;
  for (const ClockOptions* opt :
       {&minute_markers_, &hour_markers_, &quarter_markers_}) {
    if (!opt->visible) continue;
    has_markers = true;
    const float half_w = 0.5f * std::max(opt->width, opt->tip_width);
    const float lo = std::min(opt->start, opt->end) - opt->tip_radius - half_w;
    const float hi = std::max(opt->start, opt->end) + opt->tip_radius + half_w;
    min_marker_r = std::min(min_marker_r, lo);
    max_marker_r = std::max(max_marker_r, hi);
  }

  const RgbF bg_col = rgb_from_color(background_color_);
  const RgbF border_col = rgb_from_color(border_color_);
  const Color hub_src =
      has_center_color_
          ? center_color_
          : (second_hand_.visible ? second_hand_.color
                                  : (minute_hand_.visible ? minute_hand_.color
                                                          : hour_hand_.color));
  const RgbF hub_col = rgb_from_color(hub_src);
  const float hub_r =
      center_radius_ > 0.0f ? std::max(center_radius_, 0.60f * aa) : 0.0f;
  const bool draw_hub =
      hub_r > 0.0f && (has_center_color_ || hour_hand_.visible ||
                       minute_hand_.visible || second_hand_.visible);

  const int px_min =
      std::max<int>(bounds.x, static_cast<int>(std::floor(cx - radius)) - 1);
  const int px_max =
      std::min<int>(bounds.x2(), static_cast<int>(std::ceil(cx + radius)) + 1);
  const int py_min =
      std::max<int>(bounds.y, static_cast<int>(std::floor(cy - radius)) - 1);
  const int py_max =
      std::min<int>(bounds.y2(), static_cast<int>(std::ceil(cy + radius)) + 1);

  for (int py = py_min; py < py_max; ++py) {
    const float ny = (static_cast<float>(py) + 0.5f - cy) * inv_radius;
    for (int px = px_min; px < px_max; ++px) {
      const float nx = (static_cast<float>(px) + 0.5f - cx) * inv_radius;
      const float dist = std::sqrt(nx * nx + ny * ny);

      float cr = 0.0f;
      float cg = 0.0f;
      float cb = 0.0f;
      float ca = 0.0f;

      if (has_background_color_) {
        blend_over(cr, cg, cb, ca, bg_col, sdf_aa_coverage(dist - 1.0f, aa));
      }

      if (has_border_color_ && border_width_ > 0.0f) {
        const float half_bw = 0.5f * border_width_;
        const float d_border = std::abs(dist - (1.0f - half_bw)) - half_bw;
        blend_over(cr, cg, cb, ca, border_col, sdf_aa_coverage(d_border, aa));
      }

      if (has_markers && dist >= min_marker_r - aa &&
          dist <= max_marker_r + aa) {
        float theta = std::atan2(ny, nx) + kHalfPi;
        if (theta < 0.0f) theta += kTwoPi;
        if (minute_markers_.visible) {
          const int m_idx =
              static_cast<int>(std::lround(theta * 60.0f / kTwoPi)) % 60;
          const bool shadowed = (quarter_markers_.visible && m_idx % 15 == 0) ||
                                (hour_markers_.visible && m_idx % 5 == 0);
          if (!shadowed) {
            eval_marker_sector(theta, dist, 60, minute_markers_, min_hw, aa, cr,
                               cg, cb, ca);
          }
        }
        eval_marker_sector(theta, dist, 12, hour_markers_, min_hw, aa, cr, cg,
                           cb, ca, quarter_markers_.visible ? 3 : 0);
        eval_marker_sector(theta, dist, 4, quarter_markers_, min_hw, aa, cr, cg,
                           cb, ca);
      }

      eval_hand(nx, ny, hour_h, aa, cr, cg, cb, ca);
      eval_hand(nx, ny, min_h, aa, cr, cg, cb, ca);
      eval_hand(nx, ny, sec_h, aa, cr, cg, cb, ca);

      if (draw_hub) {
        blend_over(cr, cg, cb, ca, hub_col, sdf_aa_coverage(dist - hub_r, aa));
      }

      if (ca > 0.004f) {
        const uint8_t r8 = static_cast<uint8_t>(
            std::clamp(std::lround(cr * 255.0f), 0L, 255L));
        const uint8_t g8 = static_cast<uint8_t>(
            std::clamp(std::lround(cg * 255.0f), 0L, 255L));
        const uint8_t b8 = static_cast<uint8_t>(
            std::clamp(std::lround(cb * 255.0f), 0L, 255L));
        display.draw_pixel_at(px, py, Color(r8, g8, b8, 0));
      }
    }
  }
}

}  // namespace esphome::elements
