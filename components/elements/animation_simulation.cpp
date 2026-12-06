#include "animation_simulation.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "display.h"
#include "esphome/core/helpers.h"

namespace esphome::elements {

namespace {

inline float fire_gamma_byte(uint8_t heat) {
  static const std::array<float, 256> kGammaLut = [] {
    std::array<float, 256> lut{};
    for (int i = 0; i < 256; ++i) {
      lut[i] = std::pow(static_cast<float>(i) / 255.0f, 0.8f);
    }
    return lut;
  }();
  return kGammaLut[heat];
}

}  // namespace

// ---------------------------------------------------------------------------
// MatrixAnimationElement
// ---------------------------------------------------------------------------

void MatrixAnimationElement::draw(display::Display& display,
                                  const display::Rect& bounds, float time,
                                  const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0) return;
  for (int x = 0; x < width; ++x) {
    if (animation_noise(x, 0, 123) > (1.0f - density_)) {
      uint32_t column_seed = animation_hash(x + start_time_);
      float speed_mult = 0.5f + 1.0f * (animation_noise(x, 1, column_seed));
      float drop_y = std::fmod(time * height * 2.0f * speed_mult +
                                   animation_noise(x, 2, column_seed) * height,
                               (float)height * 2.0f);
      float gradient_offset =
          std::fmod(animation_noise(x, 3, column_seed) +
                        time * 0.05f * animation_noise(x, 4, column_seed),
                    1.0f);
      for (int y = 0; y < height; ++y) {
        float dist = (float)y - drop_y;
        if (dist < 0 && dist > -length_) {
          float fade = 1.0f - (std::abs(dist) / length_);
          float val = std::fmod(fade * 0.8f + gradient_offset, 1.0f);
          display.draw_pixel_at(ox + x, oy + y, get_color_(val));
        }
      }
    }
  }
}

// ---------------------------------------------------------------------------
// FireAnimationElement
// ---------------------------------------------------------------------------

void FireAnimationElement::on_hide() {
  heat_buffer_.reset();
  next_heat_.reset();
  sim_accum_ = 0.0f;
  Element::on_hide();
}

void FireAnimationElement::draw(display::Display& display,
                                const display::Rect& bounds, float time,
                                const FrameContext& ctx) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0) return;
  const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height);
  if (ctx.read_only) {
    if (heat_buffer_.size() != size) return;
    for (int y = 0; y < height; y++) {
      for (int x = 0; x < width; x++) {
        float heat =
            fire_gamma_byte(heat_buffer_[static_cast<size_t>(y) * width + x]);
        display.draw_pixel_at(ox + x, oy + y, get_color_(heat));
      }
    }
    return;
  }

  if (heat_buffer_.size() != size && !heat_buffer_.assign(size, 0)) {
    return;
  }
  // Use a second buffer for the next state to avoid using already-cooled pixels
  // in the same pass
  if (next_heat_.size() != size && !next_heat_.assign(size, 0)) {
    return;
  }

  constexpr float kFireStep = 0.05f;
  constexpr int kMaxFireSteps = 4;
  sim_accum_ += ctx.dt * speed_;
  int steps = 0;
  while (sim_accum_ >= kFireStep && steps < kMaxFireSteps) {
    sim_accum_ -= kFireStep;
    ++steps;
    // Seed the bottom row with noise
    const size_t bottom_row = static_cast<size_t>(height - 1) * width;
    for (int x = 0; x < width; x++) {
      // Seed with full [0, 1] range, but keep it hot overall
      float seeded = std::sqrt(animation_noise(x, (int)time, start_time_));
      next_heat_[bottom_row + x] = static_cast<uint8_t>(
          std::clamp(seeded * 255.0f + 0.5f, 0.0f, 255.0f));
    }
    // Propagate heat upwards with diffusion and cooling
    for (int y = 0; y < height - 1; y++) {
      const size_t src_row = static_cast<size_t>(y + 1) * width;
      const size_t dst_row = static_cast<size_t>(y) * width;
      float height_factor = 1.0f + static_cast<float>(height - 1 - y) / height;
      for (int x = 0; x < width; x++) {
        // Average 3 cells below to diffuse upwards
        uint32_t sum = heat_buffer_[src_row + std::max(0, x - 1)] +
                       heat_buffer_[src_row + x] +
                       heat_buffer_[src_row + std::min(width - 1, x + 1)];
        float h = (static_cast<float>(sum) / (3.0f * 255.0f)) * strength_;
        // Random jitter for the cooling factor makes it look "wispy"
        float jitter = 0.8f + 0.4f * animation_noise(x, y, (int)(time * 2.0f));
        float cooled =
            std::clamp(h - (cooling_ * jitter * height_factor), 0.0f, 1.0f);
        next_heat_[dst_row + x] = static_cast<uint8_t>(cooled * 255.0f + 0.5f);
      }
    }
    heat_buffer_.swap(next_heat_);
  }
  for (int y = 0; y < height; y++) {
    const size_t row = static_cast<size_t>(y) * width;
    for (int x = 0; x < width; x++) {
      // Apply a gamma-like curve to "stretch" the lower heat values
      // (reds/oranges)
      float heat = fire_gamma_byte(heat_buffer_[row + x]);
      display.draw_pixel_at(ox + x, oy + y, get_color_(heat));
    }
  }
}

