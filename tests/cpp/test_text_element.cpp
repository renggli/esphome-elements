#include <cmath>

#include "delegate_element.h"
#include "font.h"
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
  EXPECT_FALSE(tt.is_active());
  EXPECT_EQ(tt.get_text(), "");

  ESPTime invalid_time;
  invalid_time.valid = false;
  rtc.set_time(invalid_time);
  tt.set_time(&rtc);
  tt.set_format("%H:%M:%S");
  EXPECT_FALSE(tt.is_active());
  EXPECT_EQ(tt.get_text(), "");

  rtc.set_time(t);
  EXPECT_TRUE(tt.is_active());
  EXPECT_EQ(tt.get_text(), "14:05:09");
}

TEST(TextElement, StaticDrawPlacementAndClipping) {
  TestCanvas canvas(32, 32);
  MockFont font(6, 8);
  StaticTextElement st(nullptr, nullptr);
  st.set_font(&font);
  st.set_color(Color(10, 200, 30));
  st.set_background_color(Color(1, 2, 3));
  st.set_align(Align::CENTER);
  st.set_anchor(
      {.offset = {.x = 0, .y = 0}, .fraction = {.x = 0.5f, .y = 0.5f}});
  st.set_text("AB");

  Rect<float> bounds{8, 8, 16, 16};
  st.draw(canvas, bounds, make_ctx());

  ASSERT_TRUE(font.draw_calls.size() == 1);
  // Anchor center (16, 16) minus half of "AB" (12x8) -> top-left (10, 12)
  EXPECT_NEAR(font.draw_calls[0].x, 10.0f, 0.01f);
  EXPECT_NEAR(font.draw_calls[0].y, 12.0f, 0.01f);
  EXPECT_EQ(font.draw_calls[0].text, "AB");
  EXPECT_FALSE(canvas.has_pixels_outside(bounds));
}

TEST(TextElement, ScrollingFourDirectionsAndCompletion) {
  const ScrollMode modes[] = {
      ScrollMode::LEFT_TO_RIGHT,
      ScrollMode::RIGHT_TO_LEFT,
      ScrollMode::BOTTOM_TO_TOP,
      ScrollMode::TOP_TO_BOTTOM,
  };

  for (ScrollMode mode : modes) {
    TestCanvas canvas(24, 16);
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
    st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
    ASSERT_TRUE(!font.draw_calls.empty());
    float x0 = font.draw_calls.back().x;
    float y0 = font.draw_calls.back().y;

    esphome::test::g_mock_millis = 1250;  // +5 px
    st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1250));
    if (!font.draw_calls.empty() && completed == 0) {
      float x1 = font.draw_calls.back().x;
      float y1 = font.draw_calls.back().y;
      if (mode == ScrollMode::LEFT_TO_RIGHT) EXPECT_LT(x1, x0);
      if (mode == ScrollMode::RIGHT_TO_LEFT) EXPECT_GT(x1, x0);
      if (mode == ScrollMode::BOTTOM_TO_TOP) EXPECT_LT(y1, y0);
      if (mode == ScrollMode::TOP_TO_BOTTOM) EXPECT_GT(y1, y0);
    }

    // Advance enough to exit viewport and fire on_complete
    for (int step = 0; step < 20 && completed == 0; step++) {
      esphome::test::g_mock_millis += 500;
      st.draw(canvas, Rect<float>{0, 0, 24, 16},
              make_ctx(esphome::test::g_mock_millis));
    }
    EXPECT_EQ(completed, 1);
  }
}

TEST(TextElement, ReadOnlyDrawDoesNotAdvanceScrollOrComplete) {
  TestCanvas canvas(24, 16);
  MockFont font(6, 8);
  StaticTextElement st(nullptr, nullptr);
  st.set_font(&font);
  st.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  st.set_scroll_speed(20.0f);
  st.set_text("HI");

  int completed = 0;
  st.add_on_complete_callback([&](Element*) { completed++; });

  esphome::test::g_mock_millis = 1000;
  st.update_visibility(true);
  st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
  float x0 = font.draw_calls.back().x;

  // Read-only draw at a later timestamp does not advance scroll or complete.
  st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(5000, 0.0f, true));
  EXPECT_NEAR(font.draw_calls.back().x, x0, 0.01f);
  EXPECT_EQ(completed, 0);

  // Subsequent normal frame resumes cleanly from previous timestamp.
  st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1250, 0.25f, false));
  EXPECT_NEAR(font.draw_calls.back().x, x0 - 5.0f, 0.01f);
  EXPECT_EQ(completed, 0);
}

