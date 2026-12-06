#include "display.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(Display, ImageDisplayAllocationAndPixels) {
  ImageDisplay img(4, 3);
  EXPECT_TRUE(img.is_valid());
  EXPECT_EQ(img.get_width(), 4);
  EXPECT_EQ(img.get_height(), 3);
  EXPECT_EQ(img.get_display_type(), display::DisplayType::DISPLAY_TYPE_COLOR);

  Color red(255, 0, 0);
  img.draw_pixel_at(2, 1, red);
  img.draw_pixel_at(-1, 0, red);
  img.draw_pixel_at(4, 0, red);

  EXPECT_EQ(img.get_pixel(2, 1), red);
  EXPECT_EQ(img.get_pixel(0, 0), display::COLOR_OFF);
  EXPECT_EQ(img.get_pixel(-1, 0), display::COLOR_OFF);
  EXPECT_EQ(img.get_pixel(4, 0), display::COLOR_OFF);

  MockDisplay target(8, 8);
  img.draw(3, 2, &target, display::COLOR_ON, display::COLOR_OFF);
  EXPECT_EQ(target.get_pixel(5, 3), red);
  EXPECT_EQ(target.get_pixel(3, 2), display::COLOR_OFF);

  ImageDisplay empty(0, 0);
  EXPECT_FALSE(empty.is_valid());

  ImageDisplay both_negative(-4, -4);
  EXPECT_FALSE(both_negative.is_valid());
  EXPECT_EQ(both_negative.get_width(), 0);
  EXPECT_EQ(both_negative.get_height(), 0);

  // Fast fill and clear update every pixel.
  Color green(0, 200, 0);
  img.fill(green);
  for (int y = 0; y < 3; y++) {
    for (int x = 0; x < 4; x++) {
      EXPECT_EQ(img.get_pixel(x, y), green);
    }
  }
  img.clear();
  for (int y = 0; y < 3; y++) {
    for (int x = 0; x < 4; x++) {
      EXPECT_EQ(img.get_pixel(x, y), display::COLOR_OFF);
    }
  }
}

TEST(Display, ImageDisplayRespectsClipping) {
  ImageDisplay img(4, 4);
  Color blue(0, 0, 255);
  img.start_clipping(display::Rect(1, 1, 2, 2));
  img.draw_pixel_at(0, 0, blue);
  img.draw_pixel_at(1, 1, blue);
  img.draw_pixel_at(2, 2, blue);
  img.draw_pixel_at(3, 3, blue);
  img.end_clipping();

  EXPECT_EQ(img.get_pixel(0, 0), display::COLOR_OFF);
  EXPECT_EQ(img.get_pixel(1, 1), blue);
  EXPECT_EQ(img.get_pixel(2, 2), blue);
  EXPECT_EQ(img.get_pixel(3, 3), display::COLOR_OFF);
}

