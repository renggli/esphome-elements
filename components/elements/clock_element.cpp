#include "clock_element.h"

#include <sys/time.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace esphome::elements {

namespace {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kHalfPi = 0.5f * kPi;
inline constexpr float kTwoPi = 2.0f * kPi;

/// Signed distance in bar-local coordinates (`along` axis, `perp >= 0`
/// perpendicular distance from axis) to a symmetric trapezoid over
/// `[start, end]` tapering linearly from `half_w0` to `half_w1`.
inline float sd_tapered_bar(float along, float perp, float start, float end,
                            float half_w0, float half_w1) {
  if (start > end) {
    std::swap(start, end);
    std::swap(half_w0, half_w1);
  }
  const float len = end - start;
  if (len < 1e-6f) {
    return sd_segment(along, perp, start, 0.0f, start,
                      std::max(half_w0, half_w1));
  }
  if (std::abs(half_w0 - half_w1) < 1e-5f) {
    return sd_box(along, perp, 0.5f * (start + end), 0.0f, 0.5f * len, half_w0);
  }
  const float dx0 = along - start;
  const float dy0 = perp - std::clamp(perp, 0.0f, std::max(0.0f, half_w0));
  const float d0_sq = dx0 * dx0 + dy0 * dy0;
  const float d1_sq = sd_segment_sq(along, perp, start, half_w0, end, half_w1);
  const float dx2 = along - end;
  const float dy2 = perp - std::clamp(perp, 0.0f, std::max(0.0f, half_w1));
  const float d2_sq = dx2 * dx2 + dy2 * dy2;
  const float d = std::sqrt(std::min({d0_sq, d1_sq, d2_sq}));
  const float u = (along - start) / len;
  const float hw_at = half_w0 + (half_w1 - half_w0) * u;
  const bool inside = (along >= start && along <= end && perp <= hw_at);
  return inside ? -d : d;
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
  ColorF color{};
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
  m.color = ColorF::from_color(opt.color);
  return m;
}

inline void eval_marker_sector(float nx, float ny, int idx60,
                               const MarkerDir* dirs,
                               const PreparedMarker& marker, float aa,
                               ColorF& acc) {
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
  blend_over(acc, marker.color, sdf_aa_coverage(d, aa));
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
  ColorF bg_col{};
  ColorF border_col{};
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
  d.bg_col = ColorF::from_color(bg_color);
  d.border_col = ColorF::from_color(border_color);
  d.dirs = d.has_markers ? get_marker_dirs_60() : nullptr;
  return d;
}

inline ColorF eval_dial_at(float nx, float ny, const PreparedDial& dial,
                           float aa) {
  ColorF acc{0.0f, 0.0f, 0.0f, 0.0f};
  const float dist = std::sqrt(nx * nx + ny * ny);
  if (dial.has_bg) {
    blend_over(acc, dial.bg_col, sdf_aa_coverage(dist - 1.0f, aa));
  }
  if (dial.has_border) {
    const float half_bw = 0.5f * dial.border_width;
    const float d_border = std::abs(dist - (1.0f - half_bw)) - half_bw;
    blend_over(acc, dial.border_col, sdf_aa_coverage(d_border, aa));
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
        eval_marker_sector(nx, ny, m_idx, dial.dirs, dial.min_m, aa, acc);
      }
    }
    if (dial.hour_m.visible) {
      const int h_idx =
          static_cast<int>(std::lround(theta * (12.0f / kTwoPi))) % 12;
      if (!dial.qtr_m.visible || h_idx % 3 != 0) {
        eval_marker_sector(nx, ny, h_idx * 5, dial.dirs, dial.hour_m, aa, acc);
      }
    }
    if (dial.qtr_m.visible) {
      const int q_idx =
          static_cast<int>(std::lround(theta * (4.0f / kTwoPi))) % 4;
      eval_marker_sector(nx, ny, q_idx * 15, dial.dirs, dial.qtr_m, aa, acc);
    }
  }
  return acc;
}

