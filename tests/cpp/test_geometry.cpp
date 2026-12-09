#include "geometry.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(Geometry, PointEquality) {
  Point<int> a{.x = 3, .y = 4};
  Point<int> b{.x = 3, .y = 4};
  Point<int> c{.x = 3, .y = 5};
  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a == c);
}

TEST(Geometry, AnchorGetWithOriginOffsetsAndFractions) {
  display::Rect bounds(10, 20, 100, 50);

  Anchor center;
  EXPECT_EQ(center.get(bounds), (Point<int>{.x = 60, .y = 45}));

  Anchor top_left{.offset = {.x = 2, .y = -3},
                  .fraction = {.x = 0.0f, .y = 0.0f}};
  EXPECT_EQ(top_left.get(bounds), (Point<int>{.x = 12, .y = 17}));

  Anchor bottom_right{.offset = {.x = -1, .y = 4},
                      .fraction = {.x = 1.0f, .y = 1.0f}};
  EXPECT_EQ(bottom_right.get(bounds), (Point<int>{.x = 109, .y = 74}));
}

TEST(Geometry, InsetsDefaults) {
  Insets insets;
  EXPECT_EQ(insets.top, 0);
  EXPECT_EQ(insets.right, 0);
  EXPECT_EQ(insets.bottom, 0);
  EXPECT_EQ(insets.left, 0);
}

TEST(Geometry, RectOperationsAndRoundOut) {
  Rect<int> a{.x = 2, .y = 3, .w = 10, .h = 8};
  Rect<int> b{.x = 6, .y = 5, .w = 10, .h = 10};
  EXPECT_EQ(a.x2(), 12);
  EXPECT_EQ(a.y2(), 11);
  EXPECT_FALSE(a.empty());
  EXPECT_TRUE(a.contains(2, 3));
  EXPECT_TRUE(a.contains(11, 10));
  EXPECT_FALSE(a.contains(12, 10));
  EXPECT_EQ(a.intersect(b), (Rect<int>{.x = 6, .y = 5, .w = 6, .h = 6}));

  Rect<int> disjoint{.x = 20, .y = 20, .w = 4, .h = 4};
  EXPECT_TRUE(a.intersect(disjoint).empty());

  Rect<float> f{.x = 1.2f, .y = 2.8f, .w = 3.5f, .h = 2.4f};
  // x in [1.2, 4.7) -> [1, 5), y in [2.8, 5.2) -> [2, 6)
  EXPECT_EQ(f.round_out(), (Rect<int>{.x = 1, .y = 2, .w = 4, .h = 4}));
  EXPECT_NEAR(f.center().x, 2.95f, 1e-5f);
  EXPECT_NEAR(f.center().y, 4.0f, 1e-5f);

  Anchor anchor{.offset = {.x = 1, .y = -1},
                .fraction = {.x = 0.5f, .y = 0.5f}};
  const Point<float> pf = anchor.get_float(f);
  EXPECT_NEAR(pf.x, 3.95f, 1e-5f);
  EXPECT_NEAR(pf.y, 3.0f, 1e-5f);
  EXPECT_EQ(anchor.get(a), (Point<int>{.x = 8, .y = 6}));
}

TEST(Geometry, AlignFlags) {
  EXPECT_EQ(static_cast<uint8_t>(Align::CENTER),
            static_cast<uint8_t>(Align::CENTER_VERTICAL) |
                static_cast<uint8_t>(Align::CENTER_HORIZONTAL));
  EXPECT_EQ(
      static_cast<uint8_t>(Align::BOTTOM_RIGHT),
      static_cast<uint8_t>(Align::BOTTOM) | static_cast<uint8_t>(Align::RIGHT));
}

}  // namespace esphome::elements::test
