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

  TestCanvas canvas(20, 20);
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(Align::TOP_LEFT);
  Rect<float> bounds{5, 6, 10, 10};
  elem.draw(canvas, bounds, make_ctx());

  EXPECT_EQ(canvas.get_pixel(6, 6), Color(255, 0, 0));
  EXPECT_FALSE(canvas.has_pixels_outside(bounds));

  elem.clear_image();
  EXPECT_FALSE(elem.is_active());
  canvas.clear();
  elem.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 0);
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
  elem.set_align(Align::TOP_LEFT);

  TestCanvas canvas(16, 16);
  elem.draw(canvas, Rect<float>{2, 3, 10, 10}, make_ctx());
  // Top-left 2x2 has two opaque reds (100,0,0) and (200,0,0) plus two
  // transparent pixels: box-filtered premultiplied average yields pure red.
  Color top_left = canvas.get_pixel(2, 3);
  EXPECT_GT(top_left.r, 80);
  EXPECT_EQ(top_left.g, 0);
  EXPECT_EQ(top_left.b, 0);
  Color bot_right = canvas.get_pixel(3, 4);
  EXPECT_EQ(bot_right.r, 0);
  EXPECT_GT(bot_right.g, 80);
  EXPECT_EQ(bot_right.b, 0);

  // Center and Bottom-Right alignment checks
  canvas.clear();
  elem.set_align(Align::CENTER);
  elem.set_anchor({.fraction = {.x = 0.5f, .y = 0.5f}});
  elem.draw(canvas, Rect<float>{0, 0, 10, 10}, make_ctx());
  // center=(5,5), dst=2x2 -> origin=(4,4) -> pixel (0,0) at (4,4), (1,1) at
  // (5,5)
  EXPECT_GT(canvas.get_pixel(4, 4).r, 80);
  EXPECT_GT(canvas.get_pixel(5, 5).g, 80);

  canvas.clear();
  elem.set_align(Align::BOTTOM_RIGHT);
  elem.set_anchor({.fraction = {.x = 1.0f, .y = 1.0f}});
  elem.draw(canvas, Rect<float>{0, 0, 10, 10}, make_ctx());
  EXPECT_GT(canvas.get_pixel(8, 8).r, 80);
  EXPECT_GT(canvas.get_pixel(9, 9).g, 80);

  // Very small scale that rounds to 0x0 should safely no-op
  canvas.clear();
  elem.set_scale(0.01f);
  elem.draw(canvas, Rect<float>{0, 0, 10, 10}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<float>{0, 0, 10, 10}), 0);
}

TEST(ImageElement, UpscaleDrawsExpandedRegion) {
  image::Image img(2, 2);
  img.set_pixel(0, 0, Color(0, 0, 255));
  ImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_scale(2.0f);  // 4x4
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(Align::TOP_LEFT);

  TestCanvas canvas(8, 8);
  elem.draw(canvas, Rect<float>{1, 1, 6, 6}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(1, 1), Color(0, 0, 255));
  EXPECT_GT(canvas.get_pixel(2, 2).b, 120);
  EXPECT_LT(canvas.get_pixel(3, 3).b, canvas.get_pixel(2, 2).b);
  EXPECT_EQ(canvas.get_pixel(4, 4), Color::BLACK);
}

TEST(ImageElement, ScaledCacheReuseInvalidationAndHideRelease) {
  image::Image img(4, 4);
  img.set_pixel(0, 0, Color(100, 0, 0));
  img.set_pixel(2, 2, Color(0, 200, 0));

  ImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_scale(0.5f);
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(Align::TOP_LEFT);

  TestCanvas canvas(8, 8);
  elem.update_visibility(true);
  elem.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_GT(img.pixel_reads, 0);

  // Repeat draw reuses cached scaled image without touching source pixels.
  img.pixel_reads = 0;
  canvas.clear();
  elem.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_EQ(img.pixel_reads, 0);
  EXPECT_GT(canvas.get_pixel(0, 0).r, 40);
  EXPECT_GT(canvas.get_pixel(1, 1).g, 80);

  // Changing scale invalidates the cache.
  elem.set_scale(0.75f);
  img.pixel_reads = 0;
  elem.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_GT(img.pixel_reads, 0);

  // Hiding releases cache so next show recomputes it cleanly.
  elem.update_visibility(false);
  elem.update_visibility(true);
  img.pixel_reads = 0;
  elem.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_GT(img.pixel_reads, 0);

  // Zero-size source image safely skips scaled drawing without reading pixels.
  image::Image empty_img(0, 0);
  elem.set_image(&empty_img);
  canvas.clear();
  elem.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<float>{0, 0, 8, 8}), 0);
  EXPECT_EQ(empty_img.pixel_reads, 0);
}

