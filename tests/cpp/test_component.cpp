#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>

#include "animation_3d.h"
#include "animation_shader.h"
#include "component.h"
#include "container_element.h"
#include "esphome/components/light/addressable_light.h"
#include "image_element.h"
#include "mocks/test_helpers.h"
#include "rectangle_element.h"
#include "select_element.h"
#include "test_framework.h"
#include "text_element.h"
#include "weather_element.h"
#include "web_server.h"

namespace esphome::elements::test {

namespace {

LinearLut make_test_linear_lut(float gamma) {
  LinearLut lut{};
  const float inv_g = 1.0f / gamma;
  for (int i = 0; i < 256; ++i) {
    const float x = static_cast<float>(i) / 255.0f;
    lut.to_linear[i] =
        static_cast<uint16_t>(std::lround(std::pow(x, gamma) * 65535.0f));
    const float lin_low = static_cast<float>(i) / 65535.0f;
    const int val_low =
        static_cast<int>(std::lround(std::pow(lin_low, inv_g) * 255.0f));
    lut.to_srgb_low[i] = static_cast<uint8_t>(std::clamp(val_low, 0, 255));
  }
  lut.to_linear[0] = 0;
  lut.to_linear[255] = 65535;
  lut.to_srgb_low[0] = 0;
  for (int i = 0; i < 1024; ++i) {
    const float lin = static_cast<float>(i * 64 + 32) / 65535.0f;
    const int val =
        static_cast<int>(std::lround(std::pow(lin, inv_g) * 255.0f));
    lut.to_srgb_high[i] = static_cast<uint8_t>(std::clamp(val, 0, 255));
  }
  lut.to_srgb_high[1023] = 255;
  return lut;
}

}  // namespace

TEST(ElementComponent, SetupLoopDrawWithoutWebServer) {
  ElementComponent comp;
  // Without display or root
  comp.setup();
  comp.loop();
  comp.dump_config();

  MockDisplay disp(12, 8);
  MockElement root(&comp, nullptr);
  comp.set_display(&disp);
  comp.set_root(&root);
  EXPECT_EQ(comp.get_display(), &disp);
  EXPECT_EQ(comp.get_root(), &root);

  comp.setup();
  EXPECT_EQ(disp.get_show_page_calls(), 1);
  ASSERT_TRUE(disp.get_page() != nullptr);

  comp.loop();
  EXPECT_TRUE(root.is_visible());
  EXPECT_EQ(root.update_state_count, 1);

  disp.fill(Color::WHITE);
  disp.get_page()->show(disp);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);
  ASSERT_TRUE(root.draw_bounds.size() == 1);
  EXPECT_EQ(root.draw_bounds[0], (Rect<float>{0, 0, 12, 8}));

  comp.dump_config();
}

TEST(ElementComponent, DrawBeforeFirstLoopInitializesAndDrawsRoot) {
  ElementComponent comp;
  MockDisplay disp(8, 8);
  MockElement root(&comp, nullptr);
  root.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(50, 150, 200));
  };
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  // Read-only snapshot before loop() does not mutate visibility.
  Surface preview;
  ASSERT_TRUE(preview.resize(8, 8, Surface::Format::RGB888));
  preview.clear();
  comp.draw(preview, true);
  EXPECT_FALSE(root.is_visible());

  // First live display page draw before loop() initializes visibility + state.
  ASSERT_TRUE(disp.get_page() != nullptr);
  disp.get_page()->show(disp);
  EXPECT_TRUE(root.is_visible());
  EXPECT_EQ(root.show_count, 1);
  EXPECT_EQ(root.update_state_count, 1);
  EXPECT_EQ(disp.get_pixel(0, 0), Color(50, 150, 200));
}

