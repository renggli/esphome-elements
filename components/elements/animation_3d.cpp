#include "animation_3d.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "fast_math.h"

namespace esphome::elements {

// ---------------------------------------------------------------------------
// SolidAnimationElement
// ---------------------------------------------------------------------------

void SolidAnimationElement::on_hide() {
  scratch_.reset();
  Element::on_hide();
}

void SolidAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                 float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty() || points_ == nullptr || num_points_ == 0) {
    return;
  }
  const int width = vp.width, height = vp.height;

  const float ax = std::fmod(time * TWO_PI_F * 0.397f, TWO_PI_F);
  const float ay = std::fmod(time * TWO_PI_F, TWO_PI_F);
  const float cx_r = std::cos(ax), sx_r = std::sin(ax);
  const float cy_r = std::cos(ay), sy_r = std::sin(ay);
  const float scale = std::min(width, height) * 0.42f;
  const float ox = (width - 1) * 0.5f, oy = (height - 1) * 0.5f;
  const float fcx = bounds.x + 0.5f * bounds.w;
  const float fcy = bounds.y + 0.5f * bounds.h;
  const float min_fx = bounds.w >= 1.0f ? bounds.x + 0.5f : fcx;
  const float max_fx = bounds.w >= 1.0f ? bounds.x2() - 0.5f : fcx;
  const float min_fy = bounds.h >= 1.0f ? bounds.y + 0.5f : fcy;
  const float max_fy = bounds.h >= 1.0f ? bounds.y2() - 0.5f : fcy;

  SolidScratch local_scratch;
  SolidScratch* scratch_ptr = &local_scratch;
  if (!ctx.read_only) {
    if (!scratch_) {
      scratch_ =
          std::unique_ptr<SolidScratch>(new (std::nothrow) SolidScratch());
      if (!scratch_) return;
    }
    scratch_ptr = scratch_.get();
  }
  SolidScratch& scratch = *scratch_ptr;
  auto& rz = scratch.rz;
  auto& fx = scratch.fx;
  auto& fy = scratch.fy;
  auto& px = scratch.px;
  auto& py = scratch.py;
  auto& pz = scratch.pz;
  if (px.size() < num_points_) {
    if (!px.resize(num_points_) || !py.resize(num_points_) ||
        !pz.resize(num_points_) || !rz.resize(num_points_) ||
        !fx.resize(num_points_) || !fy.resize(num_points_)) {
      return;
    }
  }

  int min_py = height - 1;
  int max_py = 0;

  // Transform and project points.
  for (size_t i = 0; i < num_points_; i++) {
    const Vec3& vert = points_[i];
    const float y1 = vert.y * cx_r - vert.z * sx_r;
    const float z1 = vert.y * sx_r + vert.z * cx_r;
    const float x2 = vert.x * cy_r + z1 * sy_r;
    rz[i] = -vert.x * sy_r + z1 * cy_r;
    fx[i] = std::clamp(fcx + x2 * scale, min_fx, max_fx);
    fy[i] = std::clamp(fcy - y1 * scale, min_fy, max_fy);
    px[i] =
        std::clamp(static_cast<int>(std::round(ox + x2 * scale)), 0, width - 1);
    py[i] = std::clamp(static_cast<int>(std::round(oy - y1 * scale)), 0,
                       height - 1);
    const float z_norm = std::clamp((rz[i] + 1.5f) / 3.0f, 0.0f, 1.0f);
    pz[i] = static_cast<uint16_t>(z_norm * 65535.0f);

    min_py = std::min(min_py, py[i]);
    max_py = std::max(max_py, py[i]);
  }

  if (mode_ == SolidMode::WIRE || faces_ == nullptr || num_faces_ == 0 ||
      normals_ == nullptr) {
    if (edges_ == nullptr || num_edges_ == 0) {
      return;
    }
    auto clip = canvas.push_clip(bounds);
    if (clip.is_empty()) return;
    // Draw background lines first
    for (size_t i = 0; i < num_edges_; i++) {
      const Edge& edge = edges_[i];
      if (edge.a >= num_points_ || edge.b >= num_points_) {
        continue;
      }
      const float depth = ((rz[edge.a] + rz[edge.b]) * 0.5f + 1.0f) * 0.5f;
      if (depth < 0.5f) {
        canvas.stroke_line(Vec2{fx[edge.a], fy[edge.a]},
                           Vec2{fx[edge.b], fy[edge.b]}, Stroke(1.0f),
                           get_color_(std::clamp(depth, 0.0f, 1.0f)));
      }
    }
    // Draw foreground lines on top
    for (size_t i = 0; i < num_edges_; i++) {
      const Edge& edge = edges_[i];
      if (edge.a >= num_points_ || edge.b >= num_points_) {
        continue;
      }
      const float depth = ((rz[edge.a] + rz[edge.b]) * 0.5f + 1.0f) * 0.5f;
      if (depth >= 0.5f) {
        canvas.stroke_line(Vec2{fx[edge.a], fy[edge.a]},
                           Vec2{fx[edge.b], fy[edge.b]}, Stroke(1.0f),
                           get_color_(std::clamp(depth, 0.0f, 1.0f)));
      }
    }
    return;
  }

  auto& depth_buffer = scratch.depth_buffer;
  const size_t buffer_size =
      static_cast<size_t>(width) * static_cast<size_t>(height);
  if (depth_buffer.size() != buffer_size) {
    if (!depth_buffer.resize(buffer_size)) {
      return;
    }
    depth_buffer.zero();
  }

  auto& edge_front = scratch.edge_front;
  if (edges_ != nullptr && num_edges_ > 0) {
    if (edge_front.size() < num_edges_ && !edge_front.resize(num_edges_)) {
      return;
    }
    std::fill_n(edge_front.data(), num_edges_, 0);
  }

  auto& edge_intensity = scratch.edge_intensity;
  if (mode_ == SolidMode::SOLID && edges_ != nullptr && num_edges_ > 0) {
    if (edge_intensity.size() < num_edges_ &&
        !edge_intensity.resize(num_edges_)) {
      return;
    }
    std::fill_n(edge_intensity.data(), num_edges_, 0.0f);
  }

  constexpr float LX = -0.577350269f;
  constexpr float LY = 0.577350269f;
  constexpr float LZ = 0.577350269f;

  for (size_t i = 0; i < num_faces_; i++) {
    const Vec3& normal = normals_[i];
    const float nz1 = normal.y * sx_r + normal.z * cx_r;
    const float nz2 = -normal.x * sy_r + nz1 * cy_r;

    if (nz2 <= 0.0f) {
      continue;
    }

    const Face& face = faces_[i];
    if (face.a >= num_points_ || face.b >= num_points_ ||
        face.c >= num_points_) {
      continue;
    }

    float face_intensity = 0.0f;
    if (mode_ == SolidMode::HIDDEN) {
      rasterize_triangle_(canvas, depth_buffer.data(), vp, px[face.a],
                          py[face.a], pz[face.a], px[face.b], py[face.b],
                          pz[face.b], px[face.c], py[face.c], pz[face.c], false,
                          Color{});
    } else if (mode_ == SolidMode::SOLID) {
      const float ny1 = normal.y * cx_r - normal.z * sx_r;
      const float nx2 = normal.x * cy_r + nz1 * sy_r;
      const float dot_key = nx2 * LX + ny1 * LY + nz2 * LZ;
      const float dot_fill = nx2 * (-LX) + ny1 * (-LY) + nz2 * LZ;
      const float diff_key = std::max(0.0f, dot_key);
      const float diff_fill = std::max(0.0f, dot_fill);
      const float intensity = 0.10f + 0.65f * diff_key + 0.15f * diff_fill;
      face_intensity = std::clamp(intensity, 0.0f, 0.85f);
      const Color color = get_color_(face_intensity);

      rasterize_triangle_(canvas, depth_buffer.data(), vp, px[face.a],
                          py[face.a], pz[face.a], px[face.b], py[face.b],
                          pz[face.b], px[face.c], py[face.c], pz[face.c], true,
                          color);
    }

    // Mark edges belonging to this front-facing face
    if (edges_ != nullptr && num_edges_ > 0) {
      auto mark_edge = [&](size_t e) {
        edge_front[e] = 1;
        if (mode_ == SolidMode::SOLID) {
          edge_intensity[e] = std::max(edge_intensity[e], face_intensity);
        }
      };
      if (face_edges_ != nullptr) {
        const FaceEdges& fe = face_edges_[i];
        if (fe.a < num_edges_) mark_edge(fe.a);
        if (fe.b < num_edges_) mark_edge(fe.b);
        if (fe.c < num_edges_) mark_edge(fe.c);
      } else {
        for (size_t e = 0; e < num_edges_; ++e) {
          const Edge& edge = edges_[e];
          if ((face.a == edge.a && face.b == edge.b) ||
              (face.a == edge.b && face.b == edge.a) ||
              (face.b == edge.a && face.c == edge.b) ||
              (face.b == edge.b && face.c == edge.a) ||
              (face.c == edge.a && face.a == edge.b) ||
              (face.c == edge.b && face.a == edge.a)) {
            mark_edge(e);
          }
        }
      }
    }
  }

  constexpr uint16_t BIAS = 2048;

  auto clear_depth_band = [&]() {
    if (min_py <= max_py) {
      const size_t clear_start = static_cast<size_t>(min_py) * width;
      const size_t clear_count =
          static_cast<size_t>(max_py - min_py + 1) * width;
      std::memset(&depth_buffer[clear_start], 0,
                  clear_count * sizeof(uint16_t));
    }
  };

  if (edges_ != nullptr &&
      (mode_ == SolidMode::HIDDEN || mode_ == SolidMode::SOLID)) {
    auto& visible_edges = scratch.visible_edges;
    if (visible_edges.size() < num_edges_ &&
        !visible_edges.resize(num_edges_)) {
      clear_depth_band();
      return;
    }
    size_t visible_edge_count = 0;
    for (size_t i = 0; i < num_edges_; i++) {
      if (!edge_front[i]) {
        continue;
      }
      const Edge& edge = edges_[i];
      if (edge.a >= num_points_ || edge.b >= num_points_) {
        continue;
      }
      const float depth = ((rz[edge.a] + rz[edge.b]) * 0.5f + 1.0f) * 0.5f;
      visible_edges[visible_edge_count++] = {
          .depth = depth,
          .index = static_cast<uint16_t>(i),
      };
    }
    std::sort(
        visible_edges.data(), visible_edges.data() + visible_edge_count,
        [](const SolidScratch::EdgeDrawItem& a,
           const SolidScratch::EdgeDrawItem& b) { return a.depth < b.depth; });
    for (size_t i = 0; i < visible_edge_count; i++) {
      const auto& item = visible_edges[i];
      const Edge& edge = edges_[item.index];
      const Color color =
          mode_ == SolidMode::HIDDEN
              ? get_color_(std::clamp(item.depth, 0.0f, 1.0f))
              : get_color_(std::clamp(edge_intensity[item.index] + 0.15f, 0.15f,
                                      1.0f));
      draw_line_depth_(scratch, canvas, depth_buffer.data(), vp, px[edge.a],
                       py[edge.a], pz[edge.a], px[edge.b], py[edge.b],
                       pz[edge.b], BIAS, color);
    }
  }

  // Reset depth buffer for the active vertical span while cache-warm.
  clear_depth_band();
}

