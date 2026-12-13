#include "animation_shader.h"

#include <algorithm>
#include <cmath>

#include "fast_math.h"

namespace esphome::elements {

// ---------------------------------------------------------------------------
// MetaballsAnimationElement
// ---------------------------------------------------------------------------

void MetaballsAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                     float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  constexpr int kStackCap = 16;
  struct Blob {
    float cx, cy;
  };
  Blob stack_blobs[kStackCap];
  RAMBuffer<Blob> heap_blobs;
  Blob* blobs = stack_blobs;
  float stack_dy2[kStackCap];
  RAMBuffer<float> heap_dy2;
  float* dy2 = stack_dy2;
  if (count_ > kStackCap) {
    if (!heap_blobs.resize(static_cast<size_t>(count_)) ||
        !heap_dy2.resize(static_cast<size_t>(count_))) {
      return;
    }
    blobs = heap_blobs.data();
    dy2 = heap_dy2.data();
  }
  const float base_phase = wrap_cycles_rad(time, 1.0f);
  for (int i = 0; i < count_; i++) {
    float bx = 0.25f + 0.5f * animation_noise(i, 5, start_time_);
    float by = 0.25f + 0.5f * animation_noise(i, 6, start_time_);
    blobs[i] = {
        .cx = width * bx + std::sin(base_phase + i * 2.1f) * (width / 3.5f),
        .cy = height * by + std::cos(base_phase + i * 3.3f) * (height / 3.5f),
    };
  }

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float fy = static_cast<float>(y);
    for (int i = 0; i < count_; i++) {
      float dy = fy - blobs[i].cy;
      dy2[i] = dy * dy;
    }
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float val = 0;
      const float fx = static_cast<float>(x);
      for (int i = 0; i < count_; i++) {
        float dx = fx - blobs[i].cx;
        float dist2 = dx * dx + dy2[i];
        val += 80.0f / (dist2 + 1.0f);
      }
      val = std::min(val / 5.5f, 0.85f);
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// PlasmaAnimationElement
// ---------------------------------------------------------------------------

void PlasmaAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                  float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;

  constexpr int kStackCap = 64;
  struct XPrecomp {
    float sin_x;
    float ax;
    float cx_sq;
  };
  XPrecomp stack_x[kStackCap];
  RAMBuffer<XPrecomp> heap_x;
  XPrecomp* px = stack_x;
  if (width > kStackCap) {
    if (!heap_x.resize(static_cast<size_t>(width))) return;
    px = heap_x.data();
  }

  const float phase = wrap_cycles_rad(time, 1.0f);
  const float sin_t = std::sin(wrap_cycles_rad(time, 0.5f));
  const float cos_t = std::cos(wrap_cycles_rad(time, 0.5f));
  const float cx_off = 0.5f * std::sin(wrap_cycles_rad(time, 0.33f));
  const float cy_off = 0.5f * cos_t;
  const float inv_w = 1.0f / static_cast<float>(width);
  const float inv_h = 1.0f / static_cast<float>(height);

  for (int x = 0; x < width; ++x) {
    float nx = static_cast<float>(x) * inv_w;
    float cx = nx + cx_off;
    px[x] = {
        .sin_x = std::sin(nx * 10.0f + phase),
        .ax = 10.0f * nx * sin_t + phase,
        .cx_sq = cx * cx,
    };
  }

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    float ny = static_cast<float>(y) * inv_h;
    float ay_term = 10.0f * ny * cos_t;
    float cy = ny + cy_off;
    float cy_sq = cy * cy;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float val = px[x].sin_x;
      val += fast_sin(px[x].ax + ay_term);
      val += fast_sin(std::sqrt(128.0f * (px[x].cx_sq + cy_sq) + 1.0f) + phase);
      val = (val / 3.0f + 1.0f) / 2.0f;
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// RipplesAnimationElement
// ---------------------------------------------------------------------------

void RipplesAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                   float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  constexpr int kStackCap = 16;
  struct Ripple {
    float cx, cy, radius, fade, reach, max_r_sq;
  };
  Ripple stack_ripples[kStackCap];
  RAMBuffer<Ripple> heap_ripples;
  Ripple* ripples = stack_ripples;
  float stack_dy2[kStackCap];
  RAMBuffer<float> heap_dy2;
  float* dy2 = stack_dy2;
  if (count_ > kStackCap) {
    if (!heap_ripples.resize(static_cast<size_t>(count_)) ||
        !heap_dy2.resize(static_cast<size_t>(count_))) {
      return;
    }
    ripples = heap_ripples.data();
    dy2 = heap_dy2.data();
  }