TEST(ElementComponent, ReadOnlyDrawDoesNotMutateElementState) {
  TestCanvas canvas(16, 16);
  MockFont font(6, 8);

  // 1. TextElement with lambda: read_only skips cached lambda re-invocation and
  // leaves text cache unpopulated when called before loop/draw.
  int lambda_calls = 0;
  TextElement dyn_text(nullptr, nullptr);
  dyn_text.set_font(&font);
  dyn_text.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  dyn_text.set_scroll_overflow_only(true);
  dyn_text.set_lambda([&](TextElement&) {
    lambda_calls++;
    return lambda_calls == 1 ? std::string("FIRST") : std::string("SECOND");
  });

  // Uncached read_only evaluates once into a local string without caching.
  FrameContext ro_ctx{.frame_time = 100, .dt = 0.0f, .read_only = true};
  dyn_text.draw(canvas, Rect<float>{0, 0, 16, 16}, ro_ctx);
  EXPECT_EQ(lambda_calls, 1);
  EXPECT_GT(font.draw_calls.size(), size_t(0));
  EXPECT_EQ(font.draw_calls.back().text, "FIRST");

  // Live update populates the cache; a subsequent read_only draw reuses it
  // without invoking the lambda again.
  FrameContext rw_ctx{.frame_time = 200, .dt = 0.1f, .read_only = false};
  dyn_text.update_state(rw_ctx);
  EXPECT_EQ(lambda_calls, 2);
  font.draw_calls.clear();
  FrameContext ro_ctx_later{.frame_time = 999, .dt = 0.0f, .read_only = true};
  dyn_text.draw(canvas, Rect<float>{0, 0, 16, 16}, ro_ctx_later);
  EXPECT_EQ(lambda_calls, 2);
  EXPECT_EQ(font.draw_calls.back().text, "SECOND");

  // 2. Scaled ImageElement: read_only does not populate scaled_cache_.
  image::Image img(4, 4);
  img.set_pixel(0, 0, Color(10, 20, 30));
  ImageElement scaled_img(nullptr, nullptr);
  scaled_img.set_image(&img);
  scaled_img.set_scale(0.5f);
  canvas.clear();
  img.pixel_reads = 0;
  scaled_img.draw(canvas, Rect<float>{0, 0, 8, 8}, ro_ctx);
  EXPECT_GT(img.pixel_reads, 0);
  // Because read_only did not populate scaled_cache_, live draw still samples.
  img.pixel_reads = 0;
  scaled_img.draw(canvas, Rect<float>{0, 0, 8, 8}, rw_ctx);
  EXPECT_GT(img.pixel_reads, 0);
  // Repeating live draw now hits the cache.
  img.pixel_reads = 0;
  scaled_img.draw(canvas, Rect<float>{0, 0, 8, 8}, ro_ctx);
  EXPECT_EQ(img.pixel_reads, 0);

  // 3. SelectElement FADE transition: read_only renders buffered transition
  // without mutating transition state or clearing buffers.
  MockElement a, b;
  a.draw_callback = [](Canvas& c, const Rect<float>& r) {
    c.fill_rect(r, Color(200, 0, 0));
  };
  b.draw_callback = [](Canvas& c, const Rect<float>& r) {
    c.fill_rect(r, Color(0, 0, 200));
  };
  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.set_transition(TransitionType::FADE, 500);
  seq.update_visibility(true);
  seq.update_state(rw_ctx);
  seq.next();
  canvas.clear();
  seq.draw(canvas, Rect<float>{0, 0, 8, 8}, ro_ctx);
  EXPECT_TRUE(a.is_visible());
  EXPECT_TRUE(b.is_visible());
}

TEST(ElementComponent, ConcurrentLoopMutationsAndHttpSnapshots) {
  static constexpr Vec3 kTetraVerts[] = {
      {1.0f, 1.0f, 1.0f},
      {1.0f, -1.0f, -1.0f},
      {-1.0f, 1.0f, -1.0f},
      {-1.0f, -1.0f, 1.0f},
  };
  static constexpr Edge kTetraEdges[] = {
      {0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3},
  };
  static constexpr Face kTetraFaces[] = {
      {0, 1, 2},
      {0, 2, 3},
      {0, 3, 1},
      {1, 3, 2},
  };
  static constexpr Vec3 kTetraNormals[] = {
      {0.577f, 0.577f, -0.577f},
      {-0.577f, 0.577f, 0.577f},
      {0.577f, -0.577f, 0.577f},
      {-0.577f, -0.577f, -0.577f},
  };
  static constexpr Color kPalette[] = {
      Color(0, 30, 60),
      Color(0, 200, 255),
  };
  const ColorScheme scheme(kPalette, 2);

  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(16, 16);
  MockFont font(5, 8);
  image::Image img(8, 8);
  img.set_pixel(1, 1, Color(100, 180, 255));

  ElementComponent comp;
  comp.set_display(&disp);

  SequenceElement seq(&comp, nullptr);
  seq.set_transition(TransitionType::FADE, 200);

  OverlayElement screen1(&comp, &seq);
  SolidAnimationElement solid(&comp, &screen1);
  solid.set_color_scheme(&scheme);
  solid.set_points(kTetraVerts, 4);
  solid.set_edges(kTetraEdges, 6);
  solid.set_faces(kTetraFaces, kTetraNormals, 4);
  solid.set_mode(SolidMode::SOLID);

  FlexElement flex(&comp, &screen1);
  TextElement label(&comp, &flex);
  label.set_font(&font);
  label.set_text("HELLO");
  label.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);

  ImageElement icon(&comp, &flex);
  icon.set_image(&img);
  icon.set_scale(0.5f);

  flex.add_element(&label);
  flex.add_element(&icon);
  screen1.add_element(&solid, {.blend_mode = BlendMode::NORMAL, .alpha = 1.0f});
  screen1.add_element(&flex, {.blend_mode = BlendMode::ADD, .alpha = 0.7f});

  TextElement screen2(&comp, &seq);
  screen2.set_font(&font);
  screen2.set_text("WORLD");

  seq.add_element(&screen1);
  seq.add_element(&screen2);
  comp.set_root(&seq);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = ws.handlers()[0].get();

  comp.loop();
  comp.draw(disp, false);

  std::atomic<bool> failed{false};
  std::thread http_thread([&]() {
    for (int i = 0; i < 60; ++i) {
      AsyncWebServerRequest req(HTTP_GET,
                                (i % 2 == 0) ? "/stream" : "/preview");
      handler->handleRequest(&req);
      if (req.response_code() != 200 || req.response_bytes().size() < 8) {
        failed.store(true);
        break;
      }
    }
  });

  MockDisplay live(16, 16);
  for (int i = 0; i < 60; ++i) {
    label.set_text((i & 1) ? "TICK" : "LONG_TEXT_STRING");
    if (i % 5 == 0) {
      seq.next();
    }
    comp.loop();
    comp.draw(live, false);
  }
  http_thread.join();
  EXPECT_FALSE(failed.load());
}

