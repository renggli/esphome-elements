#include "clock_element.h"

#include <sys/time.h>

#include <algorithm>
#include <array>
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

struct MarkerDir {
  float x;
  float y;
};

const MarkerDir* get_marker_dirs_60() {
  static const std::array<MarkerDir, 60> kDirs = [] {
    std::array<MarkerDir, 60> dirs{};
    for (int i = 0; i < 60; ++i) {
      const float angle = (static_cast<float>(i) / 60.0f) * kTwoPi - kHalfPi;
      dirs[i] = {std::cos(angle), std::sin(angle)};
    }
    return dirs;
  }();
  return kDirs.data();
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
  float min_along = 0.0f;
  float max_along = 0.0f;
  float max_perp = 0.0f;
  RgbF color{};
};

PreparedHand prepare_hand(const ClockOptions& opt, float fraction, float min_hw,
                          float aa) {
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
  h.min_along =
      std::min(h.start, h.end) - std::max({h.hw0, h.hw1, h.tip_radius}) - aa;
  h.max_along =
      std::max(h.start, h.end) + std::max({h.hw0, h.hw1, h.tip_radius}) + aa;
  h.max_perp = std::max({h.hw0, h.hw1, h.tip_radius}) + aa;
  h.color = rgb_from_color(opt.color);
  return h;
}

struct PreparedMarker {
  bool visible = false;
  float start = 0.0f;
  float end = 1.0f;
  float hw0 = 0.0f;
  float hw1 = 0.0f;
  float tip_radius = 0.0f;
  float min_along = 0.0f;
  float max_along = 0.0f;
  float max_perp = 0.0f;
  RgbF color{};
};

PreparedMarker prepare_marker(const ClockOptions& opt, float min_hw, float aa) {
  PreparedMarker m;
  m.visible = opt.visible;
  if (!m.visible) return m;
  m.start = opt.start;
  m.end = opt.end;
  m.hw0 = opt.width > 0.0f ? std::max(0.5f * opt.width, min_hw) : 0.0f;
  m.hw1 = opt.tip_width > 0.0f ? std::max(0.5f * opt.tip_width, min_hw) : 0.0f;
  m.tip_radius =
      opt.tip_radius > 0.0f ? std::max(opt.tip_radius, min_hw) : 0.0f;
  const float pad = std::max({m.hw0, m.hw1, m.tip_radius}) + aa;
  m.min_along = std::min(m.start, m.end) - pad;
  m.max_along = std::max(m.start, m.end) + pad;
  m.max_perp = pad;
  m.color = rgb_from_color(opt.color);
  return m;
}

inline void eval_marker_sector(float nx, float ny, int idx60,
                               const MarkerDir* dirs,
                               const PreparedMarker& marker, float aa,
                               float& cr, float& cg, float& cb, float& ca) {
  const MarkerDir& dir = dirs[idx60];
  const float along = nx * dir.x + ny * dir.y;
  if (along < marker.min_along || along > marker.max_along) return;
  const float perp = std::abs(-nx * dir.y + ny * dir.x);
  if (perp > marker.max_perp) return;
  float d = sd_tapered_bar(along, perp, marker.start, marker.end, marker.hw0,
                           marker.hw1);
  if (marker.tip_radius > 0.0f) {
    d = std::min(d,
                 sd_circle(along, perp, marker.end, 0.0f, marker.tip_radius));
  }
  blend_over(cr, cg, cb, ca, marker.color, sdf_aa_coverage(d, aa));
}

struct PreparedDial {
  PreparedMarker min_m;
  PreparedMarker hour_m;
  PreparedMarker qtr_m;
  bool has_markers = false;
  float min_marker_r = 1e9f;
  float max_marker_r = -1e9f;
  bool has_bg = false;
  bool has_border = false;
  float border_width = 0.0f;
  RgbF bg_col{};
  RgbF border_col{};
  const MarkerDir* dirs = nullptr;
};

