#include "animation_sdf.h"

#include <algorithm>
#include <cmath>

#include "fast_math.h"

namespace esphome::elements {

namespace {

inline float aa_cov_inv(float dist, float inv_aa) {
  return sdf_clamp01(0.5f - dist * inv_aa);
}

struct NormGrid {
  float half_w;
  float half_h;
  float scale;
  float inv_px_size;

  static NormGrid from_bounds(int width, int height) {
    const float inv_min = 1.0f / static_cast<float>(std::min(width, height));
    const float s = 2.0f * inv_min;
    return {
        .half_w = 0.5f * static_cast<float>(width),
        .half_h = 0.5f * static_cast<float>(height),
        .scale = s,
        .inv_px_size = 1.0f / s,
    };
  }

  float norm_x(int x) const {
    return (static_cast<float>(x) + 0.5f - half_w) * scale;
  }

  float norm_y(int y) const {
    return (static_cast<float>(y) + 0.5f - half_h) * scale;
  }
};

struct ShadowObstacle {
  float cx, cy;
  float radius;
  float bound_r;
  float cos_a, sin_a;
  int kind;
};

float evaluate_shadows_scene(float px, float py, const ShadowObstacle* obs,
                             int count) {
  float d = 1e6f;
  for (int i = 0; i < count; ++i) {
    const ShadowObstacle& ob = obs[i];
    const float dx = px - ob.cx;
    const float dy = py - ob.cy;
    const float dist2 = dx * dx + dy * dy;
    if (d < 1e5f) {
      const float limit = d + ob.bound_r;
      if (limit > 0.0f && dist2 >= limit * limit) continue;
    }
    float di;
    if (ob.kind == 0) {
      di = std::sqrt(dist2) - ob.radius;
    } else {
      const float rx = dx * ob.cos_a + dy * ob.sin_a;
      const float ry = -dx * ob.sin_a + dy * ob.cos_a;
      if (ob.kind == 1) {
        di = sd_rounded_box(rx, ry, 0.0f, 0.0f, ob.radius * 0.9f,
                            ob.radius * 0.65f, ob.radius * 0.2f);
      } else if (ob.kind == 2) {
        di = sd_regular_polygon(rx, ry, ob.radius * 0.65f, 3);
      } else {
        di = sd_star_polygon(rx, ry, ob.radius * 1.1f, 5, 0.48f);
      }
    }
    d = std::min(d, di);
  }
  return d;
}

float evaluate_morph_shape(float px, float py, int shape_idx) {
  switch (shape_idx) {
    case 0:
      return sd_circle(px, py, 0.0f, 0.0f, 0.50f);
    case 1:
      return sd_regular_polygon(px, py, 0.34f, 3);
    case 2:
      return sd_rounded_box(px, py, 0.0f, 0.0f, 0.45f, 0.45f, 0.08f);
    case 3:
      return sd_regular_polygon(px, py, 0.46f, 6);
    default:
      return sd_star_polygon(px, py, 0.62f, 5, 0.45f);
  }
}

}  // namespace

// ---------------------------------------------------------------------------
// ShadowsAnimationElement
// ---------------------------------------------------------------------------

void ShadowsAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                   float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  const float light_phase = wrap_phase(time * 0.85f);
  const float lx = 0.74f * std::cos(light_phase);
  const float ly = 0.70f * std::sin(light_phase);

