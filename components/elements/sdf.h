#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace esphome::elements {

/// 2D floating-point point/vector for signed-distance evaluation.
struct Vec2 {
  float x;
  float y;
};

/// Normalized linear RGB color in [0, 1] per channel.
struct RgbF {
  float r;
  float g;
  float b;
};

/// Clamps `v` into `[0, 1]`.
inline float sdf_clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

/// Cubic Hermite smooth interpolation from `0` at `edge0` to `1` at `edge1`
/// (supports inverted edges for descending ramps).
inline float sdf_smoothstep(float edge0, float edge1, float x) {
  float u = sdf_clamp01((x - edge0) / (edge1 - edge0));
  return u * u * (3.0f - 2.0f * u);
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

/// Signed distance to a tapered capsule connecting disks `(ax, ay, ra)` and
/// `(bx, by, rb)` (falls back to the larger disk if endpoints coincide).
inline float sd_uneven_capsule(float px, float py, float ax, float ay, float bx,
                               float by, float ra, float rb) {
  float pax = px - ax;
  float pay = py - ay;
  float bax = bx - ax;
  float bay = by - ay;
  float l2 = bax * bax + bay * bay;
  if (l2 < 1e-6f) {
    return std::sqrt(pax * pax + pay * pay) - std::max(ra, rb);
  }
  float rr = ra - rb;
  float a2 = l2 - rr * rr;
  float il2 = 1.0f / l2;
  float y = pax * bax + pay * bay;
  float z = y - l2;
  float x_num = pax * l2 - bax * y;
  float y_num = pay * l2 - bay * y;
  float x2 = x_num * x_num + y_num * y_num;
  float y2 = y * y * l2;
  float z2 = z * z * l2;
  float k = std::copysign(1.0f, rr) * rr * rr * x2;
  if (std::copysign(1.0f, z) * a2 * z2 > k) {
    return std::sqrt(x2 + z2) * il2 - rb;
  }
  if (std::copysign(1.0f, y) * a2 * y2 < k) {
    return std::sqrt(x2 + y2) * il2 - ra;
  }
  return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - ra;
}

/// Exact signed distance from `(px, py)` to triangle `(a, b, c)`
/// independent of vertex winding order.
inline float sd_triangle(float px, float py, Vec2 a, Vec2 b, Vec2 c) {
  Vec2 e0{b.x - a.x, b.y - a.y};
  Vec2 e1{c.x - b.x, c.y - b.y};
  Vec2 e2{a.x - c.x, a.y - c.y};
  Vec2 v0{px - a.x, py - a.y};
  Vec2 v1{px - b.x, py - b.y};
  Vec2 v2{px - c.x, py - c.y};
  auto dot2 = [](Vec2 u, Vec2 v) { return u.x * v.x + u.y * v.y; };
  float t0 = std::clamp(dot2(v0, e0) / dot2(e0, e0), 0.0f, 1.0f);
  float t1 = std::clamp(dot2(v1, e1) / dot2(e1, e1), 0.0f, 1.0f);
  float t2 = std::clamp(dot2(v2, e2) / dot2(e2, e2), 0.0f, 1.0f);
  Vec2 pq0{v0.x - e0.x * t0, v0.y - e0.y * t0};
  Vec2 pq1{v1.x - e1.x * t1, v1.y - e1.y * t1};
  Vec2 pq2{v2.x - e2.x * t2, v2.y - e2.y * t2};
  float s = std::copysign(1.0f, e0.x * e2.y - e0.y * e2.x);
  float dx = std::min({dot2(pq0, pq0), dot2(pq1, pq1), dot2(pq2, pq2)});
  float dy = std::min({s * (v0.x * e0.y - v0.y * e0.x),
                       s * (v1.x * e1.y - v1.y * e1.x),
                       s * (v2.x * e2.y - v2.y * e2.x)});
  return -std::sqrt(dx) * std::copysign(1.0f, dy);
}

/// Signed distance from `(px, py)` to a closed simple polygon of `count`
/// vertices via edge distance and even-odd ray casting.
inline float sd_polygon(float px, float py, const Vec2* verts, int count) {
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
/// `(cx, cy)` rotated by `tilt_rad` with a circular cutout of radius `cut_r` at
/// local offset `(cut_dx, cut_dy)`.
inline float sd_crescent(float px, float py, float cx, float cy, float r,
                         float cut_dx, float cut_dy, float cut_r,
                         float tilt_rad) {
  float lx = px - cx;
  float ly = py - cy;
  float c = std::cos(tilt_rad);
  float s = std::sin(tilt_rad);
  float rx = lx * c + ly * s;
  float ry = -lx * s + ly * c;
  float outer = sd_circle(rx, ry, 0.0f, 0.0f, r);
  float inner = sd_circle(rx, ry, cut_dx, cut_dy, cut_r);
  return std::max(outer, -inner);
}

/// Signed distance to a 45-degree rotated square (diamond) centered at
/// `(cx, cy)` with vertex half-diagonal `r`.
inline float sd_diamond(float px, float py, float cx, float cy, float r) {
  constexpr float kInvSqrt2 = 0.70710678f;
  float dx = std::abs(px - cx);
  float dy = std::abs(py - cy);
  return (dx + dy - r) * kInvSqrt2;
}

/// Approximate signed distance to a stroked single-cycle polyline sine wave
/// across `[x0, x1]` centered at `y_mid` with amplitude `amp`, phase `phase`,
/// and `half_width` (tapered at the start and optionally at the end via
/// `taper_end`).
inline float sd_sine_wave(float px, float py, float x0, float x1, float y_mid,
                          float amp, float phase, float half_width,
                          bool taper_end = true) {
  constexpr int kSamples = 14;
  constexpr float kCosStep = 0.90096887f;  // cos(2*pi/14)
  constexpr float kSinStep = 0.43388374f;  // sin(2*pi/14)
  float span = std::max(0.001f, x1 - x0);
  float dx_step = span / static_cast<float>(kSamples);
  float best_sq = 1e18f;
  float s = std::sin(phase);
  float c = std::cos(phase);
  float prev_x = x0;
  float prev_y = y_mid + amp * s;
  for (int i = 1; i <= kSamples; ++i) {
    float s_next = s * kCosStep + c * kSinStep;
    float c_next = c * kCosStep - s * kSinStep;
    s = s_next;
    c = c_next;
    float nx = x0 + dx_step * static_cast<float>(i);
    float ny = y_mid + amp * s;
    best_sq = std::min(best_sq, sd_segment_sq(px, py, prev_x, prev_y, nx, ny));
    prev_x = nx;
    prev_y = ny;
  }
  float u_px = sdf_clamp01((px - x0) / span);
  float end_taper = taper_end ? sdf_smoothstep(1.0f, 0.82f, u_px) : 1.0f;
  float taper = sdf_smoothstep(0.0f, 0.18f, u_px) * end_taper;
  float w = half_width * (0.35f + 0.65f * taper);
  return std::sqrt(best_sq) - w;
}

/// Signed distance to a stroked circular arc of radius `r` and `half_width`
/// centered at `(cx, cy)` spanning `[a0, a1]` radians (`a1 >= a0`) with round
/// end caps.
inline float sd_arc(float px, float py, float cx, float cy, float r, float a0,
                    float a1, float half_width) {
  float dx = px - cx;
  float dy = py - cy;
  float half = 0.5f * (a1 - a0);
  if (half >= std::numbers::pi_v<float>) {
    return std::abs(std::sqrt(dx * dx + dy * dy) - r) - half_width;
  }
  float mid = 0.5f * (a0 + a1);
  float cm = std::cos(mid);
  float sm = std::sin(mid);
  float rx = dx * cm + dy * sm;
  float ry = std::abs(-dx * sm + dy * cm);
  float ch = std::cos(half);
  float sh = std::sin(half);
  if (half > 0.0f && ry * ch <= rx * sh) {
    return std::abs(std::sqrt(rx * rx + ry * ry) - r) - half_width;
  }
  float ex = rx - r * ch;
  float ey = ry - r * sh;
  return std::sqrt(ex * ex + ey * ey) - half_width;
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
