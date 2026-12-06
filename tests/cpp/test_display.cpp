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
}

}  // namespace esphome::elements::test
