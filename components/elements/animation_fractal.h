#pragma once

#include <cstdint>

#include "animation_element.h"

namespace esphome::elements {

enum class FractalFormula : uint8_t {
  JULIA,
  MANDELBROT,
  SIERPINSKI,
  TREE,
  NEWTON,
  KOCH,
};

enum class FractalColoring : uint8_t {
  SMOOTH,
  ORBIT_TRAP,
};

/// Unified 2D fractal animation supporting multiple escape-time, root-finding,
/// and recursive geometric formulas with smooth or orbit-trap shading.
class FractalAnimationElement : public AnimationElement {
 public:
  using AnimationElement::AnimationElement;
  const char* get_type_name() const override { return "fractal_animation"; }

  void set_formula(FractalFormula formula) { set_locked_(formula_, formula); }
  void set_coloring(FractalColoring coloring) {
    set_locked_(coloring_, coloring);
  }

  void draw(Canvas& canvas, const Rect<float>& bounds, float time,
            const FrameContext& ctx) override;

 protected:
  FractalFormula formula_{FractalFormula::JULIA};
  FractalColoring coloring_{FractalColoring::SMOOTH};
};

}  // namespace esphome::elements
