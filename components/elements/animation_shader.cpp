#include "animation_shader.h"

#include <algorithm>
#include <cmath>

namespace esphome::elements {

// ---------------------------------------------------------------------------
// MetaballsAnimationElement
// ---------------------------------------------------------------------------

void MetaballsAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                     float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  SmallScratch<float, 16 * 3> scratch;
  float* buf = scratch.prepare(static_cast<size_t>(count_) * 3u, &scratch_,
                               ctx.read_only);
  if (buf == nullptr) return;
  float* bx_arr = buf;
  float* by_arr = buf + count_;
  float* dy2 = buf + count_ * 2;
  const float base_phase = wrap_cycles_rad(time, 1.0f);
  for (int i = 0; i < count_; i++) {
    float bx = 0.25f + 0.5f * animation_noise(i, 5, start_time_);
    float by = 0.25f + 0.5f * animation_noise(i, 6, start_time_);
    bx_arr[i] = width * bx + std::sin(base_phase + i * 2.1f) * (width / 3.5f);
    by_arr[i] = height * by + std::cos(base_phase + i * 3.3f) * (height / 3.5f);
  }

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float fy = static_cast<float>(y);
    for (int i = 0; i < count_; i++) {
      float dy = fy - by_arr[i];
      dy2[i] = dy * dy;
    }
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float val = 0;
      const float fx = static_cast<float>(x);
      for (int i = 0; i < count_; i++) {
        float dx = fx - bx_arr[i];
        float dist2 = dx * dx + dy2[i];
        val += 80.0f / (dist2 + 1.0f);
      }
      val = std::min(val * (1.0f / 5.5f), 0.85f);
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// PlasmaAnimationElement
// ---------------------------------------------------------------------------

void PlasmaAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                  float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  const int x0 = vp.x0(), x1 = vp.x1();
  const int vis_w = x1 - x0;

  SmallScratch<float, 64 * 3> scratch;
  float* buf = scratch.prepare(static_cast<size_t>(vis_w) * 3u, &col_scratch_,
                               ctx.read_only);
  if (buf == nullptr) return;
  float* px_sin_x = buf;
  float* px_ax = buf + vis_w;
  float* px_cx_sq = buf + vis_w * 2;

  const float phase = wrap_cycles_rad(time, 1.0f);
  const float half_phase = wrap_cycles_rad(time, 0.5f);
  const float sin_t = std::sin(half_phase);
  const float cos_t = std::cos(half_phase);
  const float cx_off = 0.5f * std::sin(wrap_cycles_rad(time, 0.33f));
  const float cy_off = 0.5f * cos_t;
  const float inv_w = 1.0f / static_cast<float>(width);
  const float inv_h = 1.0f / static_cast<float>(height);

