#include "color.h"
#include "container_element.h"
#include "mocks/test_helpers.h"
#include "rectangle_element.h"
#include "test_framework.h"

namespace esphome::elements::test {

namespace {

constexpr Color kWhiteColor = Color::WHITE;
const ColorScheme kWhiteScheme(&kWhiteColor, 1);

constexpr Color kFillColor(10, 20, 30);
const ColorScheme kFillScheme(&kFillColor, 1);

constexpr Color kRedColor(255, 0, 0);
const ColorScheme kRedScheme(&kRedColor, 1);

constexpr Color kGradientStops[] = {
    Color(16, 32, 48),
    Color(128, 128, 128),
    Color(255, 255, 255),
};
const ColorScheme kTestGradient(kGradientStops, 3);

constexpr Color kBorderGradientStops[] = {
    Color(200, 0, 0),
    Color(0, 200, 0),
    Color(0, 0, 200),
};
const ColorScheme kBorderGradient(kBorderGradientStops, 3);

constexpr Color kConicStops[] = {
    Color(255, 0, 0),   Color(0, 255, 0),   Color(0, 0, 255),
    Color(255, 255, 0), Color(255, 0, 255),
};
const ColorScheme kConicGradient(kConicStops, 5);

}  // namespace

TEST(RectangleElement, TypeNameAndSolidFill) {
  RectangleElement rect(nullptr, nullptr);
  EXPECT_EQ(std::string(rect.get_type_name()), "rectangle");

  TestCanvas canvas(16, 16);
  Rect<float> bounds{3, 4, 5, 6};

  // Default rectangle without explicit fill or border draws nothing.
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 0);

  canvas.clear();
  rect.fill_binding()->set_scheme(&kFillScheme);
  rect.draw(canvas, bounds, make_ctx());

  EXPECT_EQ(canvas.pixel_count_in(bounds), 30);
  EXPECT_FALSE(canvas.has_pixels_outside(bounds));
  EXPECT_EQ(canvas.get_pixel(3, 4), kFillColor);
  EXPECT_EQ(canvas.get_pixel(7, 9), kFillColor);

  canvas.clear();
  rect.fill_binding()->set_scheme(nullptr);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 0);
}

TEST(RectangleElement, EmptyAndZeroBoundsAreNoOps) {
  RectangleElement rect(nullptr, nullptr);
  rect.fill_binding()->set_scheme(&kTestGradient);

  TestCanvas canvas(8, 8);
  rect.draw(canvas, Rect<float>{0, 0, 0, 4}, make_ctx());
  rect.draw(canvas, Rect<float>{0, 0, 4, 0}, make_ctx());
  rect.draw(canvas, Rect<float>{0, 0, -2, 4}, make_ctx());
  rect.draw(canvas, Rect<float>{0, 0, 4, -2}, make_ctx());

  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);
}

TEST(RectangleElement, GradientDirections) {
  TestCanvas canvas(16, 16);
  Rect<float> bounds{2, 3, 5, 5};
  const Color start = kGradientStops[0];
  const Color mid = kGradientStops[1];
  const Color end = kGradientStops[2];

  RectangleElement rect(nullptr, nullptr);
  rect.fill_binding()->set_scheme(&kTestGradient);

  // Horizontal: left edge start, right edge end, constant vertically.
  rect.set_fill_direction(GradientDirection::HORIZONTAL);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.get_pixel(2, 3), start);
  EXPECT_EQ(canvas.get_pixel(2, 7), start);
  EXPECT_EQ(canvas.get_pixel(4, 5), mid);
  EXPECT_EQ(canvas.get_pixel(6, 3), end);
  EXPECT_EQ(canvas.get_pixel(6, 7), end);
  EXPECT_FALSE(canvas.has_pixels_outside(bounds));

  // Vertical: top edge start, bottom edge end, constant horizontally.
  canvas.clear();
  rect.set_fill_direction(GradientDirection::VERTICAL);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.get_pixel(2, 3), start);
  EXPECT_EQ(canvas.get_pixel(6, 3), start);
  EXPECT_EQ(canvas.get_pixel(4, 5), mid);
  EXPECT_EQ(canvas.get_pixel(2, 7), end);
  EXPECT_EQ(canvas.get_pixel(6, 7), end);

  // Diagonal: top-left start, center mid, bottom-right end.
  canvas.clear();
  rect.set_fill_direction(GradientDirection::DIAGONAL);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.get_pixel(2, 3), start);
  EXPECT_EQ(canvas.get_pixel(4, 5), mid);
  EXPECT_EQ(canvas.get_pixel(6, 7), end);

  // Radial: center start, corners end.
  canvas.clear();
  rect.set_fill_direction(GradientDirection::RADIAL);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.get_pixel(4, 5), start);
  EXPECT_EQ(canvas.get_pixel(2, 3), end);
  EXPECT_EQ(canvas.get_pixel(6, 7), end);

  // Conic: clockwise from top-center (0.0 -> 0.25 -> 0.5 -> 0.75).
  canvas.clear();
  rect.fill_binding()->set_scheme(&kConicGradient);
  rect.set_fill_direction(GradientDirection::CONIC);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.get_pixel(4, 3), kConicStops[0]);
  EXPECT_EQ(canvas.get_pixel(6, 5), kConicStops[1]);
  EXPECT_EQ(canvas.get_pixel(4, 7), kConicStops[2]);
  EXPECT_EQ(canvas.get_pixel(2, 5), kConicStops[3]);
  EXPECT_EQ(canvas.get_pixel(4, 5), kConicStops[0]);
}

