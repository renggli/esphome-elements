#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "geometry.h"

namespace esphome::elements {

/// Clamps `v` into `[0, 1]`.
inline float sdf_clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

/// Cubic Hermite smooth interpolation from `0` at `edge0` to `1` at `edge1`
/// (supports inverted edges for descending ramps).
inline float sdf_smoothstep(float edge0, float edge1, float x) {
  if (!std::isfinite(x) || !std::isfinite(edge0) || !std::isfinite(edge1)) {
    return 0.0f;
  }
  const float span = edge1 - edge0;
  if (!std::isfinite(span) || span == 0.0f) {
    return x < edge0 ? 0.0f : 1.0f;
  }
  float u = sdf_clamp01((x - edge0) / span);
  return u * u * (3.0f - 2.0f * u);
}

/// Converts signed distance `dist` (`<= 0` inside) to anti-aliased coverage
/// in `[0, 1]` over transition width `aa` (hard step when `aa <= 0`).
inline float sdf_aa_coverage(float dist, float aa) {
  return aa > 0.0f ? sdf_clamp01(0.5f - dist / aa)
                   : (dist <= 0.0f ? 1.0f : 0.0f);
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
  ra = std::max(0.0f, ra);
  rb = std::max(0.0f, rb);
  PreparedUnevenCapsule cap{};
  cap.ax = ax;
  cap.ay = ay;
  cap.ra = ra;
  cap.rb = rb;
  cap.bax = bx - ax;
  cap.bay = by - ay;
  cap.l2 = cap.bax * cap.bax + cap.bay * cap.bay;
  cap.rr = ra - rb;
  cap.a2 = cap.l2 - cap.rr * cap.rr;
  cap.degenerate = cap.l2 < 1e-6f || cap.a2 <= 0.0f;
  if (cap.degenerate) {
    if (rb > ra) {
      cap.ax = bx;
      cap.ay = by;
      cap.ra = rb;
    } else {
      cap.rb = ra;
    }
    cap.min_x = cap.ax - cap.ra;
    cap.max_x = cap.ax + cap.ra;
    cap.min_y = cap.ay - cap.ra;
    cap.max_y = cap.ay + cap.ra;
    return cap;
  }
  cap.il2 = 1.0f / cap.l2;
  cap.k_sign = std::copysign(1.0f, cap.rr) * cap.rr * cap.rr;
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
  if (verts == nullptr || count <= 0) return 1e9f;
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

/// Polynomial smooth minimum of two signed distances (blend radius `k`).
inline float sdf_smin(float a, float b, float k) {
  const float m = std::min(a, b);
  if (k <= 0.0f) return m;
  const float h = k - std::abs(a - b);
  if (h <= 0.0f) return m;
  return m - h * h * (0.25f / k);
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
