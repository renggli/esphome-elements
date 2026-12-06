#include "color.h"
#include "container_element.h"
#include "mocks/test_helpers.h"
#include "rectangle_element.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

constexpr Color kGradientStops[] = {
    Color(16, 32, 48),
    Color(128, 128, 128),
    Color(255, 255, 255),
};
const ColorScheme kTestGradient(kGradientStops, 3);

}  // namespace

TEST(RectangleElement, TypeNameAndSolidFill) {
  RectangleElement rect(nullptr, nullptr);
  EXPECT_EQ(std::string(rect.get_type_name()), "rectangle");

  MockDisplay disp(16, 16);
  display::Rect bounds(3, 4, 5, 6);

  // Default fill without explicit color or color_scheme is Color::WHITE.
  rect.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.pixel_count_in(bounds), 30);
  EXPECT_EQ(disp.get_pixel(3, 4), Color::WHITE);

  disp.clear_records();
  rect.set_color(Color(10, 20, 30));
  rect.draw(disp, bounds, make_ctx());

  EXPECT_EQ(disp.pixel_count_in(bounds), 30);
  EXPECT_FALSE(disp.has_pixels_outside(bounds));
  EXPECT_EQ(disp.get_pixel(3, 4), Color(10, 20, 30));
  EXPECT_EQ(disp.get_pixel(7, 9), Color(10, 20, 30));
}

TEST(RectangleElement, EmptyAndZeroBoundsAreNoOps) {
  RectangleElement rect(nullptr, nullptr);
  rect.set_color(Color::WHITE);
  rect.set_color_scheme(&kTestGradient);

  MockDisplay disp(8, 8);
  rect.draw(disp, display::Rect(0, 0, 0, 4), make_ctx());
  rect.draw(disp, display::Rect(0, 0, 4, 0), make_ctx());
  rect.draw(disp, display::Rect(0, 0, -2, 4), make_ctx());
  rect.draw(disp, display::Rect(0, 0, 4, -2), make_ctx());

  EXPECT_EQ(disp.pixel_count_in(display::Rect(0, 0, 8, 8)), 0);
}

TEST(RectangleElement, GradientDirections) {
  MockDisplay disp(16, 16);
  display::Rect bounds(2, 3, 5, 5);
  const Color start = kGradientStops[0];
  const Color mid = kGradientStops[1];
  const Color end = kGradientStops[2];

  RectangleElement rect(nullptr, nullptr);
  rect.set_color_scheme(&kTestGradient);

  // Horizontal: left edge start, right edge end, constant vertically.
  rect.set_direction(GradientDirection::HORIZONTAL);
  rect.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.get_pixel(2, 3), start);
  EXPECT_EQ(disp.get_pixel(2, 7), start);
  EXPECT_EQ(disp.get_pixel(4, 5), mid);
  EXPECT_EQ(disp.get_pixel(6, 3), end);
  EXPECT_EQ(disp.get_pixel(6, 7), end);
  EXPECT_FALSE(disp.has_pixels_outside(bounds));

  // Vertical: top edge start, bottom edge end, constant horizontally.
  disp.clear_records();
  rect.set_direction(GradientDirection::VERTICAL);
  rect.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.get_pixel(2, 3), start);
  EXPECT_EQ(disp.get_pixel(6, 3), start);
  EXPECT_EQ(disp.get_pixel(4, 5), mid);
  EXPECT_EQ(disp.get_pixel(2, 7), end);
  EXPECT_EQ(disp.get_pixel(6, 7), end);

  // Diagonal: top-left start, center mid, bottom-right end.
  disp.clear_records();
  rect.set_direction(GradientDirection::DIAGONAL);
  rect.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.get_pixel(2, 3), start);
  EXPECT_EQ(disp.get_pixel(4, 5), mid);
  EXPECT_EQ(disp.get_pixel(6, 7), end);

  // Radial: center start, corners end.
  disp.clear_records();
  rect.set_direction(GradientDirection::RADIAL);
  rect.draw(disp, bounds, make_ctx());
  EXPECT_EQ(disp.get_pixel(4, 5), start);
  EXPECT_EQ(disp.get_pixel(2, 3), end);
  EXPECT_EQ(disp.get_pixel(6, 7), end);
}

TEST(RectangleElement, SinglePixelDimensionsDoNotDivideByZero) {
  RectangleElement rect(nullptr, nullptr);
  rect.set_color_scheme(&kTestGradient);
  MockDisplay disp(8, 8);

  for (auto dir : {GradientDirection::HORIZONTAL, GradientDirection::VERTICAL,
                   GradientDirection::DIAGONAL, GradientDirection::RADIAL}) {
    disp.clear_records();
    rect.set_direction(dir);
    rect.draw(disp, display::Rect(1, 1, 1, 1), make_ctx());
    EXPECT_EQ(disp.get_pixel(1, 1), kGradientStops[0]);

    disp.clear_records();
    rect.draw(disp, display::Rect(2, 1, 4, 1), make_ctx());
    EXPECT_EQ(disp.pixel_count_in(display::Rect(2, 1, 4, 1)), 4);

    disp.clear_records();
    rect.draw(disp, display::Rect(1, 2, 1, 4), make_ctx());
    EXPECT_EQ(disp.pixel_count_in(display::Rect(1, 2, 1, 4)), 4);
  }
}

TEST(RectangleElement, OverlayBlendIntegration) {
  RectangleElement bg(nullptr, nullptr);
  bg.set_color(Color(100, 100, 100));

  RectangleElement fg(nullptr, nullptr);
  fg.set_color_scheme(&kTestGradient);
  fg.set_direction(GradientDirection::HORIZONTAL);

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&bg);
  overlay.add_element(&fg, OverlayItem{BlendMode::ADD, 128});

  MockDisplay disp(3, 2);
  overlay.draw(disp, display::Rect(0, 0, 3, 2), make_ctx());

  // ADD clamps dst+src before opacity lerp:
  // x=0 (src.r=16): ADD(100,16)=116 -> lerp(100,116,128/255) ≈ 108.
  // x=2 (src.r=255): ADD(100,255)=255 -> lerp(100,255,128/255) ≈ 178.
  Color left = disp.get_pixel(0, 0);
  Color right = disp.get_pixel(2, 0);
  EXPECT_GE(left.r, 106);
  EXPECT_LE(left.r, 110);
  EXPECT_GE(right.r, 175);
  EXPECT_LE(right.r, 181);
  EXPECT_LT(left.r, right.r);
}

TEST(RectangleElement, DisjointParentClipDrawsZeroPixels) {
  RectangleElement rect(nullptr, nullptr);
  rect.set_color(Color::WHITE);

  MockDisplay disp(10, 10);
  disp.start_clipping(display::Rect(0, 0, 4, 10));
  rect.draw(disp, display::Rect(6, 0, 4, 10), make_ctx());
  disp.end_clipping();
  EXPECT_EQ(disp.pixel_count_in(display::Rect(0, 0, 10, 10)), 0);
}

}  // namespace esphome::elements::test
