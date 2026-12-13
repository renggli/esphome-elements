#include "bar_element.h"
#include "container_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(ContainerElement, ActiveAndCompleteModes) {
  MockElement a(nullptr, nullptr, true, true);
  MockElement b(nullptr, nullptr, false, true);

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&a);
  overlay.add_element(&b);

  overlay.set_active_mode(ActiveMode::ALWAYS);
  EXPECT_TRUE(overlay.is_active());
  overlay.set_active_mode(ActiveMode::ANY);
  EXPECT_TRUE(overlay.is_active());
  overlay.set_active_mode(ActiveMode::ALL);
  EXPECT_FALSE(overlay.is_active());
  b.active_ = true;
  EXPECT_TRUE(overlay.is_active());
  overlay.set_active_mode(ActiveMode::NEVER);
  EXPECT_FALSE(overlay.is_active());

  int completed = 0;
  overlay.add_on_complete_callback([&](Element*) { completed++; });
  overlay.update_visibility(true);

  overlay.set_complete_mode(CompleteMode::NEVER);
  EXPECT_FALSE(overlay.can_complete());
  overlay.on_child_complete(&a);
  EXPECT_EQ(completed, 0);

  overlay.set_complete_mode(CompleteMode::ANY);
  EXPECT_TRUE(overlay.can_complete());
  overlay.on_child_complete(&a);
  EXPECT_EQ(completed, 1);

  overlay.set_complete_mode(CompleteMode::ALL);
  overlay.on_show();
  overlay.on_child_complete(&a);
  EXPECT_EQ(completed, 1);
  overlay.on_child_complete(&b);
  EXPECT_EQ(completed, 2);
}

TEST(OverlayElement, DrawsAllChildrenWithParentBounds) {
  MockElement a, b;
  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&a);
  overlay.add_element(&b);

  TestCanvas canvas(32, 32);
  Rect<float> bounds{4, 5, 20, 10};
  overlay.draw(canvas, bounds, make_ctx());

  ASSERT_TRUE(a.draw_bounds.size() == 1);
  ASSERT_TRUE(b.draw_bounds.size() == 1);
  EXPECT_EQ(a.draw_bounds[0], bounds);
  EXPECT_EQ(b.draw_bounds[0], bounds);
}

TEST(OverlayElement, BlendedModesAlphaZeroAndHideCleanup) {
  MockElement bg, fg, hidden;
  bg.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(100, 100, 100));
  };
  fg.draw_callback = [](Canvas& c, const Rect<float>& b) {
    // Draw only one pixel inside bounds to test sparse-pixel preservation
    c.set_pixel(static_cast<int>(b.x) + 1, static_cast<int>(b.y) + 1,
                Color(100, 50, 200));
  };
  hidden.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color::WHITE);
  };

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&bg, {.blend_mode = BlendMode::NORMAL, .alpha = 1.0f});
  overlay.add_element(&fg, {.blend_mode = BlendMode::ADD, .alpha = 1.0f});
  overlay.add_element(&hidden,
                      {.blend_mode = BlendMode::NORMAL, .alpha = 0.0f});

  TestCanvas canvas(10, 10);
  Rect<float> bounds{2, 3, 4, 4};
  overlay.update_visibility(true);
  overlay.draw(canvas, bounds, make_ctx());

  // Layer 2 alpha=0 was skipped; bg(100,100,100) + sparse fg(100,50,200)
  EXPECT_EQ(canvas.get_pixel(3, 4), Color(200, 150, 255));
  EXPECT_EQ(canvas.get_pixel(2, 3), Color(100, 100, 100));
  EXPECT_FALSE(canvas.has_pixels_outside(bounds));

  // Hide resets visibility and redraws cleanly on next show
  overlay.update_visibility(false);
  overlay.update_visibility(true);
  canvas.clear();
  overlay.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.get_pixel(3, 4), Color(200, 150, 255));
}