TEST(RectangleElement, SinglePixelDimensionsDoNotDivideByZero) {
  RectangleElement rect(nullptr, nullptr);
  rect.fill_binding()->set_scheme(&kTestGradient);
  TestCanvas canvas(8, 8);

  for (auto dir : {GradientDirection::HORIZONTAL, GradientDirection::VERTICAL,
                   GradientDirection::DIAGONAL, GradientDirection::RADIAL,
                   GradientDirection::CONIC}) {
    canvas.clear();
    rect.set_fill_direction(dir);
    rect.draw(canvas, Rect<float>{1, 1, 1, 1}, make_ctx());
    EXPECT_EQ(canvas.get_pixel(1, 1), kGradientStops[0]);

    canvas.clear();
    rect.draw(canvas, Rect<float>{2, 1, 4, 1}, make_ctx());
    EXPECT_EQ(canvas.pixel_count_in(Rect<int>{2, 1, 4, 1}), 4);

    canvas.clear();
    rect.draw(canvas, Rect<float>{1, 2, 1, 4}, make_ctx());
    EXPECT_EQ(canvas.pixel_count_in(Rect<int>{1, 2, 1, 4}), 4);
  }
}

TEST(RectangleElement, OverlayBlendIntegration) {
  static constexpr Color kBgCol(100, 100, 100);
  static const ColorScheme kBgScheme(&kBgCol, 1);

  RectangleElement bg(nullptr, nullptr);
  bg.fill_binding()->set_scheme(&kBgScheme);

  RectangleElement fg(nullptr, nullptr);
  fg.fill_binding()->set_scheme(&kTestGradient);
  fg.set_fill_direction(GradientDirection::HORIZONTAL);

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&bg);
  overlay.add_element(&fg, OverlayItem{BlendMode::ADD, 0.5f});

  TestCanvas canvas(3, 2);
  overlay.draw(canvas, Rect<float>{0, 0, 3, 2}, make_ctx());

  // ADD clamps dst+src before alpha lerp:
  // x=0 (src.r=16): ADD(100,16)=116 -> lerp(100,116,0.5) ≈ 108.
  // x=2 (src.r=255): ADD(100,255)=255 -> lerp(100,255,0.5) ≈ 178.
  Color left = canvas.get_pixel(0, 0);
  Color right = canvas.get_pixel(2, 0);
  EXPECT_GE(left.r, 106);
  EXPECT_LE(left.r, 110);
  EXPECT_GE(right.r, 175);
  EXPECT_LE(right.r, 181);
  EXPECT_LT(left.r, right.r);
}

TEST(RectangleElement, DisjointParentClipDrawsZeroPixels) {
  RectangleElement rect(nullptr, nullptr);
  rect.fill_binding()->set_scheme(&kWhiteScheme);

  TestCanvas canvas(10, 10);
  {
    auto clip = canvas->push_clip(Rect<float>{0, 0, 4, 10});
    rect.draw(canvas, Rect<float>{6, 0, 4, 10}, make_ctx());
  }
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 10, 10}), 0);
}