  constexpr int kMaxObstacles = 8;
  const int count = std::min(count_, kMaxObstacles);
  ShadowObstacle obs[kMaxObstacles];
  for (int i = 0; i < count; ++i) {
    const float angle_seed =
        static_cast<float>(i) * (TWO_PI_F / static_cast<float>(count)) +
        0.25f * (animation_noise(i, 1, start_time_) - 0.5f);
    const float orbit_r = 0.34f + 0.08f * animation_noise(i, 2, start_time_);
    const float rot =
        wrap_phase(time * (0.35f + 0.12f * static_cast<float>(i))) + angle_seed;
    float cx = orbit_r * std::cos(angle_seed);
    float cy = orbit_r * std::sin(angle_seed);
    const float radius = 0.10f + 0.03f * animation_noise(i, 3, start_time_);
    const float min_sep = radius + 0.18f;
    const float dlx = cx - lx;
    const float dly = cy - ly;
    const float dl_sq = dlx * dlx + dly * dly;
    if (dl_sq < min_sep * min_sep) {
      if (dl_sq > 1e-8f) {
        const float scale_sep = min_sep / std::sqrt(dl_sq);
        cx = lx + dlx * scale_sep;
        cy = ly + dly * scale_sep;
      } else {
        cx = lx + min_sep;
      }
    }
    const int kind = i % 4;
    float bound_r = radius;
    if (kind == 1) {
      bound_r = 1.12f * radius;
    } else if (kind == 2) {
      bound_r = 1.31f * radius;
    } else if (kind == 3) {
      bound_r = 1.11f * radius;
    }
    obs[i] = {
        .cx = cx,
        .cy = cy,
        .radius = radius,
        .bound_r = bound_r,
        .cos_a = std::cos(rot),
        .sin_a = std::sin(rot),
        .kind = kind,
    };
  }