// ---------------------------------------------------------------------------
// StarsAnimationElement
// ---------------------------------------------------------------------------

void StarsAnimationElement::draw(display::Display& display,
                                 const display::Rect& bounds, float time,
                                 const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0) return;

  const float threshold = 1.0f - density_;
  const Color bg_color = get_color_(0.0f);
  uint32_t seed = start_time_;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x, ++seed) {
      float base_brightness = animation_noise(x, y, seed);
      if (base_brightness > threshold) {
        // Each star has its own twinkle frequency and phase
        float freq = 0.5f + animation_noise(x, y, seed + 1) * 2.0f;
        float phase = animation_noise(x, y, seed + 2) * TWO_PI_F;
        float twinkle =
            (std::sin(time * freq * TWO_PI_F + phase) + 1.0f) * 0.5f;
        float val = base_brightness * twinkle;
        display.draw_pixel_at(ox + x, oy + y, get_color_(val));
      } else {
        display.draw_pixel_at(ox + x, oy + y, bg_color);
      }
    }
  }
}

// ---------------------------------------------------------------------------
// LorenzAnimationElement
// ---------------------------------------------------------------------------

void LorenzAnimationElement::step_() {
  float dt = 0.012f;
  float dx = sigma_ * (y_ - x_) * dt;
  float dy = (x_ * (rho_ - z_) - y_) * dt;
  float dz = (x_ * y_ - beta_ * z_) * dt;
  x_ += dx;
  y_ += dy;
  z_ += dz;
}

void LorenzAnimationElement::on_show() {
  AnimationElement::on_show();
  std::deque<Vec3>().swap(points_);
  sim_accum_ = 0.0f;
  x_ = (animation_noise(1, 0, start_time_) - 0.5f) * 10.0f;
  y_ = (animation_noise(2, 0, start_time_) - 0.5f) * 10.0f;
  z_ = animation_noise(3, 0, start_time_) * 20.0f + 10.0f;
  for (int i = 0; i < 150; i++) {
    this->step_();
  }
}

void LorenzAnimationElement::on_hide() {
  std::deque<Vec3>().swap(points_);
  sim_accum_ = 0.0f;
  Element::on_hide();
}

void LorenzAnimationElement::draw(display::Display& display,
                                  const display::Rect& bounds, float time,
                                  const FrameContext& ctx) {
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0) return;
  ScopedDisplayClip clip(display, bounds);
  if (!ctx.read_only) {
    constexpr float kLorenzStep = 0.025f;
    constexpr int kMaxLorenzSteps = 8;
    sim_accum_ += ctx.dt * speed_;
    int steps = 0;
    while (sim_accum_ >= kLorenzStep && steps < kMaxLorenzSteps) {
      sim_accum_ -= kLorenzStep;
      this->step_();
      points_.push_back({x_, y_, z_});
      ++steps;
    }
    while (points_.size() > (size_t)length_) {
      points_.pop_front();
    }
  }
  if (points_.size() < 2) return;
  float ax = time * TWO_PI_F * 0.2f;
  float ay = time * TWO_PI_F * 0.3f;
  float cx_r = std::cos(ax), sx_r = std::sin(ax);
  float cy_r = std::cos(ay), sy_r = std::sin(ay);
  float scale = std::min(width, height) * 0.015f;
  float ox = bounds.x + width * 0.5f, oy = bounds.y + height * 0.5f;
  auto project = [&](const Vec3& pt, int& out_x, int& out_y) {
    const float pz = pt.z - 24.0f;
    const float y1 = pt.y * cx_r - pz * sx_r;
    const float z1 = pt.y * sx_r + pz * cx_r;
    const float x2 = pt.x * cy_r + z1 * sy_r;
    out_x = static_cast<int>(ox + x2 * scale);
    out_y = static_cast<int>(oy - y1 * scale);
  };
  int prev_px = 0;
  int prev_py = 0;
  project(points_[0], prev_px, prev_py);
  const float inv_count = 1.0f / static_cast<float>(points_.size());
  for (size_t i = 1; i < points_.size(); i++) {
    int cur_px = 0;
    int cur_py = 0;
    project(points_[i], cur_px, cur_py);
    display.line(prev_px, prev_py, cur_px, cur_py,
                 get_color_(static_cast<float>(i) * inv_count));
    prev_px = cur_px;
    prev_py = cur_py;
  }
}

