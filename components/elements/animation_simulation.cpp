#include "animation_simulation.h"

#include <algorithm>
#include <cmath>

#include "esphome/core/helpers.h"
#include "fast_math.h"

namespace esphome::elements {

namespace {

static constexpr uint8_t kFireGammaU8[256] PROGMEM = {
    0,   3,   5,   7,   9,   11,  13,  14,  16,  18,  19,  21,  22,  24,  25,
    26,  28,  29,  31,  32,  33,  35,  36,  37,  39,  40,  41,  42,  44,  45,
    46,  47,  48,  50,  51,  52,  53,  54,  56,  57,  58,  59,  60,  61,  63,
    64,  65,  66,  67,  68,  69,  70,  71,  73,  74,  75,  76,  77,  78,  79,
    80,  81,  82,  83,  84,  85,  86,  88,  89,  90,  91,  92,  93,  94,  95,
    96,  97,  98,  99,  100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110,
    111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 123, 124,
    125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139,
    140, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 151, 152,
    153, 154, 155, 156, 157, 158, 159, 160, 161, 161, 162, 163, 164, 165, 166,
    167, 168, 169, 169, 170, 171, 172, 173, 174, 175, 176, 177, 177, 178, 179,
    180, 181, 182, 183, 183, 184, 185, 186, 187, 188, 189, 190, 190, 191, 192,
    193, 194, 195, 196, 196, 197, 198, 199, 200, 201, 202, 202, 203, 204, 205,
    206, 207, 207, 208, 209, 210, 211, 212, 212, 213, 214, 215, 216, 217, 217,
    218, 219, 220, 221, 222, 222, 223, 224, 225, 226, 227, 227, 228, 229, 230,
    231, 232, 232, 233, 234, 235, 236, 236, 237, 238, 239, 240, 240, 241, 242,
    243, 244, 245, 245, 246, 247, 248, 249, 249, 250, 251, 252, 253, 253, 254,
    255,
};

inline float fire_gamma_byte(uint8_t heat) {
  return static_cast<float>(progmem_read_byte(&kFireGammaU8[heat])) *
         (1.0f / 255.0f);
}

}  // namespace

// ---------------------------------------------------------------------------
// MatrixAnimationElement
// ---------------------------------------------------------------------------

void MatrixAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                  float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  if (!std::isfinite(time)) time = 0.0f;
  const int height = vp.height;
  const float fheight = static_cast<float>(height);
  const float double_height = fheight * 2.0f;
  const float threshold = 1.0f - density_;
  const float inv_length = 1.0f / length_;
  for (int x = vp.x0(); x < vp.x1(); ++x) {
    if (animation_noise(x, 0, 123) > threshold) {
      uint32_t column_seed = animation_hash(x + start_time_);
      float speed_mult = 0.5f + animation_noise(x, 1, column_seed);
      float drop_y = std::fmod(time * double_height * speed_mult +
                                   animation_noise(x, 2, column_seed) * fheight,
                               double_height);
      float gradient_offset =
          std::fmod(animation_noise(x, 3, column_seed) +
                        time * 0.05f * animation_noise(x, 4, column_seed),
                    1.0f);
      const int sx = vp.ox + x;
      for (int y = vp.y0(); y < vp.y1(); ++y) {
        float dist = static_cast<float>(y) - drop_y;
        if (dist < 0.0f && dist > -length_) {
          float fade = 1.0f - (-dist * inv_length);
          float val = std::fmod(fade * 0.8f + gradient_offset, 1.0f);
          canvas.row_unchecked(vp.oy + y).set(sx, get_color_(val));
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
  buf_width_ = 0;
  buf_height_ = 0;
  sim_accum_ = 0.0f;
  step_count_ = 0;
  Element::on_hide();
}

void FireAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width, height = vp.height;
  size_t size = 0;
  if (!checked_buffer_count<uint8_t>(width, height, size)) return;
  if (ctx.read_only) {
    if (heat_buffer_.size() != size || buf_width_ != width ||
        buf_height_ != height) {
      return;
    }
    for (int y = vp.y0(); y < vp.y1(); y++) {
      RowView row_view = canvas.row_unchecked(vp.oy + y);
      for (int x = vp.x0(); x < vp.x1(); x++) {
        float heat = fire_gamma_byte(
            heat_buffer_[static_cast<size_t>(y) * static_cast<size_t>(width) +
                         static_cast<size_t>(x)]);
        row_view.set(vp.ox + x, get_color_(heat));
      }
    }
    return;
  }

  if (heat_buffer_.size() != size || buf_width_ != width ||
      buf_height_ != height) {
    if (!heat_buffer_.assign(size, 0) || !next_heat_.assign(size, 0)) {
      buf_width_ = 0;
      buf_height_ = 0;
      return;
    }
    buf_width_ = width;
    buf_height_ = height;
  } else if (next_heat_.size() != size && !next_heat_.assign(size, 0)) {
    return;
  }

  constexpr float kFireStep = 0.05f;
  constexpr int kMaxFireSteps = 4;
  const float cool_round_bias = cooling_ > 0.0f ? 0.0f : 0.5f;
  if (!std::isfinite(sim_accum_) || sim_accum_ < 0.0f) sim_accum_ = 0.0f;
  if (std::isfinite(ctx.dt) && ctx.dt > 0.0f) {
    sim_accum_ += ctx.dt * speed_;
  }
  int steps = 0;
  while (sim_accum_ >= kFireStep && steps < kMaxFireSteps) {
    sim_accum_ -= kFireStep;
    ++steps;
    ++step_count_;
    // Seed the bottom row with noise
    const size_t bottom_row = static_cast<size_t>(height - 1) * width;
    for (int x = 0; x < width; x++) {
      // Seed with full [0, 1] range, but keep it hot overall
      float seeded = std::sqrt(
          animation_noise(x, static_cast<int>(step_count_), start_time_));
      next_heat_[bottom_row + x] = static_cast<uint8_t>(
          std::clamp(seeded * 255.0f + 0.5f, 0.0f, 255.0f));
    }
    const uint32_t step_seed = start_time_ ^ (step_count_ * 0x9e3779b9u);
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
        float jitter = 0.8f + 0.4f * animation_noise(x, y, step_seed);
        float cooled =
            std::clamp(h - (cooling_ * jitter * height_factor), 0.0f, 1.0f);
        next_heat_[dst_row + x] = static_cast<uint8_t>(
            std::clamp(cooled * 255.0f + cool_round_bias, 0.0f, 255.0f));
      }
    }
    heat_buffer_.swap(next_heat_);
  }
  sim_accum_ = std::clamp(sim_accum_, 0.0f, kFireStep);
  for (int y = vp.y0(); y < vp.y1(); y++) {
    const size_t row = static_cast<size_t>(y) * width;
    RowView row_view = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); x++) {
      // Apply a gamma-like curve to "stretch" the lower heat values
      // (reds/oranges)
      float heat = fire_gamma_byte(heat_buffer_[row + x]);
      row_view.set(vp.ox + x, get_color_(heat));
    }
  }
}