TEST(TextElement, ScrollOverflowOnlySkipsShortAndScrollsLong) {
  MockFont font(6, 8);

  // Short string ("OK" = 12px wide in 24px viewport) renders statically at
  // configured anchor/align and never completes when pause == 0.
  {
    TestCanvas canvas(24, 16);
    StaticTextElement st(nullptr, nullptr);
    st.set_font(&font);
    st.set_anchor({.offset = {0, 0}, .fraction = {0.5f, 0.5f}});
    st.set_align(Align::CENTER);
    st.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    st.set_scroll_speed(20.0f);
    st.set_scroll_overflow_only(true);
    st.set_text("OK");

    int completed = 0;
    st.add_on_complete_callback([&](Element*) { completed++; });

    esphome::test::g_mock_millis = 1000;
    st.update_visibility(true);
    st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
    EXPECT_FALSE(st.can_complete());
    ASSERT_TRUE(font.draw_calls.size() == 1);
    EXPECT_NEAR(font.draw_calls[0].x, 6.0f, 0.01f);
    EXPECT_NEAR(font.draw_calls[0].y, 4.0f, 0.01f);

    for (int i = 0; i < 10; i++) {
      esphome::test::g_mock_millis += 1000;
      st.draw(canvas, Rect<float>{0, 0, 24, 16},
              make_ctx(esphome::test::g_mock_millis));
      EXPECT_NEAR(font.draw_calls.back().x, 6.0f, 0.01f);
      EXPECT_NEAR(font.draw_calls.back().y, 4.0f, 0.01f);
    }
    EXPECT_EQ(completed, 0);
  }

  // Long string ("HELLO WORLD" = 66px > 24px) scrolls and completes.
  {
    TestCanvas canvas(24, 16);
    font.draw_calls.clear();
    StaticTextElement st(nullptr, nullptr);
    st.set_font(&font);
    st.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    st.set_scroll_speed(20.0f);
    st.set_scroll_overflow_only(true);
    st.set_text("HELLO WORLD");

    int completed = 0;
    st.add_on_complete_callback([&](Element*) { completed++; });

    esphome::test::g_mock_millis = 1000;
    st.update_visibility(true);
    st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
    EXPECT_TRUE(st.can_complete());
    ASSERT_TRUE(font.draw_calls.size() == 1);
    float x0 = font.draw_calls[0].x;
    EXPECT_NEAR(x0, 24.0f, 0.01f);

    esphome::test::g_mock_millis = 1250;
    st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1250));
    EXPECT_LT(font.draw_calls.back().x, x0);

    for (int i = 0; i < 30 && completed == 0; i++) {
      esphome::test::g_mock_millis += 500;
      st.draw(canvas, Rect<float>{0, 0, 24, 16},
              make_ctx(esphome::test::g_mock_millis));
    }
    EXPECT_EQ(completed, 1);
  }

  // Vertical overflow check uses bounds.h against font height (8px).
  {
    StaticTextElement st(nullptr, nullptr);
    st.set_font(&font);
    st.set_scroll_mode(ScrollMode::BOTTOM_TO_TOP);
    st.set_scroll_speed(20.0f);
    st.set_scroll_overflow_only(true);
    st.set_text("A");

    TestCanvas canvas_fit(24, 16);
    esphome::test::g_mock_millis = 1000;
    st.update_visibility(true);
    st.draw(canvas_fit, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
    EXPECT_FALSE(st.can_complete());

    TestCanvas canvas_small(24, 6);
    esphome::test::g_mock_millis = 2000;
    st.draw(canvas_small, Rect<float>{0, 0, 24, 6}, make_ctx(2000));
    EXPECT_TRUE(st.can_complete());
  }
}

