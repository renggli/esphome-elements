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

}  // namespace esphome::elements::test
