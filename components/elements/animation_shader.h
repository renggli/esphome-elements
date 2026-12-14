#pragma once

#include <algorithm>

#include "animation_element.h"

namespace esphome::elements {

class MetaballsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "meatballs_animation"; }

  void set_count(int count) { set_locked_(count_, std::max(1, count)); }
  void on_hide() override {
    scratch_.reset();
    Element::on_hide();
  }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{3};
  RAMBuffer<float> scratch_;
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class PlasmaAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "plasma_animation"; }

  void on_hide() override {
    col_scratch_.reset();
    Element::on_hide();
  }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  RAMBuffer<float> col_scratch_;
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class RipplesAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "ripples_animation"; }

  void set_count(int count) { set_locked_(count_, std::max(1, count)); }
  void on_hide() override {
    scratch_.reset();
    Element::on_hide();
  }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{8};
  RAMBuffer<float> scratch_;
};

class SpiralAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "spiral_animation"; }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class VoronoiAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "voronoi_animation"; }

  void set_count(int count) { set_locked_(count_, std::max(1, count)); }
  void on_hide() override {
    scratch_.reset();
    Element::on_hide();
  }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{5};
  RAMBuffer<float> scratch_;
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class InterferenceAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override {
    return "interference_animation";
  }

  void set_count(int count) { set_locked_(count_, std::max(1, count)); }
  void on_hide() override {
    scratch_.reset();
    Element::on_hide();
  }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{3};
  RAMBuffer<float> scratch_;
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class JuliaAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "julia_animation"; }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 5.0f; }
};

class TunnelAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "tunnel_animation"; }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f / 2.0f; }
};

class WaveAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "wave_animation"; }

  void on_hide() override {
    sin_x_scratch_.reset();
    Element::on_hide();
  }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  RAMBuffer<float> sin_x_scratch_;
  float get_time_scale_() const override { return 1.0f / 3.0f; }
};

class CausticsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "caustics_animation"; }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 1.0f; }
};

class ClockworkAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "clockwork_animation"; }

  void set_count(int count) { set_locked_(count_, std::max(1, count)); }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  int count_{3};
  float get_time_scale_() const override { return 1.0f / 3.0f; }
};

class SpectralAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "spectral_animation"; }

  void set_length(float length) {
    set_locked_(length_, min_finite(length, 1.0f, 12.0f));
  }
  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float length_{12.0f};
  float get_time_scale_() const override { return 1.0f / 3.0f; }
};

}  // namespace esphome::elements