TEST(OverlayElement, RuntimeBlendSettersAndAlphaClamping) {
  MockElement bg, fg;
  bg.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(100, 100, 100));
  };
  fg.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(100, 50, 100));
  };

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&bg);
  overlay.add_element(&fg);

  // Defaults and out-of-bounds safety
  EXPECT_NEAR(overlay.get_alpha(1), 1.0f, 0.001f);
  overlay.set_alpha(5, 0.2f);
  overlay.set_blend_mode(5, BlendMode::ADD);
  EXPECT_NEAR(overlay.get_alpha(5), 1.0f, 0.001f);

  // Lazy activation via set_blend_mode and set_alpha with clamping
  overlay.set_blend_mode(1, BlendMode::ADD);
  overlay.set_alpha(1, 2.0f);
  EXPECT_NEAR(overlay.get_alpha(1), 1.0f, 0.001f);

  TestCanvas canvas(4, 4);
  overlay.draw(canvas, Rect<float>{0, 0, 4, 4}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(0, 0), Color(200, 150, 200));

  overlay.set_alpha(1, -0.5f);
  EXPECT_NEAR(overlay.get_alpha(1), 0.0f, 0.001f);
  overlay.draw(canvas, Rect<float>{0, 0, 4, 4}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(0, 0), Color(100, 100, 100));

  // set_item sets both blend mode and alpha; set_blend_mode /
  // set_alpha preserve the sibling field when updating individually.
  overlay.set_item(1, OverlayItem{BlendMode::ADD, 0.5f});
  EXPECT_NEAR(overlay.get_alpha(1), 0.5f, 0.005f);
  overlay.set_blend_mode(1, BlendMode::MULTIPLY);
  EXPECT_NEAR(overlay.get_alpha(1), 0.5f, 0.005f);
  canvas.clear();
  overlay.draw(canvas, Rect<float>{0, 0, 4, 4}, make_ctx());
  // MULTIPLY of (100,100,100) and (100,50,100) is (~39, ~20, ~39), blended at
  // 50% -> R ≈ 70, G ≈ 60, B ≈ 70.
  Color mult_half = canvas.get_pixel(0, 0);
  EXPECT_GT(mult_half.g, 55);
  EXPECT_LT(mult_half.g, 65);
  EXPECT_GT(mult_half.r, mult_half.g);

  overlay.set_alpha(1, 1.0f);
  canvas.clear();
  overlay.draw(canvas, Rect<float>{0, 0, 4, 4}, make_ctx());
  Color mult_full = canvas.get_pixel(0, 0);
  EXPECT_LT(mult_full.r, 42);
  EXPECT_LT(mult_full.g, 22);

  // Resetting all layers back to opaque NORMAL bypasses offscreen layer
  // buffering while still rendering layers directly.
  overlay.set_blend_mode(1, BlendMode::NORMAL);
  canvas.clear();
  overlay.draw(canvas, Rect<float>{0, 0, 4, 4}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(0, 0), Color(100, 50, 100));
}

TEST(FlexElement, RowWeightedGrowAndColumnDirection) {
  MockElement a, b, c;
  FlexElement flex(nullptr, nullptr);
  flex.add_element(&a, {.grow = 1.0f});
  flex.add_element(&b, {.grow = 2.0f});
  flex.add_element(&c, {.grow = 1.0f});

  TestCanvas canvas(40, 50);
  flex.draw(canvas, Rect<float>{0, 0, 40, 20}, make_ctx());
  ASSERT_TRUE(a.draw_bounds.size() == 1);
  ASSERT_TRUE(b.draw_bounds.size() == 1);
  ASSERT_TRUE(c.draw_bounds.size() == 1);
  EXPECT_EQ(a.draw_bounds[0], (Rect<float>{0, 0, 10, 20}));
  EXPECT_EQ(b.draw_bounds[0], (Rect<float>{10, 0, 20, 20}));
  EXPECT_EQ(c.draw_bounds[0], (Rect<float>{30, 0, 10, 20}));

  a.draw_bounds.clear();
  b.draw_bounds.clear();
  c.draw_bounds.clear();
  flex.set_direction(FlexDirection::COLUMN);
  flex.draw(canvas, Rect<float>{2, 4, 16, 40}, make_ctx());
  ASSERT_TRUE(a.draw_bounds.size() == 1);
  ASSERT_TRUE(b.draw_bounds.size() == 1);
  ASSERT_TRUE(c.draw_bounds.size() == 1);
  EXPECT_EQ(a.draw_bounds[0], (Rect<float>{2, 4, 16, 10}));
  EXPECT_EQ(b.draw_bounds[0], (Rect<float>{2, 14, 16, 20}));
  EXPECT_EQ(c.draw_bounds[0], (Rect<float>{2, 34, 16, 10}));
}

