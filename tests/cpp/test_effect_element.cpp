#include "effect_element.h"
#include "mocks/test_helpers.h"
#include "rectangle_element.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(EffectElement, PulseBlinkAndZeroAlphaCull) {
  MockElement child(nullptr, nullptr, true, false);

  // 1. BLINK switches between max_alpha and min_alpha according to duty_cycle.
  EffectElement blink(nullptr, nullptr);
  blink.set_element(&child);
  blink.set_effect(EffectType::BLINK);
  blink.set_period(1000);
  blink.set_duty_cycle(0.5f);
  blink.set_min_alpha(0.0f);
  blink.set_max_alpha(1.0f);
  blink.update_visibility(true);

  const Rect<float> bounds{0, 0, 12, 12};
  TestCanvas c_on(12, 12);
  blink.update_state(make_ctx(0));
  blink.draw(c_on, bounds, make_ctx(0));
  EXPECT_EQ(child.draw_bounds.size(), 1u);

  // When alpha == 0.0f in the off half of blink, child draw is culled.
  TestCanvas c_off(12, 12);
  blink.update_state(make_ctx(600));
  blink.draw(c_off, bounds, make_ctx(600));
  EXPECT_EQ(child.draw_bounds.size(), 1u);

  // 2. PULSE modulates child intensity smoothly over period.
  RectangleElement rect(nullptr, nullptr);
  rect.set_fill_color(Color::WHITE);
  rect.set_border_width(0.0f);

  EffectElement pulse(nullptr, nullptr);
  pulse.set_element(&rect);
  pulse.set_effect(EffectType::PULSE);
  pulse.set_period(1000);
  pulse.set_min_alpha(0.1f);
  pulse.set_max_alpha(1.0f);
  pulse.update_visibility(true);

  TestCanvas p0(8, 8);
  pulse.draw(p0, Rect<float>{0, 0, 8, 8}, make_ctx(0));
  TestCanvas p_mid(8, 8);
  pulse.draw(p_mid, Rect<float>{0, 0, 8, 8}, make_ctx(500));

  EXPECT_GT(p0.get_pixel(4, 4).r, 0u);
  EXPECT_LT(p0.get_pixel(4, 4).r, 110u);
  EXPECT_EQ(p_mid.get_pixel(4, 4).r, 255u);
}

TEST(EffectElement, FadeInAndFadeOutCompleteOnceAndRespectReadOnly) {
  RectangleElement rect(nullptr, nullptr);
  rect.set_fill_color(Color(0, 200, 255));
  rect.set_border_width(0.0f);

  EffectElement fade_in(nullptr, nullptr);
  fade_in.set_element(&rect);
  fade_in.set_effect(EffectType::FADE_IN);
  fade_in.set_duration(400);
  fade_in.set_easing(TransitionEasing::LINEAR);
  int done = 0;
  fade_in.add_on_complete_callback([&](Element*) { done++; });
  fade_in.update_visibility(true);
  EXPECT_TRUE(fade_in.can_complete());

  const Rect<float> bounds{0, 0, 8, 8};
  fade_in.update_state(make_ctx(0));
  FrameContext ro = make_ctx(500);
  ro.read_only = true;
  fade_in.update_state(ro);
  EXPECT_EQ(done, 0);

  TestCanvas c_half(8, 8);
  fade_in.update_state(make_ctx(200));
  fade_in.draw(c_half, bounds, make_ctx(200));
  EXPECT_EQ(done, 0);
  EXPECT_GT(c_half.get_pixel(4, 4).b, 50);
  EXPECT_LT(c_half.get_pixel(4, 4).b, 255);

  fade_in.update_state(make_ctx(450));
  fade_in.update_state(make_ctx(600));
  EXPECT_EQ(done, 1);

  EffectElement fade_out(nullptr, nullptr);
  fade_out.set_element(&rect);
  fade_out.set_effect(EffectType::FADE_OUT);
  fade_out.set_duration(400);
  fade_out.set_easing(TransitionEasing::LINEAR);
  fade_out.update_visibility(true);
  TestCanvas f0(8, 8), f1(8, 8);
  fade_out.draw(f0, bounds, make_ctx(0));
  fade_out.draw(f1, bounds, make_ctx(400));
  EXPECT_EQ(f0.get_pixel(4, 4).b, 255);
  EXPECT_EQ(f1.get_pixel(4, 4).b, 0);
}