TEST(ElementComponent, EnableDisablePausesLoopHidesRootAndSkipsDraw) {
  MockDisplay disp(8, 8);
  MockElement child0, child1;
  child0.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(200, 0, 0));
  };
  child1.draw_callback = [](Canvas& c, const Rect<float>& b) {
    c.fill_rect(b, Color(0, 200, 0));
  };

  SequenceElement root(nullptr, nullptr);
  root.set_transition(TransitionType::SLIDE_LEFT, 500);
  root.add_element(&child0);
  root.add_element(&child1);

  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  EXPECT_TRUE(comp.is_enabled());
  EXPECT_TRUE(comp.is_loop_enabled());

  // First loop + draw shows child0
  esphome::test::g_mock_millis = 100;
  comp.loop();
  EXPECT_TRUE(root.is_visible());
  EXPECT_TRUE(child0.is_visible());

  // Start transition 0 -> 1 so both children are visible
  root.next();
  EXPECT_TRUE(child0.is_visible());
  EXPECT_TRUE(child1.is_visible());

  // Disable pauses loop, hides root & children, cancels transition, skips draws
  comp.set_enabled(false);
  EXPECT_FALSE(comp.is_enabled());
  EXPECT_FALSE(comp.is_loop_enabled());
  EXPECT_FALSE(root.is_visible());
  EXPECT_FALSE(child0.is_visible());
  EXPECT_FALSE(child1.is_visible());
  EXPECT_EQ(child1.hide_count, 1);

  int states_before = child1.update_state_count;
  esphome::test::g_mock_millis = 200;
  comp.loop();
  EXPECT_EQ(child1.update_state_count, states_before);
  EXPECT_FALSE(root.is_visible());

  disp.clear();
  disp.clear_records();
  comp.draw(disp, false);
  EXPECT_EQ(disp.get_pixel(0, 0), Color(0, 0, 0));
  Surface preview;
  ASSERT_TRUE(preview.resize(8, 8, Surface::Format::RGB888));
  preview.clear();
  comp.draw(preview, true);
  EXPECT_EQ(preview.get_pixel(0, 0), Color(0, 0, 0));

  // Re-enable via action resumes loop and draw cleanly
  ElementEnableAction<> enable_act(&comp);
  enable_act.play();
  EXPECT_TRUE(comp.is_enabled());
  EXPECT_TRUE(comp.is_loop_enabled());

  esphome::test::g_mock_millis = 300;
  comp.loop();
  EXPECT_TRUE(root.is_visible());
  EXPECT_TRUE(child1.is_visible());
  comp.draw(disp, false);
  EXPECT_EQ(disp.get_pixel(0, 0), Color(0, 200, 0));

  // Disable via action
  ElementDisableAction<> disable_act(&comp);
  disable_act.play();
  EXPECT_FALSE(comp.is_enabled());
  EXPECT_FALSE(comp.is_loop_enabled());
  EXPECT_FALSE(root.is_visible());

  // set_enabled(false) before setup() defers disable_loop() until setup()
  ElementComponent pre_disabled;
  MockElement pre_root(&pre_disabled, nullptr);
  pre_disabled.set_root(&pre_root);
  pre_disabled.set_enabled(false);
  EXPECT_TRUE(pre_disabled.is_loop_enabled());
  pre_disabled.setup();
  EXPECT_FALSE(pre_disabled.is_loop_enabled());
  pre_disabled.loop();
  EXPECT_FALSE(pre_root.is_visible());

  // Re-entrant set_enabled(false) inside on_show during loop() leaves root
  // hidden
  ElementComponent reentrant;
  MockElement reentrant_root(&reentrant, nullptr);
  reentrant_root.add_on_show_callback(
      [&](Element*) { reentrant.set_enabled(false); });
  reentrant.set_root(&reentrant_root);
  reentrant.setup();
  reentrant.loop();
  EXPECT_FALSE(reentrant.is_enabled());
  EXPECT_FALSE(reentrant.is_loop_enabled());
  EXPECT_FALSE(reentrant_root.is_visible());
}

TEST(ElementComponent, DisplayWriterClearsWhenDisabledAndIsEnabledSafe) {
  static constexpr Color kWhite[] = {Color::WHITE};
  const ColorScheme white_scheme(kWhite, 1);

  MockDisplay disp(8, 8);
  ElementComponent comp;
  RectangleElement root(&comp, nullptr);
  root.fill_binding()->set_scheme(&white_scheme);
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(disp.get_page() != nullptr);
  disp.get_page()->show(disp);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::WHITE);

  comp.set_enabled(false);
  disp.get_page()->show(disp);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);

  std::atomic<bool> stop{false};
  std::thread toggler([&]() {
    for (int i = 0; i < 200; ++i) {
      comp.set_enabled((i & 1) == 0);
    }
    stop.store(true);
  });

  int loop_reads = 0;
  while (!stop.load()) {
    (void)comp.is_enabled();
    loop_reads++;
    disp.get_page()->show(disp);
    for (int y = 0; y < 16; ++y) {
      for (int x = 0; x < 16; ++x) {
        const Color c = disp.get_pixel(x, y);
        EXPECT_TRUE(c == Color::BLACK || c == Color::WHITE);
      }
    }
  }
  toggler.join();
  EXPECT_GT(loop_reads, 0);

  comp.set_enabled(false);
  disp.get_page()->show(disp);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);
}