TEST(RectangleElement, BorderOnlyAndWidths) {
  const Rect<float> bounds{2, 3, 6, 5};
  TestCanvas canvas(12, 12);

  RectangleElement rect(nullptr, nullptr);
  rect.border_binding()->set_scheme(&kRedScheme);

  // Default border_width = 1 draws only the 1px perimeter (6*5 - 4*3 = 18).
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_FALSE(canvas.has_pixels_outside(bounds));
  EXPECT_EQ(canvas.pixel_count_in(bounds), 18);
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{3, 4, 4, 3}), 0);
  EXPECT_EQ(canvas.get_pixel(2, 3), kRedColor);
  EXPECT_EQ(canvas.get_pixel(7, 7), kRedColor);

  // border_width = 2 leaves a 2x1 interior untouched (6*5 - 2*1 = 28).
  canvas.clear();
  rect.set_border_width(2);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 28);
  EXPECT_EQ(canvas.get_pixel(4, 5), Color::BLACK);
  EXPECT_EQ(canvas.get_pixel(5, 5), Color::BLACK);
  EXPECT_EQ(canvas.get_pixel(3, 4), kRedColor);

  // border_width = 0 draws nothing.
  canvas.clear();
  rect.set_border_width(0);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 0);

  // border_width larger than half bounds fills the entire bounds.
  canvas.clear();
  rect.set_border_width(10);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 30);
  EXPECT_EQ(canvas.get_pixel(4, 5), kRedColor);

  // border_binding()->set_scheme(nullptr) disables border drawing.
  canvas.clear();
  rect.border_binding()->set_scheme(nullptr);
  rect.draw(canvas, bounds, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(bounds), 0);
}

TEST(RectangleElement, FillAndBorderCombined) {
  static constexpr Color kSolidFill(20, 40, 60);
  static const ColorScheme kSolidFillScheme(&kSolidFill, 1);
  static constexpr Color kSolidBorder(200, 100, 50);
  static const ColorScheme kSolidBorderScheme(&kSolidBorder, 1);

  const Rect<float> bounds{1, 1, 8, 6};
  TestCanvas canvas(12, 12);

  RectangleElement rect(nullptr, nullptr);
  rect.fill_binding()->set_scheme(&kSolidFillScheme);
  rect.border_binding()->set_scheme(&kSolidBorderScheme);
  rect.set_border_width(2);
  rect.draw(canvas, bounds, make_ctx());

  EXPECT_FALSE(canvas.has_pixels_outside(bounds));
  EXPECT_EQ(canvas.pixel_count_in(bounds), 48);
  for (int ly = 0; ly < 6; ++ly) {
    for (int lx = 0; lx < 8; ++lx) {
      const bool is_border = lx < 2 || lx >= 6 || ly < 2 || ly >= 4;
      EXPECT_EQ(canvas.get_pixel(1 + lx, 1 + ly),
                is_border ? kSolidBorder : kSolidFill);
    }
  }

  // Gradient fill keeps full-bounds coordinates when masked by a border.
  canvas.clear();
  const Rect<float> grad_bounds{0, 0, 5, 5};
  rect.fill_binding()->set_scheme(&kTestGradient);
  rect.set_fill_direction(GradientDirection::HORIZONTAL);
  rect.set_border_width(1);
  rect.draw(canvas, grad_bounds, make_ctx());

  EXPECT_EQ(canvas.get_pixel(0, 2), kSolidBorder);
  EXPECT_EQ(canvas.get_pixel(4, 2), kSolidBorder);
  EXPECT_EQ(canvas.get_pixel(1, 2), kTestGradient.get_color(0.25f));
  EXPECT_EQ(canvas.get_pixel(2, 2), kTestGradient.get_color(0.50f));
  EXPECT_EQ(canvas.get_pixel(3, 2), kTestGradient.get_color(0.75f));

  // Border covering the entire rect omits the fill without leaking.
  canvas.clear();
  rect.fill_binding()->set_scheme(&kSolidFillScheme);
  rect.set_border_width(3);
  rect.draw(canvas, grad_bounds, make_ctx());
  for (int y = 0; y < 5; ++y) {
    for (int x = 0; x < 5; ++x) {
      EXPECT_EQ(canvas.get_pixel(x, y), kSolidBorder);
    }
  }
}