// ---------------------------------------------------------------------------
// StarsAnimationElement
// ---------------------------------------------------------------------------

void StarsAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                 float time, const FrameContext& /*ctx*/) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  const int width = vp.width;

  const float threshold = 1.0f - density_;
  const Color bg_color = get_color_(0.0f);
  for (int y = vp.y0(); y < vp.y1(); ++y) {
    uint32_t seed = start_time_ +
                    static_cast<uint32_t>(y) * static_cast<uint32_t>(width) +
                    static_cast<uint32_t>(vp.x0());
    RowView row_view = canvas.row_unchecked(vp.oy + y);
    for (int x = vp.x0(); x < vp.x1(); ++x, ++seed) {
      float base_brightness = animation_noise(x, y, seed);
      if (base_brightness > threshold) {
        // Each star has its own twinkle frequency and phase
        float freq = 0.5f + animation_noise(x, y, seed + 1) * 2.0f;
        float phase = animation_noise(x, y, seed + 2) * TWO_PI_F;
        float twinkle =
            (fast_sin(wrap_cycles_rad(time, freq) + phase) + 1.0f) * 0.5f;
        float val = base_brightness * twinkle;
        row_view.set(vp.ox + x, get_color_(val));
      } else {
        row_view.set(vp.ox + x, bg_color);
      }
    }
  }
}

// ---------------------------------------------------------------------------
// LorenzAnimationElement
// ---------------------------------------------------------------------------