// ---------------------------------------------------------------------------
// FrizzleAnimationElement
// ---------------------------------------------------------------------------

void FrizzleAnimationElement::draw(display::Display& display,
                                   const display::Rect& bounds, float time,
                                   const FrameContext& /*ctx*/) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0) return;
  ScopedDisplayClip clip(display, bounds);
  const int count = std::clamp(count_, 1, 12);
  const uint32_t step = (uint32_t)(time * 18.0f);
  const float cx = (float)width * 0.5f;
  const float cy = (float)height * 0.5f;
  const float max_reach = (float)std::min(width, height);
  for (int i = 0; i < count; ++i) {
    uint32_t seed = step * 101u + (uint32_t)i * 37u;
    if ((animation_hash(seed) % 100u) < 20u) continue;
    float angle =
        ((float)(animation_hash(seed + 1u) % 1000u) / 1000.0f) * TWO_PI_F;
    float reach = (0.35f + 0.45f * ((float)(animation_hash(seed + 2u) % 1000u) /
                                    1000.0f)) *
                  max_reach;
    float target_x = cx + std::cos(angle) * reach;
    float target_y = cy + std::sin(angle) * reach;
    float x0 = cx;
    float y0 = cy;
    const int segments = 5;
    for (int s = 1; s <= segments; ++s) {
      float t_seg = (float)s / (float)segments;
      float next_x = cx + (target_x - cx) * t_seg;
      float next_y = cy + (target_y - cy) * t_seg;
      if (s < segments) {
        float jitter_x =
            (((float)(animation_hash(seed + (uint32_t)s * 13u) % 1000u) /
              1000.0f) -
             0.5f) *
            5.0f;
        float jitter_y =
            (((float)(animation_hash(seed + (uint32_t)s * 29u) % 1000u) /
              1000.0f) -
             0.5f) *
            5.0f;
        next_x += jitter_x;
        next_y += jitter_y;
      }
      float brightness = 1.0f - (t_seg * 0.4f);
      display.line(ox + (int)x0, oy + (int)y0, ox + (int)next_x,
                   oy + (int)next_y, get_color_(brightness));
      if (s == 2 && (animation_hash(seed + 77u) % 100u) < 60u) {
        float br_x =
            next_x +
            (((float)(animation_hash(seed + 83u) % 1000u) / 1000.0f) - 0.5f) *
                8.0f;
        float br_y =
            next_y +
            (((float)(animation_hash(seed + 89u) % 1000u) / 1000.0f) - 0.5f) *
                8.0f;
        display.line(ox + (int)next_x, oy + (int)next_y, ox + (int)br_x,
                     oy + (int)br_y, get_color_(0.55f));
      }
      x0 = next_x;
      y0 = next_y;
    }
  }
}

// ---------------------------------------------------------------------------
// SplatterAnimationElement
// ---------------------------------------------------------------------------

void SplatterAnimationElement::on_show() {
  canvas_.reset();
  last_baked_splat_ = -1;
  activation_seed_ = random_uint32();
  AnimationElement::on_show();
}

void SplatterAnimationElement::on_hide() {
  canvas_.reset();
  last_baked_splat_ = -1;
  AnimationElement::on_hide();
}