  const float max_radius = std::max(width, height) * 0.6f;
  const float inv_count = 1.0f / static_cast<float>(count_);
  constexpr float kInvSigma2 = 1.0f / (1.5f * 1.5f);
  const float wrapped_time = animation_fract(time * 0.2f);
  for (int i = 0; i < count_; i++) {
    float burst_t = animation_fract(wrapped_time + i * inv_count);
    const float radius = burst_t * max_radius;
    const float reach = radius + 5.0f;
    ripples[i] = {
        .cx = (0.1f + 0.8f * animation_noise(i, 0, start_time_)) * width,
        .cy = (0.1f + 0.8f * animation_noise(i, 1, start_time_)) * height,
        .radius = radius,
        .fade = 1.0f - burst_t,
        .reach = reach,
        .max_r_sq = reach * reach,
    };
  }

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float fy = static_cast<float>(y);
    for (int i = 0; i < count_; i++) {
      const float dy = fy - ripples[i].cy;
      dy2[i] = (std::abs(dy) > ripples[i].reach) ? -1.0f : (dy * dy);
    }
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      const float fx = static_cast<float>(x);
      float val = 0.0f;
      for (int i = 0; i < count_; i++) {
        if (dy2[i] < 0.0f) continue;
        const float dx = fx - ripples[i].cx;
        const float d2 = dx * dx + dy2[i];
        if (d2 > ripples[i].max_r_sq) continue;
        const float diff = std::sqrt(d2) - ripples[i].radius;
        const float diff2 = diff * diff;
        if (diff2 <= 20.0f) {
          val += fast_exp_neg(diff2 * kInvSigma2) * ripples[i].fade;
        }
      }
      if (val < 0.05f) {
        val = 0.0f;
      } else {
        val = (val - 0.05f) / 0.95f;
      }
      row.set(vp.ox + x, get_color_(std::min(val, 1.0f)));
    }
  }
}

// ---------------------------------------------------------------------------
// SpiralAnimationElement
// ---------------------------------------------------------------------------

void SpiralAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                  float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  const float cx = static_cast<float>(width) * 0.5f;
  const float cy = static_cast<float>(height) * 0.5f;
  constexpr float kInvTwoPi = 1.0f / TWO_PI_F;
  const float wrapped_time = animation_fract(time);
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float dy = static_cast<float>(y) - cy;
    const float dy_sq = dy * dy;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      const float dx = static_cast<float>(x) - cx;
      const float dist = std::sqrt(dx * dx + dy_sq);
      const float val = animation_fract(fast_atan2(dy, dx) * kInvTwoPi +
                                        dist * 0.125f - wrapped_time);
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// VoronoiAnimationElement
// ---------------------------------------------------------------------------

void VoronoiAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                   float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  constexpr int kStackCap = 16;
  struct Site {
    float x, y;
  };
  Site stack_sites[kStackCap];
  RAMBuffer<Site> heap_sites;
  Site* sites = stack_sites;
  if (count_ > kStackCap) {
    if (!heap_sites.resize(static_cast<size_t>(count_))) return;
    sites = heap_sites.data();
  }

  const float phase_base = wrap_cycles_rad(time, 1.0f);
  for (int i = 0; i < count_; i++) {
    float base_x = animation_noise(i, 0, start_time_);
    float base_y = animation_noise(i, 1, start_time_);
    float orbit_r_x =
        width / 4.0f * (0.5f + animation_noise(i, 2, start_time_));
    float orbit_r_y =
        height / 4.0f * (0.5f + animation_noise(i, 3, start_time_));
    float phase = i * 1.0472f;
    sites[i] = {
        .x = width * base_x + std::sin(phase_base + phase) * orbit_r_x,
        .y =
            height * base_y + std::cos(phase_base + phase * 1.618f) * orbit_r_y,
    };
  }

  const float inv_scale = 1.0f / (static_cast<float>(width) / 2.5f);
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float min_dist_sq = 1e9f;
      for (int i = 0; i < count_; i++) {
        float dx = x - sites[i].x;
        float dy = y - sites[i].y;
        float dist_sq = dx * dx + dy * dy;
        min_dist_sq = std::min(dist_sq, min_dist_sq);
      }
      float min_dist = std::sqrt(min_dist_sq);
      float d = min_dist * inv_scale;
      float val = 1.0f - std::min(d * std::sqrt(d), 1.0f);
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// InterferenceAnimationElement
// ---------------------------------------------------------------------------

