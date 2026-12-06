#include "animation_element.h"

#include <cmath>

#include "color.h"
#include "display.h"
#include "esphome/core/color.h"
#include "esphome/core/helpers.h"

namespace esphome::elements {

namespace {
constexpr Color DEFAULT_COLORS[] PROGMEM = {{0x00, 0x00, 0x00, 0x00},
                                            {0xff, 0xff, 0xff, 0x00}};
const ColorScheme DEFAULT_SCHEME = ColorScheme(DEFAULT_COLORS, 2);
}  // namespace

// ---------------------------------------------------------------------------
// AnimationElement
// ---------------------------------------------------------------------------

void AnimationElement::draw(display::Display& display,
                            const display::Rect& bounds,
                            const FrameContext& ctx) {
  if (color_scheme_ == nullptr) set_color_scheme(&DEFAULT_SCHEME);
  const float elapsed_s =
      ctx.frame_time >= start_time_
          ? static_cast<float>(ctx.frame_time - start_time_) / 1000.0f
          : 0.0f;
  float time = elapsed_s * speed_ * get_time_scale_();
  draw(display, bounds, time, ctx);
}

void AnimationElement::on_show() {
  start_time_ = millis();
  Element::on_show();
}

// ---------------------------------------------------------------------------
// CustomAnimationElement
// ---------------------------------------------------------------------------

void CustomAnimationElement::draw(display::Display& display,
                                  const display::Rect& bounds, float time,
                                  const FrameContext& /*ctx*/) {
  if (draw_) {
    ScopedDisplayClip clip(display, bounds);
    draw_(*this, display, bounds, time);
  }
}

bool CustomAnimationElement::is_active() {
  if (is_active_) {
    return is_active_(*this);
  }
  return AnimationElement::is_active();
}

void CustomAnimationElement::test_draw_(CustomAnimationElement& /*element*/,
                                        display::Display& display,
                                        const display::Rect& bounds,
                                        float time) {
  int center_x = bounds.w / 2;
  int center_y = bounds.h / 2;
  float delta = std::fmod(time / 2.0f, TWO_PI_F);
  int x1 = center_x;
  int y1 = (center_y * std::sin(delta)) + center_y;
  for (int i = 1; i <= 0xff; i++) {
    float t = TWO_PI_F * i / 255.0f;
    float r;
    float g;
    float b;
    hsv_to_rgb(360 * i / 0xff, 1.0f, 1.0f, r, g, b);
    int x2 = (center_x * std::sin(2.0f * t)) + center_x;
    int y2 = (center_y * std::sin((3.0f * t) + delta)) + center_y;
    display.line(bounds.x + x1, bounds.y + y1, bounds.x + x2, bounds.y + y2,
                 Color(0xff * r, 0xff * g, 0xff * b));
    x1 = x2;
    y1 = y2;
  }
}

}  // namespace esphome::elements