void SplatterAnimationElement::render_splat_(display::Display* display,
                                             const display::Rect& bounds,
                                             int splat_id, float tau,
                                             bool to_canvas) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  uint32_t cycle = (uint32_t)splat_id;
  int k = splat_id % 7;
  uint32_t seed = animation_hash(cycle * 0x9e3779b9u + activation_seed_);
  float cx = (float)width * (0.20f + 0.60f * animation_noise(k, 1, seed));
  float cy = (float)height * (0.20f + 0.60f * animation_noise(k, 2, seed));

  float color_offset = animation_noise(13, 0, activation_seed_);
  float splat_color =
      animation_fract(color_offset + 0.23f * (float)cycle + 0.11f * (float)k);
  Color color = get_color_(splat_color);

  float max_r = 2.4f + 1.4f * animation_noise(k, 3, seed);
  float expand = std::min(1.0f, tau / 0.20f);
  float cur_r = max_r * expand;

  float p1 = animation_noise(k, 4, seed) * TWO_PI_F;
  float p2 = animation_noise(k, 5, seed) * TWO_PI_F;
  float p3 = animation_noise(k, 6, seed) * TWO_PI_F;

  int min_x = std::max(0, (int)(cx - cur_r * 2.0f));
  int max_x = std::min(width - 1, (int)(cx + cur_r * 2.0f));
  int min_y = std::max(0, (int)(cy - cur_r * 2.0f));
  int max_y = std::min(height - 1, (int)(cy + cur_r * 2.0f));

  for (int y = min_y; y <= max_y; ++y) {
    for (int x = min_x; x <= max_x; ++x) {
      float dx = (float)x - cx;
      float dy = (float)y - cy;
      float dist = std::sqrt(dx * dx + dy * dy);
      float angle = std::atan2(dy, dx);
      float star = 1.0f + 0.35f * std::sin(3.0f * angle + p1) +
                   0.30f * std::cos(5.0f * angle + p2) +
                   0.20f * std::sin(7.0f * angle + p3);
      if (dist <= cur_r * star) {
        if (to_canvas) {
          canvas_[y * width + x] = color;
        } else if (display != nullptr) {
          display->draw_pixel_at(ox + x, oy + y, color);
        }
      }
    }
  }

  const int num_droplets = 3;
  for (int d = 0; d < num_droplets; ++d) {
    float fd = (float)d;
    float d_angle = fd * (TWO_PI_F / (float)num_droplets) +
                    0.8f * (animation_noise(d, 7, seed) - 0.5f);
    float travel = 1.0f + 2.0f * animation_noise(d, 8, seed);
    float d_dist = cur_r + travel * (1.0f - std::exp(-tau * 5.0f));
    int dx_p = (int)(cx + std::cos(d_angle) * d_dist);
    int dy_p = (int)(cy + std::sin(d_angle) * d_dist);
    if (dx_p >= 0 && dx_p < width && dy_p >= 0 && dy_p < height) {
      if (to_canvas) {
        canvas_[dy_p * width + dx_p] = color;
      } else if (display != nullptr) {
        display->draw_pixel_at(ox + dx_p, oy + dy_p, color);
      }
    }
  }
}

void SplatterAnimationElement::draw(display::Display& display,
                                    const display::Rect& bounds, float time,
                                    const FrameContext& ctx) {
  const int ox = bounds.x, oy = bounds.y;
  const int width = bounds.w, height = bounds.h;
  if (width <= 0 || height <= 0) return;
  const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height);
  const float splat_interval = 2.5f / (float)std::clamp(count_, 1, 8);
  int current_splat = (int)(time / splat_interval);
  float tau = time - (float)current_splat * splat_interval;

  if (!ctx.read_only) {
    if (canvas_.size() != size) {
      if (!canvas_.assign(size, Color(0, 0, 0, 0))) {
        return;
      }
      last_baked_splat_ = -1;
    }

    // Bake any completed splats into canvas
    for (int s = last_baked_splat_ + 1; s < current_splat; ++s) {
      render_splat_(nullptr, bounds, s, 1.0f, true);
      last_baked_splat_ = s;
    }

    if (tau >= 0.25f && current_splat > last_baked_splat_) {
      render_splat_(nullptr, bounds, current_splat, 1.0f, true);
      last_baked_splat_ = current_splat;
    }
  }

  // Draw accumulated canvas if initialized for this viewport size
  if (canvas_.size() == size) {
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        Color c = canvas_[static_cast<size_t>(y) * width + x];
        if (c.raw_32 != 0) {
          display.draw_pixel_at(ox + x, oy + y, c);
        }
      }
    }
  }

  // Draw expanding active splat if not yet baked
  if (current_splat > last_baked_splat_) {
    render_splat_(&display, bounds, current_splat, tau, false);
  }
}

}  // namespace esphome::elements