void InterferenceAnimationElement::draw(Canvas& canvas,
                                        const Rect<float>& bounds, float time,
                                        const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  const int n = std::clamp(count_, 1, 12);
  const float k = 0.55f;
  const float omega_even = wrap_cycles_rad(time, 1.5f);
  const float omega_odd = wrap_cycles_rad(time, 1.5f * 0.7f);
  float cos_a[12];
  float sin_a[12];
  float phase_a[12];
  for (int i = 0; i < n; ++i) {
    float angle = static_cast<float>(i) * (TWO_PI_F / static_cast<float>(n));
    cos_a[i] = std::cos(angle);
    sin_a[i] = std::sin(angle);
    phase_a[i] = (i % 2 == 0) ? -omega_even : omega_odd;
  }

  struct TrigPair {
    float c, s;
  };
  constexpr size_t kStackPairs = 128;
  TrigPair stack_x[kStackPairs];
  RAMBuffer<TrigPair> heap_x;
  TrigPair* px = stack_x;
  const size_t total_x = static_cast<size_t>(width) * static_cast<size_t>(n);
  if (total_x > kStackPairs) {
    if (!heap_x.resize(total_x)) return;
    px = heap_x.data();
  }
  const float half_w = static_cast<float>(width) * 0.5f;
  for (int x = 0; x < width; ++x) {
    const float fx_k = (static_cast<float>(x) - half_w) * k;
    TrigPair* col = &px[static_cast<size_t>(x) * static_cast<size_t>(n)];
    for (int i = 0; i < n; ++i) {
      const float ax = fx_k * cos_a[i];
      col[i] = {std::cos(ax), std::sin(ax)};
    }
  }

  const float inv_n = 1.0f / static_cast<float>(n);
  const float half_h = static_cast<float>(height) * 0.5f;
  TrigPair row_y[12];
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float fy_k = (static_cast<float>(y) - half_h) * k;
    for (int i = 0; i < n; ++i) {
      const float ay = fy_k * sin_a[i] + phase_a[i];
      row_y[i] = {std::cos(ay), std::sin(ay)};
    }
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      const TrigPair* col =
          &px[static_cast<size_t>(x) * static_cast<size_t>(n)];
      float sum = 0.0f;
      for (int i = 0; i < n; ++i) {
        sum += col[i].c * row_y[i].c - col[i].s * row_y[i].s;
      }
      sum *= inv_n;
      float intensity = sum * sum;
      if (intensity < 0.20f) {
        intensity = 0.0f;
      }
      row.set(vp.ox + x, get_color_(intensity));
    }
  }
}

// ---------------------------------------------------------------------------
// JuliaAnimationElement
// ---------------------------------------------------------------------------

void JuliaAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                 float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  float off_x = 0.2f * std::sin(wrap_cycles_rad(time, 0.11f));
  float off_y = 0.2f * std::cos(wrap_cycles_rad(time, 0.13f));
  float zoom = 2.0f + 1.5f * std::sin(wrap_cycles_rad(time, 0.17f));
  float cx = -0.4f + 0.6f * std::sin(wrap_cycles_rad(time, 0.33f));
  float cy = 0.618f * std::cos(wrap_cycles_rad(time, 0.41f));

  float zoom_width_factor = 0.5f * zoom * width;
  float zoom_height_factor = 0.5f * zoom * height;

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    float zy_init = 1.0f * (y - height / 2.0f) / zoom_height_factor + off_y;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float zx = 1.5f * (x - width / 2.0f) / zoom_width_factor + off_x;
      float zy = zy_init;
      int i = 0;
      while (zx * zx + zy * zy < 4 && i < 16) {
        float tmp = zx * zx - zy * zy + cx;
        zy = 2.0f * zx * zy + cy;
        zx = tmp;
        i++;
      }
      float val = i / 16.0f;
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// TunnelAnimationElement
// ---------------------------------------------------------------------------

void TunnelAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                  float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  const float wrapped_time = std::fmod(time * 2.0f, 1.0f);
  const float half_w = static_cast<float>(width) * 0.5f;
  const float half_h = static_cast<float>(height) * 0.5f;
  constexpr float kInvTwoPi = 1.0f / TWO_PI_F;
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float dy = static_cast<float>(y) - half_h;
    const float dy_sq = dy * dy;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      const float dx = static_cast<float>(x) - half_w;
      const float d2 = dx * dx + dy_sq;
      const float dist = (d2 > 0.0f ? d2 * fast_rsqrt(d2) : 0.0f) + 0.1f;
      const float angle = animation_fract(fast_atan2(dy, dx) * kInvTwoPi);
      const float depth = 10.0f / dist;
      const float stripe = animation_fract(depth - wrapped_time);
      const float twist = animation_fract(angle + depth * 0.25f);
      const float val = animation_fract(stripe + twist);
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// WaveAnimationElement
// ---------------------------------------------------------------------------

void WaveAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;

  constexpr int kStackCap = 64;
  float stack_sin_x[kStackCap];
  RAMBuffer<float> heap_sin_x;
  float* sin_x = stack_sin_x;
  if (width > kStackCap) {
    if (!heap_sin_x.resize(static_cast<size_t>(width))) return;
    sin_x = heap_sin_x.data();
  }

  const float phase_x = std::fmod(time, 1.0f) * TWO_PI_F;
  const float phase_y = -std::fmod(time, 2.0f) * PI_F;
  const float inv_w = 1.0f / static_cast<float>(width);
  const float inv_h = 1.0f / static_cast<float>(height);
  for (int x = 0; x < width; ++x) {
    sin_x[x] = std::sin(static_cast<float>(x) * inv_w * 15.0f + phase_x);
  }
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    float sin_y = std::sin(static_cast<float>(y) * inv_h * 10.0f + phase_y);
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float val = ((sin_x[x] + sin_y) * 0.5f + 1.0f) * 0.5f;
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// CausticsAnimationElement
// ---------------------------------------------------------------------------

void CausticsAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                    float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  const float inv_w = 1.0f / (float)width;
  const float inv_h = 1.0f / (float)height;
  const float phase_u = std::fmod(time * 2.5f, TWO_PI_F);
  const float phase_v = std::fmod(time * 2.2f, TWO_PI_F);
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    float ny = ((float)y - (float)height * 0.5f) * inv_h * 8.0f;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float nx = ((float)x - (float)width * 0.5f) * inv_w * 8.0f;
      float u = nx;
      float v = ny;
      float sum = 0.0f;
      for (int i = 1; i <= 4; ++i) {
        float fi = (float)i;
        float u_next = u + (0.6f / fi) * fast_sin(fi * v + phase_u + fi * 0.4f);
        float v_next = v + (0.6f / fi) * fast_cos(fi * u - phase_v + fi * 0.6f);
        u = u_next;
        v = v_next;
        sum += std::abs(fast_sin(u) * fast_cos(v));
      }
      float t = sum * 0.25f;
      float val = std::clamp(t * t * t, 0.0f, 1.0f);
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// ClockworkAnimationElement
// ---------------------------------------------------------------------------

void ClockworkAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                     float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  if (!std::isfinite(time)) time = 0.0f;
  const int width = vp.width, height = vp.height;
  const int gear_count = std::clamp(count_, 1, 3);
  const float cx0 =
      (float)width *
      (0.5f + 0.14f * std::sin(std::fmod(time * TWO_PI_F * 0.25f, TWO_PI_F)));
  const float cy0 =
      (float)height *
      (0.5f + 0.14f * std::cos(std::fmod(time * TWO_PI_F * 0.20f, TWO_PI_F)));
  const float base_r = (float)std::min(width, height) * 0.28f;
  const float omega0 = std::fmod(time * TWO_PI_F * 1.1f, TWO_PI_F);

  struct Gear {
    float cx, cy;
    float r;
    float max_r_sq;
    int teeth;
    float omega;
    int spokes;
    float color_base;
  };
  constexpr float kToothAmp = 1.3f;
  Gear gears[3];
  const float max_r0 = base_r + kToothAmp + 0.5f;
  gears[0] = {cx0, cy0, base_r, max_r0 * max_r0, 12, omega0, 6, 0.35f};

  const float r1 = base_r * (8.0f / 12.0f);
  const float ang1 = 0.45f + std::fmod(time * 0.4f, TWO_PI_F);
  const float d1 = base_r + r1;
  const float omega1 = -omega0 * (12.0f / 8.0f);
  const float max_r1 = r1 + kToothAmp + 0.5f;
  gears[1] = {cx0 + d1 * std::cos(ang1),
              cy0 + d1 * std::sin(ang1),
              r1,
              max_r1 * max_r1,
              8,
              omega1,
              4,
              0.65f};

  const float r2 = base_r * (10.0f / 12.0f);
  const float ang2 = 0.45f + PI_F * 0.95f + std::fmod(time * 0.35f, TWO_PI_F);
  const float d2 = base_r + r2;
  const float omega2 = -omega0 * (12.0f / 10.0f);
  const float max_r2 = r2 + kToothAmp + 0.5f;
  gears[2] = {cx0 + d2 * std::cos(ang2),
              cy0 + d2 * std::sin(ang2),
              r2,
              max_r2 * max_r2,
              10,
              omega2,
              5,
              0.95f};

  float dy_g[3];
  float dy_sq_g[3];
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float fy = static_cast<float>(y);
    for (int g = 0; g < gear_count; ++g) {
      dy_g[g] = fy - gears[g].cy;
      dy_sq_g[g] = dy_g[g] * dy_g[g];
    }
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      const float fx = static_cast<float>(x);
      float pixel_val = 0.0f;
      for (int g = 0; g < gear_count; ++g) {
        const float dx = fx - gears[g].cx;
        const float dist_sq = dx * dx + dy_sq_g[g];
        if (dist_sq > gears[g].max_r_sq) continue;
        const float dist = std::sqrt(dist_sq);
        const float r = gears[g].r;

        const float angle = std::atan2(dy_g[g], dx);
        const float teeth_wave = std::cos(static_cast<float>(gears[g].teeth) *
                                          (angle - gears[g].omega));
        const float outer_r = r + kToothAmp * teeth_wave;

        if (dist > outer_r) continue;

        const float base = gears[g].color_base;
        if (dist <= 1.2f) {
          pixel_val = base + 0.04f;
        } else if (dist <= 2.2f) {
          pixel_val = base - 0.04f;
        } else if (dist >= r - kToothAmp - 1.2f) {
          pixel_val = base + 0.05f * teeth_wave;
        } else {
          const float spoke_wave =
              std::abs(std::sin(static_cast<float>(gears[g].spokes) * 0.5f *
                                (angle - gears[g].omega)));
          if (spoke_wave < 0.22f) {
            pixel_val = base - 0.06f;
          }
        }
        if (pixel_val > 0.0f) break;
      }
      if (pixel_val > 0.0f) {
        row.set(vp.ox + x, get_color_(std::clamp(pixel_val, 0.05f, 1.0f)));
      }
    }
  }
}