TEST(TransformElement, TranslationFastPathScaleRotationAndNaNSafety) {
  RectangleElement rect(nullptr, nullptr);
  rect.set_fill_color(Color(255, 0, 0));
  rect.set_border_width(0.0f);

  // 1. Translation fast path shifts drawing bounds via ScopedTransform.
  TransformElement tx(nullptr, nullptr);
  tx.set_element(&rect);
  tx.offset_x()->set_static(4.0f);
  tx.offset_y()->set_static(2.0f);
  tx.update_visibility(true);
  TestCanvas c_tx(16, 16);
  tx.draw(c_tx, Rect<float>{2, 2, 4, 4}, make_ctx(0));
  EXPECT_EQ(c_tx.get_pixel(2, 2), Color::BLACK);
  EXPECT_EQ(c_tx.get_pixel(7, 5), Color(255, 0, 0));

  // 2. Dynamic angle lambda rotates vertical bar by 90 degrees into horizontal.
  RectangleElement bar(nullptr, nullptr);
  bar.set_fill_color(Color(0, 255, 0));
  bar.set_border_width(0.0f);

  float dynamic_angle = 0.0f;
  TransformElement rot(nullptr, nullptr);
  rot.set_element(&bar);
  rot.angle()->set_fn([&]() { return dynamic_angle; });
  rot.set_filter(FilterMode::NEAREST);
  rot.update_visibility(true);

  const Rect<float> b_rect{4, 6, 8, 4};  // wide horizontal bar before rot
  TestCanvas r0(16, 16);
  rot.update_state(make_ctx(0));
  rot.draw(r0, b_rect, make_ctx(0));
  EXPECT_EQ(r0.get_pixel(5, 7), Color(0, 255, 0));
  EXPECT_EQ(r0.get_pixel(8, 4), Color::BLACK);

  dynamic_angle = 90.0f;
  TestCanvas r90(16, 16);
  rot.update_state(make_ctx(16));
  rot.draw(r90, b_rect, make_ctx(16));
  // Rotating wide 8x4 bar by 90 deg makes it tall 4x8 spanning y in [4..11].
  EXPECT_EQ(r90.get_pixel(7, 4), Color(0, 255, 0));
  EXPECT_EQ(r90.get_pixel(4, 7), Color::BLACK);

  // 3. Read-only snapshot and NaN binding fall back safely without crash.
  dynamic_angle = NAN;
  FrameContext ro = make_ctx(32);
  ro.read_only = true;
  TestCanvas r_nan(16, 16);
  rot.draw(r_nan, b_rect, ro);
  EXPECT_EQ(r_nan.get_pixel(7, 4), Color(0, 255, 0));
}

TEST(EffectElement, BlinkAndFadeSurviveHalfRangeRollover) {
  RectangleElement rect(nullptr, nullptr);
  rect.set_fill_color(Color::WHITE);
  rect.set_border_width(0.0f);

  // 1. BLINK keeps alternating past 2^31 ms.
  EffectElement blink(nullptr, nullptr);
  blink.set_element(&rect);
  blink.set_effect(EffectType::BLINK);
  blink.set_period(1000);
  blink.set_duty_cycle(0.5f);
  esphome::test::g_mock_millis = 0;
  blink.update_visibility(true);
  blink.update_state(make_ctx(0));
  blink.update_state(make_ctx(0x40000000u));
  blink.update_state(
      make_ctx(0x80000100u));  // 2147483904 ms -> %1000 = 904ms (off)

  TestCanvas c_off(8, 8);
  blink.draw(c_off, Rect<float>{0, 0, 8, 8}, make_ctx(0x80000100u));
  EXPECT_EQ(c_off.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);

  blink.update_state(make_ctx(0x80000100u + 200u));  // -> %1000 = 104ms (on)
  TestCanvas c_on(8, 8);
  blink.draw(c_on, Rect<float>{0, 0, 8, 8}, make_ctx(0x80000100u + 200u));
  EXPECT_EQ(c_on.pixel_count_in(Rect<int>{0, 0, 8, 8}), 64);

  // 2. Completed FADE_IN stays at max_alpha past 2^31 ms.
  EffectElement fade(nullptr, nullptr);
  fade.set_element(&rect);
  fade.set_effect(EffectType::FADE_IN);
  fade.set_duration(100);
  esphome::test::g_mock_millis = 0;
  fade.update_visibility(true);
  fade.update_state(make_ctx(0));
  fade.update_state(make_ctx(150));

  TestCanvas c_fade(8, 8);
  fade.draw(c_fade, Rect<float>{0, 0, 8, 8}, make_ctx(0x80000100u));
  EXPECT_EQ(c_fade.get_pixel(4, 4), Color::WHITE);
}