TEST(RectangleElement, GradientBordersSharpAndRounded) {
  static constexpr Color kInnerCol(10, 20, 30);
  static const ColorScheme kInnerScheme(&kInnerCol, 1);

  // Sharp 5x5 gradient border (HORIZONTAL) with solid interior.
  {
    RectangleElement rect(nullptr, nullptr);
    rect.fill_binding()->set_scheme(&kInnerScheme);
    rect.border_binding()->set_scheme(&kBorderGradient);
    rect.set_border_direction(GradientDirection::HORIZONTAL);
    rect.set_border_width(1);

    TestCanvas canvas(5, 5);
    rect.draw(canvas, Rect<float>{0, 0, 5, 5}, make_ctx());

    EXPECT_EQ(canvas.get_pixel(0, 0), kBorderGradient.get_color(0.0f));
    EXPECT_EQ(canvas.get_pixel(2, 0), kBorderGradient.get_color(0.5f));
    EXPECT_EQ(canvas.get_pixel(4, 0), kBorderGradient.get_color(1.0f));
    EXPECT_EQ(canvas.get_pixel(0, 2), kBorderGradient.get_color(0.0f));
    EXPECT_EQ(canvas.get_pixel(4, 2), kBorderGradient.get_color(1.0f));
    EXPECT_EQ(canvas.get_pixel(2, 2), kInnerCol);
  }

  // Rounded 11x11 independent fill (VERTICAL) and border (CONIC) gradients.
  {
    RectangleElement rect(nullptr, nullptr);
    rect.fill_binding()->set_scheme(&kTestGradient);
    rect.set_fill_direction(GradientDirection::VERTICAL);
    rect.border_binding()->set_scheme(&kConicGradient);
    rect.set_border_direction(GradientDirection::CONIC);
    rect.set_border_width(2);
    rect.set_border_radius(4);

    TestCanvas canvas(11, 11);
    rect.draw(canvas, Rect<float>{0, 0, 11, 11}, make_ctx());
    EXPECT_EQ(canvas.get_pixel(0, 0), Color::BLACK);
    EXPECT_EQ(canvas.get_pixel(10, 10), Color::BLACK);
    // Border follows clockwise conic sweep independently of fill.
    EXPECT_EQ(canvas.get_pixel(5, 0), kConicStops[0]);
    EXPECT_EQ(canvas.get_pixel(10, 5), kConicStops[1]);
    EXPECT_EQ(canvas.get_pixel(5, 10), kConicStops[2]);
    EXPECT_EQ(canvas.get_pixel(0, 5), kConicStops[3]);
    // Interior follows vertical fill independently of conic border.
    EXPECT_EQ(canvas.get_pixel(3, 5), kTestGradient.get_color(0.5f));
    EXPECT_EQ(canvas.get_pixel(7, 5), kTestGradient.get_color(0.5f));
    EXPECT_EQ(canvas.get_pixel(5, 2), kTestGradient.get_color(0.2f));
    EXPECT_EQ(canvas.get_pixel(5, 8), kTestGradient.get_color(0.8f));
  }
}