TEST(TextElement, ScrollOverflowPauseAndDynamicTransitions) {
  TestCanvas canvas(24, 16);
  MockFont font(6, 8);
  std::string current = "OK";
  DynamicTextElement dt(nullptr, nullptr);
  dt.set_font(&font);
  dt.set_anchor({.offset = {0, 0}, .fraction = {0.5f, 0.5f}});
  dt.set_align(Align::CENTER);
  dt.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  dt.set_scroll_speed(20.0f);
  dt.set_scroll_overflow_only(true);
  dt.set_scroll_overflow_pause(2000);
  dt.set_lambda([&](DynamicTextElement&) { return current; });

  int completed = 0;
  dt.add_on_complete_callback([&](Element*) { completed++; });

  esphome::test::g_mock_millis = 1000;
  dt.update_visibility(true);
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
  EXPECT_TRUE(dt.can_complete());
  EXPECT_EQ(completed, 0);

  esphome::test::g_mock_millis = 2999;
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(2999));
  EXPECT_EQ(completed, 0);

  esphome::test::g_mock_millis = 3000;
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(3000));
  EXPECT_EQ(completed, 1);

  esphome::test::g_mock_millis = 5000;
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(5000));
  EXPECT_EQ(completed, 2);

  // Switch to overflowing text -> starts scrolling from scroll placement.
  current = "VERY LONG MESSAGE";
  esphome::test::g_mock_millis = 5100;
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(5100));
  EXPECT_NEAR(font.draw_calls.back().x, 24.0f, 0.01f);

  esphome::test::g_mock_millis = 5350;  // +5px scroll
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(5350));
  EXPECT_LT(font.draw_calls.back().x, 24.0f);

  // Switch back to short text -> original centered placement preserved!
  current = "HI";
  esphome::test::g_mock_millis = 5400;
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(5400));
  EXPECT_NEAR(font.draw_calls.back().x, 6.0f, 0.01f);
  EXPECT_NEAR(font.draw_calls.back().y, 4.0f, 0.01f);
}

TEST(TextElement, PerFrameTextCacheDeduplicatesEvaluations) {
  TestCanvas canvas(24, 16);
  MockFont font(6, 8);
  int eval_count = 0;

  DynamicTextElement dt(nullptr, nullptr);
  dt.set_font(&font);
  dt.set_lambda([&](DynamicTextElement&) {
    eval_count++;
    return std::string("42");
  });

  // Same frame_time across update_state -> is_active -> draw evaluates once.
  dt.update_state(make_ctx(1000));
  EXPECT_EQ(eval_count, 1);
  EXPECT_TRUE(dt.is_active());
  EXPECT_EQ(eval_count, 1);
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
  EXPECT_EQ(eval_count, 1);

  // New frame_time refreshes the text.
  dt.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(1050));
  EXPECT_EQ(eval_count, 2);

  // Hiding invalidates the cache.
  dt.update_visibility(true);
  dt.update_visibility(false);
  EXPECT_TRUE(dt.is_active());
  EXPECT_EQ(eval_count, 3);
}

TEST(TextElement, ScrollWorksAtZeroMillisAndAcrossRollover) {
  TestCanvas canvas(24, 16);
  MockFont font(6, 8);
  StaticTextElement st(nullptr, nullptr);
  st.set_font(&font);
  st.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  st.set_scroll_speed(20.0f);
  st.set_text("HELLO WORLD");

  // Starting at millis() == 0 advances normally on next frame.
  esphome::test::g_mock_millis = 0;
  st.update_visibility(true);
  st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(0));
  float x_zero = font.draw_calls.back().x;
  st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(250));
  EXPECT_NEAR(font.draw_calls.back().x, x_zero - 5.0f, 0.01f);

  // Wraparound across UINT32_MAX advances smoothly without freezing.
  st.update_visibility(false);
  esphome::test::g_mock_millis = 0xFFFFFFCEu;  // UINT32_MAX - 49
  st.update_visibility(true);
  st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(0xFFFFFFCEu));
  float x_wrap0 = font.draw_calls.back().x;
  st.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(50u));  // +100ms -> -2px
  EXPECT_NEAR(font.draw_calls.back().x, x_wrap0 - 2.0f, 0.01f);
}

