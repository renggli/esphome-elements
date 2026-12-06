#include <cstring>

#include "component.h"
#include "display.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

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

}  // namespace esphome::elements::test