TEST(ComponentTests, EnableDisableTransitionsAndLifecycle) {
  esphome::test::g_mock_millis = 5000;
  ElementComponent comp;
  MockDisplay disp(16, 16);
  RectangleElement rect(&comp, nullptr);
  rect.set_fill_color(Color::WHITE);

  comp.set_display(&disp);
  comp.set_root(&rect);
  comp.set_enable_transition(TransitionType::IRIS_OUT);
  // Leaving disable_transition unset defaults to reverse_transition(IRIS_OUT).
  EXPECT_EQ(comp.get_disable_transition(), TransitionType::IRIS_IN);
  comp.set_transition_duration(200);
  comp.set_transition_easing(TransitionEasing::LINEAR);

  // Register a background updater and verify it runs even while disabled.
  int updater_calls = 0;
  uint32_t last_updater_now = 0;
  comp.add_background_updater([&](uint32_t now) {
    ++updater_calls;
    last_updater_now = now;
  });

  comp.setup();
  comp.set_enabled(false, TransitionType::NONE);
  EXPECT_EQ(comp.power_state(), PowerState::DISABLED);
  EXPECT_FALSE(comp.is_enabled());
  EXPECT_FALSE(rect.is_visible());

  esphome::test::g_mock_millis = 5050;
  comp.loop();
  EXPECT_EQ(updater_calls, 1);
  EXPECT_EQ(last_updater_now, 5050u);

  // Enable with IRIS_OUT: center lit, corner black at 50% progress.
  esphome::test::g_mock_millis = 5100;
  comp.set_enabled(true);
  EXPECT_EQ(comp.power_state(), PowerState::ENABLING);
  EXPECT_TRUE(comp.is_enabled());

  esphome::test::g_mock_millis = 5200;
  comp.loop();
  comp.draw(disp, false);
  EXPECT_TRUE(rect.is_visible());
  EXPECT_EQ(disp.get_pixel(8, 8), Color::WHITE);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);

  // read_only snapshot mid-transition must not complete or mutate PowerState.
  esphome::test::g_mock_millis = 5400;
  comp.draw(disp, true);
  EXPECT_EQ(comp.power_state(), PowerState::ENABLING);

  // Live draw/loop at >= duration finishes ENABLING -> ENABLED cleanly.
  comp.loop();
  EXPECT_EQ(comp.power_state(), PowerState::ENABLED);
  comp.draw(disp, false);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::WHITE);

  // Disable with default reversed IRIS_IN: logical is_enabled becomes false
  // immediately while PowerState::DISABLING keeps rendering until complete.
  esphome::test::g_mock_millis = 5500;
  comp.set_enabled(false);
  EXPECT_EQ(comp.power_state(), PowerState::DISABLING);
  EXPECT_FALSE(comp.is_enabled());
  EXPECT_TRUE(comp.is_loop_enabled());
  EXPECT_TRUE(rect.is_visible());

  esphome::test::g_mock_millis = 5600;
  comp.draw(disp, false);
  EXPECT_EQ(disp.get_pixel(8, 8), Color::WHITE);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);

  // Mid-disable reversal back to enabled restarts enabling transition cleanly.
  esphome::test::g_mock_millis = 5620;
  comp.set_enabled(true);
  EXPECT_EQ(comp.power_state(), PowerState::ENABLING);
  EXPECT_TRUE(comp.is_enabled());

  esphome::test::g_mock_millis = 5900;
  comp.loop();
  EXPECT_EQ(comp.power_state(), PowerState::ENABLED);

  // Complete disable transition flushes black, hides root, and enters DISABLED.
  esphome::test::g_mock_millis = 6000;
  ElementDisableAction<> disable_override(&comp);
  disable_override.set_transition(TransitionType::FADE);
  disable_override.play();
  EXPECT_EQ(comp.power_state(), PowerState::DISABLING);

  esphome::test::g_mock_millis = 6100;
  comp.draw(disp, false);
  EXPECT_GT(disp.get_pixel(0, 0).r, 0);
  EXPECT_LT(disp.get_pixel(0, 0).r, 255);

  esphome::test::g_mock_millis = 6250;
  comp.draw(disp, false);
  EXPECT_EQ(comp.power_state(), PowerState::DISABLED);
  EXPECT_FALSE(comp.is_enabled());
  EXPECT_FALSE(rect.is_visible());
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);

  // Re-enable using action transition override.
  esphome::test::g_mock_millis = 6300;
  ElementEnableAction<> enable_override(&comp);
  enable_override.set_transition(TransitionType::NONE);
  enable_override.play();
  EXPECT_EQ(comp.power_state(), PowerState::ENABLED);
  EXPECT_TRUE(comp.is_enabled());
}