// ---------------------------------------------------------------------------
// SpectralAnimationElement
// ---------------------------------------------------------------------------

void SpectralAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                    float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  if (!std::isfinite(time)) time = 0.0f;
  const int width = vp.width, height = vp.height;

  constexpr int kWisps = 3;
  const float falloff_len = std::max(1.0f, length_);
  const float inv_h = 1.0f / static_cast<float>(height);
  const float f_width = static_cast<float>(width);

  const float sway_phase_a = wrap_phase(time * 3.0f);
  const float sway_phase_b = wrap_phase(time * 2.2f);
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    float norm_y = static_cast<float>(y) * inv_h;
    float falloff = std::exp(-static_cast<float>(height - 1 - y) / falloff_len);
    float row_gain = (0.3f + 0.7f * norm_y) * falloff;
    float sigma = 1.3f + 0.8f * (1.0f - norm_y);
    float inv_2sigma2 = 1.0f / (2.0f * sigma * sigma);
    float wisp_x[kWisps];
    for (int w = 0; w < kWisps; ++w) {
      float fw = static_cast<float>(w);
      float base_x = f_width * (0.22f + 0.28f * fw);
      float sway = 4.5f * std::sin(norm_y * 4.0f - sway_phase_a + fw * 2.1f) +
                   2.5f * std::cos(norm_y * 7.0f + sway_phase_b + fw * 1.5f);
      wisp_x[w] = base_x + sway;
    }

    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float fx = static_cast<float>(x);
      float total_val = 0.0f;
      for (int w = 0; w < kWisps; ++w) {
        float dx = fx - wisp_x[w];
        float exponent = (dx * dx) * inv_2sigma2;
        if (exponent <= 6.0f) {
          total_val += fast_exp_neg(exponent) * row_gain;
        }
      }
      if (total_val > 0.12f) {
        row.set(vp.ox + x,
                get_color_(std::clamp(total_val * 0.85f, 0.0f, 1.0f)));
      }
    }
  }

  const int num_embers = 16;
  const float ember_base_t = wrap_phase(time * 0.8f, 1.0f);
  const float sparkle_phase = wrap_phase(time * 12.0f);
  for (int i = 0; i < num_embers; ++i) {
    float fi = (float)i;
    float ember_t =
        animation_fract(ember_base_t + fi * (1.0f / (float)num_embers));
    float ey = (1.0f - ember_t) * (float)height;
    float ex = (float)width * (0.15f + 0.7f * animation_noise(i, 1, 100)) +
               3.5f * std::sin(ember_t * 8.0f + fi * 1.7f);
    int px = (int)ex;
    int py = (int)ey;
    if (px >= vp.x0() && px < vp.x1() && py >= vp.y0() && py < vp.y1()) {
      float sparkle = 0.6f + 0.4f * std::sin(sparkle_phase + fi * 2.0f);
      canvas.row_unchecked(vp.oy + py).set(vp.ox + px, get_color_(sparkle));
    }
  }
}

}  // namespace esphome::elements