TEST(TextElement, NullGuardsAndDirectionalExitWithEntryOffset) {
  TestCanvas canvas(24, 16);
  MockFont empty_font(6, 8);
  StaticTextElement no_font(nullptr, nullptr);
  no_font.set_text("NoFont");
  no_font.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx());
  EXPECT_EQ(empty_font.draw_calls.size(), size_t(0));

  DynamicTextElement no_lambda(nullptr, nullptr);
  EXPECT_FALSE(no_lambda.is_active());
  EXPECT_EQ(no_lambda.get_text(), "");

  // Non-zero entry offset must not trigger immediate exit completion.
  struct OffsetCase {
    ScrollMode mode;
    Point<int> offset;
  };
  const OffsetCase cases[] = {
      {ScrollMode::LEFT_TO_RIGHT, {.x = 4, .y = 0}},
      {ScrollMode::RIGHT_TO_LEFT, {.x = -4, .y = 0}},
      {ScrollMode::BOTTOM_TO_TOP, {.x = 0, .y = 4}},
      {ScrollMode::TOP_TO_BOTTOM, {.x = 0, .y = -4}},
  };
  for (const auto& c : cases) {
    TestCanvas cnv(24, 16);
    MockFont font(6, 8);
    StaticTextElement st(nullptr, nullptr);
    st.set_font(&font);
    st.set_scroll_mode(c.mode);
    st.set_scroll_speed(20.0f);
    st.set_anchor({.offset = c.offset, .fraction = {0.5f, 0.5f}});
    st.set_text("HI");
    int completed = 0;
    st.add_on_complete_callback([&](Element*) { completed++; });

    st.update_visibility(true);
    st.draw(cnv, Rect<float>{0, 0, 24, 16}, make_ctx(1000));
    EXPECT_EQ(completed, 0);
    // Entry offset places text outside [0, 24) on frame 0 so Canvas culls it;
    // advancing 5px into bounds at t=1250 renders without spurious exit.
    st.draw(cnv, Rect<float>{0, 0, 24, 16}, make_ctx(1250));
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(font.draw_calls.size(), size_t(1));
  }
}

TEST(TextElement, OverflowCanCompleteBeforeDrawZeroSpeedAndEmptyBounds) {
  MockFont font(6, 8);

  // 1. scroll_overflow_only + pause=0 returns true before first draw so a
  // parent TimeoutElement with min_duration waits instead of aborting early.
  StaticTextElement st(nullptr, nullptr);
  st.set_font(&font);
  st.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  st.set_scroll_speed(20.0f);
  st.set_scroll_overflow_only(true);
  st.set_scroll_overflow_pause(0);
  st.set_text("LONG OVERFLOWING TEXT");

  TimeoutElement timeout(nullptr, nullptr);
  timeout.set_min_duration(500);
  timeout.set_element(&st);
  int timeout_completed = 0;
  timeout.add_on_complete_callback([&](Element*) { timeout_completed++; });

  EXPECT_TRUE(st.can_complete());
  esphome::test::g_mock_millis = 1000;
  timeout.update_visibility(true);
  // Even after min_duration elapses before draw, update_state does not force a
  // hard cutoff on potentially scrolling text.
  esphome::test::g_mock_millis = 2000;
  timeout.update_state(make_ctx(2000));
  EXPECT_EQ(timeout_completed, 0);

  // Once short text is drawn & measured as non-overflowing, can_complete()
  // becomes false and min_duration triggers timeout completion.
  st.set_text("OK");
  EXPECT_TRUE(st.can_complete());  // re-invalidated until measured
  TestCanvas canvas(24, 16);
  timeout.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(2000));
  EXPECT_FALSE(st.can_complete());
  timeout.update_state(make_ctx(2050));
  EXPECT_EQ(timeout_completed, 1);

  // 2. Zero scroll speed cannot complete unless non-overflowing pause > 0.
  StaticTextElement zero_speed(nullptr, nullptr);
  zero_speed.set_font(&font);
  zero_speed.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  zero_speed.set_scroll_speed(0.0f);
  zero_speed.set_text("HELLO");
  EXPECT_FALSE(zero_speed.can_complete());

  zero_speed.set_scroll_overflow_only(true);
  zero_speed.set_scroll_overflow_pause(500);
  EXPECT_TRUE(zero_speed.can_complete());
  zero_speed.set_text("VERY LONG TEXT");
  zero_speed.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(2100));
  EXPECT_FALSE(zero_speed.can_complete());

  // 3. Empty bounds must not mark text overflowing or reset scroll offset.
  StaticTextElement empty_guard(nullptr, nullptr);
  empty_guard.set_font(&font);
  empty_guard.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  empty_guard.set_scroll_speed(10.0f);
  empty_guard.set_scroll_overflow_only(true);
  empty_guard.set_text("HELLO WORLD");
  esphome::test::g_mock_millis = 3000;
  empty_guard.update_visibility(true);
  empty_guard.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(3000));
  empty_guard.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(3500));
  float x_before_empty = font.draw_calls.back().x;
  empty_guard.draw(canvas, Rect<float>{0, 0, 0, 16}, make_ctx(3600));
  empty_guard.draw(canvas, Rect<float>{0, 0, 24, 16}, make_ctx(3600));
  EXPECT_LE(font.draw_calls.back().x, x_before_empty);
}

