#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "color.h"
#include "geometry.h"

namespace esphome::elements {

/// Clamps `v` into `[0, 1]`.
inline float sdf_clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

/// Cubic Hermite smooth interpolation from `0` at `edge0` to `1` at `edge1`
/// (supports inverted edges for descending ramps).
inline float sdf_smoothstep(float edge0, float edge1, float x) {
  float u = sdf_clamp01((x - edge0) / (edge1 - edge0));
  return u * u * (3.0f - 2.0f * u);
}

/// Clamps `v` into `[0, 1]` and converts to an 8-bit rounded channel byte.
inline uint8_t sdf_to_u8(float v) {
  return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

/// Converts signed distance `dist` (`<= 0` inside) to anti-aliased coverage
/// in `[0, 1]` over transition width `aa` (hard step when `aa <= 0`).
inline float sdf_aa_coverage(float dist, float aa) {
  return aa > 0.0f ? sdf_clamp01(0.5f - dist / aa)
                   : (dist <= 0.0f ? 1.0f : 0.0f);
}

/// Linearly interpolates between linear RGB colors `a` and `b` using `factor`
/// clamped to `[0, 1]`.
inline RgbF mix_rgb(RgbF a, RgbF b, float factor) {
  float k = sdf_clamp01(factor);
  return {
      a.r + (b.r - a.r) * k,
      a.g + (b.g - a.g) * k,
      a.b + (b.b - a.b) * k,
  };
}

/// Source-over composites straight-RGB `color` with opacity `alpha` onto
/// accumulated `(cr, cg, cb, ca)`.
inline void blend_over(float& cr, float& cg, float& cb, float& ca, RgbF color,
                       float alpha) {
  if (alpha <= 0.0f) return;
  alpha = std::min(alpha, 1.0f);
  float inv = 1.0f - alpha;
  cr = color.r * alpha + cr * inv;
  cg = color.g * alpha + cg * inv;
  cb = color.b * alpha + cb * inv;
  ca = alpha + ca * inv;
}

/// Signed distance from `(px, py)` to a circle centered at `(cx, cy)` with
/// radius `r` (`< 0` inside).
inline float sd_circle(float px, float py, float cx, float cy, float r) {
  float dx = px - cx;
  float dy = py - cy;
  return std::sqrt(dx * dx + dy * dy) - r;
}

/// Signed distance from `(px, py)` to an axis-aligned box centered at
/// `(cx, cy)` with half-extents `(hx, hy)`.
inline float sd_box(float px, float py, float cx, float cy, float hx,
                    float hy) {
  float dx = std::abs(px - cx) - hx;
  float dy = std::abs(py - cy) - hy;
  float ox = std::max(dx, 0.0f);
  float oy = std::max(dy, 0.0f);
  return std::sqrt(ox * ox + oy * oy) + std::min(std::max(dx, dy), 0.0f);
}

/// Signed distance to an axis-aligned box centered at `(cx, cy)` with
/// half-extents `(hx, hy)` and corner radius `r`.
inline float sd_rounded_box(float px, float py, float cx, float cy, float hx,
                            float hy, float r) {
  return sd_box(px, py, cx, cy, hx - r, hy - r) - r;
}

/// Squared Euclidean distance from `(px, py)` to the line segment from
/// `(ax, ay)` to `(bx, by)`.
inline float sd_segment_sq(float px, float py, float ax, float ay, float bx,
                           float by) {
  float pax = px - ax;
  float pay = py - ay;
  float bax = bx - ax;
  float bay = by - ay;
  float denom = bax * bax + bay * bay;
  float h = denom > 1e-6f
                ? std::clamp((pax * bax + pay * bay) / denom, 0.0f, 1.0f)
                : 0.0f;
  float dx = pax - bax * h;
  float dy = pay - bay * h;
  return dx * dx + dy * dy;
}

/// Unsigned Euclidean distance from `(px, py)` to the line segment from
/// `(ax, ay)` to `(bx, by)`.
inline float sd_segment(float px, float py, float ax, float ay, float bx,
                        float by) {
  return std::sqrt(sd_segment_sq(px, py, ax, ay, bx, by));
}

/// Precomputed tapered capsule for fast repeated SDF queries.
struct PreparedUnevenCapsule {
  float ax, ay, ra, rb;
  float bax, bay, l2, il2, rr, a2, k_sign;
  float min_x, max_x, min_y, max_y;
  bool degenerate;
};

/// Precomputes invariants and AABB for a tapered capsule connecting `(ax, ay,
/// ra)` and `(bx, by, rb)`.
inline PreparedUnevenCapsule prepare_uneven_capsule(float ax, float ay,
                                                    float bx, float by,
                                                    float ra, float rb) {
  PreparedUnevenCapsule cap{};
  cap.ax = ax;
  cap.ay = ay;
  cap.ra = ra;
  cap.rb = rb;
  cap.bax = bx - ax;
  cap.bay = by - ay;
  cap.l2 = cap.bax * cap.bax + cap.bay * cap.bay;
  cap.degenerate = cap.l2 < 1e-6f;
  if (!cap.degenerate) {
    cap.rr = ra - rb;
    cap.a2 = cap.l2 - cap.rr * cap.rr;
    cap.il2 = 1.0f / cap.l2;
    cap.k_sign = std::copysign(1.0f, cap.rr) * cap.rr * cap.rr;
  }
  cap.min_x = std::min(ax - ra, bx - rb);
  cap.max_x = std::max(ax + ra, bx + rb);
  cap.min_y = std::min(ay - ra, by - rb);
  cap.max_y = std::max(ay + ra, by + rb);
  return cap;
}

/// Evaluates signed distance to a `PreparedUnevenCapsule`.
inline float sd_prepared_uneven_capsule(float px, float py,
                                        const PreparedUnevenCapsule& cap) {
  const float pax = px - cap.ax;
  const float pay = py - cap.ay;
  if (cap.degenerate) {
    return std::sqrt(pax * pax + pay * pay) - std::max(cap.ra, cap.rb);
  }
  const float y = pax * cap.bax + pay * cap.bay;
  const float z = y - cap.l2;
  const float x_num = pax * cap.l2 - cap.bax * y;
  const float y_num = pay * cap.l2 - cap.bay * y;
  const float x2 = x_num * x_num + y_num * y_num;
  const float y2 = y * y * cap.l2;
  const float z2 = z * z * cap.l2;
  const float k = cap.k_sign * x2;
  if (std::copysign(1.0f, z) * cap.a2 * z2 > k) {
    return std::sqrt(x2 + z2) * cap.il2 - cap.rb;
  }
  if (std::copysign(1.0f, y) * cap.a2 * y2 < k) {
    return std::sqrt(x2 + y2) * cap.il2 - cap.ra;
  }
  return (std::sqrt(x2 * cap.a2 * cap.il2) + y * cap.rr) * cap.il2 - cap.ra;
}

/// Signed distance to a tapered capsule connecting disks `(ax, ay, ra)` and
/// `(bx, by, rb)` (falls back to the larger disk if endpoints coincide).
inline float sd_uneven_capsule(float px, float py, float ax, float ay, float bx,
                               float by, float ra, float rb) {
  return sd_prepared_uneven_capsule(
      px, py, prepare_uneven_capsule(ax, ay, bx, by, ra, rb));
}

/// Precomputed triangle for fast repeated SDF queries.
struct PreparedTriangle {
  Vec2 a, b, c;
  Vec2 e0, e1, e2;
  float inv_d0, inv_d1, inv_d2;
  float s;
  bool degenerate = false;
  float min_x, max_x, min_y, max_y;
};

/// Precomputes edge vectors, inverse squared edge lengths, winding sign, and
/// AABB for triangle `(a, b, c)`.
inline PreparedTriangle prepare_triangle(Vec2 a, Vec2 b, Vec2 c) {
  PreparedTriangle tri{};
  tri.a = a;
  tri.b = b;
  tri.c = c;
  tri.e0 = {b.x - a.x, b.y - a.y};
  tri.e1 = {c.x - b.x, c.y - b.y};
  tri.e2 = {a.x - c.x, a.y - c.y};
  auto dot2 = [](Vec2 u, Vec2 v) { return u.x * v.x + u.y * v.y; };
  const float d0 = dot2(tri.e0, tri.e0);
  const float d1 = dot2(tri.e1, tri.e1);
  const float d2 = dot2(tri.e2, tri.e2);
  tri.inv_d0 = d0 > 1e-6f ? 1.0f / d0 : 0.0f;
  tri.inv_d1 = d1 > 1e-6f ? 1.0f / d1 : 0.0f;
  tri.inv_d2 = d2 > 1e-6f ? 1.0f / d2 : 0.0f;
  const float area2 = tri.e0.x * tri.e2.y - tri.e0.y * tri.e2.x;
  tri.degenerate = std::abs(area2) < 1e-6f;
  tri.s = std::copysign(1.0f, area2);
  tri.min_x = std::min({a.x, b.x, c.x});
  tri.max_x = std::max({a.x, b.x, c.x});
  tri.min_y = std::min({a.y, b.y, c.y});
  tri.max_y = std::max({a.y, b.y, c.y});
  return tri;
}

/// Evaluates exact signed distance from `(px, py)` to a `PreparedTriangle`.
inline float sd_prepared_triangle(float px, float py,
                                  const PreparedTriangle& tri) {
  const Vec2 v0{px - tri.a.x, py - tri.a.y};
  const Vec2 v1{px - tri.b.x, py - tri.b.y};
  const Vec2 v2{px - tri.c.x, py - tri.c.y};
  auto dot2 = [](Vec2 u, Vec2 v) { return u.x * v.x + u.y * v.y; };
  const float t0 = std::clamp(dot2(v0, tri.e0) * tri.inv_d0, 0.0f, 1.0f);
  const float t1 = std::clamp(dot2(v1, tri.e1) * tri.inv_d1, 0.0f, 1.0f);
  const float t2 = std::clamp(dot2(v2, tri.e2) * tri.inv_d2, 0.0f, 1.0f);
  const Vec2 pq0{v0.x - tri.e0.x * t0, v0.y - tri.e0.y * t0};
  const Vec2 pq1{v1.x - tri.e1.x * t1, v1.y - tri.e1.y * t1};
  const Vec2 pq2{v2.x - tri.e2.x * t2, v2.y - tri.e2.y * t2};
  const float dx = std::min({dot2(pq0, pq0), dot2(pq1, pq1), dot2(pq2, pq2)});
  if (tri.degenerate) return std::sqrt(dx);
  const float dy = std::min({tri.s * (v0.x * tri.e0.y - v0.y * tri.e0.x),
                             tri.s * (v1.x * tri.e1.y - v1.y * tri.e1.x),
                             tri.s * (v2.x * tri.e2.y - v2.y * tri.e2.x)});
  return -std::sqrt(dx) * std::copysign(1.0f, dy);
}

/// Exact signed distance from `(px, py)` to triangle `(a, b, c)`
/// independent of vertex winding order.
inline float sd_triangle(float px, float py, Vec2 a, Vec2 b, Vec2 c) {
  return sd_prepared_triangle(px, py, prepare_triangle(a, b, c));
}

/// Precomputed closed simple polygon (up to 12 vertices) for fast SDF queries.
struct PreparedPolygon {
  static constexpr int kMaxVerts = 12;
  int count = 0;
  Vec2 verts[kMaxVerts]{};
  float ex[kMaxVerts]{};
  float ey[kMaxVerts]{};
  float inv_denom[kMaxVerts]{};
  float inv_dy[kMaxVerts]{};
  float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
};

/// Precomputes edge deltas, inverse lengths, and AABB for a polygon of `count`
/// vertices (clamped to `PreparedPolygon::kMaxVerts`).
inline PreparedPolygon prepare_polygon(const Vec2* verts, int count) {
  PreparedPolygon poly{};
  if (verts == nullptr || count <= 0) return poly;
  poly.count = std::min(count, PreparedPolygon::kMaxVerts);
  poly.min_x = poly.max_x = verts[0].x;
  poly.min_y = poly.max_y = verts[0].y;
  for (int i = 0, j = poly.count - 1; i < poly.count; j = i++) {
    poly.verts[i] = verts[i];
    poly.min_x = std::min(poly.min_x, verts[i].x);
    poly.max_x = std::max(poly.max_x, verts[i].x);
    poly.min_y = std::min(poly.min_y, verts[i].y);
    poly.max_y = std::max(poly.max_y, verts[i].y);
    const float ex = verts[j].x - verts[i].x;
    const float ey = verts[j].y - verts[i].y;
    poly.ex[i] = ex;
    poly.ey[i] = ey;
    const float denom = ex * ex + ey * ey;
    poly.inv_denom[i] = denom > 1e-6f ? (1.0f / denom) : 0.0f;
    poly.inv_dy[i] = std::abs(ey) > 1e-9f ? (1.0f / ey) : 0.0f;
  }
  return poly;
}

/// Evaluates signed distance from `(px, py)` to a `PreparedPolygon`.
inline float sd_prepared_polygon(float px, float py,
                                 const PreparedPolygon& poly) {
  float min_d2 = 1e9f;
  bool inside = false;
  for (int i = 0, j = poly.count - 1; i < poly.count; j = i++) {
    const float xi = poly.verts[i].x;
    const float yi = poly.verts[i].y;
    const float yj = poly.verts[j].y;
    const float ex = poly.ex[i];
    const float ey = poly.ey[i];
    const float wx = px - xi;
    const float wy = py - yi;
    const float proj =
        std::clamp((wx * ex + wy * ey) * poly.inv_denom[i], 0.0f, 1.0f);
    const float bx = wx - ex * proj;
    const float by = wy - ey * proj;
    min_d2 = std::min(min_d2, bx * bx + by * by);
    if ((yi > py) != (yj > py) && px < ex * (py - yi) * poly.inv_dy[i] + xi) {
      inside = !inside;
    }
  }
  const float d = std::sqrt(min_d2);
  return inside ? -d : d;
}

/// Signed distance from `(px, py)` to a closed simple polygon of `count`
/// vertices via edge distance and even-odd ray casting.
inline float sd_polygon(float px, float py, const Vec2* verts, int count) {
  if (count <= PreparedPolygon::kMaxVerts) {
    return sd_prepared_polygon(px, py, prepare_polygon(verts, count));
  }
  float min_d2 = 1e9f;
  bool inside = false;
  for (int i = 0, j = count - 1; i < count; j = i++) {
    float xi = verts[i].x;
    float yi = verts[i].y;
    float xj = verts[j].x;
    float yj = verts[j].y;
    float ex = xj - xi;
    float ey = yj - yi;
    float wx = px - xi;
    float wy = py - yi;
    float denom = ex * ex + ey * ey;
    float proj = denom > 1e-6f
                     ? std::clamp((wx * ex + wy * ey) / denom, 0.0f, 1.0f)
                     : 0.0f;
    float bx = wx - ex * proj;
    float by = wy - ey * proj;
    min_d2 = std::min(min_d2, bx * bx + by * by);
    if ((yi > py) != (yj > py) && px < (xj - xi) * (py - yi) / (yj - yi) + xi) {
      inside = !inside;
    }
  }
  float d = std::sqrt(min_d2);
  return inside ? -d : d;
}

/// CSG signed distance (`max(outer, -inner)`) to a circle of radius `r` at
/// `(cx, cy)` using precomputed `(cos_t, sin_t)` rotation and a circular
/// cutout of radius `cut_r` at local offset `(cut_dx, cut_dy)`.
inline float sd_crescent_trig(float px, float py, float cx, float cy, float r,
                              float cut_dx, float cut_dy, float cut_r,
                              float cos_t, float sin_t) {
  const float lx = px - cx;
  const float ly = py - cy;
  float rx = lx;
  float ry = ly;
  if (sin_t != 0.0f || cos_t != 1.0f) {
    rx = lx * cos_t + ly * sin_t;
    ry = -lx * sin_t + ly * cos_t;
  }
  const float outer = sd_circle(rx, ry, 0.0f, 0.0f, r);
  const float inner = sd_circle(rx, ry, cut_dx, cut_dy, cut_r);
  return std::max(outer, -inner);
}

/// CSG signed distance (`max(outer, -inner)`) to a circle of radius `r` at
/// `(cx, cy)` rotated by `tilt_rad` with a circular cutout of radius `cut_r` at
/// local offset `(cut_dx, cut_dy)`.
inline float sd_crescent(float px, float py, float cx, float cy, float r,
                         float cut_dx, float cut_dy, float cut_r,
                         float tilt_rad) {
  const float cos_t = tilt_rad == 0.0f ? 1.0f : std::cos(tilt_rad);
  const float sin_t = tilt_rad == 0.0f ? 0.0f : std::sin(tilt_rad);
  return sd_crescent_trig(px, py, cx, cy, r, cut_dx, cut_dy, cut_r, cos_t,
                          sin_t);
}

/// Signed distance to a 45-degree rotated square (diamond) centered at
/// `(cx, cy)` with vertex half-diagonal `r`.
inline float sd_diamond(float px, float py, float cx, float cy, float r) {
  constexpr float kInvSqrt2 = 0.70710678f;
  float dx = std::abs(px - cx);
  float dy = std::abs(py - cy);
  return (dx + dy - r) * kInvSqrt2;
}

/// Precomputed stroked single-cycle polyline sine wave for fast repeated
/// queries.
struct PreparedSineWave {
  static constexpr int kSamples = 14;
  float x0 = 0.0f;
  float inv_span = 1.0f;
  float half_width = 0.0f;
  bool taper_end = true;
  float px[kSamples + 1]{};
  float py[kSamples + 1]{};
  float dx[kSamples]{};
  float dy[kSamples]{};
  float inv_len_sq[kSamples]{};
  float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
};

/// Precomputes polyline vertices, segment inverse lengths, and AABB for a
/// stroked sine wave across `[x0, x1]`.
inline PreparedSineWave prepare_sine_wave(float x0, float x1, float y_mid,
                                          float amp, float phase,
                                          float half_width,
                                          bool taper_end = true) {
  constexpr float kCosStep = 0.90096887f;  // cos(2*pi/14)
  constexpr float kSinStep = 0.43388374f;  // sin(2*pi/14)
  PreparedSineWave wave{};
  const float span = std::max(0.001f, x1 - x0);
  const float dx_step = span / static_cast<float>(PreparedSineWave::kSamples);
  wave.x0 = x0;
  wave.inv_span = 1.0f / span;
  wave.half_width = half_width;
  wave.taper_end = taper_end;

  float s = std::sin(phase);
  float c = std::cos(phase);
  wave.px[0] = x0;
  wave.py[0] = y_mid + amp * s;
  float min_y = wave.py[0];
  float max_y = wave.py[0];
  for (int i = 1; i <= PreparedSineWave::kSamples; ++i) {
    const float s_next = s * kCosStep + c * kSinStep;
    const float c_next = c * kCosStep - s * kSinStep;
    s = s_next;
    c = c_next;
    const float nx = x0 + dx_step * static_cast<float>(i);
    const float ny = y_mid + amp * s;
    wave.px[i] = nx;
    wave.py[i] = ny;
    min_y = std::min(min_y, ny);
    max_y = std::max(max_y, ny);
    const int seg = i - 1;
    const float bx = nx - wave.px[seg];
    const float by = ny - wave.py[seg];
    wave.dx[seg] = bx;
    wave.dy[seg] = by;
    const float denom = bx * bx + by * by;
    wave.inv_len_sq[seg] = denom > 1e-6f ? (1.0f / denom) : 0.0f;
  }
  wave.min_x = x0 - half_width;
  wave.max_x = x0 + span + half_width;
  wave.min_y = min_y - half_width;
  wave.max_y = max_y + half_width;
  return wave;
}

/// Evaluates signed distance from `(px, py)` to a `PreparedSineWave`.
inline float sd_prepared_sine_wave(float px, float py,
                                   const PreparedSineWave& wave) {
  float best_sq = 1e18f;
  for (int i = 0; i < PreparedSineWave::kSamples; ++i) {
    const float pax = px - wave.px[i];
    const float pay = py - wave.py[i];
    const float bax = wave.dx[i];
    const float bay = wave.dy[i];
    const float h =
        std::clamp((pax * bax + pay * bay) * wave.inv_len_sq[i], 0.0f, 1.0f);
    const float rx = pax - bax * h;
    const float ry = pay - bay * h;
    best_sq = std::min(best_sq, rx * rx + ry * ry);
  }
  const float u_px = sdf_clamp01((px - wave.x0) * wave.inv_span);
  const float end_taper =
      wave.taper_end ? sdf_smoothstep(1.0f, 0.82f, u_px) : 1.0f;
  const float taper = sdf_smoothstep(0.0f, 0.18f, u_px) * end_taper;
  const float w = wave.half_width * (0.35f + 0.65f * taper);
  return std::sqrt(best_sq) - w;
}

/// Approximate signed distance to a stroked single-cycle polyline sine wave
/// across `[x0, x1]` centered at `y_mid` with amplitude `amp`, phase `phase`,
/// and `half_width` (tapered at the start and optionally at the end via
/// `taper_end`).
inline float sd_sine_wave(float px, float py, float x0, float x1, float y_mid,
                          float amp, float phase, float half_width,
                          bool taper_end = true) {
  return sd_prepared_sine_wave(
      px, py,
      prepare_sine_wave(x0, x1, y_mid, amp, phase, half_width, taper_end));
}

/// Precomputed circular arc for fast repeated SDF queries.
struct PreparedArc {
  float cx, cy, r, half_width;
  float cm, sm, ch, sh;
  bool is_full;
  bool has_sector;
  float min_x, max_x, min_y, max_y;
};

/// Precomputes trig values and AABB for a stroked circular arc spanning `[a0,
/// a1]` radians.
inline PreparedArc prepare_arc(float cx, float cy, float r, float a0, float a1,
                               float half_width) {
  PreparedArc arc{};
  arc.cx = cx;
  arc.cy = cy;
  arc.r = r;
  arc.half_width = half_width;
  const float half = 0.5f * (a1 - a0);
  arc.is_full = half >= std::numbers::pi_v<float>;
  arc.has_sector = half > 0.0f;
  if (!arc.is_full) {
    const float mid = 0.5f * (a0 + a1);
    arc.cm = std::cos(mid);
    arc.sm = std::sin(mid);
    arc.ch = std::cos(half);
    arc.sh = std::sin(half);
  }
  const float reach = r + half_width;
  arc.min_x = cx - reach;
  arc.max_x = cx + reach;
  arc.min_y = cy - reach;
  arc.max_y = cy + reach;
  return arc;
}

/// Evaluates signed distance from `(px, py)` to a `PreparedArc`.
inline float sd_prepared_arc(float px, float py, const PreparedArc& arc) {
  const float dx = px - arc.cx;
  const float dy = py - arc.cy;
  if (arc.is_full) {
    return std::abs(std::sqrt(dx * dx + dy * dy) - arc.r) - arc.half_width;
  }
  const float rx = dx * arc.cm + dy * arc.sm;
  const float ry = std::abs(-dx * arc.sm + dy * arc.cm);
  if (arc.has_sector && ry * arc.ch <= rx * arc.sh) {
    return std::abs(std::sqrt(rx * rx + ry * ry) - arc.r) - arc.half_width;
  }
  const float ex = rx - arc.r * arc.ch;
  const float ey = ry - arc.r * arc.sh;
  return std::sqrt(ex * ex + ey * ey) - arc.half_width;
}

/// Signed distance to a stroked circular arc of radius `r` and `half_width`
/// centered at `(cx, cy)` spanning `[a0, a1]` radians (`a1 >= a0`) with round
/// end caps.
inline float sd_arc(float px, float py, float cx, float cy, float r, float a0,
                    float a1, float half_width) {
  return sd_prepared_arc(px, py, prepare_arc(cx, cy, r, a0, a1, half_width));
}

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

/// Polynomial smooth minimum of two signed distances (blend radius `k`).
inline float sdf_smin(float a, float b, float k) {
  const float m = std::min(a, b);
  if (k <= 0.0f) return m;
  const float h = k - std::abs(a - b);
  if (h <= 0.0f) return m;
  return m - h * h * (0.25f / k);
}

/// Polynomial smooth maximum of two signed distances (blend radius `k`).
inline float sdf_smax(float a, float b, float k) {
  if (k <= 0.0f) return std::max(a, b);
  return -sdf_smin(-a, -b, k);
}

/// Signed distance to a regular `sides`-gon with inradius (apothem) `r`,
/// oriented with a flat horizontal edge at `y = r`.
inline float sd_regular_polygon(float px, float py, float r, int sides) {
  if (sides < 3) return sd_circle(px, py, 0.0f, 0.0f, r);
  if (sides == 4) return sd_box(px, py, 0.0f, 0.0f, r, r);
  if (sides == 3) {
    constexpr float kSqrt3 = 1.73205081f;
    float x = std::abs(px);
    float y = -py;
    if (x + kSqrt3 * y > 0.0f) {
      const float nx = 0.5f * x - 0.5f * kSqrt3 * y;
      const float ny = -0.5f * kSqrt3 * x - 0.5f * y;
      x = nx;
      y = ny;
    }
    const float half_base = r * kSqrt3;
    const float dx = x - std::clamp(x, -half_base, half_base);
    const float dy = -r - y;
    return (dy > 0.0f) ? std::sqrt(dx * dx + dy * dy) : dy;
  }
  if (sides == 6) {
    constexpr float kHalfSqrt3 = 0.86602540f;
    constexpr float kInvSqrt3 = 0.57735027f;
    float x = std::abs(px);
    float y = std::abs(py);
    const float dot = -kHalfSqrt3 * x + 0.5f * y;
    if (dot < 0.0f) {
      x += kHalfSqrt3 * 2.0f * dot;
      y -= dot;
    }
    x = std::abs(x);
    const float dx = x - std::min(x, r * kInvSqrt3);
    const float dy = y - r;
    if (dx <= 0.0f) return dy;
    const float cy = std::max(dy, 0.0f);
    return std::sqrt(dx * dx + cy * cy);
  }
  const float an = std::numbers::pi_v<float> / static_cast<float>(sides);
  const float en = 2.0f * an;
  float angle = std::atan2(px, py);
  angle -= en * std::floor((angle + an) / en);
  const float len = std::sqrt(px * px + py * py);
  const float lx = len * std::cos(angle);
  const float ly = std::abs(len * std::sin(angle));
  const float dx = lx - r;
  const float dy = std::max(ly - r * std::tan(an), 0.0f);
  return (dx > 0.0f) ? std::sqrt(dx * dx + dy * dy) : dx;
}

/// Signed distance to a symmetric star with `points` outer tips at radius `r`
/// (first tip pointing up along -y) and inner valleys at `r * inner_ratio`.
inline float sd_star_polygon(float px, float py, float r, int points,
                             float inner_ratio) {
  if (points < 3) return sd_circle(px, py, 0.0f, 0.0f, r);
  const float ratio = std::clamp(inner_ratio, 0.05f, 1.0f);
  if (points == 5) {
    constexpr float kCos36 = 0.80901699f;
    constexpr float kSin36 = 0.58778525f;
    float x = std::abs(px);
    float y = -py;
    const float dot1 = x * kCos36 - y * kSin36;
    if (dot1 > 0.0f) {
      x -= 2.0f * dot1 * kCos36;
      y += 2.0f * dot1 * kSin36;
    }
    const float dot2 = -x * kCos36 - y * kSin36;
    if (dot2 > 0.0f) {
      x += 2.0f * dot2 * kCos36;
      y += 2.0f * dot2 * kSin36;
    }
    x = std::abs(x);
    const float bx = r * ratio * kSin36;
    const float by = r * ratio * kCos36;
    const float d = sd_segment(x, y, 0.0f, r, bx, by);
    const float cross = (by - r) * x - bx * (y - r);
    return (cross > 0.0f) ? -d : d;
  }
  const float an = std::numbers::pi_v<float> / static_cast<float>(points);
  const float en = 2.0f * an;
  float angle = std::atan2(px, -py);
  angle -= en * std::floor((angle + an) / en);
  angle = std::abs(angle);
  const float len = std::sqrt(px * px + py * py);
  const float lx = len * std::cos(angle);
  const float ly = len * std::sin(angle);
  const float bx = r * ratio * std::cos(an);
  const float by = r * ratio * std::sin(an);
  const float d = sd_segment(lx, ly, r, 0.0f, bx, by);
  const float cross = (bx - r) * ly - by * (lx - r);
  return (cross > 0.0f) ? -d : d;
}

}  // namespace esphome::elements