void LorenzAnimationElement::step_() {
  constexpr float kSubDt = 0.003f;
  for (int s = 0; s < 4; ++s) {
    const float dx1 = sigma_ * (y_ - x_);
    const float dy1 = x_ * (rho_ - z_) - y_;
    const float dz1 = x_ * y_ - beta_ * z_;
    const float mx = x_ + dx1 * (0.5f * kSubDt);
    const float my = y_ + dy1 * (0.5f * kSubDt);
    const float mz = z_ + dz1 * (0.5f * kSubDt);
    const float dx2 = sigma_ * (my - mx);
    const float dy2 = mx * (rho_ - mz) - my;
    const float dz2 = mx * my - beta_ * mz;
    x_ += dx2 * kSubDt;
    y_ += dy2 * kSubDt;
    z_ += dz2 * kSubDt;
    if (!std::isfinite(x_) || !std::isfinite(y_) || !std::isfinite(z_) ||
        std::abs(x_) > 1e4f || std::abs(y_) > 1e4f || std::abs(z_) > 1e4f) {
      x_ = 0.1f;
      y_ = 0.0f;
      z_ = 0.0f;
    }
  }
}

void LorenzAnimationElement::push_point_(const Vec3& pt) {
  const size_t cap = points_.size();
  if (cap == 0) return;
  if (point_count_ < cap) {
    points_[(point_head_ + point_count_) % cap] = pt;
    ++point_count_;
  } else {
    points_[point_head_] = pt;
    point_head_ = (point_head_ + 1) % cap;
  }
}

void LorenzAnimationElement::on_show() {
  AnimationElement::on_show();
  points_.reset();
  point_head_ = 0;
  point_count_ = 0;
  sim_accum_ = 0.0f;
  x_ = (animation_noise(1, 0, start_time_) - 0.5f) * 10.0f;
  y_ = (animation_noise(2, 0, start_time_) - 0.5f) * 10.0f;
  z_ = animation_noise(3, 0, start_time_) * 20.0f + 10.0f;
  for (int i = 0; i < 150; i++) {
    this->step_();
  }
}

void LorenzAnimationElement::on_hide() {
  points_.reset();
  point_head_ = 0;
  point_count_ = 0;
  sim_accum_ = 0.0f;
  Element::on_hide();
}

void LorenzAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                  float time, const FrameContext& ctx) {
  if (bounds.empty() || !canvas.is_visible(bounds)) return;
  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;
  if (!std::isfinite(time)) time = 0.0f;
  if (!ctx.read_only) {
    const size_t target_cap =
        static_cast<size_t>(std::clamp(length_, 10, 1000));
    if (points_.size() != target_cap) {
      if (!points_.resize(target_cap)) {
        point_head_ = 0;
        point_count_ = 0;
        return;
      }
      point_head_ = 0;
      point_count_ = 0;
    }
    constexpr float kLorenzStep = 0.025f;
    constexpr int kMaxLorenzSteps = 8;
    if (!std::isfinite(sim_accum_) || sim_accum_ < 0.0f) sim_accum_ = 0.0f;
    if (std::isfinite(ctx.dt) && ctx.dt > 0.0f) {
      sim_accum_ += ctx.dt * speed_;
    }
    int steps = 0;
    while (sim_accum_ >= kLorenzStep && steps < kMaxLorenzSteps) {
      sim_accum_ -= kLorenzStep;
      this->step_();
      push_point_({x_, y_, z_});
      ++steps;
    }
    sim_accum_ = std::clamp(sim_accum_, 0.0f, kLorenzStep);
  }
  if (point_count_ < 2 || points_.empty()) return;
  float ax = wrap_cycles_rad(time, 0.2f);
  float ay = wrap_cycles_rad(time, 0.3f);
  float cx_r = std::cos(ax), sx_r = std::sin(ax);
  float cy_r = std::cos(ay), sy_r = std::sin(ay);
  const float z_center = std::max(1.0f, rho_ - 4.0f);
  const float scale =
      std::min(bounds.w, bounds.h) * 0.015f * (28.0f / std::max(28.0f, rho_));
  float ox = bounds.x + bounds.w * 0.5f, oy = bounds.y + bounds.h * 0.5f;
  auto project = [&](const Vec3& pt) -> Vec2 {
    const float pz = pt.z - z_center;
    const float y1 = pt.y * cx_r - pz * sx_r;
    const float z1 = pt.y * sx_r + pz * cx_r;
    const float x2 = pt.x * cy_r + z1 * sy_r;
    return {ox + x2 * scale, oy - y1 * scale};
  };
  const Stroke kLorenzStroke(0.60f, LineCap::ROUND, 0.60f);
  Vec2 prev_p = project(point_at_(0));
  const float inv_count = 1.0f / static_cast<float>(point_count_);
  for (size_t i = 1; i < point_count_; i++) {
    const Vec2 cur_p = project(point_at_(i));
    const float dx = cur_p.x - prev_p.x;
    const float dy = cur_p.y - prev_p.y;
    if (i + 1 < point_count_ && (dx * dx + dy * dy) < 2.25f) {
      continue;
    }
    canvas.stroke_line(prev_p, cur_p, kLorenzStroke,
                       get_color_(static_cast<float>(i) * inv_count));
    prev_p = cur_p;
  }
}

