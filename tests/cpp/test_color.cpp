#include <limits>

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
  EXPECT_EQ(scheme.size(), 3u);
  EXPECT_FALSE(scheme.is_solid());

  EXPECT_EQ(scheme.get_color(0.0f), colors[0]);
  EXPECT_EQ(scheme.get_color(-0.5f), colors[0]);
  EXPECT_EQ(scheme.get_color(-100.0f), colors[0]);
  EXPECT_EQ(scheme.get_color(0.24f), colors[0]);
  EXPECT_EQ(scheme.get_color(0.26f), colors[1]);
  EXPECT_EQ(scheme.get_color(0.5f), colors[1]);
  EXPECT_EQ(scheme.get_color(1.0f), colors[2]);
  EXPECT_EQ(scheme.get_color(1.5f), colors[2]);
  EXPECT_EQ(scheme.get_color(2.0f), colors[2]);
  EXPECT_EQ(scheme.get_color(-0.0f), colors[0]);
  EXPECT_EQ(scheme.get_color(std::numeric_limits<float>::quiet_NaN()),
            colors[0]);
  EXPECT_EQ(scheme.get_color(-std::numeric_limits<float>::infinity()),
            colors[0]);
  EXPECT_EQ(scheme.get_color(std::numeric_limits<float>::infinity()),
            colors[2]);

  ColorScheme empty(nullptr, 0);
  EXPECT_EQ(empty.size(), 0u);
  EXPECT_TRUE(empty.is_solid());
  EXPECT_EQ(empty.get_color(0.5f), Color::BLACK);
}

TEST(ColorScheme, SingleColor) {
  static const Color only[] = {{1, 2, 3, 4}};
  ColorScheme scheme(only, 1);
  EXPECT_EQ(scheme.size(), 1u);
  EXPECT_TRUE(scheme.is_solid());

  EXPECT_EQ(scheme.get_color(0.0f), only[0]);
  EXPECT_EQ(scheme.get_color(0.5f), only[0]);
  EXPECT_EQ(scheme.get_color(1.0f), only[0]);
}

TEST(ColorBlend, AllModesAndOpacities) {
  Color dst(100, 200, 50, 40);
  Color src(200, 100, 250, 20);

  // Opacity 0 preserves destination
  EXPECT_EQ(blend_color(dst, src, BlendMode::NORMAL, 0), dst);
  EXPECT_EQ(blend_color(dst, src, BlendMode::ADD, 0), dst);

  // Full opacity (255)
  EXPECT_EQ(blend_color(dst, src, BlendMode::NORMAL, 255), src);
  EXPECT_EQ(blend_color(dst, src, BlendMode::ADD, 255),
            Color(255, 255, 255, 60));
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::ADD, 255), dst);
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::SCREEN, 255), dst);
  EXPECT_EQ(blend_color(dst, Color::WHITE, BlendMode::MULTIPLY, 255),
            Color(100, 200, 50, 0));
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::MULTIPLY, 255),
            Color::BLACK);
  EXPECT_EQ(blend_color(dst, src, BlendMode::LIGHTEN, 255),
            Color(200, 200, 250, 40));
  EXPECT_EQ(blend_color(dst, Color::BLACK, BlendMode::LIGHTEN, 255), dst);
  EXPECT_EQ(blend_color(dst, src, BlendMode::DARKEN, 255),
            Color(100, 100, 50, 20));

  // SCREEN: 255 - round((155 * 55) / 255) = 255 - 33 = 222 for r
  Color screened = blend_color(Color(100, 0, 255), Color(200, 255, 0),
                               BlendMode::SCREEN, 255);
  EXPECT_EQ(screened, Color(222, 255, 255));

  // Partial opacity (~50%, opacity=128)
  Color half = blend_color(Color(0, 200, 100), Color(200, 0, 100),
                           BlendMode::NORMAL, 128);
  EXPECT_EQ(half, Color(100, 100, 100));
}

}  // namespace esphome::elements::test