  const NormGrid grid = NormGrid::from_bounds(width, height);
  const float inv_rim_aa = grid.inv_px_size / 0.9f;
  const float nx0 = grid.norm_x(vp.x0());

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float ny = grid.norm_y(y);
    const float to_ly = ly - ny;
    const float to_ly_sq = to_ly * to_ly;
    float nx = nx0;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x, nx += grid.scale) {
      const float scene_d = evaluate_shadows_scene(nx, ny, obs, count);
      const float to_lx = lx - nx;
      const float light_dist_sq = to_lx * to_lx + to_ly_sq;
      const float inv_ld = fast_rsqrt(light_dist_sq);
      const float light_dist = light_dist_sq * inv_ld;

      float shadow = 1.0f;
      if (scene_d <= 0.0f) {
        shadow = 0.0f;
      } else if (scene_d < light_dist && light_dist > 0.02f) {
        const float dir_x = to_lx * inv_ld;
        const float dir_y = to_ly * inv_ld;
        float t = std::max(0.025f, scene_d);
        for (int step = 0; step < 12 && t < light_dist; ++step) {
          const float h = evaluate_shadows_scene(nx + dir_x * t, ny + dir_y * t,
                                                 obs, count);
          if (h < 0.002f) {
            shadow = 0.0f;
            break;
          }
          shadow = std::min(shadow, 14.0f * h / t);
          if (shadow < 0.02f) {
            shadow = 0.0f;
            break;
          }
          t += std::max(h, 0.03f);
        }
        shadow = sdf_clamp01(shadow);
      }

      const float falloff = 1.0f / (1.0f + 0.45f * light_dist_sq);
      const float orb = aa_cov_inv(light_dist - 0.075f, grid.inv_px_size);
      const float orb_halo = 0.35f * fast_exp_neg(light_dist_sq * 18.0f);
      const float floor_lit = (0.04f + 0.88f * shadow) * falloff;
      const float rim =
          aa_cov_inv(std::abs(scene_d), inv_rim_aa) * (0.25f + 0.75f * falloff);
      const float body = aa_cov_inv(scene_d, grid.inv_px_size);
      float val = floor_lit * (1.0f - body) + 0.03f * body;
      val = std::max(val, 0.72f * rim);
      val = std::max(val, orb_halo);
      val = std::max(val, orb);
      row.set(vp.ox + x, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// LavaLampAnimationElement
// ---------------------------------------------------------------------------

void LavaLampAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                    float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  const int width = vp.width, height = vp.height;

  constexpr int kMaxBlobs = 10;
  const int count = std::min(count_, kMaxBlobs);
  struct Blob {
    float cx, cy, r;
  };
  Blob blobs[kMaxBlobs];
  const float cx_phase = wrap_phase(time * 0.85f);
  for (int i = 0; i < count; ++i) {
    const float n0 = animation_noise(i, 1, start_time_);
    const float n1 = animation_noise(i, 2, start_time_);
    const float n2 = animation_noise(i, 3, start_time_);
    const float freq = 0.55f + 0.45f * n0;
    const float phase = TWO_PI_F * n1 + static_cast<float>(i) * 1.37f;
    const float lane = (count == 1)
                           ? 0.0f
                           : (-0.52f + 1.04f * static_cast<float>(i) /
                                           static_cast<float>(count - 1));
    blobs[i] = {
        .cx = lane + 0.14f * std::sin(cx_phase + phase),
        .cy = 0.82f * std::sin(wrap_phase(time * freq) + phase),
        .r = 0.17f + 0.11f * n2,
    };
  }

  const NormGrid grid = NormGrid::from_bounds(width, height);
  const int x0 = vp.x0(), x1 = vp.x1();
  const int vis_w = x1 - x0;
  SmallScratch<float, 64> scratch;
  float* wave_x = scratch.prepare(static_cast<size_t>(vis_w), &wave_x_scratch_,
                                  ctx.read_only);
  if (wave_x == nullptr) return;
  const float time_wave = wrap_phase(time * 1.4f);
  const float vis_nx0 = grid.norm_x(x0);
  {
    float nx = vis_nx0;
    for (int xi = 0; xi < vis_w; ++xi, nx += grid.scale) {
      wave_x[xi] = 0.03f * std::sin(nx * 3.2f + time_wave);
    }
  }

  const float inv_aa = grid.inv_px_size / 1.2f;
  constexpr float kInvCore = 1.0f / 0.24f;
  float dy_sq[kMaxBlobs];

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float ny = grid.norm_y(y);
    for (int i = 0; i < count; ++i) {
      const float dy = ny - blobs[i].cy;
      dy_sq[i] = dy * dy;
    }
    float nx = vis_nx0;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int xi = 0; xi < vis_w; ++xi, nx += grid.scale) {
      const float wave = wave_x[xi];
      float d = std::min(0.86f - ny + wave, ny + 0.86f - wave);
      for (int i = 0; i < count; ++i) {
        const float dx = nx - blobs[i].cx;
        const float dist_sq = dx * dx + dy_sq[i];
        const float limit = d + blobs[i].r + 0.28f;
        if (limit > 0.0f && dist_sq >= limit * limit) continue;
        const float bd = std::sqrt(dist_sq) - blobs[i].r;
        d = sdf_smin(d, bd, 0.28f);
      }

      const float inside = aa_cov_inv(d, inv_aa);
      const float core = sdf_clamp01(-d * kInvCore);
      float val = inside * (0.22f + 0.78f * core);
      if (inside < 1.0f && d < 1.2f) {
        const float halo = 0.12f * fast_exp_neg(std::max(d, 0.0f) * 6.0f);
        val += (1.0f - inside) * halo;
      }
      row.set(vp.ox + x0 + xi, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// KaleidoscopeAnimationElement
// ---------------------------------------------------------------------------

void KaleidoscopeAnimationElement::draw(Canvas& canvas,
                                        const Rect<float>& bounds, float time,
                                        const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ < 3) return;
  const int width = vp.width, height = vp.height;

  const float sector = PI_F / static_cast<float>(count_);
  const float two_sector = 2.0f * sector;
  const float inv_two_sector = 1.0f / two_sector;
  const float rot = std::fmod(time * 0.35f, two_sector);
  const float time_phase = std::fmod(time * 2.4f, TWO_PI_F);
  const float c1x = 0.42f + 0.16f * std::sin(std::fmod(time * 0.9f, TWO_PI_F));
  const float c1y = 0.14f * std::cos(std::fmod(time * 1.25f, TWO_PI_F));
  const float c2x = 0.68f + 0.14f * std::cos(std::fmod(time * 0.7f, TWO_PI_F));
  const float c2y = 0.12f * std::sin(std::fmod(time * 1.1f, TWO_PI_F));
  const NormGrid grid = NormGrid::from_bounds(width, height);
  const float inv_rim_aa = grid.inv_px_size / 1.1f;
  const float nx0 = grid.norm_x(vp.x0());

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float ny = grid.norm_y(y);
    const float ny_sq = ny * ny;
    float nx = nx0;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x, nx += grid.scale) {
      float angle = fast_atan2(ny, nx) + rot;
      angle -= two_sector * std::floor(angle * inv_two_sector);
      if (angle > sector) angle = two_sector - angle;

      const float rad_sq = nx * nx + ny_sq;
      const float rad = std::sqrt(rad_sq);
      const float kx = rad * fast_cos(angle);
      const float ky = rad * fast_sin(angle);

      const float d_box = sd_rounded_box(kx, ky, c1x, c1y, 0.16f, 0.10f, 0.03f);
      const float d_circ = sd_circle(kx, ky, c2x, c2y, 0.13f);
      const float d_center = sd_regular_polygon(kx, ky, 0.14f, 6);
      float d = sdf_smin(d_box, d_circ, 0.09f);
      d = sdf_smin(d, d_center, 0.06f);

      const float wave = 0.5f + 0.5f * fast_cos(d * 13.0f - time_phase);
      const float isoline = wave * (0.15f + 0.85f * wave);
      const float rim = aa_cov_inv(std::abs(d) - 0.025f, inv_rim_aa);
      const float falloff = 1.0f / (1.0f + 0.30f * rad_sq);
      const float val = std::max(isoline * 0.94f, rim) * falloff;
      row.set(vp.ox + x, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// MorphAnimationElement
// ---------------------------------------------------------------------------

void MorphAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                 float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  if (!std::isfinite(time)) time = 0.0f;
  const int width = vp.width, height = vp.height;

  constexpr int kShapeCount = 5;
  const float cycle = std::fmod(time * 0.55f, static_cast<float>(kShapeCount));
  const float cyc_floor = std::floor(cycle);
  int idx0 = static_cast<int>(cyc_floor) % kShapeCount;
  if (idx0 < 0) idx0 += kShapeCount;
  const int idx1 = (idx0 + 1) % kShapeCount;
  const float blend = sdf_smoothstep(0.18f, 0.82f, cycle - cyc_floor);

  const float rot = std::fmod(time * 0.45f, TWO_PI_F);
  const float ca = std::cos(rot);
  const float sa = std::sin(rot);
  const NormGrid grid = NormGrid::from_bounds(width, height);
  const float inv_rim_aa = grid.inv_px_size / 1.1f;
  const float time_phase = std::fmod(time * 3.2f, TWO_PI_F);
  constexpr float kInvCore = 1.0f / 0.35f;
  const float nx0 = grid.norm_x(vp.x0());
  const float step_rx = grid.scale * ca;
  const float step_ry = -grid.scale * sa;

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float ny = grid.norm_y(y);
    float rx = nx0 * ca + ny * sa;
    float ry = -nx0 * sa + ny * ca;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x, rx += step_rx, ry += step_ry) {
      float d;
      if (blend <= 0.0f) {
        d = evaluate_morph_shape(rx, ry, idx0);
      } else if (blend >= 1.0f) {
        d = evaluate_morph_shape(rx, ry, idx1);
      } else {
        const float d0 = evaluate_morph_shape(rx, ry, idx0);
        const float d1 = evaluate_morph_shape(rx, ry, idx1);
        d = d0 + (d1 - d0) * blend;
      }

      const float fill = aa_cov_inv(d, grid.inv_px_size);
      const float rim = aa_cov_inv(std::abs(d) - 0.018f, inv_rim_aa);
      const float echo =
          (d > 0.0f && d < 2.0f)
              ? (0.5f + 0.5f * fast_cos(d * 14.0f - time_phase)) *
                    fast_exp_neg(d * 2.3f) * 0.78f
              : 0.0f;
      const float core = sdf_clamp01(-d * kInvCore);
      float val = fill * (0.45f + 0.40f * core) + (1.0f - fill) * echo;
      val = std::max(val, rim * 0.98f);
      row.set(vp.ox + x, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// TruchetAnimationElement
// ---------------------------------------------------------------------------

void TruchetAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                   float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ <= 0) return;
  if (!std::isfinite(time)) time = 0.0f;
  const int width = vp.width, height = vp.height;

  const NormGrid grid = NormGrid::from_bounds(width, height);
  const float tile_scale = 0.5f * static_cast<float>(count_);
  const float inv_aa_tile = grid.inv_px_size / (tile_scale * 1.15f);
  const float pan_x = wrap_phase(time * 0.45f, 4096.0f);
  const float pan_y = wrap_phase(time * 0.28f, 4096.0f);
  const float phase_t = wrap_phase(time * 0.42f, 2.0f);
  const float pulse_t = wrap_phase(time * 2.8f);
  const float step_ux = grid.scale * tile_scale;
  const float ux0 = grid.norm_x(vp.x0()) * tile_scale + pan_x;
  const float step_px = step_ux * 1.6f;
  const float cos_ps = std::cos(step_px);
  const float sin_ps = std::sin(step_px);
  constexpr float kInvGlow = 1.0f / 0.11f;

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float uy = grid.norm_y(y) * tile_scale + pan_y;
    const float fty = std::floor(uy);
    const int ty = static_cast<int>(fty);
    const float ly = uy - fty - 0.5f;
    const float row_pulse = uy * 1.2f - pulse_t;
    const float angle0 = ux0 * 1.6f + row_pulse;
    float ps = std::sin(angle0);
    float pc = std::cos(angle0);

    bool have_tile = false;
    int prev_tx = 0;
    float ca = 1.0f;
    float sa = 0.0f;

    float ux = ux0;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x, ux += step_ux) {
      const float ftx = std::floor(ux);
      const int tx = static_cast<int>(ftx);
      const float lx = ux - ftx - 0.5f;

      if (!have_tile || tx != prev_tx) {
        have_tile = true;
        prev_tx = tx;
        const uint32_t h =
            animation_hash(static_cast<uint32_t>(tx) * 73856093u ^
                           static_cast<uint32_t>(ty) * 19349663u ^ start_time_);
        const int base_parity = static_cast<int>(h & 1u);
        const float stagger = static_cast<float>(tx) * 0.18f +
                              static_cast<float>(ty) * 0.13f +
                              static_cast<float>((h >> 1) & 0xFFu) / 255.0f;
        float phase = std::fmod(phase_t + stagger, 2.0f);
        if (phase < 0.0f) phase += 2.0f;
        const float step_f = std::floor(phase);
        const float frac = phase - step_f;
        const int rot_step = (base_parity + static_cast<int>(step_f)) & 1;
        if (frac <= 0.86f) {
          ca = rot_step ? 0.0f : 1.0f;
          sa = rot_step ? 1.0f : 0.0f;
        } else {
          const float rot = (static_cast<float>(rot_step) +
                             sdf_smoothstep(0.86f, 1.0f, frac)) *
                            (PI_F * 0.5f);
          ca = std::cos(rot);
          sa = std::sin(rot);
        }
      }

      const float rx = lx * ca + ly * sa;
      const float ry = -lx * sa + ly * ca;
      const float cx_arc = (rx + ry > 0.0f) ? 0.5f : -0.5f;
      const float d_arc =
          std::abs(sd_circle(rx, ry, cx_arc, cx_arc, 0.5f)) - 0.11f;

      const float track = aa_cov_inv(d_arc, inv_aa_tile);
      const float center_glow = sdf_clamp01(1.0f - (d_arc + 0.11f) * kInvGlow);
      const float pulse = 0.72f + 0.28f * ps;
      const float val = 0.04f + track * (0.55f + 0.45f * center_glow) * pulse;
      row.set(vp.ox + x, get_color_(sdf_clamp01(val)));

      const float ps_next = ps * cos_ps + pc * sin_ps;
      pc = pc * cos_ps - ps * sin_ps;
      ps = ps_next;
    }
  }
}

// ---------------------------------------------------------------------------
// TopoAnimationElement
// ---------------------------------------------------------------------------

void TopoAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || count_ < 2) return;
  const int width = vp.width, height = vp.height;

  const NormGrid grid = NormGrid::from_bounds(width, height);
  const float bands = static_cast<float>(count_);
  const float p1x = 0.45f * std::cos(wrap_phase(time * 0.55f));
  const float p1y = 0.42f * std::sin(wrap_phase(time * 0.47f));
  const float p2x = 0.52f * std::sin(wrap_phase(time * 0.39f) + 2.1f);
  const float p2y = 0.48f * std::cos(wrap_phase(time * 0.61f) + 1.3f);
  const float p3x = -0.35f * std::cos(wrap_phase(time * 0.43f) + 0.8f);
  const float p3y = 0.35f * std::sin(wrap_phase(time * 0.52f) + 2.7f);

  const int x0 = vp.x0(), x1 = vp.x1();
  const int vis_w = x1 - x0;
  SmallScratch<float, 64 * 4> scratch;
  float* cols = scratch.prepare(static_cast<size_t>(vis_w) * 4u, &cols_scratch_,
                                ctx.read_only);
  if (cols == nullptr) return;
  float* ex1 = cols;
  float* ex2 = cols + vis_w;
  float* ex3 = cols + vis_w * 2;
  float* sx = cols + vis_w * 3;
  {
    const float t_wave = wrap_phase(time * 0.4f);
    float nx = grid.norm_x(x0);
    for (int xi = 0; xi < vis_w; ++xi, nx += grid.scale) {
      const float dx1 = nx - p1x;
      const float dx2 = nx - p2x;
      const float dx3 = nx - p3x;
      ex1[xi] = 0.36f * std::exp(-dx1 * dx1 * 2.3f);
      ex2[xi] = 0.28f * std::exp(-dx2 * dx2 * 2.8f);
      ex3[xi] = 0.24f * std::exp(-dx3 * dx3 * 2.5f);
      sx[xi] = std::sin(nx * 2.4f + t_wave);
    }
  }

  const float t_cos = wrap_phase(time * 0.35f);
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float ny = grid.norm_y(y);
    const float dy1 = ny - p1y;
    const float dy2 = ny - p2y;
    const float dy3 = ny - p3y;
    const float ey1 = std::exp(-dy1 * dy1 * 2.3f);
    const float ey2 = std::exp(-dy2 * dy2 * 2.8f);
    const float ey3 = std::exp(-dy3 * dy3 * 2.5f);
    const float cy = std::cos(ny * 2.1f - t_cos);
    RowView row = canvas.row_unchecked(vp.oy + y);

    for (int xi = 0; xi < vis_w; ++xi) {
      float elev = ex1[xi] * ey1 + ex2[xi] * ey2 + ex3[xi] * ey3 +
                   0.06f * (sx[xi] * cy + 1.0f);
      elev = sdf_clamp01(elev);

      const float scaled = elev * bands;
      const float band_dist = std::abs(scaled - std::round(scaled));
      const float line = 1.0f - sdf_smoothstep(0.06f, 0.22f, band_dist);
      const float base_val = 0.04f + 0.08f * elev;
      const float line_val = 0.22f + 0.78f * elev;
      const float val = base_val + (line_val - base_val) * line;
      row.set(vp.ox + x0 + xi, get_color_(sdf_clamp01(val)));
    }
  }
}

}  // namespace esphome::elements