TEST(FlexElement, NonDivisibleRoundingAndGap) {
  MockElement a, b, c;
  FlexElement flex(nullptr, nullptr);
  flex.set_gap(1);
  flex.add_element(&a);
  flex.add_element(&b);
  flex.add_element(&c);

  TestCanvas canvas(32, 10);
  // main_size=12, total_gap=2 -> available=10 across 3 equal children -> 3, 4,
  // 3
  flex.draw(canvas, Rect<float>{0, 0, 12, 8}, make_ctx());
  EXPECT_EQ(a.draw_bounds[0], (Rect<float>{0, 0, 3, 8}));
  EXPECT_EQ(b.draw_bounds[0], (Rect<float>{4, 0, 4, 8}));
  EXPECT_EQ(c.draw_bounds[0], (Rect<float>{9, 0, 3, 8}));
}

TEST(FlexElement, BasisShrinkAndZeroShrinkClamping) {
  MockElement a, b;
  FlexElement flex(nullptr, nullptr);
  flex.add_element(&a, {.grow = 0.0f, .shrink = 1.0f, .basis = 20});
  flex.add_element(&b, {.grow = 0.0f, .shrink = 3.0f, .basis = 20});

  TestCanvas canvas(40, 10);
  // Overflow by 16: shrink weights 20 and 60 (1:3) -> shrink 4 and 12 -> 16 and
  // 8
  flex.draw(canvas, Rect<float>{0, 0, 24, 10}, make_ctx());
  EXPECT_EQ(a.draw_bounds[0], (Rect<float>{0, 0, 16, 10}));
  EXPECT_EQ(b.draw_bounds[0], (Rect<float>{16, 0, 8, 10}));

  // Zero shrink clamps second item to remaining space
  MockElement x, y;
  FlexElement fixed_flex(nullptr, nullptr);
  fixed_flex.add_element(&x, {.grow = 0.0f, .shrink = 0.0f, .basis = 15});
  fixed_flex.add_element(&y, {.grow = 0.0f, .shrink = 0.0f, .basis = 15});
  fixed_flex.draw(canvas, Rect<float>{0, 0, 20, 10}, make_ctx());
  EXPECT_EQ(x.draw_bounds[0], (Rect<float>{0, 0, 15, 10}));
  EXPECT_EQ(y.draw_bounds[0], (Rect<float>{15, 0, 5, 10}));
}