TEST(ImageElement, OpaqueBlackPreservedAndTransparencyAndWhiteLeakFixed) {
  TestCanvas canvas(8, 8);
  canvas.fill(Color(50, 60, 70));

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
  elem.set_align(Align::TOP_LEFT);
  elem.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());

  EXPECT_EQ(canvas.get_pixel(0, 0), Color(0, 0, 0));
  EXPECT_EQ(canvas.get_pixel(2, 0), Color(0, 0, 0));
  EXPECT_GT(canvas.get_pixel(0, 2).b, 80);
  EXPECT_LT(canvas.get_pixel(0, 2).b, 140);
  EXPECT_EQ(canvas.get_pixel(0, 3), Color(100, 120, 140));
  // Outside image retains background.
  EXPECT_EQ(canvas.get_pixel(5, 5), Color(50, 60, 70));

  // 2. Transparent image: opaque black (w=0xFF) draws black, while alpha-0
  // pixels are skipped cleanly.
  canvas.fill(Color(50, 60, 70));
  image::Image trans_img(4, 2);
  trans_img.set_has_transparency(true);
  // Left 2x2 box: opaque black + alpha-0 pixels -> darkens over background.
  trans_img.set_pixel_raw(0, 0, Color(0, 0, 0, 0xFF));
  trans_img.set_pixel_raw(1, 0, Color(0, 0, 0, 0xFF));
  trans_img.set_pixel_raw(0, 1, Color(0, 0, 0, 0xFF));
  trans_img.set_pixel_raw(1, 1, Color(0, 0, 0, 0xFF));
  // Right 2x2 box: all transparent (alpha-0) -> skipped!
  trans_img.set_pixel_raw(2, 0, Color(0, 1, 0, 0));
  trans_img.set_pixel_raw(3, 0, Color(255, 0, 0, 0));
  trans_img.set_pixel_raw(2, 1, Color(0, 0, 0, 0));
  trans_img.set_pixel_raw(3, 1, Color(0, 0, 0, 0));

  elem.set_image(&trans_img);
  elem.set_scale(0.5f);  // 2x1 output
  elem.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());

  EXPECT_EQ(canvas.get_pixel(0, 0), Color(0, 0, 0));
  EXPECT_EQ(canvas.get_pixel(1, 0), Color(50, 60, 70));
}

TEST(ImageElement, ImageElementUpscaleUsesBilinearSmoothing) {
  image::Image img(2, 1);
  img.set_has_transparency(false);
  img.set_pixel_raw(0, 0, Color(255, 0, 0, 255));
  img.set_pixel_raw(1, 0, Color(0, 0, 255, 255));

  ImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_scale(2.0f);  // 4x2 output
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(Align::TOP_LEFT);

  TestCanvas c(6, 4);
  elem.draw(c, Rect<float>{0.0f, 0.0f, 4.0f, 2.0f}, make_ctx());
  const Color p1 = c.get_pixel(1, 0);
  const Color p2 = c.get_pixel(2, 0);
  EXPECT_TRUE((p1.r > 40 && p1.b > 40) || (p2.r > 40 && p2.b > 40));
}

TEST(ImageElement, SetScaleRejectsNonFiniteNonPositiveAndHugeDimensions) {
  image::Image img(4, 2);
  img.set_pixel(1, 0, Color(255, 0, 0));

  ImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_anchor({.fraction = {.x = 0.0f, .y = 0.0f}});
  elem.set_align(Align::TOP_LEFT);

  for (float bad : {NAN, INFINITY, -INFINITY, -2.0f, 0.0f}) {
    TestCanvas c(8, 8);
    elem.set_scale(bad);
    elem.draw(c, Rect<float>{0.0f, 0.0f, 8.0f, 8.0f}, make_ctx());
    EXPECT_EQ(c.get_pixel(1, 0), Color(255, 0, 0));
  }

  TestCanvas huge_c(8, 8);
  elem.set_scale(1e10f);
  elem.draw(huge_c, Rect<float>{0.0f, 0.0f, 8.0f, 8.0f}, make_ctx());
  EXPECT_EQ(huge_c.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);
}

TEST(ImageElement, ReleasesDownscaleCacheOnClearAndScaleUp) {
  struct InspectableImageElement : public ImageElement {
    using ImageElement::ImageElement;
    bool has_cache() const { return scaled_cache_.valid(); }
  };
  image::Image img(8, 8);
  img.set_has_transparency(false);
  img.set_pixel_raw(0, 0, Color(255, 0, 0, 255));

  InspectableImageElement elem(nullptr, nullptr);
  elem.set_image(&img);
  elem.set_scale(0.5f);
  TestCanvas c(8, 8);
  elem.draw(c, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_TRUE(elem.has_cache());

  elem.set_scale(1.0f);
  EXPECT_FALSE(elem.has_cache());

  elem.set_scale(0.5f);
  elem.draw(c, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_TRUE(elem.has_cache());

  elem.clear_image();
  EXPECT_FALSE(elem.has_cache());
}

}  // namespace esphome::elements::test