inline Rect<float> compute_hand_aabb(const PreparedHand& h, float cx, float cy,
                                     float radius) {
  const float x_a = cx + h.start * radius * h.dir_x;
  const float y_a = cy + h.start * radius * h.dir_y;
  const float x_b = cx + h.end * radius * h.dir_x;
  const float y_b = cy + h.end * radius * h.dir_y;
  const float pad = std::max({h.hw0, h.hw1, h.tip_radius}) * radius;
  const float min_x = std::min(x_a, x_b) - pad;
  const float min_y = std::min(y_a, y_b) - pad;
  return {min_x, min_y, std::max(x_a, x_b) - min_x + pad,
          std::max(y_a, y_b) - min_y + pad};
}

inline void rasterize_hand(Canvas& canvas, const PreparedHand& hand,
                           const ClockOptions& opt, float cx, float cy,
                           float radius, float inv_radius) {
  if (!hand.visible) return;
  const Rect<float> aabb = compute_hand_aabb(hand, cx, cy, radius);
  canvas.fill_sdf(
      aabb,
      [cx, cy, inv_radius, radius, &hand](float px, float py) {
        const float nx = (px - cx) * inv_radius;
        const float ny = (py - cy) * inv_radius;
        const float along = nx * hand.dir_x + ny * hand.dir_y;
        const float perp = std::abs(-nx * hand.dir_y + ny * hand.dir_x);
        float d = sd_tapered_bar(along, perp, hand.start, hand.end, hand.hw0,
                                 hand.hw1);
        if (hand.tip_radius > 0.0f) {
          d = std::min(d,
                       sd_circle(along, perp, hand.end, 0.0f, hand.tip_radius));
        }
        return d * radius;
      },
      opt.color, 1.0f);
}

}  // namespace