TEST(Display, ScopedDisplayClipSkipsFullDisplayAndClipsSubRect) {
  MockDisplay disp(10, 8);

  {
    ScopedDisplayClip full(disp, display::Rect(0, 0, 10, 8));
    EXPECT_EQ(disp.clip_start_count, 0);
    disp.draw_pixel_at(9, 7, Color::WHITE);
  }
  EXPECT_EQ(disp.clip_end_count, 0);
  EXPECT_EQ(disp.get_pixel(9, 7), Color::WHITE);

  disp.clear_records();
  {
    ScopedDisplayClip outer(disp, display::Rect(2, 2, 6, 4));
    EXPECT_EQ(disp.clip_start_count, 1);
    disp.draw_pixel_at(1, 2, Color::WHITE);
    disp.draw_pixel_at(2, 2, Color::WHITE);
    {
      ScopedDisplayClip inner(disp, display::Rect(4, 3, 4, 3));
      EXPECT_EQ(disp.clip_start_count, 2);
      EXPECT_EQ(disp.max_clip_depth, 2);
      disp.draw_pixel_at(3, 3, Color::WHITE);
      disp.draw_pixel_at(4, 3, Color::WHITE);
    }
    EXPECT_EQ(disp.clip_end_count, 1);
    disp.draw_pixel_at(3, 4, Color::WHITE);
  }
  EXPECT_EQ(disp.clip_end_count, 2);
  EXPECT_TRUE(disp.get_clipping_stack().empty());
  EXPECT_EQ(disp.get_pixel(1, 2), display::COLOR_OFF);
  EXPECT_EQ(disp.get_pixel(2, 2), Color::WHITE);
  EXPECT_EQ(disp.get_pixel(3, 3), display::COLOR_OFF);
  EXPECT_EQ(disp.get_pixel(4, 3), Color::WHITE);
  EXPECT_EQ(disp.get_pixel(3, 4), Color::WHITE);

  // Negative origin should still activate clipping
  disp.clear_records();
  {
    ScopedDisplayClip neg(disp, display::Rect(-5, 0, 10, 8));
    EXPECT_EQ(disp.clip_start_count, 1);
    disp.draw_pixel_at(5, 0, Color::WHITE);
    disp.draw_pixel_at(4, 0, Color::WHITE);
  }
  EXPECT_EQ(disp.clip_end_count, 1);
  EXPECT_EQ(disp.get_pixel(5, 0), display::COLOR_OFF);
  EXPECT_EQ(disp.get_pixel(4, 0), Color::WHITE);

  // Disjoint, edge-touching, and empty nested clips must drop all pixels
  // rather than resetting ESPHome's clip rectangle to unset.
  disp.clear_records();
  {
    ScopedDisplayClip outer(disp, display::Rect(2, 2, 4, 4));
    EXPECT_FALSE(outer.is_empty());
    {
      ScopedDisplayClip disjoint(disp, display::Rect(8, 2, 2, 4));
      EXPECT_TRUE(disjoint.is_empty());
      disp.filled_rectangle(0, 0, 10, 8, Color::WHITE);
    }
    {
      ScopedDisplayClip touching(disp, display::Rect(6, 2, 2, 4));
      EXPECT_TRUE(touching.is_empty());
      disp.filled_rectangle(0, 0, 10, 8, Color::WHITE);
    }
    {
      ScopedDisplayClip empty_nested(disp, display::Rect(2, 2, 0, 4));
      EXPECT_TRUE(empty_nested.is_empty());
      disp.filled_rectangle(0, 0, 10, 8, Color::WHITE);
    }
  }
  EXPECT_TRUE(disp.get_clipping_stack().empty());
  EXPECT_EQ(disp.pixel_count_in(display::Rect(0, 0, 10, 8)), 0);
}

TEST(Display, BlendDisplayPreservesUntouchedPixelsAndRespectsClipping) {
  ImageDisplay target(4, 4);
  Color bg(20, 40, 60);
  target.fill(bg);

  BlendDisplay proxy(target, BlendMode::ADD, 255);
  EXPECT_EQ(proxy.get_width(), 4);
  EXPECT_EQ(proxy.get_height(), 4);
  EXPECT_EQ(proxy.get_display_type(), display::DisplayType::DISPLAY_TYPE_COLOR);

  proxy.start_clipping(display::Rect(1, 1, 2, 2));
  proxy.draw_pixel_at(0, 0, Color(10, 10, 10));  // clipped
  proxy.draw_pixel_at(1, 1, Color(10, 20, 30));  // inside
  proxy.end_clipping();

  // Clipped and untouched pixels remain equal to background
  EXPECT_EQ(target.get_pixel(0, 0), bg);
  EXPECT_EQ(target.get_pixel(2, 2), bg);
  // Drawn pixel is additive blended
  EXPECT_EQ(target.get_pixel(1, 1), Color(30, 60, 90));
}

}  // namespace esphome::elements::test