PreparedDial prepare_dial(const ClockOptions& min_opt,
                          const ClockOptions& hour_opt,
                          const ClockOptions& qtr_opt, bool has_bg,
                          Color bg_color, bool has_border, Color border_color,
                          float border_width, float min_hw, float aa) {
  PreparedDial d;
  d.min_m = prepare_marker(min_opt, min_hw, aa);
  d.hour_m = prepare_marker(hour_opt, min_hw, aa);
  d.qtr_m = prepare_marker(qtr_opt, min_hw, aa);
  for (const PreparedMarker* pm : {&d.min_m, &d.hour_m, &d.qtr_m}) {
    if (!pm->visible) continue;
    d.has_markers = true;
    d.min_marker_r = std::min(d.min_marker_r, pm->min_along);
    d.max_marker_r = std::max(d.max_marker_r, pm->max_along);
  }
  d.has_bg = has_bg;
  d.has_border = has_border && border_width > 0.0f;
  d.border_width = border_width;
  d.bg_col = rgb_from_color(bg_color);
  d.border_col = rgb_from_color(border_color);
  d.dirs = d.has_markers ? get_marker_dirs_60() : nullptr;
  return d;
}

inline void eval_dial_pixel(float nx, float ny, float dist,
                            const PreparedDial& dial, float aa, float& cr,
                            float& cg, float& cb, float& ca) {
  if (dial.has_bg) {
    blend_over(cr, cg, cb, ca, dial.bg_col, sdf_aa_coverage(dist - 1.0f, aa));
  }
  if (dial.has_border) {
    const float half_bw = 0.5f * dial.border_width;
    const float d_border = std::abs(dist - (1.0f - half_bw)) - half_bw;
    blend_over(cr, cg, cb, ca, dial.border_col, sdf_aa_coverage(d_border, aa));
  }
  if (dial.has_markers && dist >= dial.min_marker_r &&
      dist <= dial.max_marker_r) {
    float theta = std::atan2(ny, nx) + kHalfPi;
    if (theta < 0.0f) theta += kTwoPi;
    if (dial.min_m.visible) {
      const int m_idx =
          static_cast<int>(std::lround(theta * (60.0f / kTwoPi))) % 60;
      const bool shadowed = (dial.qtr_m.visible && m_idx % 15 == 0) ||
                            (dial.hour_m.visible && m_idx % 5 == 0);
      if (!shadowed) {
        eval_marker_sector(nx, ny, m_idx, dial.dirs, dial.min_m, aa, cr, cg, cb,
                           ca);
      }
    }
    if (dial.hour_m.visible) {
      const int h_idx =
          static_cast<int>(std::lround(theta * (12.0f / kTwoPi))) % 12;
      if (!dial.qtr_m.visible || h_idx % 3 != 0) {
        eval_marker_sector(nx, ny, h_idx * 5, dial.dirs, dial.hour_m, aa, cr,
                           cg, cb, ca);
      }
    }
    if (dial.qtr_m.visible) {
      const int q_idx =
          static_cast<int>(std::lround(theta * (4.0f / kTwoPi))) % 4;
      eval_marker_sector(nx, ny, q_idx * 15, dial.dirs, dial.qtr_m, aa, cr, cg,
                         cb, ca);
    }
  }
}