TEST(ComponentTests, DirectAddressableLightOutputAndDithering) {
  esphome::test::g_mock_millis = 7000;
  light::AddressableLight mock_light(16);
  light::AddressableLightState light_state(&mock_light);

  ElementComponent comp;
  OverlayElement root(&comp, nullptr);
  RectangleElement bg(&comp, &root);
  bg.set_fill_color(Color(1, 1, 1));
  root.add_element(&bg);

  // Remap rows in serpentine/mirrored order and verify pixel placement.
  comp.set_light(&light_state);
  comp.set_light_dimensions(4, 4);
  comp.set_update_interval(20);
  comp.set_dither_mode(DitherMode::NONE);
  comp.set_brightness(0.25f);
  comp.set_color_balance(1.0f, 1.0f, 1.0f);
  comp.set_pixel_mapper([](int x, int y) { return y * 4 + (3 - x); });
  comp.set_root(&root);
  comp.setup();

  EXPECT_TRUE(mock_light.is_effect_active());
  EXPECT_EQ(comp.get_width(), 4);
  EXPECT_EQ(comp.get_height(), 4);

  // Near-black sRGB (1,1,1) at 25% brightness maps to strictly 0 (no clamp to
  // 1).
  comp.loop();
  EXPECT_EQ(comp.get_width(), 4);
  EXPECT_EQ(mock_light.raw_pixel(0), Color::BLACK);
  EXPECT_EQ(mock_light.show_count(), 0);

  // Add a partial-column bright strip on x=0 and verify pixel_mapper maps x=0
  // -> index 3 on row 0, and identical next frame skips schedule_show().
  RectangleElement col(&comp, &root);
  col.set_fill_color(Color(255, 128, 0));
  OverlayItem col_item;
  col_item.width = 1;
  col_item.height = 4;
  col_item.anchor.fraction = {.x = 0.0f, .y = 0.0f};
  col_item.align = Align::TOP_LEFT;
  col_item.has_placement = true;
  root.add_element(&col, col_item);

  esphome::test::g_mock_millis = 7020;
  comp.loop();
  EXPECT_EQ(mock_light.show_count(), 1);
  EXPECT_GT(mock_light.raw_pixel(3).r, 0);
  EXPECT_LT(mock_light.raw_pixel(3).r,
            128);  // 25% perceptual brightness of 255 (~12)
  EXPECT_EQ(mock_light.raw_pixel(0), Color::BLACK);

  esphome::test::g_mock_millis = 7040;
  comp.loop();
  EXPECT_EQ(mock_light.show_count(), 1);

  // Temporal dithering across 4 frames modulates fractional LSBs without ever
  // lighting pure-black pixels.
  bg.set_fill_color(Color::BLACK);
  col.set_fill_color(Color(90, 0, 0));
  comp.set_brightness(0.2f);
  comp.set_dither_mode(DitherMode::TEMPORAL);
  int sum_r = 0;
  for (int f = 0; f < 4; ++f) {
    esphome::test::g_mock_millis = 7060 + static_cast<uint32_t>(f * 20);
    comp.loop();
    sum_r += mock_light.raw_pixel(3).r;
    EXPECT_EQ(mock_light.raw_pixel(0), Color::BLACK);
  }
  EXPECT_GT(sum_r, 0);

  // set_brightness_scale(0.0f) forces strictly zero output on all LEDs.
  comp.set_brightness_scale(0.0f);
  esphome::test::g_mock_millis = 7200;
  comp.loop();
  for (int i = 0; i < 16; ++i) {
    EXPECT_EQ(mock_light.raw_pixel(i), Color::BLACK);
  }

  // Restore scale -> lights up, then set_enabled(false) zeroes LEDs cleanly.
  comp.set_brightness_scale(1.0f);
  esphome::test::g_mock_millis = 7220;
  comp.loop();
  EXPECT_GT(mock_light.raw_pixel(3).r, 0);

  comp.set_enabled(false);
  for (int i = 0; i < 16; ++i) {
    EXPECT_EQ(mock_light.raw_pixel(i), Color::BLACK);
  }
}