void SolidAnimationElement::rasterize_triangle_(
    Canvas& canvas, uint16_t* depth_buffer, const AnimationViewport& vp, int x0,
    int y0, uint16_t z0, int x1, int y1, uint16_t z1, int x2, int y2,
    uint16_t z2, bool write_color, Color color) {
  const int width = vp.width, height = vp.height;
  const float det =
      static_cast<float>((x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0));
  if (std::abs(det) < 0.001f) {
    return;
  }

  // Sort vertices by Y ascending: a <= b <= c
  int ax = x0, ay = y0;
  uint16_t az = z0;
  int bx = x1, by = y1;
  uint16_t bz = z1;
  int cx = x2, cy = y2;
  uint16_t cz = z2;

  if (ay > by) {
    std::swap(ax, bx);
    std::swap(ay, by);
    std::swap(az, bz);
  }
  if (ay > cy) {
    std::swap(ax, cx);
    std::swap(ay, cy);
    std::swap(az, cz);
  }
  if (by > cy) {
    std::swap(bx, cx);
    std::swap(by, cy);
    std::swap(bz, cz);
  }

  if (ay == cy) {
    return;
  }

  const float z0_f = static_cast<float>(z0);
  const float z1_f = static_cast<float>(z1);
  const float z2_f = static_cast<float>(z2);
  const float min_z = std::min({z0_f, z1_f, z2_f});
  const float max_z = std::max({z0_f, z1_f, z2_f});
  const float inv_det = 1.0f / det;
  const float dz_dx = ((z1_f - z0_f) * static_cast<float>(y2 - y0) -
                       (z2_f - z0_f) * static_cast<float>(y1 - y0)) *
                      inv_det;
  const float dz_dy = (static_cast<float>(x1 - x0) * (z2_f - z0_f) -
                       static_cast<float>(x2 - x0) * (z1_f - z0_f)) *
                      inv_det;

  // Slope-dependent polygon depth offset prevents depth fighting with edges;
  // clamp >= 1 so back-hemisphere triangles still pass > 0 in the depth buffer.
  const float poly_offset =
      std::min(12000.0f, 2.0f * (std::abs(dz_dx) + std::abs(dz_dy)) + 1024.0f);
  const float z_min_limit = std::max(1.0f, min_z - poly_offset);
  const float z_max_limit = std::max(1.0f, max_z - poly_offset);

  const int y_start = std::max(ay, 0);
  const int y_end = std::min(cy, height - 1);

  const float inv_cy_ay = 1.0f / static_cast<float>(cy - ay);
  const float inv_by_ay =
      (by != ay) ? (1.0f / static_cast<float>(by - ay)) : 0.0f;
  const float inv_cy_by =
      (cy != by) ? (1.0f / static_cast<float>(cy - by)) : 0.0f;

  for (int y = y_start; y <= y_end; ++y) {
    const float y_ay = static_cast<float>(y - ay);
    const float x_ac =
        static_cast<float>(ax) + static_cast<float>(cx - ax) * y_ay * inv_cy_ay;
    float x_other;
    if (y < by) {
      x_other = static_cast<float>(ax) +
                static_cast<float>(bx - ax) * y_ay * inv_by_ay;
    } else {
      const float y_by = static_cast<float>(y - by);
      x_other = (cy != by) ? (static_cast<float>(bx) +
                              static_cast<float>(cx - bx) * y_by * inv_cy_by)
                           : static_cast<float>(bx);
    }

    const int min_x = static_cast<int>(std::round(std::min(x_ac, x_other)));
    const int max_x = static_cast<int>(std::round(std::max(x_ac, x_other)));

    const int xs = std::max(min_x, 0);
    const int xe = std::min(max_x, width - 1);

    if (xs > xe) {
      continue;
    }

    const size_t row_idx = static_cast<size_t>(y) * width;
    uint16_t* dptr = &depth_buffer[row_idx + xs];
    float z_curr = z0_f + static_cast<float>(xs - x0) * dz_dx +
                   static_cast<float>(y - y0) * dz_dy;

    if (write_color) {
      const bool row_vis = y >= vp.y0() && y < vp.y1();
      RowView row = row_vis ? canvas.row_unchecked(vp.oy + y)
                            : canvas.row_unchecked(vp.vis.y);
      for (int x = xs; x <= xe; ++x, z_curr += dz_dx, ++dptr) {
        const float z_write = z_curr - poly_offset;
        const uint16_t z_val = static_cast<uint16_t>(
            std::clamp(z_write, z_min_limit, z_max_limit));
        if (z_val > *dptr) {
          *dptr = z_val;
          if (row_vis && x >= vp.x0() && x < vp.x1()) {
            row.set(vp.ox + x, color);
          }
        }
      }
    } else {
      for (int x = xs; x <= xe; ++x, z_curr += dz_dx, ++dptr) {
        const float z_write = z_curr - poly_offset;
        const uint16_t z_val = static_cast<uint16_t>(
            std::clamp(z_write, z_min_limit, z_max_limit));
        if (z_val > *dptr) {
          *dptr = z_val;
        }
      }
    }
  }
}