// ---------------------------------------------------------------------------
// FrizzleAnimationElement
// ---------------------------------------------------------------------------

void FrizzleAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                   float time, const FrameContext& /*ctx*/) {
  if (bounds.empty() || !canvas.is_visible(bounds)) return;
  auto clip = canvas.push_clip(bounds);
  if (clip.is_empty()) return;
  if (!std::isfinite(time)) time = 0.0f;
  const int count = std::clamp(count_, 1, 12);
  const uint32_t step =
      static_cast<uint32_t>(std::fmod(std::max(0.0f, time), 100000.0f) * 18.0f);
  const float cx = bounds.x + bounds.w * 0.5f;
  const float cy = bounds.y + bounds.h * 0.5f;
  const float max_reach = std::min(bounds.w, bounds.h);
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
      canvas.stroke_line(Vec2{x0, y0}, Vec2{next_x, next_y},
                         Stroke(0.60f, LineCap::ROUND, 0.60f),
                         get_color_(brightness));
      if (s == 2 && (animation_hash(seed + 77u) % 100u) < 60u) {
        float br_x =
            next_x +
            (((float)(animation_hash(seed + 83u) % 1000u) / 1000.0f) - 0.5f) *
                8.0f;
        float br_y =
            next_y +
            (((float)(animation_hash(seed + 89u) % 1000u) / 1000.0f) - 0.5f) *
                8.0f;
        canvas.stroke_line(Vec2{next_x, next_y}, Vec2{br_x, br_y},
                           Stroke(0.50f, LineCap::ROUND, 0.55f),
                           get_color_(0.55f));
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
  buf_width_ = 0;
  buf_height_ = 0;
  last_baked_splat_ = -1;
  AnimationElement::on_hide();
}

void SplatterAnimationElement::render_splat_(Canvas* canvas,
                                             const AnimationViewport& vp,
                                             uint32_t splat_id, float tau,
                                             bool to_canvas) {
  const int width = vp.width, height = vp.height;
  uint32_t cycle = splat_id;
  int k = static_cast<int>(splat_id % 7u);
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

  const int x_lo = to_canvas ? 0 : vp.x0();
  const int x_hi = to_canvas ? width - 1 : vp.x1() - 1;
  const int y_lo = to_canvas ? 0 : vp.y0();
  const int y_hi = to_canvas ? height - 1 : vp.y1() - 1;
  const int min_x = std::max(x_lo, (int)(cx - cur_r * 2.0f));
  const int max_x = std::min(x_hi, (int)(cx + cur_r * 2.0f));
  const int min_y = std::max(y_lo, (int)(cy - cur_r * 2.0f));
  const int max_y = std::min(y_hi, (int)(cy + cur_r * 2.0f));

  const float max_star_r = cur_r * 1.85f;
  const float max_star_r2 = max_star_r * max_star_r;
  for (int y = min_y; y <= max_y; ++y) {
    const float dy = static_cast<float>(y) - cy;
    const float dy2 = dy * dy;
    for (int x = min_x; x <= max_x; ++x) {
      const float dx = static_cast<float>(x) - cx;
      const float d2 = dx * dx + dy2;
      if (d2 > max_star_r2) continue;
      const float angle = fast_atan2(dy, dx);
      const float star = 1.0f + 0.35f * fast_sin(3.0f * angle + p1) +
                         0.30f * fast_cos(5.0f * angle + p2) +
                         0.20f * fast_sin(7.0f * angle + p3);
      const float r_limit = cur_r * star;
      if (d2 <= r_limit * r_limit) {
        if (to_canvas) {
          Color stored = color;
          stored.w = 1;
          canvas_[static_cast<size_t>(y) * static_cast<size_t>(width) +
                  static_cast<size_t>(x)] = stored;
        } else if (canvas != nullptr) {
          canvas->row_unchecked(vp.oy + y).set(vp.ox + x, color);
        }
      }
    }
  }

  const int num_droplets = 3;
  const float droplet_reach = 1.0f - fast_exp_neg(tau * 5.0f);
  for (int d = 0; d < num_droplets; ++d) {
    float fd = (float)d;
    float d_angle = fd * (TWO_PI_F / (float)num_droplets) +
                    0.8f * (animation_noise(d, 7, seed) - 0.5f);
    float travel = 1.0f + 2.0f * animation_noise(d, 8, seed);
    float d_dist = cur_r + travel * droplet_reach;
    int dx_p = (int)(cx + std::cos(d_angle) * d_dist);
    int dy_p = (int)(cy + std::sin(d_angle) * d_dist);
    if (to_canvas) {
      if (dx_p >= 0 && dx_p < width && dy_p >= 0 && dy_p < height) {
        Color stored = color;
        stored.w = 1;
        canvas_[static_cast<size_t>(dy_p) * static_cast<size_t>(width) +
                static_cast<size_t>(dx_p)] = stored;
      }
    } else if (canvas != nullptr && dx_p >= vp.x0() && dx_p < vp.x1() &&
               dy_p >= vp.y0() && dy_p < vp.y1()) {
      canvas->row_unchecked(vp.oy + dy_p).set(vp.ox + dx_p, color);
    }
  }
}

void SplatterAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                    float time, const FrameContext& ctx) {
  const AnimationViewport vp = animation_viewport(canvas, bounds);
  if (vp.empty()) return;
  if (!std::isfinite(time)) time = 0.0f;
  const int width = vp.width, height = vp.height;
  size_t size = 0;
  if (!checked_buffer_count<Color>(width, height, size)) return;
  const float splat_interval = 2.5f / (float)std::clamp(count_, 1, 8);
  const float safe_time = std::max(0.0f, time);
  const float splats_f = safe_time / splat_interval;
  const uint32_t current_splat =
      splats_f >= 16777216.0f ? 16777216u : static_cast<uint32_t>(splats_f);
  const float tau = std::max(
      0.0f, safe_time - static_cast<float>(current_splat) * splat_interval);

  if (!ctx.read_only) {
    if (canvas_.size() != size || buf_width_ != width ||
        buf_height_ != height) {
      if (!canvas_.assign(size, Color(0, 0, 0, 0))) {
        buf_width_ = 0;
        buf_height_ = 0;
        return;
      }
      buf_width_ = width;
      buf_height_ = height;
      last_baked_splat_ = -1;
    }

    // Bake missed splats into canvas, capped to avoid watchdog stalls after
    // long display-off periods or mid-run viewport changes. Rebase if count
    // shrank dynamically so subsequent splats do not stall.
    constexpr int64_t kMaxBakeSplats = 16;
    const int64_t target_splat = static_cast<int64_t>(current_splat);
    if (target_splat < last_baked_splat_) {
      last_baked_splat_ = target_splat - 1;
    }
    const int64_t first_bake =
        std::max<int64_t>(last_baked_splat_ + 1, target_splat - kMaxBakeSplats);
    for (int64_t s = first_bake; s < target_splat; ++s) {
      render_splat_(nullptr, vp, static_cast<uint32_t>(s), 1.0f, true);
      last_baked_splat_ = s;
    }

    if (tau >= 0.25f && target_splat > last_baked_splat_) {
      render_splat_(nullptr, vp, current_splat, 1.0f, true);
      last_baked_splat_ = target_splat;
    }
  }

  // Draw accumulated canvas if initialized for this viewport size
  if (canvas_.size() == size && buf_width_ == width && buf_height_ == height) {
    for (int y = vp.y0(); y < vp.y1(); ++y) {
      RowView row_view = canvas.row_unchecked(vp.oy + y);
      for (int x = vp.x0(); x < vp.x1(); ++x) {
        const Color c = canvas_[static_cast<size_t>(y) * width + x];
        if (c.w != 0) {
          row_view.set(vp.ox + x, Color(c.r, c.g, c.b));
        }
      }
    }
  }

  // Draw expanding active splat if not yet baked
  if (static_cast<int64_t>(current_splat) > last_baked_splat_) {
    render_splat_(&canvas, vp, current_splat, tau, false);
  }
}

}  // namespace esphome::elements