TEST(FlexElement, CollapseInactiveVsKeepEmptySlots) {
  MockElement a(nullptr, nullptr, false), b(nullptr, nullptr, true);
  FlexElement flex(nullptr, nullptr);
  flex.set_gap(2);
  flex.add_element(&a);
  flex.add_element(&b);

  flex.update_visibility(true);
  EXPECT_FALSE(a.is_visible());
  EXPECT_TRUE(b.is_visible());

  TestCanvas canvas(20, 10);
  flex.draw(canvas, Rect<float>{0, 0, 20, 10}, make_ctx());
  EXPECT_EQ(a.draw_bounds.size(), size_t(0));
  ASSERT_TRUE(b.draw_bounds.size() == 1);
  EXPECT_EQ(b.draw_bounds[0], (Rect<float>{0, 0, 20, 10}));

  b.draw_bounds.clear();
  flex.set_collapse_inactive(false);
  flex.update_visibility(true);
  EXPECT_TRUE(a.is_visible());
  flex.draw(canvas, Rect<float>{0, 0, 20, 10}, make_ctx());
  EXPECT_EQ(a.draw_bounds.size(), size_t(0));
  ASSERT_TRUE(b.draw_bounds.size() == 1);
  // main=20, gap=2 -> 18 split in half (9 each); b starts at 9+2=11
  EXPECT_EQ(b.draw_bounds[0], (Rect<float>{11, 0, 9, 10}));
}

TEST(FlexElement, JustifyContentModesAndDegenerateBounds) {
  TestCanvas canvas(30, 10);
  auto run_justify = [&](JustifyContent jc) {
    MockElement a, b;
    FlexElement flex(nullptr, nullptr);
    flex.set_justify_content(jc);
    flex.add_element(&a, {.grow = 0.0f, .basis = 4});
    flex.add_element(&b, {.grow = 0.0f, .basis = 4});
    flex.draw(canvas, Rect<float>{0, 0, 20, 10}, make_ctx());
    return std::pair{a.draw_bounds[0].x, b.draw_bounds[0].x};
  };

  EXPECT_EQ(run_justify(JustifyContent::START).first, 0.0f);
  EXPECT_EQ(run_justify(JustifyContent::START).second, 4.0f);

  EXPECT_EQ(run_justify(JustifyContent::CENTER).first, 6.0f);
  EXPECT_EQ(run_justify(JustifyContent::CENTER).second, 10.0f);

  EXPECT_EQ(run_justify(JustifyContent::END).first, 12.0f);
  EXPECT_EQ(run_justify(JustifyContent::END).second, 16.0f);

  EXPECT_EQ(run_justify(JustifyContent::SPACE_BETWEEN).first, 0.0f);
  EXPECT_EQ(run_justify(JustifyContent::SPACE_BETWEEN).second, 16.0f);

  EXPECT_EQ(run_justify(JustifyContent::SPACE_AROUND).first, 3.0f);
  EXPECT_EQ(run_justify(JustifyContent::SPACE_AROUND).second, 13.0f);

  EXPECT_EQ(run_justify(JustifyContent::SPACE_EVENLY).first, 4.0f);
  EXPECT_EQ(run_justify(JustifyContent::SPACE_EVENLY).second, 12.0f);

  // Zero-size and empty bounds should not crash
  FlexElement empty_flex(nullptr, nullptr);
  empty_flex.draw(canvas, Rect<float>{0, 0, 20, 10}, make_ctx());
  MockElement x;
  empty_flex.add_element(&x);
  empty_flex.draw(canvas, Rect<float>{0, 0, 0, 10}, make_ctx());
  empty_flex.draw(canvas, Rect<float>{0, 0, 10, 0}, make_ctx());
  EXPECT_EQ(x.draw_bounds.size(), size_t(0));
}

