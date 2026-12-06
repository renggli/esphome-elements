#include "image_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(ImageElement, ActiveClearAndNativeDraw) {
  ImageElement elem(nullptr, nullptr);
  EXPECT_FALSE(elem.is_active());

  image::Image img(4, 2);
  img.set_pixel(1, 0, Color(255, 0, 0));
  elem.set_image(&img);
  EXPECT_TRUE(elem.is_active());

  MockDisplay disp(20, 20);
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(display::ImageAlign::TOP_LEFT);
  display::Rect bounds(5, 6, 10, 10);
  elem.draw(disp, bounds, make_ctx());

  ASSERT_TRUE(disp.image_calls.size() == 1);
  EXPECT_EQ(disp.image_calls[0].x, 5);
  EXPECT_EQ(disp.image_calls[0].y, 6);
  EXPECT_EQ(disp.get_pixel(6, 6), Color(255, 0, 0));
  EXPECT_FALSE(disp.has_pixels_outside(bounds));

  elem.clear_image();
  EXPECT_FALSE(elem.is_active());
  elem.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.image_calls.size(), size_t(1));
}

TEST(ImageElement, ScaledDownscaleBoxFilterAndAlignments) {
  image::Image img(4, 4);
  // Top-left 2x2: one opaque (100, 0, 0), one opaque (200, 0, 0), two
  // transparent
  img.set_pixel(0, 0, Color(100, 0, 0));
  img.set_pixel(1, 0, Color(200, 0, 0));
  img.set_pixel(2, 2, Color(0, 255, 0));

  ImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_scale(0.5f);  // 4x4 -> 2x2
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(display::ImageAlign::TOP_LEFT);

  MockDisplay disp(16, 16);
  elem.draw(disp, display::Rect(2, 3, 10, 10), make_ctx());
  EXPECT_EQ(disp.image_calls.size(), size_t(0));
  // Average of non-transparent (100 and 200) = 150
  EXPECT_EQ(disp.get_pixel(2, 3), Color(150, 0, 0));
  EXPECT_EQ(disp.get_pixel(3, 4), Color(0, 255, 0));

  // Center and Bottom-Right alignment checks
  disp.clear_records();
  elem.set_align(display::ImageAlign::CENTER);
  elem.set_anchor({.fraction = {.x = 0.5f, .y = 0.5f}});
  elem.draw(disp, display::Rect(0, 0, 10, 10), make_ctx());
  // center=(5,5), dst=2x2 -> origin=(4,4) -> pixel (0,0) at (4,4), (1,1) at
  // (5,5)
  EXPECT_EQ(disp.get_pixel(4, 4), Color(150, 0, 0));
  EXPECT_EQ(disp.get_pixel(5, 5), Color(0, 255, 0));

  disp.clear_records();
  elem.set_align(display::ImageAlign::BOTTOM_RIGHT);
  elem.set_anchor({.fraction = {.x = 1.0f, .y = 1.0f}});
  elem.draw(disp, display::Rect(0, 0, 10, 10), make_ctx());
  EXPECT_EQ(disp.get_pixel(8, 8), Color(150, 0, 0));
  EXPECT_EQ(disp.get_pixel(9, 9), Color(0, 255, 0));

  // Very small scale that rounds to 0x0 should safely no-op
  disp.clear_records();
  elem.set_scale(0.01f);
  elem.draw(disp, display::Rect(0, 0, 10, 10), make_ctx());
  EXPECT_EQ(disp.pixel_count_in(display::Rect(0, 0, 10, 10)), 0);
}

TEST(ImageElement, UpscaleDrawsExpandedRegion) {
  image::Image img(2, 2);
  img.set_pixel(0, 0, Color(0, 0, 255));
  ImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_scale(2.0f);  // 4x4
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(display::ImageAlign::TOP_LEFT);

  MockDisplay disp(8, 8);
  elem.draw(disp, display::Rect(1, 1, 6, 6), make_ctx());
  EXPECT_EQ(disp.get_pixel(1, 1), Color(0, 0, 255));
  EXPECT_EQ(disp.get_pixel(2, 2), Color(0, 0, 255));
  EXPECT_EQ(disp.get_pixel(3, 3), Color::BLACK);
}