TEST(ComponentTests, DitherModesSpatialAndTemporalAntiFlicker) {
  esphome::test::g_mock_millis = 8000;
  light::AddressableLight mock_light(16);
  light::AddressableLightState light_state(&mock_light);

  ElementComponent comp;
  EXPECT_EQ(comp.get_dither_mode(), DitherMode::NONE);
  RectangleElement fill(&comp, nullptr);
  fill.set_border_width(0);
  comp.set_light(&light_state);
  comp.set_light_dimensions(4, 4);
  comp.set_update_interval(20);
  comp.set_brightness(0.5f);
  comp.set_root(&fill);
  comp.setup();

  // 1. Perceptual gamma-2.8 brightness matches ESPHome's (0.5)^2.8 (~37/255).
  const LinearLut lut28 = make_test_linear_lut(2.8f);
  fill.set_fill_color(Color::WHITE);
  comp.set_linear_lut(&lut28);
  comp.set_dither_mode(DitherMode::NONE);
  comp.loop();
  EXPECT_GE(mock_light.raw_pixel(0).r, 36);
  EXPECT_LE(mock_light.raw_pixel(0).r, 38);

  // Switch back to default 2.2 LUT for deterministic Bayer fractional tests.
  comp.set_linear_lut(&LinearLut::srgb_2_2());

  // 2. SPATIAL mode distributes fractional values across the 4x4 grid with
  // zero temporal flicker or redundant schedule_show() calls on static frames.
  // sRGB 80 at perceptual b=0.5 (gamma 2.2) -> q8=1109 (int=4, frac=85):
  // 5 of 16 Bayer thresholds (8, 24, 40, 56, 72) satisfy frac > thr -> 5.
  fill.set_fill_color(Color(80, 0, 0));
  comp.set_dither_mode(DitherMode::SPATIAL);
  esphome::test::g_mock_millis = 8020;
  comp.loop();
  const int shows_after_spatial = mock_light.show_count();
  int count_lo = 0;
  int count_hi = 0;
  for (int i = 0; i < 16; ++i) {
    const uint8_t r = mock_light.raw_pixel(i).r;
    if (r == 4) count_lo++;
    if (r == 5) count_hi++;
  }
  EXPECT_EQ(count_lo, 11);
  EXPECT_EQ(count_hi, 5);

  for (int f = 1; f <= 4; ++f) {
    esphome::test::g_mock_millis = 8020 + static_cast<uint32_t>(f * 20);
    comp.loop();
  }
  EXPECT_EQ(mock_light.show_count(), shows_after_spatial);

  // 3. TEMPORAL dark-pixel strobe suppression: when integer == 0 (sRGB 40 at
  // perceptual b=0.5 -> q8=241, int=0, frac=241), pixels stay spatially
  // dithered across all 4 frames without 0 <-> 1 blinking.
  fill.set_fill_color(Color(40, 0, 0));
  comp.set_dither_mode(DitherMode::TEMPORAL);
  esphome::test::g_mock_millis = 8120;
  comp.loop();
  uint8_t dim_baseline[16];
  int lit_count = 0;
  for (int i = 0; i < 16; ++i) {
    dim_baseline[i] = mock_light.raw_pixel(i).r;
    EXPECT_TRUE(dim_baseline[i] == 0 || dim_baseline[i] == 1);
    if (dim_baseline[i] == 1) lit_count++;
  }
  EXPECT_GT(lit_count, 0);
  EXPECT_LT(lit_count, 16);

  const int shows_after_dim_first = mock_light.show_count();
  for (int f = 1; f < 4; ++f) {
    esphome::test::g_mock_millis = 8120 + static_cast<uint32_t>(f * 20);
    comp.loop();
    for (int i = 0; i < 16; ++i) {
      EXPECT_EQ(mock_light.raw_pixel(i).r, dim_baseline[i]);
    }
  }
  EXPECT_EQ(mock_light.show_count(), shows_after_dim_first);

  // 4. TEMPORAL 25 Hz cadence & spatial anti-phase for integer >= 1 (sRGB 80 at
  // perceptual b=0.5 -> int=4, frac=85): pixel (0,0) (spatial_thr=8) alternates
  // ON/OFF every frame while neighbor (1,0) (spatial_thr=136) stays opposite.
  fill.set_fill_color(Color(80, 0, 0));
  uint8_t p00[4];
  uint8_t p10[4];
  for (int f = 0; f < 4; ++f) {
    esphome::test::g_mock_millis = 8220 + static_cast<uint32_t>(f * 20);
    comp.loop();
    p00[f] = mock_light.raw_pixel(0).r;
    p10[f] = mock_light.raw_pixel(1).r;
    EXPECT_TRUE(p00[f] == 4 || p00[f] == 5);
    EXPECT_TRUE(p10[f] == 4 || p10[f] == 5);
    EXPECT_NE(p00[f], p10[f]);
  }
  EXPECT_EQ(p00[0], p00[2]);
  EXPECT_EQ(p00[1], p00[3]);
  EXPECT_NE(p00[0], p00[1]);
}

TEST(ComponentTests, ConcurrentAccessorsLockedSafe) {
  MockDisplay disp(32, 32);
  ElementComponent comp;
  FlexElement flex(&comp, nullptr);
  OverlayElement overlay(&comp, &flex);
  WeatherElement weather(&comp, &overlay);
  RandomElement random(&comp, &flex);
  MetaballsAnimationElement anim(&comp, &random);
  RectangleElement rect(&comp, &random);

  rect.fill_binding()->set_color(Color::WHITE);
  random.add_element(&anim);
  random.add_element(&rect);
  overlay.add_element(&weather);
  flex.add_element(&overlay);
  flex.add_element(&random);

  comp.set_display(&disp);
  comp.set_root(&flex);
  comp.setup();

  std::atomic<bool> stop{false};
  std::thread mutator([&]() {
    for (int i = 0; i < 200; ++i) {
      flex.set_direction((i & 1) ? FlexDirection::ROW : FlexDirection::COLUMN);
      flex.set_justify_content((i & 1) ? JustifyContent::START
                                       : JustifyContent::CENTER);
      flex.set_gap(i & 3);
      flex.set_collapse_inactive((i & 1) == 0);
      flex.set_active_mode((i & 1) ? ActiveMode::ALL : ActiveMode::ANY);
      (void)flex.get_active_mode();
      weather.set_condition((i & 1) ? "sunny" : "clear-night");
      weather.set_night((i & 2) != 0);
      weather.set_speed(1.0f + 0.1f * static_cast<float>(i % 5));
      (void)weather.get_condition();
      (void)weather.is_night();
      anim.set_count(2 + (i % 4));
      anim.set_speed(1.0f + 0.25f * static_cast<float>(i % 4));
      if ((i & 1) == 0) {
        random.push(0);
      } else {
        random.clear_queue();
      }
      (void)random.has_queue();
      (void)random.queue_size();
      comp.brightness_binding()->set_static(0.5f);
      (void)comp.get_width();
      (void)comp.get_height();
    }
    stop.store(true);
  });

  while (!stop.load()) {
    comp.draw(disp, true);
  }
  mutator.join();
}

