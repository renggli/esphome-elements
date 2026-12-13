#pragma once

#include <algorithm>
#include <cstdint>

#include "animation_element.h"

namespace esphome::elements {

class MatrixAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "matrix_animation"; }

  void set_density(float density) {
    set_locked_(density_, clamp_finite(density, 0.0f, 1.0f, 0.5f));
  }
  void set_length(float length) {
    set_locked_(length_, min_finite(length, 1.0f, 10.0f));
  }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float length_{10.0f};
  float density_{0.5f};
  float get_time_scale_() const override { return 1.0f / 2.5f; }
};

class FireAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "fire_animation"; }

  void set_strength(float strength) {
    set_locked_(strength_, clamp_finite(strength, 0.0f, 5.0f, 0.98f));
  }
  void set_cooling(float cooling) {
    set_locked_(cooling_, clamp_finite(cooling, 0.0f, 1.0f, 0.02f));
  }

  void on_hide() override;
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float strength_{0.98f};
  float cooling_{0.02f};
  float sim_accum_{0.0f};
  uint32_t step_count_{0};
  RAMBuffer<uint8_t> heat_buffer_;
  RAMBuffer<uint8_t> next_heat_;
  int buf_width_{0};
  int buf_height_{0};
  float get_time_scale_() const override { return 5.0f; }
};

class StarsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "stars_animation"; }

  void set_density(float density) {
    set_locked_(density_, clamp_finite(density, 0.0f, 1.0f, 0.05f));
  }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float density_{0.05f};
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class LorenzAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "lorenz_animation"; }

  void set_length(int length) {
    set_locked_(length_, std::clamp(length, 10, 1000));
  }
  void set_sigma(float sigma) {
    set_locked_(sigma_, clamp_finite(sigma, 0.1f, 50.0f, 10.0f));
  }
  void set_rho(float rho) {
    set_locked_(rho_, clamp_finite(rho, 0.1f, 100.0f, 28.0f));
  }
  void set_beta(float beta) {
    set_locked_(beta_, clamp_finite(beta, 0.1f, 20.0f, 8.0f / 3.0f));
  }

  void on_show() override;
  void on_hide() override;
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  void step_();
  void push_point_(const Vec3& pt);
  const Vec3& point_at_(size_t idx) const {
    return points_[(point_head_ + idx) % points_.size()];
  }

  RAMBuffer<Vec3> points_;
  size_t point_head_{0};
  size_t point_count_{0};
  float x_{0.1f}, y_{0.0f}, z_{0.0f};
  float sim_accum_{0.0f};
  int length_{300};
  float sigma_{10.0f};
  float rho_{28.0f};
  float beta_{8.0f / 3.0f};
  float get_time_scale_() const override { return 1.0f / 10.0f; }
};

class FrizzleAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "frizzle_animation"; }

  void set_count(int count) { set_locked_(count_, std::max(1, count)); }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{6};
  float get_time_scale_() const override { return 1.0f / 2.0f; }
};

class SplatterAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "splatter_animation"; }

  void set_count(int count) { set_locked_(count_, std::max(1, count)); }
  void on_show() override;
  void on_hide() override;
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{5};
  float get_time_scale_() const override { return 1.0f / 3.0f; }
  RAMBuffer<Color> canvas_;
  int buf_width_{0};
  int buf_height_{0};
  int64_t last_baked_splat_{-1};
  uint32_t activation_seed_{0};
  void render_splat_(Canvas* canvas, const AnimationViewport& vp,
                     uint32_t splat_id, float tau, bool to_canvas);
};

}  // namespace esphome::elements