TEST(ImageElement, ScaledCacheReuseInvalidationAndHideRelease) {
  image::Image img(4, 4);
  img.set_pixel(0, 0, Color(100, 0, 0));
  img.set_pixel(2, 2, Color(0, 200, 0));

  ImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_scale(0.5f);
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(display::ImageAlign::TOP_LEFT);

  MockDisplay disp(8, 8);
  elem.update_visibility(true);
  elem.draw(disp, display::Rect(0, 0, 8, 8), make_ctx());
  EXPECT_GT(img.pixel_reads, 0);

  // Repeat draw reuses cached scaled image without touching source pixels.
  img.pixel_reads = 0;
  disp.clear_records();
  elem.draw(disp, display::Rect(0, 0, 8, 8), make_ctx());
  EXPECT_EQ(img.pixel_reads, 0);
  EXPECT_EQ(disp.get_pixel(0, 0), Color(100, 0, 0));
  EXPECT_EQ(disp.get_pixel(1, 1), Color(0, 200, 0));

  // Changing scale invalidates the cache.
  elem.set_scale(0.75f);
  img.pixel_reads = 0;
  elem.draw(disp, display::Rect(0, 0, 8, 8), make_ctx());
  EXPECT_GT(img.pixel_reads, 0);

  // Hiding releases cache so next show recomputes it cleanly.
  elem.update_visibility(false);
  elem.update_visibility(true);
  img.pixel_reads = 0;
  elem.draw(disp, display::Rect(0, 0, 8, 8), make_ctx());
  EXPECT_GT(img.pixel_reads, 0);

  // Zero-size source image safely skips scaled drawing without reading pixels.
  image::Image empty_img(0, 0);
  elem.set_image(&empty_img);
  disp.clear_records();
  elem.draw(disp, display::Rect(0, 0, 8, 8), make_ctx());
  EXPECT_EQ(disp.pixel_count_in(display::Rect(0, 0, 8, 8)), 0);
  EXPECT_EQ(empty_img.pixel_reads, 0);
}

TEST(ImageElement, OpaqueBlackPreservedAndTransparencyAndWhiteLeakFixed) {
  MockDisplay disp(8, 8);
  disp.fill(Color(50, 60, 70));

  // 1. Opaque image draws black pixels over non-black background when scaled.
  image::Image opaque_img(2, 2);
  opaque_img.set_has_transparency(false);
  opaque_img.set_pixel_raw(0, 0, Color(0, 0, 0, 0xFF));
  opaque_img.set_pixel_raw(1, 0, Color(0, 0, 0, 0));
  opaque_img.set_pixel_raw(0, 1, Color(100, 120, 140, 0xFF));
  opaque_img.set_pixel_raw(1, 1, Color(100, 120, 140, 0xFF));

  ImageElement elem(nullptr, nullptr);
  elem.set_image(&opaque_img);
  elem.set_scale(2.0f);  // 4x4 output
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(display::ImageAlign::TOP_LEFT);
  elem.draw(disp, display::Rect(0, 0, 8, 8), make_ctx());

  EXPECT_EQ(disp.get_pixel(0, 0), Color(0, 0, 0, 0));
  EXPECT_EQ(disp.get_pixel(2, 0), Color(0, 0, 0, 0));
  EXPECT_EQ(disp.get_pixel(0, 2), Color(100, 120, 140, 0));
  EXPECT_EQ(disp.get_pixel(0, 2).w, uint8_t(0));
  // Outside image retains background.
  EXPECT_EQ(disp.get_pixel(5, 5), Color(50, 60, 70));

  // 2. Transparent image: opaque black (w=0xFF) draws black, while chroma-key
  // (0,1,0,0) and alpha-0 (255,0,0,0) pixels are skipped cleanly.
  disp.fill(Color(50, 60, 70));
  image::Image trans_img(4, 2);
  trans_img.set_has_transparency(true);
  // Left 2x2 box: opaque black + chroma-key + alpha-0 -> averages only opaque
  // black -> (0,0,0,0) written.
  trans_img.set_pixel_raw(0, 0, Color(0, 0, 0, 0xFF));
  trans_img.set_pixel_raw(1, 0, Color(0, 1, 0, 0));
  trans_img.set_pixel_raw(0, 1, Color(255, 0, 0, 0));
  trans_img.set_pixel_raw(1, 1, Color(0, 1, 0, 0));
  // Right 2x2 box: all transparent (chroma-key + alpha-0) -> skipped!
  trans_img.set_pixel_raw(2, 0, Color(0, 1, 0, 0));
  trans_img.set_pixel_raw(3, 0, Color(255, 0, 0, 0));
  trans_img.set_pixel_raw(2, 1, Color(0, 0, 0, 0));
  trans_img.set_pixel_raw(3, 1, Color(0, 0, 0, 0));

  elem.set_image(&trans_img);
  elem.set_scale(0.5f);  // 2x1 output
  elem.draw(disp, display::Rect(0, 0, 8, 8), make_ctx());

  EXPECT_EQ(disp.get_pixel(0, 0), Color(0, 0, 0, 0));
  EXPECT_EQ(disp.get_pixel(1, 0), Color(50, 60, 70));
}

}  // namespace esphome::elements::test