TEST(ComponentTests, ReentrantDisableDuringDrawAndTransitionSafe) {
  esphome::test::g_mock_millis = 100;
  ElementComponent comp;
  MockDisplay disp(16, 16);
  comp.set_display(&disp);

  // 1. Re-entrant disable during normal ContainerElement draw must not free
  // the active Surface while sibling elements still render into Canvas.
  OverlayElement root1(&comp, nullptr);
  MockElement trigger(&comp, &root1);
  RectangleElement sibling(&comp, &root1);
  sibling.set_fill_color(Color::WHITE);
  trigger.draw_callback = [&](Canvas&, const Rect<float>&) {
    comp.set_enabled(false, TransitionType::NONE);
  };
  root1.add_element(&trigger);
  root1.add_element(&sibling);

  comp.set_root(&root1);
  comp.setup();
  comp.draw(disp, false);
  EXPECT_FALSE(comp.is_enabled());
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);

  // 2. Re-entrant disable during an active TransitionRunner::draw must not
  // delete the running TransitionRunner (heap UAF) or active Surface.
  ElementComponent comp2;
  MockDisplay disp2(16, 16);
  comp2.set_display(&disp2);
  MockElement root2(&comp2, nullptr);
  int draw_calls = 0;
  root2.draw_callback = [&](Canvas& c, const Rect<float>& b) {
    ++draw_calls;
    c.fill_rect(b, Color::WHITE);
    comp2.set_enabled(false, TransitionType::NONE);
  };
  comp2.set_root(&root2);
  comp2.set_enable_transition(TransitionType::FADE);
  comp2.set_transition_duration(200);
  comp2.set_enabled(false, TransitionType::NONE);
  comp2.setup();
  comp2.set_enabled(true, TransitionType::FADE);
  esphome::test::g_mock_millis = 150;
  comp2.draw(disp2, false);
  EXPECT_EQ(draw_calls, 1);
  EXPECT_FALSE(comp2.is_enabled());
  EXPECT_EQ(disp2.get_pixel(0, 0), Color::BLACK);
}

TEST(ComponentTests, PowerTransitionsRecoverFromTransitionBufferOom) {
  esphome::test::g_mock_millis = 1000;
  ElementComponent comp;
  MockDisplay disp(16, 16);
  RectangleElement rect(&comp, nullptr);
  rect.set_fill_color(Color::WHITE);

  comp.set_display(&disp);
  comp.set_root(&rect);
  comp.set_transition_duration(200);
  comp.setup();

  // Warm up main Surface allocation before injecting OOM on transition buffers.
  comp.draw(disp, false);
  EXPECT_EQ(disp.get_pixel(0, 0), Color::WHITE);

  // 1. DISABLING transition OOM cancels TransitionRunner; next loop/draw must
  // still transition cleanly to DISABLED rather than staying stuck DISABLING.
  comp.set_enabled(false, TransitionType::FADE);
  EXPECT_EQ(comp.power_state(), PowerState::DISABLING);

  esphome::test::g_mock_millis = 1050;
  esphome::test::g_mock_ram_alloc_fail_after = 0;
  comp.draw(disp, false);
  esphome::test::g_mock_ram_alloc_fail_after = -1;

  esphome::test::g_mock_millis = 1300;
  comp.loop();
  comp.draw(disp, false);
  EXPECT_EQ(comp.power_state(), PowerState::DISABLED);
  EXPECT_FALSE(comp.is_enabled());
  EXPECT_EQ(disp.get_pixel(0, 0), Color::BLACK);

  // 2. ENABLING transition OOM must similarly recover to ENABLED.
  comp.set_enabled(true, TransitionType::FADE);
  EXPECT_EQ(comp.power_state(), PowerState::ENABLING);

  esphome::test::g_mock_millis = 1350;
  comp.draw(disp, false);  // allocate surface first
  comp.set_enabled(false, TransitionType::NONE);
  comp.set_enabled(true, TransitionType::FADE);
  esphome::test::g_mock_millis = 1400;
  // Let surface_ resize succeed, fail TransitionRunner::from_buf_ resize.
  esphome::test::g_mock_ram_alloc_fail_after = 1;
  comp.draw(disp, false);
  esphome::test::g_mock_ram_alloc_fail_after = -1;

  esphome::test::g_mock_millis = 1650;
  comp.loop();
  EXPECT_EQ(comp.power_state(), PowerState::ENABLED);
  EXPECT_TRUE(comp.is_enabled());
}

TEST(ComponentTests, Rgb565DisplayFlushColorBalanceAndOobPixelMapperSafe) {
  // 1. Display > 4096 px uses RGB565 surface format cleanly.
  esphome::test::g_mock_millis = 9000;
  MockDisplay large_disp(65, 65);
  ElementComponent disp_comp;
  RectangleElement fill(&disp_comp, nullptr);
  fill.set_fill_color(Color(255, 128, 0));
  disp_comp.set_display(&large_disp);
  disp_comp.set_root(&fill);
  disp_comp.setup();
  disp_comp.draw(large_disp, false);
  const Color flushed = large_disp.get_pixel(32, 32);
  EXPECT_GT(flushed.r, 240);
  EXPECT_GT(flushed.g, 110);
  EXPECT_LT(flushed.g, 145);
  EXPECT_EQ(flushed.b, 0);

  // 2. color_balance scales RGB channels and OOB pixel_mapper indices are
  // ignored without crashing or writing out of bounds.
  light::AddressableLight mock_light(8);
  light::AddressableLightState light_state(&mock_light);
  ElementComponent light_comp;
  RectangleElement white(&light_comp, nullptr);
  white.set_fill_color(Color::WHITE);
  light_comp.set_light(&light_state);
  light_comp.set_light_dimensions(4, 2);
  light_comp.set_dither_mode(DitherMode::NONE);
  light_comp.set_brightness(1.0f);
  light_comp.set_color_balance(1.0f, 0.5f, 0.0f);
  light_comp.set_pixel_mapper([](int x, int y) -> int {
    if (x == 0 && y == 0) return -1;   // negative OOB
    if (x == 1 && y == 0) return 999;  // past light->size()
    return y * 4 + x;
  });
  light_comp.set_root(&white);
  light_comp.setup();
  light_comp.loop();

  EXPECT_EQ(mock_light.raw_pixel(0), Color::BLACK);
  EXPECT_EQ(mock_light.raw_pixel(1), Color::BLACK);
  const Color balanced = mock_light.raw_pixel(2);
  EXPECT_EQ(balanced.r, 255);
  EXPECT_GT(balanced.g, 115);
  EXPECT_LT(balanced.g, 140);
  EXPECT_EQ(balanced.b, 0);
}