TEST(OverlayElement,
     BlendedOverlayPreservesUntouchedBackgroundAndExplicitBlack) {
  TestCanvas canvas(8, 8);
  canvas.fill(Color(10, 20, 30));

  MockElement layer0, layer1;
  layer0.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.set_pixel(static_cast<int>(b.x) + 1, static_cast<int>(b.y) + 1,
                Color(100, 50, 20));
    c.set_pixel(static_cast<int>(b.x) + 2, static_cast<int>(b.y) + 2,
                Color::BLACK);
  };
  layer1.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.set_pixel(static_cast<int>(b.x) + 1, static_cast<int>(b.y) + 1,
                Color(50, 100, 30));
    c.set_pixel(static_cast<int>(b.x) + 3, static_cast<int>(b.y) + 1,
                Color(40, 80, 120));
  };

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&layer0,
                      {.blend_mode = BlendMode::NORMAL, .alpha = 1.0f});
  overlay.add_element(&layer1, {.blend_mode = BlendMode::ADD, .alpha = 1.0f});

  Rect<float> bounds{1, 1, 5, 5};
  overlay.draw(canvas, bounds, make_ctx());

  // Untouched pixel inside overlay bounds preserves underlying background.
  EXPECT_EQ(canvas.get_pixel(1, 1), Color(10, 20, 30));
  EXPECT_EQ(canvas.get_pixel(5, 5), Color(10, 20, 30));
  // Overlapping pixels blend normally.
  EXPECT_EQ(canvas.get_pixel(2, 2), Color(150, 150, 50));
  // Explicitly drawn black pixel overwrites underlying background.
  EXPECT_EQ(canvas.get_pixel(3, 3), Color::BLACK);
  // Blended sparse pixel drawn only on layer1 composites cleanly over
  // preserved underlying background (10,20,30) + ADD(40,80,120) = (50,100,150).
  EXPECT_EQ(canvas.get_pixel(4, 2), Color(50, 100, 150));
}

TEST(ContainerElement, OverlayPlacementSubBoxesAndClipping) {
  TestCanvas canvas(16, 16);
  MockElement bg;
  bg.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(10, 10, 10));
  };
  MockElement corner_pip;
  corner_pip.draw_callback = [](Canvas& c, const Rect<float>& b) {
    // Attempt to draw outside child bounds; OverlayElement clip should guard.
    c.fill_rect({b.x - 2, b.y - 2, b.w + 4, b.h + 4}, Color(255, 0, 0));
  };
  MockElement bottom_strip;
  bottom_strip.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(0, 255, 0));
  };

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&bg);
  overlay.add_element(
      &corner_pip, {
                       .width = 3,
                       .height = 3,
                       .anchor = {.offset = {-1, 1}, .fraction = {1.0f, 0.0f}},
                       .align = Align::TOP_RIGHT,
                       .has_placement = true,
                   });
  overlay.add_element(
      &bottom_strip, {
                         .width = 0,  // inherit parent width
                         .height = 2,
                         .anchor = {.offset = {0, 0}, .fraction = {0.5f, 1.0f}},
                         .align = Align::BOTTOM_CENTER,
                         .has_placement = true,
                     });

  overlay.draw(canvas, Rect<float>{0, 0, 16, 16}, make_ctx());

  // Corner pip occupies [12, 15) x [1, 4).
  ASSERT_TRUE(corner_pip.draw_bounds.size() == 1);
  EXPECT_EQ(corner_pip.draw_bounds[0], (Rect<float>{12, 1, 3, 3}));
  EXPECT_EQ(canvas.get_pixel(12, 1), Color(255, 0, 0));
  EXPECT_EQ(canvas.get_pixel(14, 3), Color(255, 0, 0));
  EXPECT_EQ(canvas.get_pixel(11, 1), Color(10, 10, 10));
  EXPECT_EQ(canvas.get_pixel(15, 1), Color(10, 10, 10));

  // Bottom strip inherits full width 16 at y = [14, 16).
  ASSERT_TRUE(bottom_strip.draw_bounds.size() == 1);
  EXPECT_EQ(bottom_strip.draw_bounds[0], (Rect<float>{0, 14, 16, 2}));
  EXPECT_EQ(canvas.get_pixel(0, 14), Color(0, 255, 0));
  EXPECT_EQ(canvas.get_pixel(15, 15), Color(0, 255, 0));
  EXPECT_EQ(canvas.get_pixel(0, 13), Color(10, 10, 10));
}

