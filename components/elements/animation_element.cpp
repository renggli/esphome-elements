#include "animation_element.h"

namespace esphome::elements {

namespace {
constexpr Color DEFAULT_COLORS[] PROGMEM = {{0x00, 0x00, 0x00, 0x00},
                                            {0xff, 0xff, 0xff, 0x00}};
const ColorScheme DEFAULT_SCHEME = ColorScheme(DEFAULT_COLORS, 2);
}  // namespace

// ---------------------------------------------------------------------------
// AnimationElement
// ---------------------------------------------------------------------------

const ColorScheme& AnimationElement::default_color_scheme_() {
  return DEFAULT_SCHEME;
}

void AnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                            const FrameContext& ctx) {
  const float elapsed_s =
      static_cast<float>(elapsed_ms(ctx.frame_time, start_time_)) / 1000.0f;
  float time = elapsed_s * speed_ * get_time_scale_();
  draw(canvas, bounds, time, ctx);
}

void AnimationElement::on_show() {
  start_time_ = millis();
  Element::on_show();
}

// ---------------------------------------------------------------------------
// CustomAnimationElement
// ---------------------------------------------------------------------------

void CustomAnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                                  float time, const FrameContext& /*ctx*/) {
  if (draw_) {
    auto clip = canvas.push_clip(bounds);
    if (!clip.is_empty()) {
      draw_(*this, canvas, bounds, time);
    }
  }
}

bool CustomAnimationElement::is_active() {
  if (is_active_) {
    return is_active_(*this);
  }
  return AnimationElement::is_active();
}

void CustomAnimationElement::test_draw_(CustomAnimationElement& /*element*/,
                                        Canvas& canvas,
                                        const Rect<float>& bounds, float time) {
  const float center_x = bounds.x + bounds.w * 0.5f;
  const float center_y = bounds.y + bounds.h * 0.5f;
  const float half_w = bounds.w * 0.5f;
  const float half_h = bounds.h * 0.5f;
  const float delta = std::fmod(time / 2.0f, TWO_PI_F);
  const Stroke kCurveStroke(0.60f, LineCap::ROUND, 0.60f);
  float x1 = center_x;
  float y1 = half_h * std::sin(delta) + center_y;
  for (int i = 1; i <= 0xff; i++) {
    const float t = TWO_PI_F * static_cast<float>(i) / 255.0f;
    float r;
    float g;
    float b;
    hsv_to_rgb(360 * i / 0xff, 1.0f, 1.0f, r, g, b);
    const float x2 = half_w * std::sin(2.0f * t) + center_x;
    const float y2 = half_h * std::sin((3.0f * t) + delta) + center_y;
    const float dx = x2 - x1;
    const float dy = y2 - y1;
    if (i < 0xff && (dx * dx + dy * dy) < 1.0f) {
      continue;
    }
    canvas.stroke_line(Vec2{x1, y1}, Vec2{x2, y2}, kCurveStroke,
                       Color(0xff * r, 0xff * g, 0xff * b));
    x1 = x2;
    y1 = y2;
  }
}

}  // namespace esphome::elements