  for (int i = 0; i < vis_w; ++i) {
    float nx = static_cast<float>(x0 + i) * inv_w;
    float cx = nx + cx_off;
    px_sin_x[i] = std::sin(nx * 10.0f + phase);
    px_ax[i] = 10.0f * nx * sin_t + phase;
    px_cx_sq[i] = cx * cx;
  }

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    float ny = static_cast<float>(y) * inv_h;
    float ay_term = 10.0f * ny * cos_t;
    float cy = ny + cy_off;
    float cy_sq = cy * cy;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int i = 0; i < vis_w; ++i) {
      float val = px_sin_x[i];
      val += fast_sin(px_ax[i] + ay_term);
      val += fast_sin(std::sqrt(128.0f * (px_cx_sq[i] + cy_sq) + 1.0f) + phase);
      val = (val * (1.0f / 3.0f) + 1.0f) * 0.5f;
      row.set(vp.ox + x0 + i, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// RipplesAnimationElement
// ---------------------------------------------------------------------------

void RipplesAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                   float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  SmallScratch<float, 16 * 7> scratch;
  float* buf = scratch.prepare(static_cast<size_t>(count_) * 7u, &scratch_,
                               ctx.read_only);
  if (buf == nullptr) return;
  float* r_cx = buf;
  float* r_cy = buf + count_;
  float* r_rad = buf + count_ * 2;
  float* r_fade = buf + count_ * 3;
  float* r_reach = buf + count_ * 4;
  float* r_max2 = buf + count_ * 5;
  float* dy2 = buf + count_ * 6;

  const float max_radius = std::max(width, height) * 0.6f;
  const float inv_count = 1.0f / static_cast<float>(count_);
  constexpr float kInvSigma2 = 1.0f / (1.5f * 1.5f);
  const float wrapped_time = animation_fract(time * 0.2f);
  for (int i = 0; i < count_; i++) {
    float burst_t = animation_fract(wrapped_time + i * inv_count);
    const float radius = burst_t * max_radius;
    const float reach = radius + 5.0f;
    r_cx[i] = (0.1f + 0.8f * animation_noise(i, 0, start_time_)) * width;
    r_cy[i] = (0.1f + 0.8f * animation_noise(i, 1, start_time_)) * height;
    r_rad[i] = radius;
    r_fade[i] = 1.0f - burst_t;
    r_reach[i] = reach;
    r_max2[i] = reach * reach;
  }

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float fy = static_cast<float>(y);
    for (int i = 0; i < count_; i++) {
      const float dy = fy - r_cy[i];
      dy2[i] = (std::abs(dy) > r_reach[i]) ? -1.0f : (dy * dy);
    }
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      const float fx = static_cast<float>(x);
      float val = 0.0f;
      for (int i = 0; i < count_; i++) {
        if (dy2[i] < 0.0f) continue;
        const float dx = fx - r_cx[i];
        const float d2 = dx * dx + dy2[i];
        if (d2 > r_max2[i]) continue;
        const float diff = std::sqrt(d2) - r_rad[i];
        const float diff2 = diff * diff;
        if (diff2 <= 20.0f) {
          val += fast_exp_neg(diff2 * kInvSigma2) * r_fade[i];
        }
      }
      if (val < 0.05f) {
        val = 0.0f;
      } else {
        val = (val - 0.05f) * (1.0f / 0.95f);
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
                                   float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  SmallScratch<float, 16 * 2> scratch;
  float* buf = scratch.prepare(static_cast<size_t>(count_) * 2u, &scratch_,
                               ctx.read_only);
  if (buf == nullptr) return;
  float* sx = buf;
  float* sy = buf + count_;

  const float phase_base = wrap_cycles_rad(time, 1.0f);
  for (int i = 0; i < count_; i++) {
    float base_x = animation_noise(i, 0, start_time_);
    float base_y = animation_noise(i, 1, start_time_);
    float orbit_r_x =
        width / 4.0f * (0.5f + animation_noise(i, 2, start_time_));
    float orbit_r_y =
        height / 4.0f * (0.5f + animation_noise(i, 3, start_time_));
    float phase = i * 1.0472f;
    sx[i] = width * base_x + std::sin(phase_base + phase) * orbit_r_x;
    sy[i] = height * base_y + std::cos(phase_base + phase * 1.618f) * orbit_r_y;
  }

  const float inv_scale = 2.5f / static_cast<float>(width);
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x) {
      float min_dist_sq = 1e9f;
      for (int i = 0; i < count_; i++) {
        float dx = x - sx[i];
        float dy = y - sy[i];
        float dist_sq = dx * dx + dy * dy;
        min_dist_sq = std::min(dist_sq, min_dist_sq);
      }
      const float min_dist =
          min_dist_sq > 0.0f ? (min_dist_sq * fast_rsqrt(min_dist_sq)) : 0.0f;
      const float d = min_dist * inv_scale;
      const float d_pow = d > 0.0f ? (d * (d * fast_rsqrt(d))) : 0.0f;
      const float val = 1.0f - std::min(d_pow, 1.0f);
      row.set(vp.ox + x, get_color_(val));
    }
  }
}

// ---------------------------------------------------------------------------
// InterferenceAnimationElement
// ---------------------------------------------------------------------------