TEST(ContainerElement, NullAddBaseSliceAndNaNOverlayFlexInputsAreSafe) {
  TestCanvas canvas(16, 16);
  MockElement child;
  child.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(0, 255, 0));
  };

  // 1. Null children ignored cleanly on Overlay & Flex.
  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(nullptr);
  overlay.add_element(nullptr, {.alpha = 0.5f});
  overlay.add_element(&child, {.alpha = NAN});
  EXPECT_EQ(overlay.get_alpha(0), 0.0f);
  overlay.set_alpha(0, NAN);
  EXPECT_EQ(overlay.get_alpha(0), 0.0f);
  overlay.draw(canvas, Rect<float>{0, 0, 16, 16}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);

  // 2. Flex via ContainerElement* keeps items_ synced and sanitizes FlexItem.
  FlexElement flex(nullptr, nullptr);
  flex.add_element(nullptr);
  flex.add_element(nullptr, {.grow = 1.0f});
  ContainerElement* base = &flex;
  base->add_element(&child);
  flex.set_gap(-10);
  MockElement bad_child;
  bad_child.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(255, 0, 0));
  };
  flex.add_element(&bad_child, {.grow = NAN, .shrink = -1.0f, .basis = -5});
  EXPECT_TRUE(flex.is_active());
  flex.update_visibility(true);
  flex.draw(canvas, Rect<float>{0, 0, 16, 16}, make_ctx());
  EXPECT_GT(child.draw_bounds.size(), size_t(0));
}