TEST(TransformElement, DrawUpdatesBindingsNeutralShowSeedsAndHugeBoundsSafe) {
  RectangleElement rect(nullptr, nullptr);
  rect.set_fill_color(Color(255, 0, 0));
  rect.set_border_width(0.0f);

  // 1. Display-driven draw() calls without update_state() must refresh
  // bindings on new frame_time.
  float dyn_x = 0.0f;
  TransformElement tx(nullptr, nullptr);
  tx.set_element(&rect);
  tx.offset_x()->set_fn([&]() { return dyn_x; });
  tx.update_visibility(true);

  TestCanvas c0(16, 16), c1(16, 16);
  tx.draw(c0, Rect<float>{2, 2, 4, 4}, make_ctx(0));
  EXPECT_EQ(c0.get_pixel(3, 3), Color(255, 0, 0));

  dyn_x = 6.0f;
  tx.draw(c1, Rect<float>{2, 2, 4, 4}, make_ctx(100));
  EXPECT_EQ(c1.get_pixel(3, 3), Color::BLACK);
  EXPECT_EQ(c1.get_pixel(9, 3), Color(255, 0, 0));

  // 2. snap_on_show = false seeds neutral identity values (0 offset, 1 scale).
  TransformElement smoothed(nullptr, nullptr);
  smoothed.set_element(&rect);
  smoothed.offset_x()->set_static(10.0f);
  smoothed.offset_x()->set_smoothing({.mode = SmoothingMode::LINEAR,
                                      .duration_s = 1.0f,
                                      .snap_on_show = false});
  smoothed.scale_x()->set_static(2.0f);
  smoothed.scale_x()->set_smoothing({.mode = SmoothingMode::LINEAR,
                                     .duration_s = 1.0f,
                                     .snap_on_show = false});
  smoothed.update_visibility(true);
  smoothed.update_state(make_ctx(0));
  EXPECT_NEAR(smoothed.offset_x()->current_smoothed(), 0.0f, 1e-4f);
  EXPECT_NEAR(smoothed.scale_x()->current_smoothed(), 1.0f, 1e-4f);

  // 3. Empty/clipped canvas and huge bounds must not allocate or overflow
  // ceil->int.
  TransformElement huge(nullptr, nullptr);
  huge.set_element(&rect);
  huge.set_scale(2.0f);
  huge.update_visibility(true);
  Surface invalid_surf;
  Canvas empty_canvas(invalid_surf);
  huge.draw(empty_canvas, Rect<float>{0, 0, 16, 16}, make_ctx(0));
  TestCanvas tiny(8, 8);
  huge.draw(tiny, Rect<float>{0, 0, 1e20f, 1e20f}, make_ctx(16));

  // 4. Uniform scale evaluates scale_x lambda once per frame and scales both
  // axes equally.
  int scale_calls = 0;
  TransformElement uniform(nullptr, nullptr);
  uniform.set_element(&rect);
  uniform.set_uniform_scale(true);
  uniform.scale_x()->set_fn([&]() {
    ++scale_calls;
    return 0.5f;
  });
  uniform.scale_y()->set_fn([&]() -> float {
    scale_calls += 100;
    return 2.0f;
  });
  uniform.update_visibility(true);
  TestCanvas u_canvas(16, 16);
  uniform.update_state(make_ctx(50));
  uniform.draw(u_canvas, Rect<float>{0, 0, 16, 16}, make_ctx(50));
  EXPECT_EQ(scale_calls, 1);
  EXPECT_GT(u_canvas.pixel_count_in(Rect<int>{4, 4, 8, 8}), 0);
  EXPECT_EQ(u_canvas.pixel_count_in(Rect<int>{0, 0, 3, 16}), 0);

  // 5. Non-uniform scale and zero-scale early-out.
  TransformElement asym(nullptr, nullptr);
  asym.set_element(&rect);
  asym.scale_x()->set_static(2.0f);
  asym.scale_y()->set_static(0.5f);
  asym.update_visibility(true);
  TestCanvas asym_c(16, 16);
  asym.update_state(make_ctx(60));
  asym.draw(asym_c, Rect<float>{4, 4, 4, 4}, make_ctx(60));
  EXPECT_GT(asym_c.pixel_count_in(Rect<int>{2, 5, 8, 2}), 0);
  EXPECT_EQ(asym_c.pixel_count_in(Rect<int>{0, 0, 16, 4}), 0);

  TransformElement zero_s(nullptr, nullptr);
  zero_s.set_element(&rect);
  zero_s.set_scale(0.0f);
  zero_s.update_visibility(true);
  TestCanvas zero_c(16, 16);
  zero_s.update_state(make_ctx(70));
  zero_s.draw(zero_c, Rect<float>{4, 4, 4, 4}, make_ctx(70));
  EXPECT_EQ(zero_c.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
}

}  // namespace esphome::elements::test
