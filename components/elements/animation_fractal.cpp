#include "animation_fractal.h"

#include <algorithm>
#include <cmath>

namespace esphome::elements {

namespace {

inline float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

inline float smooth_escape_nu(int i, float r2) {
  const float lg = 0.5f * fast_log2(r2);
  return static_cast<float>(i) + 1.0f - fast_log2(lg);
}

inline void update_axis_trap(float zx, float zy, float& trap) {
  const float d = std::min(std::fabs(zx), std::fabs(zy));
  if (d < trap) trap = d;
}

inline float eval_quadratic(float zx, float zy, float cx, float cy,
                            int max_iter, float base_nu, float trap_decay,
                            bool orbit_trap, bool gate_trap) {
  constexpr float kBailout = 64.0f;
  constexpr float kInvSpan = 1.0f / 10.5f;
  constexpr float kInvGate = 1.0f / 9.0f;
  float zx2 = zx * zx;
  float zy2 = zy * zy;
  float r2 = zx2 + zy2;
  float trap = 1e9f;
  int i = 0;
  while (r2 < kBailout && i < max_iter) {
    zy = 2.0f * zx * zy + cy;
    zx = zx2 - zy2 + cx;
    zx2 = zx * zx;
    zy2 = zy * zy;
    r2 = zx2 + zy2;
    if (orbit_trap) {
      update_axis_trap(zx, zy, trap);
    }
    ++i;
  }
  if (i >= max_iter) return 0.0f;
  if (orbit_trap) {
    const float raw =
        clamp01((fast_exp_neg(trap_decay * trap) - 0.15f) * 1.18f);
    if (!gate_trap) return raw;
    const float nu = smooth_escape_nu(i, r2);
    const float gate = clamp01((nu - base_nu + 1.5f) * kInvGate);
    return raw * (0.30f + 0.70f * gate);
  }
  const float nu = smooth_escape_nu(i, r2);
  return std::pow(clamp01((nu - base_nu) * kInvSpan), 0.72f);
}

inline Color scale_color(Color c, float scale) {
  const float s = clamp01(scale);
  return Color(static_cast<uint8_t>(static_cast<float>(c.r) * s + 0.5f),
               static_cast<uint8_t>(static_cast<float>(c.g) * s + 0.5f),
               static_cast<uint8_t>(static_cast<float>(c.b) * s + 0.5f));
}

template <typename EvalFn>
void render_plane(Canvas& canvas, const AnimationViewport& vp, float radius,
                  float rot, EvalFn&& eval_fn) {
  const int width = vp.width;
  const int height = vp.height;
  const float inv_scale =
      radius / (0.5f * static_cast<float>(std::min(width, height)));
  const float half_w = static_cast<float>(width) * 0.5f;
  const float half_h = static_cast<float>(height) * 0.5f;
  const float cr = fast_cos(rot);
  const float sr = fast_sin(rot);
  const float step_x = cr * inv_scale;
  const float step_y = sr * inv_scale;
  const int x0 = vp.x0();
  const int x1 = vp.x1();

  for (int y = vp.y0(); y < vp.y1(); ++y) {
    const float dy = (static_cast<float>(y) + 0.5f - half_h) * inv_scale;
    const float dx_start = (static_cast<float>(x0) + 0.5f - half_w) * inv_scale;
    float px = dx_start * cr - dy * sr;
    float py = dx_start * sr + dy * cr;
    RowView row = canvas.row_unchecked(vp.oy + y);
    for (int x = x0; x < x1; ++x, px += step_x, py += step_y) {
      row.set(vp.ox + x, eval_fn(px, py));
    }
  }
}

template <typename ColorFn>
void render_julia(Canvas& canvas, const AnimationViewport& vp, float time,
                  float seed_offset, FractalColoring coloring,
                  ColorFn&& color_fn) {
  // Stay strictly inside the connected Mandelbrot region (never Cantor dust).
  const float theta =
      PI_F +
      1.45f * fast_sin(wrap_phase(time * 0.42f + seed_offset * TWO_PI_F));
  const float scale_c =
      0.955f + 0.030f * fast_cos(wrap_phase(time * 0.67f + seed_offset * 4.0f));
  const float cx =
      (0.5f * fast_cos(theta) - 0.25f * fast_cos(2.0f * theta)) * scale_c;
  const float cy =
      (0.5f * fast_sin(theta) - 0.25f * fast_sin(2.0f * theta)) * scale_c;
  const float rot = wrap_phase(time * 0.25f);
  const float radius = 1.42f - 0.14f * fast_sin(wrap_phase(time * 0.37f));
  const bool orbit_trap = (coloring == FractalColoring::ORBIT_TRAP);
  constexpr int kMaxIter = 36;

  auto eval_sample = [cx, cy, orbit_trap](float px, float py) -> float {
    return eval_quadratic(px, py, cx, cy, kMaxIter, 1.5f, 5.5f, orbit_trap,
                          false);
  };

  const int width = vp.width;
  const int height = vp.height;
  const float inv_scale =
      radius / (0.5f * static_cast<float>(std::min(width, height)));
  const float cr = fast_cos(rot);
  const float sr = fast_sin(rot);
  const float step_x = cr * inv_scale;
  const float step_y = sr * inv_scale;
  const bool use_ssaa = (width * height <= 2048);
  const float ox_x = 0.25f * step_x;
  const float ox_y = 0.25f * step_y;
  const float oy_x = -0.25f * step_y;
  const float oy_y = 0.25f * step_x;

  auto eval = [&](float px, float py) -> Color {
    if (!use_ssaa) return color_fn(eval_sample(px, py));
    const float v = 0.25f * (eval_sample(px - ox_x - oy_x, py - ox_y - oy_y) +
                             eval_sample(px + ox_x - oy_x, py + ox_y - oy_y) +
                             eval_sample(px - ox_x + oy_x, py - ox_y + oy_y) +
                             eval_sample(px + ox_x + oy_x, py + ox_y + oy_y));
    return color_fn(v);
  };

  // Exploit exact 180-degree rotational symmetry f(-z) = f(z) when unclipped.
  if (vp.x0() == 0 && vp.x1() == width && vp.y0() == 0 && vp.y1() == height) {
    const float half_w = static_cast<float>(width) * 0.5f;
    const float half_h = static_cast<float>(height) * 0.5f;
    const int half_rows = (height + 1) / 2;

    for (int y = 0; y < half_rows; ++y) {
      const int my = height - 1 - y;
      const float dy = (static_cast<float>(y) + 0.5f - half_h) * inv_scale;
      const float dx_start = (0.5f - half_w) * inv_scale;
      float px = dx_start * cr - dy * sr;
      float py = dx_start * sr + dy * cr;
      RowView row = canvas.row_unchecked(vp.oy + y);
      const bool mirror_row = (my != y);
      RowView mrow = mirror_row ? canvas.row_unchecked(vp.oy + my) : row;
      const int x_limit = mirror_row ? width : (width + 1) / 2;
      for (int x = 0; x < x_limit; ++x, px += step_x, py += step_y) {
        const Color c = eval(px, py);
        row.set(vp.ox + x, c);
        mrow.set(vp.ox + width - 1 - x, c);
      }
    }
    return;
  }

  render_plane(canvas, vp, radius, rot, eval);
}

template <typename ColorFn>
void render_mandelbrot(Canvas& canvas, const AnimationViewport& vp, float time,
                       float seed_offset, FractalColoring coloring,
                       ColorFn&& color_fn) {
  struct Target {
    float tx, ty, min_r, max_base;
  };
  static constexpr Target kTargets[4] = {
      {-0.745f, 0.125f, 0.16f, 6.2f},   // Seahorse valley
      {-0.140f, 0.760f, 0.18f, 5.5f},   // Upper rabbit bud
      {-1.380f, 0.000f, 0.20f, 5.8f},   // West period-2 antenna
      {-0.745f, -0.125f, 0.16f, 6.2f},  // Lower seahorse valley
  };
  constexpr float kHomeX = -0.55f;
  constexpr float kHomeY = 0.0f;
  constexpr float kROut = 1.35f;
  constexpr float kBaseOut = 1.6f;
  const int start_idx = static_cast<int>(seed_offset * 12.0f);
  const float cycle = time * 0.16f + static_cast<float>(start_idx % 4);
  const float cycle_floor = std::floor(cycle);
  int idx = static_cast<int>(cycle_floor) % 4;
  if (idx < 0) idx += 4;
  const float u = cycle - cycle_floor;
  const float zoom_t = 0.5f - 0.5f * fast_cos(u * TWO_PI_F);
  const Target& target = kTargets[idx];
  const float radius = kROut * std::pow(target.min_r / kROut, zoom_t);
  const float frac = (radius - target.min_r) / (kROut - target.min_r);
  const float cx0 = target.tx + (kHomeX - target.tx) * frac;
  const float cy0 = target.ty + (kHomeY - target.ty) * frac;
  const float base_nu =
      kBaseOut + (target.max_base - kBaseOut) * (zoom_t * zoom_t);
  const float rot = 0.35f * fast_sin(wrap_phase(time * 0.22f));
  const bool orbit_trap = (coloring == FractalColoring::ORBIT_TRAP);
  const Color interior = color_fn(0.0f);
  constexpr int kMaxIter = 40;

  render_plane(canvas, vp, radius, rot, [&](float px, float py) -> Color {
    const float ccx = cx0 + px;
    const float ccy = cy0 + py;
    const float ccy2 = ccy * ccy;
    const float qx = ccx - 0.25f;
    const float q = qx * qx + ccy2;
    if (q * (q + qx) <= 0.25f * ccy2 ||
        (ccx + 1.0f) * (ccx + 1.0f) + ccy2 <= 0.0625f) {
      return interior;
    }
    return color_fn(eval_quadratic(0.0f, 0.0f, ccx, ccy, kMaxIter, base_nu,
                                   6.5f, orbit_trap, true));
  });
}

template <typename ColorFn>
void render_sierpinski(Canvas& canvas, const Rect<float>& bounds, float time,
                       float seed_offset, FractalColoring coloring,
                       const ColorScheme* scheme, ColorFn&& color_fn) {
  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  const Color bg = color_fn(0.0f);
  canvas.fill_rect(bounds, bg);

  constexpr float kPeriod = 2.4f;
  constexpr int kDepth = 4;
  const float scale = std::min(bounds.w, bounds.h);
  const float u = animation_fract(time * (1.0f / kPeriod) + seed_offset);
  const float zoom = std::pow(2.0f, u);
  const float fade_in = u * u * (3.0f - 2.0f * u);
  const float rot = 0.08f * fast_sin(u * TWO_PI_F);
  const float cr = fast_cos(rot);
  const float sr = fast_sin(rot);
  const float cx = bounds.x + bounds.w * 0.5f;
  const float y_top = bounds.y + std::max(0.8f, bounds.h * 0.03f);
  const float tri_h = bounds.h * 1.06f + 2.0f;
  const float half_w = tri_h * 0.57735027f;
  const float stroke_w = std::max(0.75f, scale * 0.026f);
  const float min_x = bounds.x - 2.0f;
  const float max_x = bounds.x + bounds.w + 2.0f;
  const float min_y = bounds.y - 2.0f;
  const float max_y = bounds.y + bounds.h + 2.0f;
  const float dot_r = std::max(0.60f, scale * 0.024f);
  const Color dot_color = color_fn(1.0f);
  const Stroke edge_stroke(stroke_w, LineCap::ROUND, 0.70f);
  const bool orbit_trap = (coloring == FractalColoring::ORBIT_TRAP);
  const Rect<float> grad_bounds{bounds.x, bounds.y - (0.45f / 0.55f) * bounds.h,
                                bounds.w, bounds.h / 0.55f + 1.0f};

  auto make_paint = [&](float alpha) -> Paint {
    if (scheme != nullptr) {
      return Paint::gradient(scheme, GradientDirection::VERTICAL, grad_bounds,
                             alpha);
    }
    return Paint::solid(color_fn(0.75f), alpha);
  };

  const Paint full_paint = make_paint(1.0f);
  const Paint fade_paint = make_paint(fade_in);
  const Paint bg_full = Paint::solid(bg, 1.0f);
  const Paint bg_fade = Paint::solid(bg, fade_in);
  const Paint dot_full = Paint::solid(dot_color, 1.0f);
  const Paint dot_fade = Paint::solid(dot_color, fade_in);

  auto xform = [&](float lx, float ly) -> Vec2 {
    const float zx = lx * zoom;
    const float zy = ly * zoom;
    return Vec2{zx * cr - zy * sr + cx, zx * sr + zy * cr + y_top};
  };

  auto tri_visible = [&](const Vec2& p0, const Vec2& p1,
                         const Vec2& p2) -> bool {
    return !(std::max({p0.x, p1.x, p2.x}) < min_x ||
             std::min({p0.x, p1.x, p2.x}) > max_x ||
             std::max({p0.y, p1.y, p2.y}) < min_y ||
             std::min({p0.y, p1.y, p2.y}) > max_y);
  };

  auto draw_cutout = [&](auto&& self, const Vec2& p0, const Vec2& p1,
                         const Vec2& p2, int depth) -> void {
    if (!tri_visible(p0, p1, p2)) return;
    const bool is_leaf = (depth == 1);
    if (is_leaf && !(fade_in > 0.01f)) return;

    const Vec2 m01{0.5f * (p0.x + p1.x), 0.5f * (p0.y + p1.y)};
    const Vec2 m12{0.5f * (p1.x + p2.x), 0.5f * (p1.y + p2.y)};
    const Vec2 m20{0.5f * (p2.x + p0.x), 0.5f * (p2.y + p0.y)};

    if (orbit_trap) {
      canvas.fill_triangle(m01, m12, m20, is_leaf ? bg_fade : bg_full);
    } else {
      const Paint& edge_paint = is_leaf ? fade_paint : full_paint;
      canvas.stroke_line(m01, m12, edge_stroke, edge_paint);
      canvas.stroke_line(m12, m20, edge_stroke, edge_paint);
      canvas.stroke_line(m20, m01, edge_stroke, edge_paint);
    }
    if (!is_leaf) {
      self(self, p0, m01, m20, depth - 1);
      self(self, m01, p1, m12, depth - 1);
      self(self, m20, m12, p2, depth - 1);
    }
    if (orbit_trap) {
      const Paint& dot_paint = is_leaf ? dot_fade : dot_full;
      canvas.fill_circle(m01, dot_r, dot_paint);
      canvas.fill_circle(m12, dot_r, dot_paint);
      canvas.fill_circle(m20, dot_r, dot_paint);
    }
  };

  const Vec2 v0 = xform(0.0f, 0.0f);
  const Vec2 v1 = xform(-half_w, tri_h);
  const Vec2 v2 = xform(half_w, tri_h);

  if (orbit_trap) {
    canvas.fill_triangle(v0, v1, v2, full_paint);
    draw_cutout(draw_cutout, v0, v1, v2, kDepth);
    canvas.fill_circle(v0, dot_r, dot_full);
  } else {
    canvas.stroke_line(v0, v1, edge_stroke, full_paint);
    canvas.stroke_line(v1, v2, edge_stroke, full_paint);
    canvas.stroke_line(v2, v0, edge_stroke, full_paint);
    draw_cutout(draw_cutout, v0, v1, v2, kDepth);
  }
}

template <typename ColorFn>
void render_tree(Canvas& canvas, const Rect<float>& bounds, float time,
                 float seed_offset, FractalColoring coloring,
                 ColorFn&& color_fn) {
  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  canvas.fill_rect(bounds, color_fn(0.0f));

  const float wind =
      0.22f * fast_sin(wrap_phase(time * 0.85f + seed_offset * TWO_PI_F)) +
      0.08f * fast_sin(wrap_phase(time * 1.9f + seed_offset * 5.0f));
  const float spread =
      0.44f + 0.14f * fast_sin(wrap_phase(time * 0.55f + seed_offset * 3.0f));
  const float asym =
      0.06f * fast_cos(wrap_phase(time * 0.41f + seed_offset * 4.0f));
  const float shrink = 0.72f + 0.03f * fast_cos(wrap_phase(time * 0.43f));
  const float scale = std::min(bounds.w, bounds.h);
  const bool orbit_trap = (coloring == FractalColoring::ORBIT_TRAP);
  const Color bud_colors[2] = {color_fn(1.0f), color_fn(0.85f)};
  const float bud_radii[2] = {std::max(0.7f, scale * 0.032f),
                              std::max(0.7f, scale * 0.022f)};

  constexpr int kMaxDepth = 5;
  Stroke strokes[kMaxDepth + 1];
  Color colors[kMaxDepth + 1];
  float sways[kMaxDepth + 1];
  for (int d = 0; d <= kMaxDepth; ++d) {
    const float t_depth =
        1.0f - static_cast<float>(d) * (1.0f / static_cast<float>(kMaxDepth));
    strokes[d] =
        Stroke(std::max(0.75f, scale * (0.015f + 0.028f * (1.0f - t_depth))),
               LineCap::ROUND, 0.75f);
    colors[d] = color_fn(orbit_trap ? (0.36f + 0.28f * t_depth)
                                    : (0.42f + 0.58f * t_depth));
    sways[d] = wind * (1.0f + 0.18f * static_cast<float>(kMaxDepth + 1 - d));
  }

  auto draw_branch = [&](auto&& self, float x, float y, float length, float ang,
                         int depth) -> void {
    const float x2 = x + length * fast_cos(ang);
    const float y2 = y + length * fast_sin(ang);
    canvas.stroke_line(Vec2{x, y}, Vec2{x2, y2}, strokes[depth], colors[depth]);
    if (orbit_trap && depth <= 1) {
      canvas.fill_circle(Vec2{x2, y2}, bud_radii[depth], bud_colors[depth]);
    }
    if (depth > 0) {
      const float next_len = length * shrink;
      const float base = ang + asym + sways[depth];
      self(self, x2, y2, next_len, base - spread, depth - 1);
      self(self, x2, y2, next_len, base + spread, depth - 1);
    }
  };

  draw_branch(draw_branch, bounds.x + bounds.w * 0.5f,
              bounds.y + bounds.h - scale * 0.03f, scale * 0.27f,
              -PI_F * 0.5f + wind * 0.25f, kMaxDepth);
}

template <typename ColorFn>
void render_newton(Canvas& canvas, const AnimationViewport& vp, float time,
                   float seed_offset, FractalColoring coloring,
                   ColorFn&& color_fn) {
  float rx[3];
  float ry[3];
  for (int k = 0; k < 3; ++k) {
    const float fk = static_cast<float>(k);
    const float ang =
        wrap_phase(time * (0.35f + 0.07f * fk) + seed_offset * TWO_PI_F +
                   fk * (TWO_PI_F / 3.0f));
    const float rad =
        0.88f + 0.20f * fast_sin(wrap_phase(time * 0.47f + fk * 2.1f));
    rx[k] = rad * fast_cos(ang);
    ry[k] = rad * fast_sin(ang);
  }
  const float ar = 1.0f + 0.10f * fast_sin(wrap_phase(time * 0.33f));
  const float ai = 0.22f * fast_cos(wrap_phase(time * 0.41f));
  const bool orbit_trap = (coloring == FractalColoring::ORBIT_TRAP);
  constexpr int kMaxIter = 20;
  constexpr float kTol = 1e-4f;
  const float kLogTol = fast_log2(kTol);

  render_plane(canvas, vp, 1.65f, 0.0f, [&](float px, float py) -> Color {
    float zx = px;
    float zy = py;
    float trap = 1e9f;
    float prev_m = 1e9f;
    float smooth_i = static_cast<float>(kMaxIter);
    int root_idx = 0;
    for (int i = 0; i < kMaxIter; ++i) {
      const float dx0 = zx - rx[0];
      const float dy0 = zy - ry[0];
      const float m0 = dx0 * dx0 + dy0 * dy0;
      const float dx1 = zx - rx[1];
      const float dy1 = zy - ry[1];
      const float m1 = dx1 * dx1 + dy1 * dy1;
      const float dx2 = zx - rx[2];
      const float dy2 = zy - ry[2];
      const float m2 = dx2 * dx2 + dy2 * dy2;

      float min_m = m0;
      int min_k = 0;
      if (m1 < min_m) {
        min_m = m1;
        min_k = 1;
      }
      if (m2 < min_m) {
        min_m = m2;
        min_k = 2;
      }
      root_idx = min_k;
      if (min_m < kTol) {
        float frac = 0.0f;
        if (i > 0 && (orbit_trap || i > 2)) {
          const float l_prev = fast_log2(prev_m);
          const float l_cur = fast_log2(std::max(min_m, 1e-9f));
          const float denom = l_prev - l_cur;
          if (denom > 1e-5f) {
            frac = clamp01((kLogTol - l_cur) / denom);
          }
        }
        smooth_i = static_cast<float>(i) - frac;
        break;
      }
      prev_m = min_m;
      const float m01 = m0 * m1;
      const float prod = m01 * m2;
      if (!(prod < 1e36f)) break;
      const float inv_prod = 1.0f / prod;
      const float inv_m0 = (m1 * m2) * inv_prod;
      const float inv_m1 = (m0 * m2) * inv_prod;
      const float inv_m2 = m01 * inv_prod;
      const float sx = dx0 * inv_m0 + dx1 * inv_m1 + dx2 * inv_m2;
      const float sy = -(dy0 * inv_m0 + dy1 * inv_m1 + dy2 * inv_m2);
      const float sm = sx * sx + sy * sy + 1e-8f;
      const float inv_sm = 1.0f / sm;
      const float pr = sx * inv_sm;
      const float pi = -sy * inv_sm;
      zx -= ar * pr - ai * pi;
      zy -= ar * pi + ai * pr;
      if (orbit_trap) {
        update_axis_trap(zx, zy, trap);
      }
    }
    float shade = 0.0f;
    if (orbit_trap) {
      const float braid = clamp01((smooth_i - 3.0f) / 6.5f);
      shade = clamp01(fast_exp_neg(6.5f * trap) * (0.20f + 0.80f * braid));
    } else {
      const float braid = std::pow(clamp01((smooth_i - 2.8f) / 6.2f), 0.85f);
      shade = braid < 0.10f ? 0.0f : braid;
    }
    if (!(shade > 0.0f)) return Color::BLACK;
    const float p =
        (static_cast<float>(root_idx) + 0.15f + 0.70f * shade) * (1.0f / 3.0f);
    return scale_color(color_fn(p), shade);
  });
}

template <typename ColorFn>
void render_koch(Canvas& canvas, const Rect<float>& bounds, float time,
                 float seed_offset, FractalColoring coloring,
                 ColorFn&& color_fn) {
  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;

  canvas.fill_rect(bounds, color_fn(0.0f));

  constexpr float kPeriod = 6.0f;
  const float scale = std::min(bounds.w, bounds.h);
  const float cx = bounds.x + bounds.w * 0.5f;
  const float cy = bounds.y + bounds.h * 0.5f;
  const float rot =
      wrap_phase(time * (TWO_PI_F / (3.0f * kPeriod)) + seed_offset * TWO_PI_F);
  const float inner_rot = wrap_phase(-rot + PI_F * (1.0f / 3.0f));
  const float bump =
      0.24f + 0.14f * fast_sin(wrap_phase(time * (TWO_PI_F / kPeriod) +
                                          seed_offset * TWO_PI_F));
  const float dot_r = std::max(0.65f, scale * 0.026f);
  const bool orbit_trap = (coloring == FractalColoring::ORBIT_TRAP);
  const Color dot_color = color_fn(1.0f);

  auto koch_edge = [&](auto&& self, float x0, float y0, float x1, float y1,
                       int depth, const Stroke& stroke, Color color) -> void {
    if (depth == 0) {
      canvas.stroke_line(Vec2{x0, y0}, Vec2{x1, y1}, stroke, color);
      return;
    }
    const float ex = x1 - x0;
    const float ey = y1 - y0;
    const float dx = ex * (1.0f / 3.0f);
    const float dy = ey * (1.0f / 3.0f);
    const float ax = x0 + dx;
    const float ay = y0 + dy;
    const float bx = x1 - dx;
    const float by = y1 - dy;
    const float px = (x0 + x1) * 0.5f + ey * bump;
    const float py = (y0 + y1) * 0.5f - ex * bump;
    self(self, x0, y0, ax, ay, depth - 1, stroke, color);
    self(self, ax, ay, px, py, depth - 1, stroke, color);
    self(self, px, py, bx, by, depth - 1, stroke, color);
    self(self, bx, by, x1, y1, depth - 1, stroke, color);
    if (orbit_trap && depth == 1) {
      canvas.fill_circle(Vec2{px, py}, dot_r, dot_color);
    }
  };

  auto draw_ring = [&](float rad, int depth, float angle, float stroke_w,
                       float val) {
    const Stroke stroke(stroke_w, LineCap::ROUND, 0.75f);
    const Color color = color_fn(val);
    Vec2 pts[3];
    for (int k = 0; k < 3; ++k) {
      const float a = angle + static_cast<float>(k) * (TWO_PI_F / 3.0f);
      pts[k] = Vec2{cx + rad * fast_cos(a), cy + rad * fast_sin(a)};
    }
    for (int k = 0; k < 3; ++k) {
      const Vec2& p0 = pts[k];
      const Vec2& p1 = pts[(k + 1) % 3];
      koch_edge(koch_edge, p0.x, p0.y, p1.x, p1.y, depth, stroke, color);
    }
  };

  draw_ring(scale * 0.42f, 2, rot, std::max(0.85f, scale * 0.032f),
            orbit_trap ? 0.62f : 1.0f);
  draw_ring(scale * 0.225f, 1, inner_rot, std::max(0.75f, scale * 0.026f),
            orbit_trap ? 0.48f : 0.65f);
}

}  // namespace

void FractalAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                   float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;

  FractalFormula formula;
  FractalColoring coloring;
  const ColorScheme* scheme;
  with_lock_([&] {
    formula = formula_;
    coloring = coloring_;
    scheme = color_scheme_;
  });

  const float seed_offset = animation_noise(1, 0, start_time_);
  auto color_fn = [this](float v) { return get_color_(v); };

  switch (formula) {
    case FractalFormula::JULIA:
      render_julia(canvas, vp, time, seed_offset, coloring, color_fn);
      break;
    case FractalFormula::MANDELBROT:
      render_mandelbrot(canvas, vp, time, seed_offset, coloring, color_fn);
      break;
    case FractalFormula::SIERPINSKI:
      render_sierpinski(canvas, bounds, time, seed_offset, coloring, scheme,
                        color_fn);
      break;
    case FractalFormula::TREE:
      render_tree(canvas, bounds, time, seed_offset, coloring, color_fn);
      break;
    case FractalFormula::NEWTON:
      render_newton(canvas, vp, time, seed_offset, coloring, color_fn);
      break;
    case FractalFormula::KOCH:
      render_koch(canvas, bounds, time, seed_offset, coloring, color_fn);
      break;
  }
}

}  // namespace esphome::elements