TEST(ContainerElementTests,
     OverlayDynamicAlphaBindingAndBlendModePreservation) {
  esphome::test::g_mock_millis = 1000;
  OverlayElement ov(nullptr, nullptr);
  MockElement bg(nullptr, &ov);
  MockElement fg(nullptr, &ov);
  bg.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(0, 0, 200));
  };
  fg.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(200, 0, 0));
  };
  ov.add_element(&bg);
  ov.add_element(&fg, {.blend_mode = BlendMode::ADD, .alpha = 1.0f});

  // Dynamic wave alpha with reset_on_show.
  ov.alpha_binding(1)->set_wave({.type = WaveType::RAMP,
                                 .min = 0.0f,
                                 .max = 1.0f,
                                 .period_ms = 1000,
                                 .reset_on_show = true});

  ov.update_visibility(true);  // captures start = 1000
  TestCanvas c0(8, 8);
  ov.update_state(make_ctx(1000, 0.0f));
  ov.draw(c0, Rect<float>{0, 0, 8, 8}, make_ctx(1000, 0.0f));
  EXPECT_NEAR(ov.get_alpha(1), 0.0f, 1e-4f);
  EXPECT_EQ(c0.get_pixel(4, 4).r, 0);
  EXPECT_GT(c0.get_pixel(4, 4).b, 180);

  // At t=1500 (50% ramp), ADD blends red on top of blue.
  esphome::test::g_mock_millis = 1500;
  TestCanvas c_mid(8, 8);
  ov.update_state(make_ctx(1500, 0.5f));
  ov.draw(c_mid, Rect<float>{0, 0, 8, 8}, make_ctx(1500, 0.5f));
  EXPECT_NEAR(ov.get_alpha(1), 0.5f, 1e-3f);
  EXPECT_GT(c_mid.get_pixel(4, 4).r, 80);
  EXPECT_GT(c_mid.get_pixel(4, 4).b, 180);

  // read_only draw does not mutate wave/binding state.
  esphome::test::g_mock_millis = 1900;
  TestCanvas c_ro(8, 8);
  ov.draw(c_ro, Rect<float>{0, 0, 8, 8}, make_ctx(1900, 0.0f, true));
  EXPECT_NEAR(ov.get_alpha(1), 0.5f, 1e-3f);

  // set_blend_mode preserves dynamic alpha binding.
  ov.set_blend_mode(1, BlendMode::NORMAL);
  esphome::test::g_mock_millis = 1999;
  TestCanvas c_full(8, 8);
  ov.update_state(make_ctx(1999, 0.5f));
  ov.draw(c_full, Rect<float>{0, 0, 8, 8}, make_ctx(1999, 0.5f));
  EXPECT_GT(ov.get_alpha(1), 0.99f);
  EXPECT_GT(c_full.get_pixel(4, 4).r, 180);
  EXPECT_LT(c_full.get_pixel(4, 4).b, 20);

  // set_alpha overrides and clears dynamic binding.
  ov.set_alpha(1, 0.25f);
  EXPECT_NEAR(ov.get_alpha(1), 0.25f, 1e-4f);
  esphome::test::g_mock_millis = 1500;
  ov.update_state(make_ctx(1500, 0.0f));
  EXPECT_NEAR(ov.get_alpha(1), 0.25f, 1e-4f);

  // set_item also clears an active dynamic alpha binding.
  ov.alpha_binding(1)->set_fn([]() { return 0.9f; });
  ov.set_item(1, {.blend_mode = BlendMode::SCREEN, .alpha = 0.35f});
  EXPECT_NEAR(ov.get_alpha(1), 0.35f, 1e-4f);

  // Dynamic smoothed alpha + non-NORMAL blend mode under read_only draw before
  // first update_state must not mutate state or crash.
  OverlayElement smooth_ov(nullptr, nullptr);
  smooth_ov.add_element(&bg);
  smooth_ov.add_element(&fg, {.blend_mode = BlendMode::SCREEN, .alpha = 1.0f});
  float target_a = 0.6f;
  smooth_ov.alpha_binding(1)->set_fn([&]() { return target_a; });
  smooth_ov.alpha_binding(1)->set_smoothing(
      {.mode = SmoothingMode::EXPONENTIAL, .duration_s = 0.5f});
  TestCanvas ro_before(8, 8);
  smooth_ov.draw(ro_before, Rect<float>{0, 0, 8, 8},
                 make_ctx(2000, 0.0f, true));
  EXPECT_GT(ro_before.get_pixel(4, 4).r, 50);
  EXPECT_GT(ro_before.get_pixel(4, 4).b, 180);

  // Synchronized Overlay alpha wave + child BarElement wave anchor to the exact
  // same ctx.frame_time (independent of g_mock_millis drift during on_show).
  OverlayElement sync_ov(nullptr, nullptr);
  BarElement bar(nullptr, &sync_ov);
  bar.set_min(0.0f);
  bar.set_max(1.0f);
  bar.set_fill_color(Color(0, 255, 0));
  bar.clear_background();
  const WaveConfig ramp_cfg{.type = WaveType::RAMP,
                            .min = 0.0f,
                            .max = 1.0f,
                            .period_ms = 1000,
                            .reset_on_show = true};
  bar.value_binding()->set_wave(ramp_cfg);
  sync_ov.add_element(&bg);
  sync_ov.add_element(&fg, {.blend_mode = BlendMode::NORMAL, .alpha = 1.0f});
  sync_ov.add_element(&bar);
  sync_ov.alpha_binding(1)->set_wave(ramp_cfg);

  esphome::test::g_mock_millis = 99999;  // deliberately unrelated to frame_time
  sync_ov.update_visibility(true);
  sync_ov.update_state(make_ctx(3000, 0.0f));
  EXPECT_NEAR(sync_ov.get_alpha(1), 0.0f, 1e-4f);

  // At frame_time=3500 (50% of 1000ms ramp), both overlay alpha and bar are
  // 50%.
  TestCanvas sync_c(10, 4);
  sync_ov.update_state(make_ctx(3500, 0.5f));
  sync_ov.draw(sync_c, Rect<float>{0, 0, 10, 4}, make_ctx(3500, 0.5f));
  EXPECT_NEAR(sync_ov.get_alpha(1), 0.5f, 1e-3f);
  EXPECT_EQ(sync_c.get_pixel(4, 2), Color(0, 255, 0));  // left half filled
  EXPECT_NE(sync_c.get_pixel(5, 2), Color(0, 255, 0));  // right half unfilled
}

}  // namespace esphome::elements::test
