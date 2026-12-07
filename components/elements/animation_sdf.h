#pragma once

#include <algorithm>

#include "animation_element.h"

namespace esphome::elements {

/// 2D raymarched soft shadows cast by drifting SDF obstacles around an orbiting
/// point light.
class ShadowsAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;

  const char* get_type_name() const override { return "shadows_animation"; }

  void set_count(int count) { count_ = std::clamp(count, 1, 8); }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 0.6f; }

 private:
  int count_{4};
};

/// Rising and merging smooth-boolean SDF wax blobs with top/bottom pools.
class LavaLampAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;

  const char* get_type_name() const override { return "lavalamp_animation"; }

  void set_count(int count) { count_ = std::clamp(count, 1, 10); }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 0.45f; }

 private:
  int count_{5};
};

/// N-fold dihedral polar kaleidoscope over drifting glowing SDF primitives.
class KaleidoscopeAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;

  const char* get_type_name() const override {
    return "kaleidoscope_animation";
  }

  void set_count(int count) { count_ = std::clamp(count, 3, 16); }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 0.5f; }

 private:
  int count_{6};
};

/// Smooth SDF shape morphing across circle, triangle, rounded box, hexagon,
/// and 5-point star with outward-marching contour rings.
class MorphAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;

  const char* get_type_name() const override { return "morph_animation"; }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 0.7f; }
};

/// Panning tiled quarter-circle Truchet maze with smooth 90-degree tile spins
/// and traveling pulse highlights.
class TruchetAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;

  const char* get_type_name() const override { return "truchet_animation"; }

  void set_count(int count) { count_ = std::clamp(count, 1, 12); }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 0.65f; }

 private:
  int count_{4};
};

/// Drifting topographic elevation isoline map colored by height.
class TopoAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;

  const char* get_type_name() const override { return "topo_animation"; }

  void set_count(int count) { count_ = std::clamp(count, 2, 12); }
  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  float get_time_scale_() const override { return 0.45f; }

 private:
  int count_{5};
};

}  // namespace esphome::elements
