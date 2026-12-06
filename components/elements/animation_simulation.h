#pragma once

#include <cstdint>
#include <deque>
#include <vector>

#include "animation_element.h"

namespace esphome::elements {

class MatrixAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "matrix_animation"; }

  void set_density(float density) { density_ = density; }
  void set_length(float length) { length_ = length; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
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

  void set_strength(float strength) { strength_ = strength; }
  void set_cooling(float cooling) { cooling_ = cooling; }

  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float strength_{0.98f};
  float cooling_{0.02f};
  float sim_accum_{0.0f};
  uint32_t step_count_{0};
  RAMBuffer<uint8_t> heat_buffer_;
  RAMBuffer<uint8_t> next_heat_;
  float get_time_scale_() const override { return 5.0f; }
};

class StarsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "stars_animation"; }

  void set_density(float density) { density_ = density; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float density_{0.05f};
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class LorenzAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "lorenz_animation"; }

  void set_length(int length) { length_ = length; }
  void set_sigma(float sigma) { sigma_ = sigma; }
  void set_rho(float rho) { rho_ = rho; }
  void set_beta(float beta) { beta_ = beta; }

  void on_show() override;
  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  void step_();

  std::deque<Vec3> points_;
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

  void set_count(int count) { count_ = count; }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{6};
  float get_time_scale_() const override { return 1.0f / 2.0f; }
};

class SplatterAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "splatter_animation"; }

  void set_count(int count) { count_ = count; }
  void on_show() override;
  void on_hide() override;
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{5};
  float get_time_scale_() const override { return 1.0f / 3.0f; }
  RAMBuffer<Color> canvas_;
  int64_t last_baked_splat_{-1};
  uint32_t activation_seed_{0};
  void render_splat_(display::Display* display, const display::Rect& bounds,
                     uint32_t splat_id, float tau, bool to_canvas);
};

}  // namespace esphome::elements