TEST(ComponentTests, BrightnessScaleBindingActionsConditionsAndPixelMapLut) {
  esphome::test::g_mock_millis = 1000;
  light::AddressableLight mock_light(4);
  light::AddressableLightState light_state(&mock_light);
  ElementComponent comp;
  RectangleElement rect(&comp, nullptr);
  rect.set_fill_color(Color::WHITE);

  comp.set_light(&light_state);
  comp.set_light_dimensions(2, 2);
  comp.set_dither_mode(DitherMode::NONE);
  comp.set_brightness(1.0f);

  // 1. Pixel map LUT maps pixels and skips kUnmappedPixel (0xFFFF).
  static constexpr uint16_t kLut[4] = {
      3,
      ElementComponent::kUnmappedPixel,
      1,
      0,
  };
  comp.set_pixel_map_lut(kLut, 4);

  // 2. Dynamic brightness_scale_binding with NaN fallback to 1.0f in flush.
  float scale_val = 0.5f;
  comp.brightness_scale_binding()->set_fn([&]() { return scale_val; });
  comp.set_root(&rect);
  comp.setup();
  comp.loop();

  EXPECT_EQ(mock_light.raw_pixel(2), Color::BLACK);  // unmapped LED untouched
  EXPECT_GT(mock_light.raw_pixel(3).r, 10);
  EXPECT_LT(mock_light.raw_pixel(3).r, 128);
  const uint8_t half_r = mock_light.raw_pixel(3).r;

  // Dynamic NaN brightness_scale falls back to 1.0 in both effective
  // brightness and get_brightness_scale(), while static set(NAN) clamps to 0.
  scale_val = NAN;
  esphome::test::g_mock_millis = 1050;
  comp.loop();
  EXPECT_EQ(mock_light.raw_pixel(3).r, 255);
  EXPECT_GT(mock_light.raw_pixel(3).r, half_r);
  EXPECT_NEAR(comp.get_brightness_scale(), 1.0f, 1e-4f);

  // Wave brightness with reset_on_show=true animates on an initially-enabled
  // component without requiring disable+enable first.
  ElementComponent wave_comp;
  light::AddressableLight wave_light(1);
  light::AddressableLightState wave_state(&wave_light);
  RectangleElement wave_rect(&wave_comp, nullptr);
  wave_rect.set_fill_color(Color::WHITE);
  wave_comp.set_light(&wave_state);
  wave_comp.set_light_dimensions(1, 1);
  wave_comp.set_dither_mode(DitherMode::NONE);
  wave_comp.brightness_binding()->set_wave({.type = WaveType::RAMP,
                                            .min = 0.0f,
                                            .max = 1.0f,
                                            .period_ms = 1000,
                                            .reset_on_show = true});
  wave_comp.set_root(&wave_rect);
  esphome::test::g_mock_millis = 5000;
  wave_comp.setup();
  wave_comp.loop();
  EXPECT_EQ(wave_light.raw_pixel(0).r, 0);
  esphome::test::g_mock_millis = 5500;
  wave_comp.loop();
  EXPECT_GT(wave_light.raw_pixel(0).r, 20);
  esphome::test::g_mock_millis = 5999;
  wave_comp.loop();
  EXPECT_GT(wave_light.raw_pixel(0).r, 240);

  // 3. ElementSetBrightnessScaleAction sets static scale.
  ElementSetBrightnessScaleAction<> set_scale_act(&comp);
  set_scale_act.set_scale(0.0f);
  set_scale_act.play();
  EXPECT_NEAR(comp.get_brightness_scale(), 0.0f, 1e-4f);
  esphome::test::g_mock_millis = 1100;
  comp.loop();
  EXPECT_EQ(mock_light.raw_pixel(3), Color::BLACK);

  // 4. ElementIsEnabledCondition and ElementPowerStateCondition.
  ElementIsEnabledCondition<> is_en(&comp);
  ElementPowerStateCondition<> is_disabled(&comp);
  is_disabled.set_state(PowerState::DISABLED);
  ElementPowerStateCondition<> is_disabling(&comp);
  is_disabling.set_state(PowerState::DISABLING);
  ElementPowerStateCondition<> is_enabled(&comp);
  is_enabled.set_state(PowerState::ENABLED);

  EXPECT_TRUE(is_en.check());
  EXPECT_TRUE(is_enabled.check());
  EXPECT_FALSE(is_disabled.check());

  comp.set_disable_transition(TransitionType::FADE);
  comp.set_transition_duration(200);
  comp.set_enabled(false);
  EXPECT_FALSE(is_en.check());
  EXPECT_TRUE(is_disabling.check());
  EXPECT_FALSE(is_disabled.check());

  esphome::test::g_mock_millis = 1400;
  comp.loop();
  EXPECT_FALSE(is_en.check());
  EXPECT_TRUE(is_disabled.check());
  EXPECT_FALSE(is_disabling.check());
}

}  // namespace esphome::elements::test
