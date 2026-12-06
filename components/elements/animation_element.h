#pragma once

#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>

#include "color.h"
#include "element.h"

namespace esphome::elements {

inline constexpr float PI_F = std::numbers::pi_v<float>;
inline constexpr float TWO_PI_F = 2.0f * PI_F;

struct Vec3 {
  float x, y, z;
};

inline uint32_t animation_hash(uint32_t v) {
  v ^= v >> 16;
  v *= 0x85ebca6b;
  v ^= v >> 13;
  v *= 0xc2b2ae35;
  v ^= v >> 16;
  return v;
}

inline float animation_noise(int x, int y, uint32_t seed) {
  uint32_t val = animation_hash(seed + static_cast<uint32_t>(y) * 10000u +
                                static_cast<uint32_t>(x));
  return (val % 1000) / 1000.0f;
}

inline float animation_fract(float v) { return v - std::floor(v); }

class AnimationElement : public Element {
 public:
  using Element::Element;

  void set_color_scheme(const ColorScheme* color_scheme) {
    color_scheme_ = color_scheme;
  }
  void set_speed(float speed) { speed_ = speed; }

  void draw(display::Display& display, const display::Rect& bounds,
            const FrameContext& ctx) override;
  virtual void draw(display::Display& display, const display::Rect& bounds,
                    float time, const FrameContext& ctx) = 0;

  void on_show() override;

 protected:
  const ColorScheme* color_scheme_{nullptr};
  uint32_t start_time_{0};
  float speed_{1.0f};

  Color get_color_(float p) const {
    return (color_scheme_ != nullptr ? color_scheme_ : &default_color_scheme_())
        ->get_color(p);
  }
  virtual float get_time_scale_() const { return 1.0f; }

 private:
  static const ColorScheme& default_color_scheme_();
};

class CustomAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "custom_animation"; }

  using DrawFunction = std::function<void(
      CustomAnimationElement&, display::Display&, const display::Rect&, float)>;
  using PredicateFunction = std::function<bool(const CustomAnimationElement&)>;

  void set_draw(DrawFunction draw) { draw_ = std::move(draw); }
  void set_is_active(PredicateFunction is_active) {
    is_active_ = std::move(is_active);
  }

  void draw(display::Display& display, const display::Rect& bounds, float time,
            const FrameContext& ctx) override;

  bool is_active() override;

 protected:
  DrawFunction draw_{test_draw_};
  PredicateFunction is_active_;

  static void test_draw_(CustomAnimationElement& element,
                         display::Display& display, const display::Rect& bounds,
                         float time);
};

}  // namespace esphome::elements
