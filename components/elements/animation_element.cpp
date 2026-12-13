#include "animation_element.h"

namespace esphome::elements {

namespace {
constexpr Color DEFAULT_COLORS[] PROGMEM = {
    {0x00, 0x00, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x00},
    {0x10, 0x10, 0x10, 0x00}, {0x19, 0x19, 0x19, 0x00},
    {0x21, 0x21, 0x21, 0x00}, {0x29, 0x29, 0x29, 0x00},
    {0x31, 0x31, 0x31, 0x00}, {0x3a, 0x3a, 0x3a, 0x00},
    {0x42, 0x42, 0x42, 0x00}, {0x4a, 0x4a, 0x4a, 0x00},
    {0x52, 0x52, 0x52, 0x00}, {0x5a, 0x5a, 0x5a, 0x00},
    {0x63, 0x63, 0x63, 0x00}, {0x6b, 0x6b, 0x6b, 0x00},
    {0x73, 0x73, 0x73, 0x00}, {0x7b, 0x7b, 0x7b, 0x00},
    {0x84, 0x84, 0x84, 0x00}, {0x8c, 0x8c, 0x8c, 0x00},
    {0x94, 0x94, 0x94, 0x00}, {0x9c, 0x9c, 0x9c, 0x00},
    {0xa5, 0xa5, 0xa5, 0x00}, {0xad, 0xad, 0xad, 0x00},
    {0xb5, 0xb5, 0xb5, 0x00}, {0xbd, 0xbd, 0xbd, 0x00},
    {0xc5, 0xc5, 0xc5, 0x00}, {0xce, 0xce, 0xce, 0x00},
    {0xd6, 0xd6, 0xd6, 0x00}, {0xde, 0xde, 0xde, 0x00},
    {0xe6, 0xe6, 0xe6, 0x00}, {0xef, 0xef, 0xef, 0x00},
    {0xf7, 0xf7, 0xf7, 0x00}, {0xff, 0xff, 0xff, 0x00},
};
const ColorScheme DEFAULT_SCHEME = ColorScheme(
    DEFAULT_COLORS, sizeof(DEFAULT_COLORS) / sizeof(DEFAULT_COLORS[0]));
}  // namespace

// ---------------------------------------------------------------------------
// AnimationElement
// ---------------------------------------------------------------------------

const ColorScheme& AnimationElement::default_color_scheme_() {
  return DEFAULT_SCHEME;
}

void AnimationElement::draw(Canvas& canvas, const Rect<float>& bounds,
                            const FrameContext& ctx) {
  const uint32_t step = elapsed_ms(ctx.frame_time, last_frame_time_);
  const uint64_t total_ms = elapsed_ms_accum_ + step;
  if (!ctx.read_only && step > 0) {
    elapsed_ms_accum_ = total_ms;
    last_frame_time_ = ctx.frame_time;
  }
  const float elapsed_s = static_cast<float>(total_ms) / 1000.0f;
  float time = elapsed_s * speed_ * get_time_scale_();
  if (!std::isfinite(time)) time = 0.0f;
  draw(canvas, bounds, time, ctx);
}

void AnimationElement::on_show() {
  start_time_ = millis();
  last_frame_time_ = start_time_;
  elapsed_ms_accum_ = 0;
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