TEST(TextElement, SiblingScrollLinesStayPhaseLockedAndStaticCacheRefreshes) {
  MockFont font(6, 8);
  StaticTextElement short_line(nullptr, nullptr);
  StaticTextElement long_line(nullptr, nullptr);
  for (auto* line : {&short_line, &long_line}) {
    line->set_font(&font);
    line->set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    line->set_scroll_speed(20.0f);  // 1 px per 50 ms
  }
  short_line.set_text("AB");          // 12 px wide -> exits after 44 px (2.2s)
  long_line.set_text("ABCDEFGHIJK");  // 66 px wide

  // Simulate stagger in millis() during on_show() (e.g. logging delay between
  // sibling on_show callbacks).
  esphome::test::g_mock_millis = 1000;
  short_line.update_visibility(true);
  esphome::test::g_mock_millis = 1005;
  long_line.update_visibility(true);

  TestCanvas canvas(32, 16);
  const Rect<float> top_bounds{0, 0, 32, 8};
  const Rect<float> bot_bounds{0, 8, 32, 8};

  bool saw_wrap = false;
  float prev_short_x = -999.0f;
  float prev_long_x = -999.0f;
  uint32_t t = 1020;
  // Use 17ms frame step (non-divisor of 50ms) so fractional phase matters
  // across wraps.
  for (int frame = 0; frame < 180; ++frame, t += 17) {
    font.draw_calls.clear();
    short_line.draw(canvas, top_bounds, make_ctx(t));
    long_line.draw(canvas, bot_bounds, make_ctx(t));
    if (font.draw_calls.size() == 2) {
      const float sx = font.draw_calls[0].x;
      const float lx = font.draw_calls[1].x;
      if (!saw_wrap) {
        EXPECT_NEAR(sx, lx, 0.01f);
      }
      if (prev_short_x > -900.0f && prev_long_x > -900.0f) {
        EXPECT_EQ(sx != prev_short_x, lx != prev_long_x);
      }
      prev_short_x = sx;
      prev_long_x = lx;
    } else {
      // Exactly the frame where short_line exits and resets phase.
      saw_wrap = true;
      prev_short_x = -999.0f;
      prev_long_x = -999.0f;
    }
  }
  EXPECT_TRUE(saw_wrap);

  // StaticTextElement cache refreshes cleanly on set_text() and on_hide().
  StaticTextElement cached(nullptr, nullptr);
  cached.set_font(&font);
  cached.set_text("ONE");
  cached.update_visibility(true);
  font.draw_calls.clear();
  cached.update_state(make_ctx(3000));
  cached.draw(canvas, top_bounds, make_ctx(3000));
  EXPECT_EQ(font.draw_calls.back().text, "ONE");

  cached.set_text("TWO");
  cached.update_state(make_ctx(3020));
  cached.draw(canvas, top_bounds, make_ctx(3020));
  EXPECT_EQ(font.draw_calls.back().text, "TWO");

  cached.update_visibility(false);
  cached.set_text("THREE");
  cached.update_visibility(true);
  cached.draw(canvas, top_bounds, make_ctx(3040));
  EXPECT_EQ(font.draw_calls.back().text, "THREE");
}