void SolidAnimationElement::draw_line_depth_(
    SolidScratch& scratch, Canvas& canvas, const uint16_t* depth_buffer,
    const AnimationViewport& vp, int x0, int y0, uint16_t z0, int x1, int y1,
    uint16_t z1, uint16_t bias, Color color) {
  const int width = vp.width, height = vp.height;
  if (width <= 0 || height <= 0) {
    return;
  }
  const int dx = std::abs(x1 - x0);
  const int dy = std::abs(y1 - y0);
  const int steps = std::max(dx, dy);

  if (steps == 0) {
    if (x0 >= 0 && x0 < width && y0 >= 0 && y0 < height) {
      const size_t idx = static_cast<size_t>(y0) * width + x0;
      if (static_cast<uint32_t>(z0) + bias >= depth_buffer[idx] &&
          x0 >= vp.x0() && x0 < vp.x1() && y0 >= vp.y0() && y0 < vp.y1()) {
        canvas.row_unchecked(vp.oy + y0).set(vp.ox + x0, color);
      }
    }
    return;
  }

  // Re-usable scratch vectors avoiding static retention when hidden
  auto& line_x = scratch.line_x;
  auto& line_y = scratch.line_y;
  auto& line_pass = scratch.line_pass;
  const size_t total_points = static_cast<size_t>(steps + 1);
  if (line_x.size() < total_points) {
    if (!line_x.resize(total_points) || !line_y.resize(total_points) ||
        !line_pass.resize(total_points)) {
      return;
    }
  }

  // Fast path: if both endpoints pass depth test, line connects visible
  // vertices. The algorithm renders an unbroken continuous line to prevent
  // gaps.
  const bool pass0 = (x0 >= 0 && x0 < width && y0 >= 0 && y0 < height) &&
                     (static_cast<uint32_t>(z0) + bias >=
                      depth_buffer[static_cast<size_t>(y0) * width + x0]);
  const bool pass1 = (x1 >= 0 && x1 < width && y1 >= 0 && y1 < height) &&
                     (static_cast<uint32_t>(z1) + bias >=
                      depth_buffer[static_cast<size_t>(y1) * width + x1]);

  if (pass0 && pass1) {
    int cur_x = x0;
    int cur_y = y0;
    const int sx = (x0 < x1) ? 1 : -1;
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    for (int i = 0; i <= steps; ++i) {
      if (cur_x >= vp.x0() && cur_x < vp.x1() && cur_y >= vp.y0() &&
          cur_y < vp.y1()) {
        canvas.row_unchecked(vp.oy + cur_y).set(vp.ox + cur_x, color);
      }
      if (i < steps) {
        const int e2 = 2 * err;
        if (e2 > -dy) {
          err -= dy;
          cur_x += sx;
        }
        if (e2 < dx) {
          err += dx;
          cur_y += sy;
        }
      }
    }
    return;
  }

  const int sx = (x0 < x1) ? 1 : -1;
  const int sy = (y0 < y1) ? 1 : -1;
  int err = dx - dy;
  float z_curr = static_cast<float>(z0);
  const float dz = (static_cast<float>(z1) - static_cast<float>(z0)) /
                   static_cast<float>(steps);

  int cur_x = x0;
  int cur_y = y0;
  bool any_pass = false;

  for (size_t i = 0; i < total_points; ++i) {
    line_x[i] = cur_x;
    line_y[i] = cur_y;

    if (cur_x >= 0 && cur_x < width && cur_y >= 0 && cur_y < height) {
      const size_t idx = static_cast<size_t>(cur_y) * width + cur_x;
      const uint16_t z_val =
          static_cast<uint16_t>(std::clamp(z_curr, 0.0f, 65535.0f));
      const bool pass =
          (static_cast<uint32_t>(z_val) + bias >= depth_buffer[idx]);
      line_pass[i] = pass;
      any_pass |= pass;
    } else {
      line_pass[i] = 0;
    }

    if (i < static_cast<size_t>(steps)) {
      const int e2 = 2 * err;
      if (e2 > -dy) {
        err -= dy;
        cur_x += sx;
      }
      if (e2 < dx) {
        err += dx;
        cur_y += sy;
      }
      z_curr += dz;
    }
  }

  if (!any_pass) {
    return;
  }

  // Fill up to 2-pixel gaps caused by rasterization/slope depth fighting
  for (size_t i = 1; i + 1 < total_points; ++i) {
    if (!line_pass[i] && line_pass[i - 1] && line_pass[i + 1]) {
      line_pass[i] = 1;
    }
  }
  for (size_t i = 1; i + 2 < total_points; ++i) {
    if (!line_pass[i] && !line_pass[i + 1] && line_pass[i - 1] &&
        line_pass[i + 2]) {
      line_pass[i] = 1;
      line_pass[i + 1] = 1;
    }
  }

  // Otherwise draw all visible pixels (including stubs and runs on partially
  // occluded edges)
  for (size_t i = 0; i < total_points; ++i) {
    if (line_pass[i]) {
      const int lx = line_x[i];
      const int ly = line_y[i];
      if (lx >= vp.x0() && lx < vp.x1() && ly >= vp.y0() && ly < vp.y1()) {
        canvas.row_unchecked(vp.oy + ly).set(vp.ox + lx, color);
      }
    }
  }
}