inline void eval_hand(float nx, float ny, const PreparedHand& hand, float aa,
                      float& cr, float& cg, float& cb, float& ca) {
  if (!hand.visible) return;
  const float along = nx * hand.dir_x + ny * hand.dir_y;
  if (along < hand.min_along || along > hand.max_along) return;
  const float perp = std::abs(-nx * hand.dir_y + ny * hand.dir_x);
  if (perp > hand.max_perp) return;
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

void ClockElement::on_hide() {
  dial_cache_.reset();
  dial_cache_bounds_w_ = 0;
  dial_cache_bounds_h_ = 0;
  dial_cache_box_w_ = 0;
  dial_cache_box_h_ = 0;
  dial_cache_version_ = 0;
  Element::on_hide();
}

void ClockElement::draw(display::Display& display, const display::Rect& bounds,
                        const FrameContext& ctx) {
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

  const PreparedHand hour_h =
      prepare_hand(hour_hand_, hours / 12.0f, min_hw, aa);
  const PreparedHand min_h =
      prepare_hand(minute_hand_, minutes / 60.0f, min_hw, aa);
  const PreparedHand sec_h =
      prepare_hand(second_hand_, second_hand_pos / 60.0f, min_hw, aa);

  const int lx_min = std::max<int>(
      0, static_cast<int>(std::floor(bounds.w * 0.5f - radius)) - 1);
  const int lx_max = std::min<int>(
      bounds.w, static_cast<int>(std::ceil(bounds.w * 0.5f + radius)) + 1);
  const int ly_min = std::max<int>(
      0, static_cast<int>(std::floor(bounds.h * 0.5f - radius)) - 1);
  const int ly_max = std::min<int>(
      bounds.h, static_cast<int>(std::ceil(bounds.h * 0.5f + radius)) + 1);
  const int box_w = lx_max - lx_min;
  const int box_h = ly_max - ly_min;
  if (box_w <= 0 || box_h <= 0) return;

  const int px_min = bounds.x + lx_min;
  const int px_max = bounds.x + lx_max;
  const int py_min = bounds.y + ly_min;
  const int py_max = bounds.y + ly_max;

  const RgbF hub_col = rgb_from_color(
      has_center_color_
          ? center_color_
          : (second_hand_.visible ? second_hand_.color
                                  : (minute_hand_.visible ? minute_hand_.color
                                                          : hour_hand_.color)));
  const float hub_r =
      center_radius_ > 0.0f ? std::max(center_radius_, 0.60f * aa) : 0.0f;
  const bool draw_hub =
      hub_r > 0.0f && (has_center_color_ || hour_hand_.visible ||
                       minute_hand_.visible || second_hand_.visible);
  const float hub_r_pad = hub_r + aa;
  const float hub_r_pad_sq = hub_r_pad * hub_r_pad;

  constexpr int kMaxDialCachePixels = 4096;
  const size_t box_pixels =
      static_cast<size_t>(box_w) * static_cast<size_t>(box_h);
  const bool cache_eligible = box_pixels <= kMaxDialCachePixels;
  bool use_dial_cache =
      cache_eligible && dial_cache_bounds_w_ == bounds.w &&
      dial_cache_bounds_h_ == bounds.h && dial_cache_box_w_ == box_w &&
      dial_cache_box_h_ == box_h && dial_cache_version_ == dial_version_ &&
      dial_cache_.size() == box_pixels * 4u;

  if (cache_eligible && !use_dial_cache && !ctx.read_only) {
    if (dial_cache_.resize(box_pixels * 4u)) {
      dial_cache_bounds_w_ = bounds.w;
      dial_cache_bounds_h_ = bounds.h;
      dial_cache_box_w_ = box_w;
      dial_cache_box_h_ = box_h;
      dial_cache_version_ = dial_version_;

      const PreparedDial dial = prepare_dial(
          minute_markers_, hour_markers_, quarter_markers_,
          has_background_color_, background_color_, has_border_color_,
          border_color_, border_width_, min_hw, aa);

      for (int by = 0; by < box_h; ++by) {
        const float ny =
            (static_cast<float>(ly_min + by) + 0.5f - bounds.h * 0.5f) *
            inv_radius;
        for (int bx = 0; bx < box_w; ++bx) {
          const float nx =
              (static_cast<float>(lx_min + bx) + 0.5f - bounds.w * 0.5f) *
              inv_radius;
          const float dist = std::sqrt(nx * nx + ny * ny);
          float cr = 0.0f;
          float cg = 0.0f;
          float cb = 0.0f;
          float ca = 0.0f;
          eval_dial_pixel(nx, ny, dist, dial, aa, cr, cg, cb, ca);

          const size_t idx =
              (static_cast<size_t>(by) * static_cast<size_t>(box_w) + bx) * 4u;
          dial_cache_[idx] = sdf_to_u8(cr);
          dial_cache_[idx + 1] = sdf_to_u8(cg);
          dial_cache_[idx + 2] = sdf_to_u8(cb);
          dial_cache_[idx + 3] = sdf_to_u8(ca);
        }
      }
      use_dial_cache = true;
    }
  }

  if (use_dial_cache) {
    constexpr float kInv255 = 1.0f / 255.0f;
    for (int py = py_min; py < py_max; ++py) {
      const int by = py - py_min;
      const float ny = (static_cast<float>(py) + 0.5f - cy) * inv_radius;
      const float ny_sq = ny * ny;
      const uint8_t* row = &dial_cache_[static_cast<size_t>(by) *
                                        static_cast<size_t>(box_w) * 4u];
      for (int px = px_min; px < px_max; ++px) {
        const size_t off = static_cast<size_t>(px - px_min) * 4u;
        float cr = static_cast<float>(row[off]) * kInv255;
        float cg = static_cast<float>(row[off + 1]) * kInv255;
        float cb = static_cast<float>(row[off + 2]) * kInv255;
        float ca = static_cast<float>(row[off + 3]) * kInv255;

        const float nx = (static_cast<float>(px) + 0.5f - cx) * inv_radius;
        eval_hand(nx, ny, hour_h, aa, cr, cg, cb, ca);
        eval_hand(nx, ny, min_h, aa, cr, cg, cb, ca);
        eval_hand(nx, ny, sec_h, aa, cr, cg, cb, ca);

        if (draw_hub) {
          const float dist_sq = nx * nx + ny_sq;
          if (dist_sq <= hub_r_pad_sq) {
            blend_over(cr, cg, cb, ca, hub_col,
                       sdf_aa_coverage(std::sqrt(dist_sq) - hub_r, aa));
          }
        }

        if (ca > 0.004f) {
          display.draw_pixel_at(
              px, py, Color(sdf_to_u8(cr), sdf_to_u8(cg), sdf_to_u8(cb), 0));
        }
      }
    }
    return;
  }

  // Direct evaluation path (large displays or read_only cache miss).
  const PreparedDial dial =
      prepare_dial(minute_markers_, hour_markers_, quarter_markers_,
                   has_background_color_, background_color_, has_border_color_,
                   border_color_, border_width_, min_hw, aa);

  for (int py = py_min; py < py_max; ++py) {
    const float ny = (static_cast<float>(py) + 0.5f - cy) * inv_radius;
    for (int px = px_min; px < px_max; ++px) {
      const float nx = (static_cast<float>(px) + 0.5f - cx) * inv_radius;
      const float dist = std::sqrt(nx * nx + ny * ny);

      float cr = 0.0f;
      float cg = 0.0f;
      float cb = 0.0f;
      float ca = 0.0f;

      eval_dial_pixel(nx, ny, dist, dial, aa, cr, cg, cb, ca);

      eval_hand(nx, ny, hour_h, aa, cr, cg, cb, ca);
      eval_hand(nx, ny, min_h, aa, cr, cg, cb, ca);
      eval_hand(nx, ny, sec_h, aa, cr, cg, cb, ca);

      if (draw_hub) {
        blend_over(cr, cg, cb, ca, hub_col, sdf_aa_coverage(dist - hub_r, aa));
      }

      if (ca > 0.004f) {
        display.draw_pixel_at(
            px, py, Color(sdf_to_u8(cr), sdf_to_u8(cg), sdf_to_u8(cb), 0));
      }
    }
  }
}

}  // namespace esphome::elements
