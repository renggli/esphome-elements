#include "mocks/test_helpers.h"
#include "test_framework.h"
#include "text_element.h"

namespace esphome::elements::test {

TEST(TextElement, VariantsActiveAndContent) {
  StaticTextElement st(nullptr, nullptr);
  EXPECT_FALSE(st.is_active());
  st.set_text("Hello");
  EXPECT_TRUE(st.is_active());
  EXPECT_EQ(st.get_text(), "Hello");
  EXPECT_FALSE(st.can_complete());

  int counter = 0;
  DynamicTextElement dt(nullptr, nullptr);
  dt.set_lambda([&](DynamicTextElement&) {
    return ++counter > 1 ? std::string("Dynamic") : std::string("");
  });
  EXPECT_FALSE(dt.is_active());
  EXPECT_TRUE(dt.is_active());
  EXPECT_EQ(dt.get_text(), "Dynamic");

  time::RealTimeClock rtc;
  ESPTime t;
  t.hour = 14;
  t.minute = 5;
  t.second = 9;
  rtc.set_time(t);
  TimeTextElement tt(nullptr, nullptr);
  tt.set_time(&rtc);
  tt.set_format("%H:%M:%S");
  EXPECT_TRUE(tt.is_active());
  EXPECT_EQ(tt.get_text(), "14:05:09");
}

TEST(TextElement, StaticDrawPlacementAndClipping) {
  MockDisplay disp(32, 32);
  MockFont font(6, 8);
  StaticTextElement st(nullptr, nullptr);
  st.set_font(&font);
  st.set_color(Color(10, 200, 30));
  st.set_background_color(Color(1, 2, 3));
  st.set_align(display::TextAlign::CENTER);
  st.set_anchor(
      {.offset = {.x = 0, .y = 0}, .fraction = {.x = 0.5f, .y = 0.5f}});
  st.set_text("AB");

  display::Rect bounds(8, 8, 16, 16);
  st.draw(disp, bounds);

  ASSERT_TRUE(disp.print_calls.size() == 1);
  EXPECT_EQ(disp.print_calls[0].x, 16);
  EXPECT_EQ(disp.print_calls[0].y, 16);
  EXPECT_EQ(disp.print_calls[0].text, "AB");
  EXPECT_FALSE(disp.has_pixels_outside(bounds));
  EXPECT_TRUE(disp.get_clipping_stack().empty());
}

TEST(TextElement, ScrollingFourDirectionsAndCompletion) {
  const ScrollMode modes[] = {
      ScrollMode::LEFT_TO_RIGHT,
      ScrollMode::RIGHT_TO_LEFT,
      ScrollMode::BOTTOM_TO_TOP,
      ScrollMode::TOP_TO_BOTTOM,
  };

  for (ScrollMode mode : modes) {
    MockDisplay disp(24, 16);
    MockFont font(6, 8);
    StaticTextElement st(nullptr, nullptr);
    st.set_font(&font);
    st.set_scroll_mode(mode);
    st.set_scroll_speed(20.0f);  // 20 px/sec -> 1 px per 50ms
    st.set_text("HI");
    EXPECT_TRUE(st.can_complete());

    int completed = 0;
    st.add_on_complete_callback([&](Element*) { completed++; });

    esphome::test::g_mock_millis = 1000;
    st.update_visibility(true);
    st.draw(disp, display::Rect(0, 0, 24, 16));
    ASSERT_TRUE(!disp.print_calls.empty());
    int x0 = disp.print_calls.back().x;
    int y0 = disp.print_calls.back().y;

    esphome::test::g_mock_millis = 1250;  // +5 px
    st.draw(disp, display::Rect(0, 0, 24, 16));
    if (!disp.print_calls.empty() && completed == 0) {
      int x1 = disp.print_calls.back().x;
      int y1 = disp.print_calls.back().y;
      if (mode == ScrollMode::LEFT_TO_RIGHT) EXPECT_LT(x1, x0);
      if (mode == ScrollMode::RIGHT_TO_LEFT) EXPECT_GT(x1, x0);
      if (mode == ScrollMode::BOTTOM_TO_TOP) EXPECT_LT(y1, y0);
      if (mode == ScrollMode::TOP_TO_BOTTOM) EXPECT_GT(y1, y0);
    }

    // Advance enough to exit viewport and fire on_complete
    for (int step = 0; step < 20 && completed == 0; step++) {
      esphome::test::g_mock_millis += 500;
      st.draw(disp, display::Rect(0, 0, 24, 16));
    }
    EXPECT_EQ(completed, 1);
  }
}

}  // namespace esphome::elements::test