// ---------------------------------------------------------------------------
// BlackholeAnimationElement
// ---------------------------------------------------------------------------

void BlackholeAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                     float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  const int min_dim = std::min(width, height);
  const int step = std::max(1, min_dim / 32);

  const float orbit_angle = std::fmod(time * 0.85f, TWO_PI_F);
  const float cam_dist = 3.6f;
  // Slowly vary elevation between ~10 deg and ~23 deg
  const float elev_phase = std::fmod(time * 0.50f, TWO_PI_F);
  const float elev = 0.28f + 0.12f * std::sin(elev_phase);

  const float cx = cam_dist * std::cos(orbit_angle) * std::cos(elev);
  const float cy = cam_dist * std::sin(elev);
  const float cz = cam_dist * std::sin(orbit_angle) * std::cos(elev);

  const float fwd_x = -cx / cam_dist;
  const float fwd_y = -cy / cam_dist;
  const float fwd_z = -cz / cam_dist;

  const float rx = fwd_z;
  const float rz = -fwd_x;
  const float rlen = std::sqrt(rx * rx + rz * rz);
  const float inv_rlen = 1.0f / (rlen + 1e-6f);
  const float right_x = rx * inv_rlen;
  const float right_z = rz * inv_rlen;

  // true up = cross(right, fwd)
  const float up_x = -right_z * fwd_y;
  const float up_y = right_z * fwd_x - right_x * fwd_z;
  const float up_z = right_x * fwd_y;

  const float rs = 0.38f;
  const float rs_capture = rs * 1.05f;
  const float rs_capture_sq = rs_capture * rs_capture;
  const float r_in = 0.75f;
  const float r_out = 2.40f;
  const float r_in_sq = r_in * r_in;
  const float r_out_sq = r_out * r_out;
  const float inv_r_span = 1.0f / (r_out - r_in);

  const float dt = 0.18f;
  const int n_steps = 38;
  const float fov_scale = 0.85f;
  const float inv_half_dim = 1.0f / ((float)min_dim * 0.5f);

  const int y_start = (vp.y0() / step) * step;
  const int x_start = (vp.x0() / step) * step;
  for (int y = y_start; y < vp.y1(); y += step) {
    const float py =
        ((float)(height - 1) * 0.5f - (float)y) * inv_half_dim * fov_scale;
    for (int x = x_start; x < vp.x1(); x += step) {
      const float px =
          ((float)x - (float)(width - 1) * 0.5f) * inv_half_dim * fov_scale;

      float rdx = fwd_x + px * right_x + py * up_x;
      float rdy = fwd_y + py * up_y;
      float rdz = fwd_z + px * right_z + py * up_z;
      const float inv_len = fast_rsqrt(rdx * rdx + rdy * rdy + rdz * rdz);
      rdx *= inv_len;
      rdy *= inv_len;
      rdz *= inv_len;

      float pos_x = cx;
      float pos_y = cy;
      float pos_z = cz;

      float val = 0.0f;
      float opacity = 0.0f;
      float min_r = 100.0f;
      bool fell_in = false;

      for (int s = 0; s < n_steps; ++s) {
        const float r2 = pos_x * pos_x + pos_y * pos_y + pos_z * pos_z;
        if (r2 <= rs_capture_sq) {
          fell_in = true;
          break;
        }
        if (r2 > 16.0f && (pos_x * rdx + pos_y * rdy + pos_z * rdz) > 0.0f) {
          break;
        }

        const float inv_r = fast_rsqrt(r2);
        const float r = r2 * inv_r;
        if (r < min_r) min_r = r;

        // Conserved angular momentum L = pos x rd
        const float lx = pos_y * rdz - pos_z * rdy;
        const float ly = pos_z * rdx - pos_x * rdz;
        const float lz = pos_x * rdy - pos_y * rdx;
        const float l2 = lx * lx + ly * ly + lz * lz;

        // Gravitational light deflection in Schwarzschild metric
        const float inv_r2 = inv_r * inv_r;
        const float bend = 1.5f * rs * l2 * inv_r2 * inv_r2 * inv_r;
        rdx -= pos_x * bend * dt;
        rdy -= pos_y * bend * dt;
        rdz -= pos_z * bend * dt;
        const float inv_rd = fast_rsqrt(rdx * rdx + rdy * rdy + rdz * rdz);
        rdx *= inv_rd;
        rdy *= inv_rd;
        rdz *= inv_rd;

        const float next_y = pos_y + rdy * dt;

        // Check if ray crosses the equatorial accretion disk plane y = 0
        if ((pos_y > 0.0f && next_y <= 0.0f) ||
            (pos_y < 0.0f && next_y >= 0.0f)) {
          const float t_c = -pos_y / (next_y - pos_y + 1e-9f);
          const float cx_p = pos_x + rdx * dt * t_c;
          const float cz_p = pos_z + rdz * dt * t_c;
          const float r_disk_sq = cx_p * cx_p + cz_p * cz_p;

          if (r_disk_sq >= r_in_sq && r_disk_sq <= r_out_sq) {
            const float inv_r_disk = fast_rsqrt(r_disk_sq);
            const float r_disk = r_disk_sq * inv_r_disk;
            const float t_d = (r_disk - r_in) * inv_r_span;
            const float prof =
                fast_sin(t_d * PI_F) * std::pow(r_in * inv_r_disk, 0.65f);
            const float phi = fast_atan2(cz_p, cx_p);
            const float omega =
                std::sqrt(rs / (r_disk_sq * r_disk + 0.1f)) * 3.2f;
            const float omega_t = std::fmod(omega * time, TWO_PI_F);
            const float omega7_t = std::fmod(0.7f * omega * time, TWO_PI_F);
            const float arm1 = fast_sin(3.0f * (phi - omega_t) - r_disk * 4.0f);
            const float arm2 =
                fast_sin(7.0f * (phi - omega7_t) + r_disk * 3.0f);
            const float swirl = 0.45f + 0.35f * arm1 + 0.20f * arm2;
            const float v_rot = 0.65f * std::sqrt(rs * inv_r_disk);
            const float v_proj = (cz_p * rdx - cx_p * rdz) * inv_r_disk * v_rot;
            const float doppler =
                std::max(0.08f, std::pow(1.0f + v_proj, 3.2f));
            const float emission = prof * swirl * doppler;

            val += emission * (1.0f - opacity);
            opacity += 0.85f * (1.0f - opacity);
            if (opacity >= 0.95f) {
              break;
            }
          }
        }

        pos_x += rdx * dt;
        pos_y = next_y;
        pos_z += rdz * dt;
      }

      // Thin photon ring encircling the event horizon shadow
      if (!fell_in && min_r < rs * 2.0f) {
        const float d_ph = std::abs(min_r - rs * 1.5f);
        const float ring =
            fast_exp_neg((d_ph * d_ph) * (1.0f / 0.008f)) * 0.45f;
        val += ring * (1.0f - opacity);
      }

      float p = 0.0f;
      if (val > 0.015f) {
        p = std::clamp(std::pow(val / 1.15f, 0.80f), 0.0f, 1.0f);
      }

      Color c = get_color_(p);
      if (step == 1) {
        if (x >= vp.x0() && x < vp.x1() && y >= vp.y0() && y < vp.y1()) {
          canvas.row_unchecked(vp.oy + y).set(vp.ox + x, c);
        }
      } else {
        canvas.fill_rect(
            Rect<float>{bounds.x + static_cast<float>(x),
                        bounds.y + static_cast<float>(y),
                        static_cast<float>(std::min(step, width - x)),
                        static_cast<float>(std::min(step, height - y))},
            c);
      }
    }
  }
}

}  // namespace esphome::elements
