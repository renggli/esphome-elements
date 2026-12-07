#include "animation_sdf.h"

#include <algorithm>
#include <cmath>

#include "display.h"
#include "sdf.h"

namespace esphome::elements {

namespace {

struct NormGrid {
  float half_w;
  float half_h;
  float scale;
  float px_size;

  static NormGrid from_bounds(int width, int height) {
    const float inv_min = 1.0f / static_cast<float>(std::min(width, height));
    const float s = 2.0f * inv_min;
    return {
        .half_w = 0.5f * static_cast<float>(width),
        .half_h = 0.5f * static_cast<float>(height),
        .scale = s,
        .px_size = s,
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
  float cos_a, sin_a;
  int kind;
};

float evaluate_obstacle(float px, float py, const ShadowObstacle& ob) {
  const float dx = px - ob.cx;
  const float dy = py - ob.cy;
  const float rx = dx * ob.cos_a + dy * ob.sin_a;
  const float ry = -dx * ob.sin_a + dy * ob.cos_a;
  switch (ob.kind) {
    case 0:
      return sd_circle(dx, dy, 0.0f, 0.0f, ob.radius);
    case 1:
      return sd_rounded_box(rx, ry, 0.0f, 0.0f, ob.radius * 0.9f,
                            ob.radius * 0.65f, ob.radius * 0.2f);
    case 2:
      return sd_regular_polygon(rx, ry, ob.radius * 0.65f, 3);
    default:
      return sd_star_polygon(rx, ry, ob.radius * 1.1f, 5, 0.48f);
  }
}

float evaluate_shadows_scene(float px, float py, const ShadowObstacle* obs,
                             int count) {
  float d = 1e6f;
  for (int i = 0; i < count; ++i) {
    d = std::min(d, evaluate_obstacle(px, py, obs[i]));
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

void ShadowsAnimationElement::draw(display::Display& display,
                                   const display::Rect& bounds, float time,
                                   const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0 || count_ <= 0) return;

  const float lx = 0.62f * std::cos(time * 0.9f);
  const float ly = 0.56f * std::sin(time * 0.67f);

  constexpr int kMaxObstacles = 8;
  const int count = std::min(count_, kMaxObstacles);
  ShadowObstacle obs[kMaxObstacles];
  for (int i = 0; i < count; ++i) {
    const float angle_seed =
        TWO_PI_F * animation_noise(i, 1, start_time_) +
        static_cast<float>(i) * (TWO_PI_F / static_cast<float>(count));
    const float orbit_r = 0.38f + 0.34f * animation_noise(i, 2, start_time_);
    const float phase =
        time * (0.45f + 0.25f * ((i & 1) ? 1.0f : -1.0f)) + angle_seed;
    const float rot = time * (0.6f + 0.2f * static_cast<float>(i)) + angle_seed;
    float cx = orbit_r * std::cos(phase);
    float cy = orbit_r * std::sin(phase * 0.87f + 0.4f);
    const float radius = 0.14f + 0.05f * animation_noise(i, 3, start_time_);
    const float min_sep = radius + 0.16f;
    const float dlx = cx - lx;
    const float dly = cy - ly;
    const float dl = std::hypot(dlx, dly);
    if (dl < min_sep) {
      if (dl > 1e-4f) {
        cx = lx + (dlx / dl) * min_sep;
        cy = ly + (dly / dl) * min_sep;
      } else {
        cx = lx + min_sep;
      }
    }
    obs[i] = {
        .cx = cx,
        .cy = cy,
        .radius = radius,
        .cos_a = std::cos(rot),
        .sin_a = std::sin(rot),
        .kind = i % 4,
    };
  }

  const NormGrid grid = NormGrid::from_bounds(width, height);

  for (int y = 0; y < height; ++y) {
    const float ny = grid.norm_y(y);
    for (int x = 0; x < width; ++x) {
      const float nx = grid.norm_x(x);
      const float scene_d = evaluate_shadows_scene(nx, ny, obs, count);
      const float to_lx = lx - nx;
      const float to_ly = ly - ny;
      const float light_dist = std::hypot(to_lx, to_ly);

      float shadow = 1.0f;
      if (scene_d <= 0.0f) {
        shadow = 0.0f;
      } else if (light_dist > 0.02f) {
        const float dir_x = to_lx / light_dist;
        const float dir_y = to_ly / light_dist;
        float t = 0.025f;
        for (int step = 0; step < 14 && t < light_dist; ++step) {
          const float h = evaluate_shadows_scene(nx + dir_x * t, ny + dir_y * t,
                                                 obs, count);
          if (h < 0.002f) {
            shadow = 0.0f;
            break;
          }
          shadow = std::min(shadow, 10.0f * h / t);
          t += std::max(h, 0.03f);
        }
        shadow = sdf_clamp01(shadow);
      }

      const float falloff = 1.0f / (1.0f + 1.6f * light_dist * light_dist);
      const float orb = sdf_aa_coverage(light_dist - 0.075f, grid.px_size);
      const float floor_lit = (0.04f + 0.86f * shadow) * falloff;
      const float rim =
          sdf_aa_coverage(std::abs(scene_d), grid.px_size * 0.9f) *
          (0.35f + 0.65f * falloff);
      const float body = sdf_aa_coverage(scene_d, grid.px_size);
      float val = floor_lit * (1.0f - body) + 0.08f * body;
      val = std::max(val, 0.72f * rim);
      val = std::max(val, orb);
      display.draw_pixel_at(ox + x, oy + y, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// LavaLampAnimationElement
// ---------------------------------------------------------------------------

void LavaLampAnimationElement::draw(display::Display& display,
                                    const display::Rect& bounds, float time,
                                    const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0 || count_ <= 0) return;

  constexpr int kMaxBlobs = 10;
  const int count = std::min(count_, kMaxBlobs);
  struct Blob {
    float cx, cy, r;
  };
  Blob blobs[kMaxBlobs];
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
        .cx = lane + 0.14f * std::sin(time * 0.85f + phase),
        .cy = 0.82f * std::sin(time * freq + phase),
        .r = 0.17f + 0.11f * n2,
    };
  }

  const NormGrid grid = NormGrid::from_bounds(width, height);
  for (int y = 0; y < height; ++y) {
    const float ny = grid.norm_y(y);
    for (int x = 0; x < width; ++x) {
      const float nx = grid.norm_x(x);
      const float wave = 0.03f * std::sin(nx * 3.2f + time * 1.4f);
      float d = std::min(0.86f - ny + wave, ny + 0.86f - wave);
      for (int i = 0; i < count; ++i) {
        const float bd =
            sd_circle(nx, ny, blobs[i].cx, blobs[i].cy, blobs[i].r);
        d = sdf_smin(d, bd, 0.28f);
      }

      const float inside = sdf_aa_coverage(d, grid.px_size * 1.2f);
      const float core = sdf_clamp01(-d / 0.22f);
      const float halo = 0.18f * std::exp(-std::max(d, 0.0f) * 5.0f);
      const float val =
          inside * (0.52f + 0.48f * core) + (1.0f - inside) * halo;
      display.draw_pixel_at(ox + x, oy + y, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// KaleidoscopeAnimationElement
// ---------------------------------------------------------------------------

void KaleidoscopeAnimationElement::draw(display::Display& display,
                                        const display::Rect& bounds, float time,
                                        const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0 || count_ < 3) return;

  const float sector = PI_F / static_cast<float>(count_);
  const float two_sector = 2.0f * sector;
  const float rot = time * 0.35f;
  const float c1x = 0.42f + 0.16f * std::sin(time * 0.9f);
  const float c1y = 0.14f * std::cos(time * 1.25f);
  const float c2x = 0.68f + 0.14f * std::cos(time * 0.7f);
  const float c2y = 0.12f * std::sin(time * 1.1f);
  const NormGrid grid = NormGrid::from_bounds(width, height);

  for (int y = 0; y < height; ++y) {
    const float ny = grid.norm_y(y);
    for (int x = 0; x < width; ++x) {
      const float nx = grid.norm_x(x);
      float angle = std::atan2(ny, nx) + rot;
      angle -= two_sector * std::floor(angle / two_sector);
      if (angle > sector) angle = two_sector - angle;

      const float rad = std::hypot(nx, ny);
      const float kx = rad * std::cos(angle);
      const float ky = rad * std::sin(angle);

      const float d_box = sd_rounded_box(kx, ky, c1x, c1y, 0.16f, 0.10f, 0.03f);
      const float d_circ = sd_circle(kx, ky, c2x, c2y, 0.13f);
      const float d_center = sd_regular_polygon(kx, ky, 0.14f, 6);
      float d = sdf_smin(d_box, d_circ, 0.09f);
      d = sdf_smin(d, d_center, 0.06f);

      const float wave = 0.5f + 0.5f * std::cos(d * 13.0f - time * 2.4f);
      const float isoline = std::pow(wave, 1.8f);
      const float rim =
          sdf_aa_coverage(std::abs(d) - 0.025f, grid.px_size * 1.1f);
      const float falloff = 1.0f / (1.0f + 0.6f * rad * rad);
      const float val = std::max(isoline * 0.82f, rim) * falloff;
      display.draw_pixel_at(ox + x, oy + y, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// MorphAnimationElement
// ---------------------------------------------------------------------------

void MorphAnimationElement::draw(display::Display& display,
                                 const display::Rect& bounds, float time,
                                 const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0) return;

  constexpr int kShapeCount = 5;
  const float cycle = time * 0.55f;
  const float cyc_floor = std::floor(cycle);
  int idx0 = static_cast<int>(cyc_floor) % kShapeCount;
  if (idx0 < 0) idx0 += kShapeCount;
  const int idx1 = (idx0 + 1) % kShapeCount;
  const float blend = sdf_smoothstep(0.18f, 0.82f, cycle - cyc_floor);

  const float rot = time * 0.45f;
  const float ca = std::cos(rot);
  const float sa = std::sin(rot);
  const NormGrid grid = NormGrid::from_bounds(width, height);

  for (int y = 0; y < height; ++y) {
    const float ny = grid.norm_y(y);
    for (int x = 0; x < width; ++x) {
      const float nx = grid.norm_x(x);
      const float rx = nx * ca + ny * sa;
      const float ry = -nx * sa + ny * ca;

      const float d0 = evaluate_morph_shape(rx, ry, idx0);
      const float d1 = evaluate_morph_shape(rx, ry, idx1);
      const float d = d0 + (d1 - d0) * blend;

      const float fill = sdf_aa_coverage(d, grid.px_size);
      const float rim =
          sdf_aa_coverage(std::abs(d) - 0.018f, grid.px_size * 1.1f);
      const float echo =
          (d > 0.0f) ? (0.5f + 0.5f * std::cos(d * 14.0f - time * 3.2f)) *
                           std::exp(-d * 2.3f) * 0.78f
                     : 0.0f;
      const float core = sdf_clamp01(-d / 0.35f);
      float val = fill * (0.45f + 0.40f * core) + (1.0f - fill) * echo;
      val = std::max(val, rim * 0.98f);
      display.draw_pixel_at(ox + x, oy + y, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// TruchetAnimationElement
// ---------------------------------------------------------------------------

void TruchetAnimationElement::draw(display::Display& display,
                                   const display::Rect& bounds, float time,
                                   const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0 || count_ <= 0) return;

  const NormGrid grid = NormGrid::from_bounds(width, height);
  const float tile_scale = 0.5f * static_cast<float>(count_);
  const float px_tile = grid.px_size * tile_scale;
  const float pan_x = time * 0.45f;
  const float pan_y = time * 0.28f;

  for (int y = 0; y < height; ++y) {
    const float uy = grid.norm_y(y) * tile_scale + pan_y;
    const float fty = std::floor(uy);
    const int ty = static_cast<int>(fty);
    const float ly = uy - fty - 0.5f;

    for (int x = 0; x < width; ++x) {
      const float ux = grid.norm_x(x) * tile_scale + pan_x;
      const float ftx = std::floor(ux);
      const int tx = static_cast<int>(ftx);
      const float lx = ux - ftx - 0.5f;

      const uint32_t h =
          animation_hash(static_cast<uint32_t>(tx) * 73856093u ^
                         static_cast<uint32_t>(ty) * 19349663u ^ start_time_);
      const int base_parity = static_cast<int>(h & 1u);
      const float stagger = static_cast<float>(tx) * 0.18f +
                            static_cast<float>(ty) * 0.13f +
                            static_cast<float>((h >> 1) & 0xFFu) / 255.0f;
      const float phase = time * 0.42f + stagger;
      const float step_f = std::floor(phase);
      const float rot = (static_cast<float>(base_parity) + step_f +
                         sdf_smoothstep(0.86f, 1.0f, phase - step_f)) *
                        (PI_F * 0.5f);
      const float ca = std::cos(rot);
      const float sa = std::sin(rot);
      const float rx = lx * ca + ly * sa;
      const float ry = -lx * sa + ly * ca;

      const float d1 = std::abs(sd_circle(rx, ry, -0.5f, -0.5f, 0.5f));
      const float d2 = std::abs(sd_circle(rx, ry, 0.5f, 0.5f, 0.5f));
      const float d = std::min(d1, d2) - 0.11f;

      const float track = sdf_aa_coverage(d, px_tile * 1.15f);
      const float center_glow = sdf_clamp01(1.0f - (d + 0.11f) / 0.11f);
      const float pulse =
          0.72f + 0.28f * std::sin(ux * 1.6f + uy * 1.2f - time * 2.8f);
      const float bg = 0.04f;
      const float val = bg + track * (0.55f + 0.45f * center_glow) * pulse;
      display.draw_pixel_at(ox + x, oy + y, get_color_(sdf_clamp01(val)));
    }
  }
}

// ---------------------------------------------------------------------------
// TopoAnimationElement
// ---------------------------------------------------------------------------

void TopoAnimationElement::draw(display::Display& display,
                                const display::Rect& bounds, float time,
                                const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0 || count_ < 2) return;

  const NormGrid grid = NormGrid::from_bounds(width, height);
  const float bands = static_cast<float>(count_);
  const float p1x = 0.45f * std::cos(time * 0.55f);
  const float p1y = 0.42f * std::sin(time * 0.47f);
  const float p2x = 0.52f * std::sin(time * 0.39f + 2.1f);
  const float p2y = 0.48f * std::cos(time * 0.61f + 1.3f);
  const float p3x = -0.35f * std::cos(time * 0.43f + 0.8f);
  const float p3y = 0.35f * std::sin(time * 0.52f + 2.7f);

  for (int y = 0; y < height; ++y) {
    const float ny = grid.norm_y(y);
    for (int x = 0; x < width; ++x) {
      const float nx = grid.norm_x(x);

      const float d1 = sd_circle(nx, ny, p1x, p1y, 0.0f);
      const float d2 = sd_circle(nx, ny, p2x, p2y, 0.0f);
      const float d3 = sd_circle(nx, ny, p3x, p3y, 0.0f);
      float elev = 0.36f * std::exp(-d1 * d1 * 2.3f) +
                   0.28f * std::exp(-d2 * d2 * 2.8f) +
                   0.24f * std::exp(-d3 * d3 * 2.5f) +
                   0.06f * (std::sin(nx * 2.4f + time * 0.4f) *
                                std::cos(ny * 2.1f - time * 0.35f) +
                            1.0f);
      elev = sdf_clamp01(elev);

      const float scaled = elev * bands;
      const float band_dist = std::abs(scaled - std::round(scaled));
      const float line = 1.0f - sdf_smoothstep(0.06f, 0.22f, band_dist);
      const float base_val = 0.05f + 0.16f * elev;
      const float line_val = 0.28f + 0.72f * elev;
      const float val = base_val + (line_val - base_val) * line;
      display.draw_pixel_at(ox + x, oy + y, get_color_(sdf_clamp01(val)));
    }
  }
}

}  // namespace esphome::elements