TEST(TextElement, StrokeFontStylingAndSubpixelScroll) {
  static constexpr Color kStops[] = {Color(255, 0, 0), Color(0, 255, 0),
                                     Color(0, 0, 255)};
  const ColorScheme scheme(kStops, 3);

  StaticTextElement el(nullptr, nullptr);
  el.set_font(&StrokeFont::instance());
  el.set_text("ABC");
  el.set_font_size(10.0f);
  el.set_color_scheme(&scheme);
  el.set_color_direction(GradientDirection::HORIZONTAL);
  el.set_outline_color(Color(10, 10, 10));
  el.set_outline_width(0.8f);
  el.set_glow_color(Color(0, 128, 255));
  el.set_glow_radius(1.5f);
  el.set_glow_alpha(0.5f);
  el.set_weight(0.2f);
  el.set_letter_spacing(0.5f);
  el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  el.set_scroll_speed(10.0f);
  el.update_visibility(true);

  const Rect<float> bounds{0, 0, 32, 16};
  TestCanvas prime(32, 16);
  el.update_state(make_ctx(0));
  el.draw(prime, bounds, make_ctx(0));

  TestCanvas c0(32, 16);
  el.update_state(make_ctx(1500));  // +15.0px scrolled into view
  el.draw(c0, bounds, make_ctx(1500));

  TestCanvas c1(32, 16);
  el.update_state(make_ctx(1750));  // +17.5px (+2.5px subpixel shift)
  el.draw(c1, bounds, make_ctx(1750));

  EXPECT_GT(c0.pixel_count_in(Rect<int>{0, 0, 32, 16}), 10);
  EXPECT_GT(c1.pixel_count_in(Rect<int>{0, 0, 32, 16}), 10);

  bool differs = false;
  for (int y = 0; y < 16 && !differs; ++y) {
    for (int x = 0; x < 32; ++x) {
      if (c0.get_pixel(x, y) != c1.get_pixel(x, y)) {
        differs = true;
        break;
      }
    }
  }
  EXPECT_TRUE(differs);
}

namespace {

class CountingMockFont : public MockFont {
 public:
  using MockFont::MockFont;

  TextMetrics measure(std::string_view text,
                      const TextStyle& style = {}) const override {
    measure_calls++;
    return MockFont::measure(text, style);
  }

  mutable int measure_calls = 0;
};

}  // namespace

TEST(TextElement, ScrollExitWaitsForOutlineAndAvoidsDoubleMeasure) {
  // Part 1: Outlined scrolling text does not report completion while outline is
  // still visible inside bounds.
  StaticTextElement el(nullptr, nullptr);
  el.set_font(&StrokeFont::instance());
  el.set_text("I");
  el.set_font_size(10.0f);
  el.set_outline_color(Color(0, 255, 0));
  el.set_outline_width(3.0f);
  el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  el.set_scroll_speed(10.0f);
  int completed = 0;
  el.add_on_complete_callback([&](Element*) { completed++; });
  el.update_visibility(true);

  const Rect<float> bounds{0, 0, 10, 16};
  const TextMetrics m = StrokeFont::instance().measure(
      "I", {.outline_width = 3.0f, .size = 10.0f});

  TestCanvas prime(10, 16);
  el.update_state(make_ctx(0));
  el.draw(prime, bounds, make_ctx(0));

  // At dist = bounds.w + m.width + 1.0f, glyph extent has exited [-width..0)
  // while the 3.0px green outline still reaches +2.0px into bounds.
  const uint32_t t_mid =
      static_cast<uint32_t>(std::lround((10.0f + m.width + 1.0f) * 100.0f));
  TestCanvas mid(10, 16);
  el.update_state(make_ctx(t_mid));
  el.draw(mid, bounds, make_ctx(t_mid));
  EXPECT_EQ(completed, 0);
  EXPECT_GT(mid.pixel_count_in(Rect<int>{0, 0, 3, 16}), 0);

  const uint32_t t_done =
      static_cast<uint32_t>(std::lround((10.0f + m.width + 5.0f) * 100.0f));
  TestCanvas done(10, 16);
  el.update_state(make_ctx(t_done));
  el.draw(done, bounds, make_ctx(t_done));
  EXPECT_GE(completed, 1);

  // Part 2: Overflow scroll measures text only once on initial overflow frame.
  CountingMockFont counting_font(6, 8);
  StaticTextElement ovf(nullptr, nullptr);
  ovf.set_font(&counting_font);
  ovf.set_text("OVERFLOWING_TEXT");
  ovf.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
  ovf.set_scroll_overflow_only(true);
  ovf.set_scroll_speed(10.0f);
  ovf.update_visibility(true);

  TestCanvas c_ovf(16, 10);
  ovf.draw(c_ovf, Rect<float>{0, 0, 16, 10}, make_ctx(0));
  EXPECT_EQ(counting_font.measure_calls, 1);
}

}  // namespace esphome::elements::test