TEST(RectangleElement, ZeroOverdrawUnderOverlayBlend) {
  static constexpr Color kBgCol(100, 100, 100);
  static const ColorScheme kBgScheme(&kBgCol, 1);
  static constexpr Color kBorderCol(20, 20, 20);
  static const ColorScheme kBorderScheme(&kBorderCol, 1);
  static constexpr Color kFillCol(40, 40, 40);
  static const ColorScheme kFillOverScheme(&kFillCol, 1);

  for (int radius : {0, 4}) {
    RectangleElement bg(nullptr, nullptr);
    bg.fill_binding()->set_scheme(&kBgScheme);

    RectangleElement fg(nullptr, nullptr);
    fg.fill_binding()->set_scheme(&kFillOverScheme);
    fg.border_binding()->set_scheme(&kBorderScheme);
    fg.set_border_width(2);
    fg.set_border_radius(radius);

    OverlayElement overlay(nullptr, nullptr);
    overlay.add_element(&bg);
    overlay.add_element(&fg, OverlayItem{BlendMode::ADD, 0.5f});

    TestCanvas canvas(12, 12);
    overlay.draw(canvas, Rect<float>{0, 0, 12, 12}, make_ctx());

    const Color expected_border =
        blend_color(kBgCol, kBorderCol, BlendMode::ADD, 128);
    const Color expected_fill =
        blend_color(kBgCol, kFillCol, BlendMode::ADD, 128);

    if (radius == 0) {
      EXPECT_EQ(canvas.get_pixel(0, 0), expected_border);
      EXPECT_EQ(canvas.get_pixel(11, 0), expected_border);
      EXPECT_EQ(canvas.get_pixel(0, 11), expected_border);
      EXPECT_EQ(canvas.get_pixel(11, 11), expected_border);
      EXPECT_EQ(canvas.get_pixel(1, 1), expected_border);
      EXPECT_EQ(canvas.get_pixel(5, 5), expected_fill);
    } else {
      EXPECT_EQ(canvas.get_pixel(0, 0), kBgCol);
      EXPECT_EQ(canvas.get_pixel(4, 0), expected_border);
      EXPECT_EQ(canvas.get_pixel(2, 1), expected_border);
      EXPECT_EQ(canvas.get_pixel(1, 2), expected_border);
      EXPECT_EQ(canvas.get_pixel(5, 5), expected_fill);
    }
  }

  // Border-only overlay leaves interior pixels untouched at background color.
  RectangleElement bg(nullptr, nullptr);
  bg.fill_binding()->set_scheme(&kBgScheme);
  RectangleElement border_only(nullptr, nullptr);
  border_only.border_binding()->set_scheme(&kBorderScheme);
  border_only.set_border_width(1);
  border_only.set_border_radius(3);

  OverlayElement overlay(nullptr, nullptr);
  overlay.add_element(&bg);
  overlay.add_element(&border_only, OverlayItem{BlendMode::ADD, 0.5f});

  TestCanvas canvas(10, 10);
  overlay.draw(canvas, Rect<float>{0, 0, 10, 10}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(0, 0), kBgCol);
  EXPECT_EQ(canvas.get_pixel(5, 5), kBgCol);
  Color edge = canvas.get_pixel(4, 0);
  EXPECT_GE(edge.r, 108);
  EXPECT_LE(edge.r, 112);
}

