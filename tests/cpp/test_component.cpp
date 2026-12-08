#include <atomic>
#include <cstring>
#include <thread>

#include "animation_3d.h"
#include "component.h"
#include "container_element.h"
#include "display.h"
#include "image_element.h"
#include "mocks/test_helpers.h"
#include "select_element.h"
#include "test_framework.h"
#include "text_element.h"

namespace esphome::elements::test {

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

  disp.get_page()->show(disp);
  EXPECT_EQ(disp.clear_calls, 1);
  ASSERT_TRUE(root.draw_bounds.size() == 1);
  EXPECT_EQ(root.draw_bounds[0], display::Rect(0, 0, 12, 8));

  comp.dump_config();
}

TEST(ElementComponent, DrawBeforeFirstLoopInitializesAndDrawsRoot) {
  ElementComponent comp;
  MockDisplay disp(8, 8);
  MockElement root(&comp, nullptr);
  root.draw_callback = [](display::Display& d, const display::Rect& b) {
    d.filled_rectangle(b.x, b.y, b.w, b.h, Color(50, 150, 200));
  };
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  // Read-only snapshot before loop() does not mutate visibility.
  ImageDisplay preview(8, 8);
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

TEST(ElementComponent, WebServerHandlerStreamsValidBmp) {
  web_server_base::WebServerBase ws;
  web_server_base::global_web_server_base = &ws;

  MockDisplay disp(3, 2);
  MockElement root;
  root.draw_callback = [](display::Display& d, const display::Rect& b) {
    d.draw_pixel_at(b.x, b.y, Color(10, 20, 30));
    d.draw_pixel_at(b.x + 2, b.y + 1, Color(40, 50, 60));
  };

  ElementComponent comp;
  comp.set_display(&disp);
  comp.set_root(&root);
  comp.setup();

  ASSERT_TRUE(ws.handlers().size() == 1);
  auto* handler = ws.handlers()[0].get();

  AsyncWebServerRequest bad_method(HTTP_POST, "/icon.bmp");
  EXPECT_FALSE(handler->canHandle(&bad_method));
  AsyncWebServerRequest bad_url(HTTP_GET, "/other");
  EXPECT_FALSE(handler->canHandle(&bad_url));
  AsyncWebServerRequest ok_req(HTTP_GET, "/icon.bmp");
  EXPECT_TRUE(handler->canHandle(&ok_req));

  // Invalid and oversized dimensions query
  AsyncWebServerRequest invalid_req(HTTP_GET, "/icon.bmp");
  invalid_req.set_param("width", "0");
  handler->handleRequest(&invalid_req);
  EXPECT_EQ(invalid_req.response_code(), 400);

  AsyncWebServerRequest oversized_req(HTTP_GET, "/icon.bmp");
  oversized_req.set_param(
      "width", std::to_string(ElementComponentHandler::MAX_BMP_DIMENSION + 1));
  oversized_req.set_param(
      "height", std::to_string(ElementComponentHandler::MAX_BMP_DIMENSION + 1));
  handler->handleRequest(&oversized_req);
  EXPECT_EQ(oversized_req.response_code(), 400);

  // Valid 3x2 BMP: row_data=9, padding=3, stride=12, headers=54 -> 78 bytes
  handler->handleRequest(&ok_req);
  EXPECT_EQ(ok_req.response_code(), 200);
  EXPECT_EQ(ok_req.response_content_type(), "image/bmp");
  EXPECT_EQ(ok_req.response_write_calls(), size_t(4));  // 2 headers + 2 rows
  const auto& bmp = ok_req.response_bytes();
  ASSERT_TRUE(bmp.size() == 78);
  EXPECT_EQ(bmp[0], 'B');
  EXPECT_EQ(bmp[1], 'M');
  // Bottom row first (y = 1): x=2 has (40, 50, 60) -> BGR at offset 54 + 6
  EXPECT_EQ(bmp[54 + 6], 60);
  EXPECT_EQ(bmp[54 + 7], 50);
  EXPECT_EQ(bmp[54 + 8], 40);
  // Row padding bytes
  EXPECT_EQ(bmp[54 + 9], 0);
  EXPECT_EQ(bmp[54 + 10], 0);
  EXPECT_EQ(bmp[54 + 11], 0);
  // Top row second (y = 0): x=0 has (10, 20, 30) -> BGR at offset 54 + 12
  EXPECT_EQ(bmp[54 + 12], 30);
  EXPECT_EQ(bmp[54 + 13], 20);
  EXPECT_EQ(bmp[54 + 14], 10);

  // Explicit width/height query override
  AsyncWebServerRequest override_req(HTTP_GET, "/icon.bmp");
  override_req.set_param("width", "4");
  override_req.set_param("height", "2");
  handler->handleRequest(&override_req);
  EXPECT_EQ(override_req.response_code(), 200);
  EXPECT_EQ(override_req.response_bytes().size(), size_t(54 + 12 * 2));
  EXPECT_TRUE(root.last_draw_ctx.read_only);
}

TEST(ElementComponent, ReadOnlyDrawDoesNotMutateElementState) {
  MockDisplay disp(16, 16);
  MockFont font(6, 8);

  // 1. DynamicTextElement: read_only skips cached lambda re-invocation and
  // leaves text cache unpopulated when called before loop/draw.
  int lambda_calls = 0;
  DynamicTextElement dyn_text(nullptr, nullptr);
  dyn_text.set_font(&font);
  dyn_text.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  dyn_text.set_scroll_overflow_only(true);
  dyn_text.set_lambda([&](DynamicTextElement&) {
    lambda_calls++;
    return lambda_calls == 1 ? std::string("FIRST") : std::string("SECOND");
  });

  // Uncached read_only evaluates once into a local string without caching.
  FrameContext ro_ctx{.frame_time = 100, .dt = 0.0f, .read_only = true};
  dyn_text.draw(disp, display::Rect(0, 0, 16, 16), ro_ctx);
  EXPECT_EQ(lambda_calls, 1);
  EXPECT_GT(disp.print_calls.size(), size_t(0));
  EXPECT_EQ(disp.print_calls.back().text, "FIRST");

  // Live update populates the cache; a subsequent read_only draw reuses it
  // without invoking the lambda again.
  FrameContext rw_ctx{.frame_time = 200, .dt = 0.1f, .read_only = false};
  dyn_text.update_state(rw_ctx);
  EXPECT_EQ(lambda_calls, 2);
  disp.clear_records();
  FrameContext ro_ctx_later{.frame_time = 999, .dt = 0.0f, .read_only = true};
  dyn_text.draw(disp, display::Rect(0, 0, 16, 16), ro_ctx_later);
  EXPECT_EQ(lambda_calls, 2);
  EXPECT_EQ(disp.print_calls.back().text, "SECOND");

  // 2. Scaled ImageElement: read_only does not populate scaled_cache_.
  image::Image img(4, 4);
  img.set_pixel(0, 0, Color(10, 20, 30));
  ImageElement scaled_img(nullptr, nullptr);
  scaled_img.set_image(&img);
  scaled_img.set_scale(0.5f);
  disp.clear_records();
  img.pixel_reads = 0;
  scaled_img.draw(disp, display::Rect(0, 0, 8, 8), ro_ctx);
  EXPECT_GT(img.pixel_reads, 0);
  // Because read_only did not populate scaled_cache_, live draw still samples.
  img.pixel_reads = 0;
  scaled_img.draw(disp, display::Rect(0, 0, 8, 8), rw_ctx);
  EXPECT_GT(img.pixel_reads, 0);
  // Repeating live draw now hits the cache.
  img.pixel_reads = 0;
  scaled_img.draw(disp, display::Rect(0, 0, 8, 8), ro_ctx);
  EXPECT_EQ(img.pixel_reads, 0);

  // 3. SelectElement FADE transition: read_only renders buffered transition
  // without mutating transition state or clearing buffers.
  MockElement a, b;
  a.draw_callback = [](display::Display& d, const display::Rect& r) {
    d.filled_rectangle(r.x, r.y, r.w, r.h, Color(200, 0, 0));
  };
  b.draw_callback = [](display::Display& d, const display::Rect& r) {
    d.filled_rectangle(r.x, r.y, r.w, r.h, Color(0, 0, 200));
  };
  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.set_transition(TransitionType::FADE, 500);
  seq.update_visibility(true);
  seq.update_state(rw_ctx);
  seq.next();
  disp.clear_records();
  seq.draw(disp, display::Rect(0, 0, 8, 8), ro_ctx);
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
  StaticTextElement label(&comp, &flex);
  label.set_font(&font);
  label.set_text("HELLO");
  label.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);

  ImageElement icon(&comp, &flex);
  icon.set_image(&img);
  icon.set_scale(0.5f);

  flex.add_element(&label);
  flex.add_element(&icon);
  screen1.add_element(&solid,
                      {.blend_mode = BlendMode::NORMAL, .opacity = 255});
  screen1.add_element(&flex, {.blend_mode = BlendMode::ADD, .opacity = 180});

  StaticTextElement screen2(&comp, &seq);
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
      AsyncWebServerRequest req(HTTP_GET, "/icon.bmp");
      if (i % 3 == 1) {
        req.set_param("width", "12");
        req.set_param("height", "12");
      } else if (i % 3 == 2) {
        req.set_param("width", "24");
        req.set_param("height", "20");
      }
      handler->handleRequest(&req);
      if (req.response_code() != 200 || req.response_bytes().size() < 54) {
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
  child0.draw_callback = [](display::Display& d, const display::Rect& b) {
    d.filled_rectangle(b.x, b.y, b.w, b.h, Color(200, 0, 0));
  };
  child1.draw_callback = [](display::Display& d, const display::Rect& b) {
    d.filled_rectangle(b.x, b.y, b.w, b.h, Color(0, 200, 0));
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
  ImageDisplay preview(8, 8);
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

}  // namespace esphome::elements::test