bool ClockElement::is_active_self() {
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

void ClockElement::draw(Canvas& canvas, const Rect<float>& bounds,
                        const FrameContext& ctx) {
  if (time_ == nullptr || bounds.empty() || bounds.w > 16384.0f ||
      bounds.h > 16384.0f || !canvas.is_visible(bounds)) {
    return;
  }
  const auto time = time_->now();
  if (!time.is_valid()) return;

  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  const float cx = bounds.x + bounds.w * 0.5f;
  const float cy = bounds.y + bounds.h * 0.5f;
  const float radius = std::min(bounds.w, bounds.h) * 0.5f;
  if (radius <= 0.0f) return;

  const float inv_radius = 1.0f / radius;
  const float aa = inv_radius;
  const float min_hw = 0.20f * aa;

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

  const int bw_i = static_cast<int>(std::lround(bounds.w));
  const int bh_i = static_cast<int>(std::lround(bounds.h));
  const int lx_min = std::max<int>(
      0, static_cast<int>(std::floor(bounds.w * 0.5f - radius)) - 1);
  const int lx_max = std::min<int>(
      bw_i, static_cast<int>(std::ceil(bounds.w * 0.5f + radius)) + 1);
  const int ly_min = std::max<int>(
      0, static_cast<int>(std::floor(bounds.h * 0.5f - radius)) - 1);
  const int ly_max = std::min<int>(
      bh_i, static_cast<int>(std::ceil(bounds.h * 0.5f + radius)) + 1);
  const int box_w = lx_max - lx_min;
  const int box_h = ly_max - ly_min;
  if (box_w <= 0 || box_h <= 0) return;

  const Rect<float> dial_dst{
      bounds.x + static_cast<float>(lx_min),
      bounds.y + static_cast<float>(ly_min),
      static_cast<float>(box_w),
      static_cast<float>(box_h),
  };

  const Color hub_color =
      has_center_color_
          ? center_color_
          : (second_hand_.visible ? second_hand_.color
                                  : (minute_hand_.visible ? minute_hand_.color
                                                          : hour_hand_.color));
  const float hub_r =
      center_radius_ > 0.0f ? std::max(center_radius_, 0.60f * aa) : 0.0f;
  const bool draw_hub =
      hub_r > 0.0f && (has_center_color_ || hour_hand_.visible ||
                       minute_hand_.visible || second_hand_.visible);

  constexpr size_t kMaxDialCachePixels = 4096;
  const bool cache_eligible =
      box_w > 0 && box_h > 0 && box_w <= 4096 && box_h <= 4096 &&
      (static_cast<size_t>(box_w) * static_cast<size_t>(box_h)) <=
          kMaxDialCachePixels;
  if (!cache_eligible && !ctx.read_only && dial_cache_.valid()) {
    dial_cache_.reset();
    dial_cache_bounds_w_ = 0;
    dial_cache_bounds_h_ = 0;
    dial_cache_box_w_ = 0;
    dial_cache_box_h_ = 0;
    dial_cache_version_ = 0;
  }
  bool use_dial_cache =
      cache_eligible && dial_cache_bounds_w_ == bw_i &&
      dial_cache_bounds_h_ == bh_i && dial_cache_box_w_ == box_w &&
      dial_cache_box_h_ == box_h && dial_cache_version_ == dial_version_ &&
      dial_cache_.valid();

  if (cache_eligible && !use_dial_cache && !ctx.read_only) {
    if (dial_cache_.resize(box_w, box_h, Surface::Format::RGBA8888_PREMUL)) {
      dial_cache_bounds_w_ = bw_i;
      dial_cache_bounds_h_ = bh_i;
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
        uint8_t* row = dial_cache_.row_ptr(by);
        for (int bx = 0; bx < box_w; ++bx) {
          const float nx =
              (static_cast<float>(lx_min + bx) + 0.5f - bounds.w * 0.5f) *
              inv_radius;
          const ColorF acc = eval_dial_at(nx, ny, dial, aa);
          uint8_t* dst = row + static_cast<size_t>(bx) * 4u;
          dst[0] = float_to_u8(acc.r);
          dst[1] = float_to_u8(acc.g);
          dst[2] = float_to_u8(acc.b);
          dst[3] = float_to_u8(acc.a);
        }
      }
      use_dial_cache = true;
    }
  }

  if (use_dial_cache) {
    canvas.draw_surface(dial_cache_, dial_dst, FilterMode::BILINEAR);
  } else {
    // Direct dial evaluation path (large displays or read_only cache miss).
    const Rect<int> vis = canvas.visible_rect(dial_dst);
    if (!vis.empty()) {
      const PreparedDial dial = prepare_dial(
          minute_markers_, hour_markers_, quarter_markers_,
          has_background_color_, background_color_, has_border_color_,
          border_color_, border_width_, min_hw, aa);
      const float world_cx = cx + canvas.origin().x;
      const float world_cy = cy + canvas.origin().y;

      for (int py = vis.y; py < vis.y2(); ++py) {
        const float ny =
            (static_cast<float>(py) + 0.5f - world_cy) * inv_radius;
        RowView row = canvas.row_unchecked(py);
        for (int px = vis.x; px < vis.x2(); ++px) {
          const float nx =
              (static_cast<float>(px) + 0.5f - world_cx) * inv_radius;
          row.blend_premul(px, eval_dial_at(nx, ny, dial, aa));
        }
      }
    }
  }

  rasterize_hand(canvas, hour_h, hour_hand_, cx, cy, radius, inv_radius);
  rasterize_hand(canvas, min_h, minute_hand_, cx, cy, radius, inv_radius);
  rasterize_hand(canvas, sec_h, second_hand_, cx, cy, radius, inv_radius);
  if (draw_hub) {
    canvas.fill_circle(Vec2{cx, cy}, hub_r * radius, hub_color);
  }
}

}  // namespace esphome::elements