TEST(RectangleElement, RoundedCornersFillAndBorder) {
  static constexpr Color kRoundedFill(30, 60, 90);
  static const ColorScheme kRoundedFillScheme(&kRoundedFill, 1);
  static constexpr Color kRoundedBorder(220, 180, 40);
  static const ColorScheme kRoundedBorderScheme(&kRoundedBorder, 1);

  // 10x10 solid fill with border_radius = 2 clips the 4 outermost corner
  // pixels.
  {
    RectangleElement rect(nullptr, nullptr);
    rect.fill_binding()->set_scheme(&kRoundedFillScheme);
    rect.set_border_radius(2);

    TestCanvas canvas(10, 10);
    rect.draw(canvas, Rect<float>{0, 0, 10, 10}, make_ctx());
    EXPECT_LT(canvas.get_pixel(0, 0).b, kRoundedFill.b);
    EXPECT_LT(canvas.get_pixel(9, 0).b, kRoundedFill.b);
    EXPECT_LT(canvas.get_pixel(0, 9).b, kRoundedFill.b);
    EXPECT_LT(canvas.get_pixel(9, 9).b, kRoundedFill.b);
    EXPECT_GE(canvas.get_pixel(1, 0).b, 80);
    EXPECT_LE(canvas.get_pixel(1, 0).b, kRoundedFill.b);
    EXPECT_GE(canvas.get_pixel(0, 1).b, 80);
    EXPECT_LE(canvas.get_pixel(0, 1).b, kRoundedFill.b);
    EXPECT_EQ(canvas.get_pixel(2, 0), kRoundedFill);
    EXPECT_EQ(canvas.get_pixel(5, 5), kRoundedFill);
    for (int y = 0; y < 10; ++y) {
      for (int x = 0; x < 10; ++x) {
        EXPECT_EQ(canvas.get_pixel(x, y), canvas.get_pixel(9 - x, y));
        EXPECT_EQ(canvas.get_pixel(x, y), canvas.get_pixel(x, 9 - y));
      }
    }
  }

  // 10x10 border-only circle (border_radius = 5, border_width = 1).
  {
    RectangleElement rect(nullptr, nullptr);
    rect.border_binding()->set_scheme(&kRoundedBorderScheme);
    rect.set_border_width(1);
    rect.set_border_radius(5);

    TestCanvas canvas(10, 10);
    rect.draw(canvas, Rect<float>{0, 0, 10, 10}, make_ctx());
    EXPECT_EQ(canvas.get_pixel(0, 0), Color::BLACK);
    EXPECT_EQ(canvas.get_pixel(1, 0), Color::BLACK);
    EXPECT_EQ(canvas.get_pixel(4, 4), Color::BLACK);
    EXPECT_EQ(canvas.get_pixel(5, 5), Color::BLACK);
    EXPECT_GT(canvas.get_pixel(3, 0).r, 150);
    EXPECT_GT(canvas.get_pixel(4, 0).r, 150);
    EXPECT_GT(canvas.get_pixel(0, 3).r, 150);
    EXPECT_GT(canvas.get_pixel(1, 1).r, 100);
    for (int y = 0; y < 10; ++y) {
      for (int x = 0; x < 10; ++x) {
        EXPECT_EQ(canvas.get_pixel(x, y), canvas.get_pixel(9 - x, y));
        EXPECT_EQ(canvas.get_pixel(x, y), canvas.get_pixel(x, 9 - y));
      }
    }

    // Excessive border_radius clamps to half the shorter side (5).
    TestCanvas canvas_clamped(10, 10);
    rect.set_border_radius(100);
    rect.draw(canvas_clamped, Rect<float>{0, 0, 10, 10}, make_ctx());
    for (int y = 0; y < 10; ++y) {
      for (int x = 0; x < 10; ++x) {
        EXPECT_EQ(canvas_clamped.get_pixel(x, y), canvas.get_pixel(x, y));
      }
    }
  }

  // 12x12 fill + border (border_width = 2, border_radius = 4).
  {
    RectangleElement rect(nullptr, nullptr);
    rect.fill_binding()->set_scheme(&kRoundedFillScheme);
    rect.border_binding()->set_scheme(&kRoundedBorderScheme);
    rect.set_border_width(2);
    rect.set_border_radius(4);

    TestCanvas canvas(12, 12);
    rect.draw(canvas, Rect<float>{0, 0, 12, 12}, make_ctx());
    EXPECT_EQ(canvas.get_pixel(0, 0), Color::BLACK);
    EXPECT_GT(canvas.get_pixel(1, 1).r, 100);
    EXPECT_EQ(canvas.get_pixel(5, 0), kRoundedBorder);
    EXPECT_EQ(canvas.get_pixel(5, 1), kRoundedBorder);
    EXPECT_EQ(canvas.get_pixel(3, 3), kRoundedFill);
    EXPECT_EQ(canvas.get_pixel(8, 8), kRoundedFill);
    for (int y = 0; y < 12; ++y) {
      for (int x = 0; x < 12; ++x) {
        EXPECT_EQ(canvas.get_pixel(x, y), canvas.get_pixel(11 - x, y));
        EXPECT_EQ(canvas.get_pixel(x, y), canvas.get_pixel(x, 11 - y));
      }
    }
  }

  // 12x12 fill + border with border_width > border_radius yields sharp inner
  // fill square [4..7] x [4..7].
  {
    RectangleElement rect(nullptr, nullptr);
    rect.fill_binding()->set_scheme(&kRoundedFillScheme);
    rect.border_binding()->set_scheme(&kRoundedBorderScheme);
    rect.set_border_width(4);
    rect.set_border_radius(2);

    TestCanvas canvas(12, 12);
    rect.draw(canvas, Rect<float>{0, 0, 12, 12}, make_ctx());
    EXPECT_GT(canvas.get_pixel(0, 0).r, 0);
    EXPECT_LT(canvas.get_pixel(0, 0).r, kRoundedBorder.r);
    for (int y = 4; y < 8; ++y) {
      for (int x = 4; x < 8; ++x) {
        EXPECT_EQ(canvas.get_pixel(x, y), kRoundedFill);
      }
    }
    EXPECT_EQ(canvas.get_pixel(3, 4), kRoundedBorder);
    EXPECT_EQ(canvas.get_pixel(4, 3), kRoundedBorder);
  }

  // Gradient + rounded corners + border (including odd height).
  {
    RectangleElement rect(nullptr, nullptr);
    rect.fill_binding()->set_scheme(&kTestGradient);
    rect.border_binding()->set_scheme(&kRoundedBorderScheme);
    rect.set_border_width(1);
    rect.set_border_radius(4);
    for (auto dir : {GradientDirection::DIAGONAL, GradientDirection::RADIAL}) {
      TestCanvas canvas(11, 11);
      rect.set_fill_direction(dir);
      rect.draw(canvas, Rect<float>{0, 0, 11, 11}, make_ctx());
      EXPECT_EQ(canvas.get_pixel(0, 0), Color::BLACK);
      EXPECT_EQ(canvas.get_pixel(5, 0), kRoundedBorder);
      EXPECT_EQ(canvas.get_pixel(5, 10), kRoundedBorder);
      EXPECT_NE(canvas.get_pixel(5, 5), Color::BLACK);
      EXPECT_NE(canvas.get_pixel(5, 5), kRoundedBorder);
    }
  }

  // Small dimensions do not crash or overflow bounds.
  for (auto bounds : {Rect<float>{1, 1, 1, 1}, Rect<float>{1, 1, 2, 2},
                      Rect<float>{1, 1, 3, 3}, Rect<float>{1, 1, 1, 5},
                      Rect<float>{1, 1, 5, 1}}) {
    RectangleElement rect(nullptr, nullptr);
    rect.fill_binding()->set_scheme(&kRoundedFillScheme);
    rect.border_binding()->set_scheme(&kRoundedBorderScheme);
    rect.set_border_width(1);
    rect.set_border_radius(5);
    TestCanvas canvas(8, 8);
    rect.draw(canvas, bounds, make_ctx());
    EXPECT_FALSE(canvas.has_pixels_outside(bounds));
    EXPECT_GT(canvas.pixel_count_in(bounds), 0);
  }
}

