#include "color.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(ColorScheme, LookupAndClamping) {
  static const Color colors[] = {
      {10, 0, 0, 0},
      {0, 20, 0, 0},
      {0, 0, 30, 0},
  };
  ColorScheme scheme(colors, 3);

  EXPECT_EQ(scheme.get_color(0.0f), colors[0]);
  EXPECT_EQ(scheme.get_color(0.24f), colors[0]);
  EXPECT_EQ(scheme.get_color(0.26f), colors[1]);
  EXPECT_EQ(scheme.get_color(0.5f), colors[1]);
  EXPECT_EQ(scheme.get_color(1.0f), colors[2]);
  EXPECT_EQ(scheme.get_color(1.5f), colors[2]);
}

TEST(ColorScheme, SingleColor) {
  static const Color only[] = {{1, 2, 3, 4}};
  ColorScheme scheme(only, 1);

  EXPECT_EQ(scheme.get_color(0.0f), only[0]);
  EXPECT_EQ(scheme.get_color(0.5f), only[0]);
  EXPECT_EQ(scheme.get_color(1.0f), only[0]);
}

}  // namespace esphome::elements::test