void InterferenceAnimationElement::draw(Canvas& canvas,
                                        const Rect<float>& bounds, float time,
                                        const FrameContext& ctx) {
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

  const int x0 = vp.x0(), x1 = vp.x1();
  const int vis_w = x1 - x0;
  SmallScratch<float, 128 * 2> scratch;
  float* px =
      scratch.prepare(static_cast<size_t>(vis_w) * static_cast<size_t>(n) * 2u,
                      &scratch_, ctx.read_only);
  if (px == nullptr) return;
  const float half_w = static_cast<float>(width) * 0.5f;
  for (int xi = 0; xi < vis_w; ++xi) {
    const float fx_k = (static_cast<float>(x0 + xi) - half_w) * k;
    float* col = &px[static_cast<size_t>(xi) * static_cast<size_t>(n) * 2u];
    for (int i = 0; i < n; ++i) {
      const float ax = fx_k * cos_a[i];
      col[2 * i] = std::cos(ax);
      col[2 * i + 1] = std::sin(ax);
    }
  }

  const float inv_n = 1.0f / static_cast<float>(n);
  const float half_h = static_cast<float>(height) * 0.5f;
  float row_y[12 * 2];
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float fy_k = (static_cast<float>(y) - half_h) * k;
    for (int i = 0; i < n; ++i) {
      const float ay = fy_k * sin_a[i] + phase_a[i];
      row_y[2 * i] = std::cos(ay);
      row_y[2 * i + 1] = std::sin(ay);
    }
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int xi = 0; xi < vis_w; ++xi) {
      const float* col =
          &px[static_cast<size_t>(xi) * static_cast<size_t>(n) * 2u];
      float sum = 0.0f;
      for (int i = 0; i < n; ++i) {
        sum += col[2 * i] * row_y[2 * i] - col[2 * i + 1] * row_y[2 * i + 1];
      }
      sum *= inv_n;
      float intensity = sum * sum;
      if (intensity < 0.20f) {
        intensity = 0.0f;
      }
      row.set(vp.ox + x0 + xi, get_color_(intensity));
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
                                float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  const int x0 = vp.x0(), x1 = vp.x1();
  const int vis_w = x1 - x0;

  SmallScratch<float, 64> scratch;
  float* sin_x = scratch.prepare(static_cast<size_t>(vis_w), &sin_x_scratch_,
                                 ctx.read_only);
  if (sin_x == nullptr) return;

  const float phase_x = std::fmod(time, 1.0f) * TWO_PI_F;
  const float phase_y = -std::fmod(time, 2.0f) * PI_F;
  const float inv_w = 1.0f / static_cast<float>(width);
  const float inv_h = 1.0f / static_cast<float>(height);
  for (int xi = 0; xi < vis_w; ++xi) {
    sin_x[xi] = std::sin(static_cast<float>(x0 + xi) * inv_w * 15.0f + phase_x);
  }
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    float sin_y = std::sin(static_cast<float>(y) * inv_h * 10.0f + phase_y);
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int xi = 0; xi < vis_w; ++xi) {
      float val = ((sin_x[xi] + sin_y) * 0.5f + 1.0f) * 0.5f;
      row.set(vp.ox + x0 + xi, get_color_(val));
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
  const int gear_count = std::clamp(get_locked_(count_), 1, 3);

  const uint32_t seed = animation_hash(start_time_ ^ 0x517cc1b7u);
  auto rand01 = [seed](int k, int row = 0) {
    return animation_noise(k, row, seed);
  };

  const bool chain_mode = (seed & 1u) != 0u;
  const float dir = ((seed >> 1) & 1u) != 0u ? 1.0f : -1.0f;
  const int color_perm = static_cast<int>((seed >> 4) % 6u);
  const float drive_hz = dir * (0.50f + 0.35f * rand01(0, 0));

  // Tooth counts & proportional pitch radii so meshing teeth always align.
  static constexpr int kHubTeeth[3] = {10, 12, 14};
  static constexpr int kSatTeeth[6] = {7, 8, 9, 10, 11, 12};
  const int t0 = kHubTeeth[animation_hash(seed + 11u) % 3u];
  int t1 = kSatTeeth[animation_hash(seed + 17u) % 6u];
  if (t1 == t0) t1 = (t1 == 12) ? 8 : 10;
  int t2 = kSatTeeth[animation_hash(seed + 23u) % 6u];
  if (t2 == t0 || t2 == t1) t2 = (t1 == 9) ? 7 : 9;
  const int teeth[3] = {t0, t1, t2};

  const float min_dim = static_cast<float>(std::min(width, height));
  const float base_r = min_dim * (0.25f + 0.05f * rand01(1, 0));
  const float inv_t0 = 1.0f / static_cast<float>(t0);
  const float r0 = base_r;
  const float r1 = base_r * (static_cast<float>(t1) * inv_t0);
  const float r2 = base_r * (static_cast<float>(t2) * inv_t0);
  const float radii[3] = {r0, r1, r2};

  // Seeded center drift (gentler in chain mode so gear 2 stays well framed).
  const float drift_amp = chain_mode ? 0.07f : 0.11f;
  const float ph_cx = rand01(2, 0) * TWO_PI_F;
  const float ph_cy = rand01(3, 0) * TWO_PI_F;
  float cx0 =
      static_cast<float>(width) *
      (0.5f +
       drift_amp * fast_sin(wrap_phase(time * TWO_PI_F * 0.22f + ph_cx)));
  float cy0 =
      static_cast<float>(height) *
      (0.5f +
       drift_amp * fast_cos(wrap_phase(time * TWO_PI_F * 0.18f + ph_cy)));

  const float base_ang = rand01(4, 0) * TWO_PI_F;
  const float carrier_dir = ((seed >> 7) & 1u) != 0u ? 1.0f : -1.0f;
  const float carrier_hz =
      chain_mode ? 0.0f : carrier_dir * (0.03f + 0.04f * rand01(5, 0));
  const float sep = PI_F * (0.72f + 0.56f * rand01(6, 0));
  const float bend_sign = ((seed >> 8) & 1u) != 0u ? 1.0f : -1.0f;
  const float bend = bend_sign * PI_F * (0.25f + 0.47f * rand01(7, 0));
  const float sway =
      chain_mode
          ? 0.45f * fast_sin(wrap_phase(time * 0.55f + rand01(8, 0) * TWO_PI_F))
          : 0.0f;

  const float carrier_ang = wrap_cycles_rad(time, carrier_hz);
  const float alpha1_0 = base_ang;
  const float alpha1 = alpha1_0 + (chain_mode ? sway : carrier_ang);
  const float alpha2_0 = chain_mode ? (base_ang + bend) : (base_ang + sep);
  const float alpha2 = alpha2_0 + (chain_mode ? sway * 1.15f : carrier_ang);

  const float d01 = r0 + r1;
  float gx[3];
  float gy[3];
  gx[0] = cx0;
  gy[0] = cy0;
  gx[1] = gx[0] + d01 * fast_cos(alpha1);
  gy[1] = gy[0] + d01 * fast_sin(alpha1);
  if (chain_mode) {
    const float d12 = r1 + r2;
    gx[2] = gx[1] + d12 * fast_cos(alpha2);
    gy[2] = gy[1] + d12 * fast_sin(alpha2);
    // Keep the 3-gear chain centered inside the viewport.
    if (gear_count >= 2) {
      float sum_x = 0.0f;
      float sum_y = 0.0f;
      for (int g = 0; g < gear_count; ++g) {
        sum_x += gx[g];
        sum_y += gy[g];
      }
      const float inv_n = 1.0f / static_cast<float>(gear_count);
      const float shift_x =
          (static_cast<float>(width) * 0.5f - sum_x * inv_n) * 0.72f;
      const float shift_y =
          (static_cast<float>(height) * 0.5f - sum_y * inv_n) * 0.72f;
      for (int g = 0; g < gear_count; ++g) {
        gx[g] += shift_x;
        gy[g] += shift_y;
      }
    }
  } else {
    const float d02 = r0 + r2;
    gx[2] = gx[0] + d02 * fast_cos(alpha2);
    gy[2] = gy[0] + d02 * fast_sin(alpha2);
  }

  // Exact tooth-meshing angular positions with continuous wrap-free drive.
  const float f_t0 = static_cast<float>(t0);
  const float f_t1 = static_cast<float>(t1);
  const float f_t2 = static_cast<float>(t2);
  const float r01 = f_t0 / f_t1;
  const float r02 = f_t0 / f_t2;
  const float r12 = f_t1 / f_t2;
  const float tooth_off1 = PI_F * (1.0f - 1.0f / f_t1);
  const float tooth_off2 = PI_F * (1.0f - 1.0f / f_t2);

  float omegas[3];
  omegas[0] = wrap_cycles_rad(time, drive_hz);
  if (chain_mode) {
    omegas[1] = alpha1 * (1.0f + r01) + tooth_off1 +
                wrap_cycles_rad(time, -drive_hz * r01);
    omegas[2] = alpha2 * (1.0f + r12) - alpha1 * (1.0f + r01) * r12 -
                tooth_off1 * r12 + tooth_off2 +
                wrap_cycles_rad(time, drive_hz * r02);
  } else {
    const float c1_hz = carrier_hz * (1.0f + r01) - drive_hz * r01;
    const float c2_hz = carrier_hz * (1.0f + r02) - drive_hz * r02;
    omegas[1] =
        alpha1_0 * (1.0f + r01) + tooth_off1 + wrap_cycles_rad(time, c1_hz);
    omegas[2] =
        alpha2_0 * (1.0f + r02) + tooth_off2 + wrap_cycles_rad(time, c2_hz);
  }

  // Permute metallic color bands across the 3 gears.
  static constexpr float kBandPool[3] = {0.30f, 0.62f, 0.92f};
  static constexpr uint8_t kPerms[6][3] = {
      {0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0},
  };

  struct Gear {
    float cx, cy;
    float r;
    float rim_r;
    float ring_lo;
    float ring_hi;
    float max_r_sq;
    float f_teeth;
    float omega;
    int style;
    float half_spokes;
    float sector;
    float inv_sector;
    float two_hole_dist;
    float hole_thresh;
    float color_base;
  };
  constexpr float kToothAmp = 1.25f;
  Gear gears[3];
  for (int g = 0; g < gear_count; ++g) {
    const float rg = radii[g];
    const float max_rg = rg + kToothAmp + 0.5f;
    const int style =
        static_cast<int>(animation_hash(seed + 41u + g * 13u) % 3u);
    const float f_spokes =
        static_cast<float>(3 + (animation_hash(seed + 71u + g * 19u) % 4u));
    const float hole_r = rg * 0.17f;
    const float hole_dist = rg * 0.52f;
    gears[g] = {
        gx[g],
        gy[g],
        rg,
        rg - kToothAmp - 1.15f,
        rg * 0.52f,
        rg * 0.66f,
        max_rg * max_rg,
        static_cast<float>(teeth[g]),
        omegas[g],
        style,
        0.5f * f_spokes,
        TWO_PI_F / f_spokes,
        f_spokes * (1.0f / TWO_PI_F),
        2.0f * hole_dist,
        hole_dist * hole_dist - hole_r * hole_r,
        kBandPool[kPerms[color_perm][g]],
    };
  }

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
        const Gear& gr = gears[g];
        const float dx = fx - gr.cx;
        const float dist_sq = dx * dx + dy_sq_g[g];
        if (dist_sq > gr.max_r_sq) continue;
        const float dist = dist_sq * fast_rsqrt(dist_sq);
        const float angle = fast_atan2(dy_g[g], dx);
        const float rel_ang = angle - gr.omega;
        const float teeth_wave = fast_cos(gr.f_teeth * rel_ang);
        const float outer_r = gr.r + kToothAmp * teeth_wave;

        if (dist > outer_r) continue;

        const float base = gr.color_base;
        if (dist <= 1.3f) {
          pixel_val = base + 0.07f;
        } else if (dist <= 2.2f) {
          pixel_val = base - 0.05f;
        } else if (dist >= gr.rim_r) {
          pixel_val = base + 0.06f * teeth_wave;
        } else if (gr.style == 0) {
          if (std::fabs(fast_sin(gr.half_spokes * rel_ang)) < 0.24f) {
            pixel_val = base - 0.06f;
          }
        } else if (gr.style == 1) {
          // Drilled balance wheel: circular cutouts around mid-radius.
          const float folded = rel_ang -
                               gr.sector * std::floor(rel_ang * gr.inv_sector) -
                               0.5f * gr.sector;
          if (dist_sq + gr.hole_thresh >
              gr.two_hole_dist * dist * fast_cos(folded)) {
            pixel_val = base - 0.05f;
          }
        } else {
          // Concentric recessed brass ring.
          pixel_val = (dist >= gr.ring_lo && dist <= gr.ring_hi)
                          ? (base + 0.03f)
                          : (base - 0.06f);
        }
        if (pixel_val > 0.0f) break;
      }
      if (pixel_val > 0.0f) {
        row.set(vp.ox + x, get_color_(pixel_val));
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