TEST(RectangleElement, RuntimeColorSettersAndClearing) {
  const Color kDynFill(12, 34, 56);
  const Color kDynBorder(210, 120, 30);

  RectangleElement rect(nullptr, nullptr);
  rect.fill_binding()->set_scheme(&kTestGradient);
  rect.border_binding()->set_scheme(&kBorderGradient);

  // Runtime color overrides scheme and clears when requested.
  rect.set_fill_color(kDynFill);
  rect.set_border_color(kDynBorder);
  rect.set_border_width(1);

  TestCanvas canvas(8, 8);
  rect.draw(canvas, Rect<float>{1, 1, 6, 6}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(1, 1), kDynBorder);
  EXPECT_EQ(canvas.get_pixel(3, 3), kDynFill);
  EXPECT_EQ(canvas.get_pixel(6, 6), kDynBorder);

  // Rounded corners with solid runtime colors.
  canvas.clear();
  rect.set_border_radius(2);
  rect.draw(canvas, Rect<float>{0, 0, 8, 8}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(4, 4), kDynFill);
  EXPECT_EQ(canvas.get_pixel(4, 0), kDynBorder);

  // Switching back to scheme clears solid color; clear_fill/clear_border
  // disable.
  canvas.clear();
  rect.set_border_radius(0);
  rect.fill_binding()->set_scheme(&kFillScheme);
  rect.clear_border();
  rect.draw(canvas, Rect<float>{1, 1, 4, 4}, make_ctx());
  EXPECT_EQ(canvas.get_pixel(1, 1), kFillColor);
  EXPECT_EQ(canvas.get_pixel(4, 4), kFillColor);

  canvas.clear();
  rect.clear_fill();
  rect.draw(canvas, Rect<float>{1, 1, 4, 4}, make_ctx());
  EXPECT_EQ(canvas.pixel_count_in(Rect<int>{0, 0, 8, 8}), 0);
}

}  // namespace esphome::elements::test
