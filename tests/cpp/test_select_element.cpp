#include "delegate_element.h"
#include "mocks/test_helpers.h"
#include "select_element.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(SelectElement, NavigationTriggersAndAutoAdvance) {
  MockElement a, b, c;
  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.add_element(&c);

  EXPECT_EQ(seq.index_of(&a), 0);
  EXPECT_EQ(seq.index_of(&c), 2);
  EXPECT_EQ(seq.index_of(nullptr), -1);

  SelectElementChangeTrigger change_trig(&seq);
  std::vector<std::pair<int, int>> changes;
  seq.add_on_change_callback([&](SelectElement*, int from, int to) {
    changes.emplace_back(from, to);
  });

  seq.update_visibility(true);
  seq.update_state(make_ctx());
  EXPECT_TRUE(a.is_visible());
  EXPECT_FALSE(b.is_visible());

  SelectNextAction<> next_act(&seq);
  SelectPrevAction<> prev_act(&seq);
  SelectGoToAction<> goto_idx(&seq);
  goto_idx.set_index(2);
  SelectGoToAction<> goto_ptr(&seq);
  goto_ptr.set_element(&b);

  next_act.play();
  seq.update_visibility(true);
  EXPECT_TRUE(b.is_visible());

  goto_idx.play();
  seq.update_visibility(true);
  EXPECT_TRUE(c.is_visible());

  prev_act.play();
  seq.update_visibility(true);
  EXPECT_TRUE(b.is_visible());

  goto_ptr.play();
  seq.update_visibility(true);
  EXPECT_TRUE(b.is_visible());
  EXPECT_GE(change_trig.trigger_count, 4);

  // auto_advance on/off
  seq.on_child_complete(&b);
  seq.update_visibility(true);
  EXPECT_TRUE(c.is_visible());

  seq.set_auto_advance(false);
  seq.on_child_complete(&c);
  EXPECT_TRUE(c.is_visible());

  // Drawing draws active child only
  TestCanvas canvas(16, 16);
  seq.draw(canvas, Rect<float>{1, 2, 10, 10}, make_ctx());
  ASSERT_TRUE(c.draw_bounds.size() == 1);
  EXPECT_EQ(c.draw_bounds[0], (Rect<float>{1, 2, 10, 10}));
}

TEST(PriorityElement, SelectsFirstActiveAndBubblesComplete) {
  MockElement a(nullptr, nullptr, false, false);
  MockElement b(nullptr, nullptr, true, true);
  MockElement c(nullptr, nullptr, true, false);

  PriorityElement prio(nullptr, nullptr);
  prio.add_element(&a);
  prio.add_element(&b);
  prio.add_element(&c);

  int completed = 0;
  prio.add_on_complete_callback([&](Element*) { completed++; });

  prio.update_visibility(true);
  prio.update_state(make_ctx());
  prio.update_visibility(true);
  EXPECT_FALSE(a.is_visible());
  EXPECT_TRUE(b.is_visible());
  EXPECT_TRUE(prio.can_complete());

  // Steady-state update_state should not re-trigger on_show or on_change
  int change_count = 0;
  prio.add_on_change_callback(
      [&](SelectElement*, int, int) { change_count++; });
  int b_shows = b.show_count;
  prio.update_state(make_ctx());
  EXPECT_EQ(change_count, 0);
  EXPECT_EQ(b.show_count, b_shows);

  // Child completion bubbles instead of advancing
  prio.on_child_complete(&b);
  EXPECT_EQ(completed, 1);

  // Higher priority becomes active
  a.active_ = true;
  prio.update_state(make_ctx());
  prio.update_visibility(true);
  EXPECT_TRUE(a.is_visible());
  EXPECT_FALSE(prio.can_complete());

  // None active -> fallback -1
  a.active_ = false;
  b.active_ = false;
  c.active_ = false;
  prio.update_state(make_ctx());
  prio.update_visibility(true);
  EXPECT_FALSE(prio.is_active());
}

TEST(SequenceElement, WrapAroundSkipsInactiveAndHandlesAllInactive) {
  MockElement a(nullptr, nullptr, true);
  MockElement b(nullptr, nullptr, false);
  MockElement c(nullptr, nullptr, true);

  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.add_element(&c);

  seq.update_state(make_ctx());
  seq.update_visibility(true);
  EXPECT_TRUE(a.is_visible());

  seq.next();
  seq.update_visibility(true);
  EXPECT_TRUE(c.is_visible());

  seq.next();
  seq.update_visibility(true);
  EXPECT_TRUE(a.is_visible());

  seq.prev();
  seq.update_visibility(true);
  EXPECT_TRUE(c.is_visible());

  a.active_ = false;
  c.active_ = false;
  seq.next();
  seq.update_visibility(true);
  EXPECT_FALSE(c.is_visible());
}

TEST(RandomElement, QueueHistoryFairnessAndActions) {
  MockElement a, b, c;
  RandomElement rnd(nullptr, nullptr);
  rnd.add_element(&a);
  rnd.add_element(&b);
  rnd.add_element(&c);

  RandomPushAction<> push_act(&rnd);
  push_act.set_clear(true);
  push_act.set_advance(true);
  push_act.add_element(&b);
  push_act.add_element(&c);

  rnd.update_visibility(true);
  b.active_ = false;  // Should be skipped in queue
  push_act.play();
  rnd.update_visibility(true);
  EXPECT_TRUE(c.is_visible());
  EXPECT_FALSE(rnd.has_queue());

  // Clear queue action
  rnd.push(&a);
  EXPECT_EQ(rnd.queue_size(), size_t(1));
  RandomClearQueueAction<> clear_act(&rnd);
  clear_act.play();
  EXPECT_FALSE(rnd.has_queue());

  // Push active element and verify prev() returns to history
  rnd.push(&a);
  rnd.next();
  rnd.update_visibility(true);
  EXPECT_TRUE(a.is_visible());
  rnd.prev();
  rnd.update_visibility(true);
  EXPECT_TRUE(c.is_visible());

  // Fairness: avoid immediate repeat via random selection
  b.active_ = true;
  esphome::test::g_mock_random_queue.push_back(0);
  rnd.next();
  rnd.update_visibility(true);
  EXPECT_TRUE(a.is_visible() || b.is_visible());
  EXPECT_FALSE(c.is_visible());
}

TEST(SelectTransition, SlideWipeFadeDissolveAndLifecycle) {
  auto make_fill = [](Color c) {
    return
        [c](Canvas& canvas, const Rect<float>& b) { canvas.fill_rect(b, c); };
  };
  const Color red(200, 0, 0);
  const Color blue(0, 0, 200);
  const Rect<float> bounds{2, 2, 8, 4};

  // SLIDE_LEFT, SLIDE_RIGHT, SLIDE_UP, SLIDE_DOWN
  struct SlideSpec {
    TransitionType type;
    int px_from_x, px_from_y;
    int px_to_x, px_to_y;
  };
  const SlideSpec slides[] = {
      {TransitionType::SLIDE_LEFT, 2, 2, 9, 2},
      {TransitionType::SLIDE_RIGHT, 9, 2, 2, 2},
      {TransitionType::SLIDE_UP, 2, 2, 2, 5},
      {TransitionType::SLIDE_DOWN, 2, 5, 2, 2},
  };
  for (const auto& s : slides) {
    MockElement a, b;
    a.draw_callback = make_fill(red);
    b.draw_callback = make_fill(blue);
    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);
    seq.set_transition(s.type, 200, TransitionEasing::LINEAR, true);

    esphome::test::g_mock_millis = 0;
    seq.update_state(make_ctx(0));  // -1 -> 0 should not transition
    seq.update_visibility(true);
    EXPECT_TRUE(a.is_visible());
    EXPECT_FALSE(b.is_visible());

    TestCanvas canvas(16, 16);
    seq.next();
    seq.update_visibility(true);
    // Both outgoing and incoming stay visible during transition
    EXPECT_TRUE(a.is_visible());
    EXPECT_TRUE(b.is_visible());

    esphome::test::g_mock_millis = 100;  // 50%
    seq.update_state(make_ctx(100));
    seq.update_visibility(true);
    seq.draw(canvas, bounds, make_ctx(100));
    EXPECT_EQ(canvas.get_pixel(s.px_from_x, s.px_from_y), red);
    EXPECT_EQ(canvas.get_pixel(s.px_to_x, s.px_to_y), blue);
    EXPECT_FALSE(canvas.has_pixels_outside(bounds));

    esphome::test::g_mock_millis = 200;  // Done
    seq.update_state(make_ctx(200));
    seq.update_visibility(true);
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(b.is_visible());
  }

  // WIPE_LEFT, WIPE_RIGHT, WIPE_UP, WIPE_DOWN
  for (TransitionType wtype :
       {TransitionType::WIPE_LEFT, TransitionType::WIPE_RIGHT,
        TransitionType::WIPE_UP, TransitionType::WIPE_DOWN}) {
    MockElement a, b;
    a.draw_callback = make_fill(red);
    b.draw_callback = make_fill(blue);
    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);
    seq.set_transition(wtype, 200, TransitionEasing::LINEAR, true);

    esphome::test::g_mock_millis = 0;
    seq.update_state(make_ctx(0));
    seq.update_visibility(true);
    seq.next();
    seq.update_visibility(true);

    TestCanvas canvas(16, 16);
    esphome::test::g_mock_millis = 100;
    seq.draw(canvas, bounds, make_ctx(100));
    ASSERT_TRUE(a.draw_bounds.size() == 1);
    ASSERT_TRUE(b.draw_bounds.size() == 1);
    EXPECT_EQ(a.draw_bounds[0], bounds);
    EXPECT_EQ(b.draw_bounds[0], bounds);
    EXPECT_FALSE(canvas.has_pixels_outside(bounds));
  }

  // FADE
  {
    MockElement a, b;
    a.draw_callback = make_fill(Color(200, 0, 0));
    b.draw_callback = make_fill(Color(0, 200, 0));
    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);
    seq.set_transition(TransitionType::FADE, 200, TransitionEasing::LINEAR,
                       true);

    esphome::test::g_mock_millis = 0;
    seq.update_state(make_ctx(0));
    seq.update_visibility(true);
    seq.next();
    seq.update_visibility(true);

    TestCanvas canvas(16, 16);
    esphome::test::g_mock_millis = 100;  // 50% cross-fade
    seq.draw(canvas, bounds, make_ctx(100));
    Color mid = canvas.get_pixel(2, 2);
    EXPECT_GT(mid.r, 85);
    EXPECT_LT(mid.r, 165);
    EXPECT_GT(mid.g, 85);
    EXPECT_LT(mid.g, 165);
    EXPECT_FALSE(canvas.has_pixels_outside(bounds));
  }

  // DISSOLVE
  {
    MockElement a, b;
    a.draw_callback = make_fill(red);
    b.draw_callback = make_fill(blue);
    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);
    seq.set_transition(TransitionType::DISSOLVE, 200, TransitionEasing::LINEAR,
                       true);

    esphome::test::g_mock_millis = 0;
    seq.update_state(make_ctx(0));
    seq.update_visibility(true);
    seq.next();
    seq.update_visibility(true);

    TestCanvas canvas(16, 16);
    esphome::test::g_mock_millis =
        100;  // 50% -> half Bayer pixels blue, half red
    seq.draw(canvas, bounds, make_ctx(100));
    int reds = 0, blues = 0;
    for (int y = 2; y < 6; y++) {
      for (int x = 2; x < 10; x++) {
        if (canvas.get_pixel(x, y) == red) reds++;
        if (canvas.get_pixel(x, y) == blue) blues++;
      }
    }
    EXPECT_GT(reds, 0);
    EXPECT_GT(blues, 0);
    EXPECT_EQ(reds + blues, 32);
  }
}

TEST(SelectTransition, ReverseOnPrevInterruptAndHideCancel) {
  MockElement a, b, c;
  a.draw_callback = [](Canvas& cnv, const Rect<float>& rect) {
    cnv.fill_rect(rect, Color(200, 0, 0));
  };
  b.draw_callback = [](Canvas& cnv, const Rect<float>& rect) {
    cnv.fill_rect(rect, Color(0, 200, 0));
  };
  c.draw_callback = [](Canvas& cnv, const Rect<float>& rect) {
    cnv.fill_rect(rect, Color(0, 0, 200));
  };

  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.add_element(&c);
  seq.set_transition(TransitionType::SLIDE_LEFT, 200, TransitionEasing::LINEAR,
                     true);

  esphome::test::g_mock_millis = 0;
  seq.go_to(1);
  seq.update_visibility(true);

  // prev() reverses SLIDE_LEFT -> SLIDE_RIGHT: outgoing (b) slides right (+4)
  seq.prev();
  seq.update_visibility(true);
  esphome::test::g_mock_millis = 100;
  TestCanvas canvas(8, 4);
  seq.draw(canvas, Rect<float>{0, 0, 8, 4}, make_ctx(100));
  EXPECT_EQ(canvas.get_pixel(0, 0), Color(200, 0, 0));
  EXPECT_EQ(canvas.get_pixel(7, 0), Color(0, 200, 0));

  // Interrupt mid-transition to c: previous outgoing b hides, new pair is a ->
  // c
  seq.go_to(2);
  seq.update_visibility(true);
  EXPECT_FALSE(b.is_visible());
  EXPECT_TRUE(a.is_visible());
  EXPECT_TRUE(c.is_visible());

  // Hiding cancels active transition
  seq.update_visibility(false);
  EXPECT_FALSE(a.is_visible());
  EXPECT_FALSE(c.is_visible());
}

TEST(SelectElement, UpdateStateScopedToActiveAndOutgoingChildren) {
  MockElement a, b, c;
  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.add_element(&c);
  seq.set_transition(TransitionType::SLIDE_LEFT, 200, TransitionEasing::LINEAR,
                     true);

  seq.update_visibility(true);
  seq.update_state(make_ctx(0));  // index becomes 0 after initial selection
  seq.update_visibility(true);

  a.update_state_count = 0;
  b.update_state_count = 0;
  c.update_state_count = 0;

  // Steady state: only active child (a) receives update_state.
  seq.update_state(make_ctx(50));
  EXPECT_EQ(a.update_state_count, 1);
  EXPECT_EQ(b.update_state_count, 0);
  EXPECT_EQ(c.update_state_count, 0);

  // During active transition (0 -> 1): both a and b receive update_state, c
  // does not.
  seq.next();
  seq.update_state(make_ctx(100));
  EXPECT_EQ(a.update_state_count, 2);
  EXPECT_EQ(b.update_state_count, 1);
  EXPECT_EQ(c.update_state_count, 0);
}

TEST(SelectTransition, MillisRolloverAndZeroDurationReadOnly) {
  MockElement a, b;
  a.draw_callback = [](Canvas& cnv, const Rect<float>& rect) {
    cnv.fill_rect(rect, Color(200, 0, 0));
  };
  b.draw_callback = [](Canvas& cnv, const Rect<float>& rect) {
    cnv.fill_rect(rect, Color(0, 200, 0));
  };

  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.set_transition(TransitionType::SLIDE_LEFT, 200, TransitionEasing::LINEAR,
                     true);

  esphome::test::g_mock_millis = 0xFFFFFF9Cu;  // UINT32_MAX - 99
  seq.update_visibility(true);
  seq.update_state(make_ctx(0xFFFFFF9Cu));
  seq.update_visibility(true);

  seq.next();  // starts transition at UINT32_MAX - 99
  seq.update_visibility(true);

  // 100ms elapsed across wraparound (now = 0) -> midpoint 50% (dx = 4 on width
  // 8)
  TestCanvas canvas(8, 4);
  seq.draw(canvas, Rect<float>{0, 0, 8, 4}, make_ctx(0u));
  EXPECT_EQ(canvas.get_pixel(0, 0), Color(200, 0, 0));
  EXPECT_EQ(canvas.get_pixel(7, 0), Color(0, 200, 0));

  // 200ms elapsed across wraparound -> completes transition
  seq.update_state(make_ctx(100u));
  seq.update_visibility(true);
  EXPECT_FALSE(a.is_visible());
  EXPECT_TRUE(b.is_visible());

  // duration == 0 under read_only == true must not divide by zero / NaN
  SequenceElement zero_seq(nullptr, nullptr);
  zero_seq.add_element(&a);
  zero_seq.add_element(&b);
  zero_seq.set_transition(TransitionType::FADE, 0, TransitionEasing::LINEAR,
                          true);
  esphome::test::g_mock_millis = 1000;
  zero_seq.update_visibility(true);
  zero_seq.update_state(make_ctx(1000));
  zero_seq.update_visibility(true);
  zero_seq.next();
  TestCanvas ro_canvas(8, 4);
  zero_seq.draw(ro_canvas, Rect<float>{0, 0, 8, 4}, make_ctx(1000, 0.0f, true));
  EXPECT_EQ(ro_canvas.get_pixel(0, 0), Color(0, 200, 0));
}

TEST(SelectElement, ImmediateReconciliationPreventsOneFrameBlankAndStaleShow) {
  // Calling go_to() while visible invokes on_show() immediately before draw().
  MockElement a, b;
  SequenceElement seq(nullptr, nullptr);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.update_visibility(true);
  seq.update_state(make_ctx(0));
  EXPECT_TRUE(a.is_visible());
  EXPECT_EQ(a.show_count, 1);

  seq.go_to(1);
  EXPECT_FALSE(a.is_visible());
  EXPECT_TRUE(b.is_visible());
  EXPECT_EQ(b.show_count, 1);

  // Nested PriorityElement renders non-blank on the exact frame it becomes
  // selected (both via update_state and via go_to).
  MockElement screen0;
  screen0.draw_callback = [](Canvas& cnv, const Rect<float>& rect) {
    cnv.fill_rect(rect, Color(10, 20, 30));
  };
  MockElement nested_leaf(nullptr, nullptr, true, true);
  nested_leaf.draw_callback = [](Canvas& cnv, const Rect<float>& rect) {
    cnv.fill_rect(rect, Color(200, 100, 50));
  };
  PriorityElement nested_prio(nullptr, nullptr);
  nested_prio.add_element(&nested_leaf);

  // PriorityElement::can_complete() works before initial update_state().
  EXPECT_TRUE(nested_prio.can_complete());

  SequenceElement parent_seq(nullptr, nullptr);
  parent_seq.add_element(&screen0);
  parent_seq.add_element(&nested_prio);
  parent_seq.update_visibility(true);
  parent_seq.update_state(make_ctx(100));

  parent_seq.next();
  TestCanvas canvas(8, 4);
  parent_seq.draw(canvas, Rect<float>{0, 0, 8, 4}, make_ctx(150));
  EXPECT_TRUE(nested_leaf.is_visible());
  EXPECT_EQ(canvas.get_pixel(0, 0), Color(200, 100, 50));
}

TEST(SelectElement, ReentrantGoToTimeoutExpiryAndDrawTransitionCleanup) {
  // 1. Self-reselection where on_hide calls go_to(-1) does not crash or
  // re-show.
  MockElement self_elem;
  SequenceElement self_seq(nullptr, nullptr);
  self_seq.add_element(&self_elem);
  self_seq.update_visibility(true);
  self_seq.go_to(0);
  EXPECT_TRUE(self_elem.is_visible());
  bool triggered_hide = false;
  self_elem.add_on_hide_callback([&](Element*) {
    if (!triggered_hide) {
      triggered_hide = true;
      self_seq.go_to(-1);
    }
  });
  self_seq.go_to(0);
  EXPECT_FALSE(self_elem.is_visible());

  // 2. on_show re-entering go_to(C) ends cleanly on C without stale
  // out-of-order on_change(A, B) firing after on_change(B, C).
  MockElement a, b, c;
  SequenceElement chain_seq(nullptr, nullptr);
  chain_seq.add_element(&a);
  chain_seq.add_element(&b);
  chain_seq.add_element(&c);
  std::vector<std::pair<int, int>> changes;
  chain_seq.add_on_change_callback([&](SelectElement*, int from, int to) {
    changes.emplace_back(from, to);
  });
  b.add_on_show_callback([&](Element*) { chain_seq.go_to(2); });

  chain_seq.update_visibility(true);
  chain_seq.go_to(0);
  changes.clear();
  chain_seq.go_to(1);
  EXPECT_FALSE(a.is_visible());
  EXPECT_FALSE(b.is_visible());
  EXPECT_TRUE(c.is_visible());
  for (const auto& entry : changes) {
    EXPECT_TRUE(entry.first != 0 || entry.second != 1);
  }
  ASSERT_TRUE(changes.size() == 1);
  EXPECT_EQ(changes[0].first, 1);
  EXPECT_EQ(changes[0].second, 2);

  // 3. TimeoutElement expiring during SequenceElement::update_state() updates
  // the newly selected child on the same tick and skips stale from_index.
  esphome::test::g_mock_millis = 1000;
  SequenceElement timeout_seq(nullptr, nullptr);
  timeout_seq.set_transition(TransitionType::SLIDE_LEFT, 500);
  MockElement warm_child, next_child;
  TimeoutElement t0(nullptr, &timeout_seq);
  t0.set_duration(100);
  t0.set_element(&warm_child);
  timeout_seq.add_element(&t0);
  timeout_seq.add_element(&next_child);
  timeout_seq.update_visibility(true);
  timeout_seq.update_state(make_ctx(1000));
  timeout_seq.update_visibility(true);
  EXPECT_TRUE(warm_child.is_visible());
  EXPECT_EQ(warm_child.update_state_count, 1);
  EXPECT_EQ(next_child.update_state_count, 0);

  // Timeout fires inside update_state at 1150ms -> starts transition to
  // next_child and updates next_child on the same tick without re-updating
  // outgoing warm_child twice in one frame.
  esphome::test::g_mock_millis = 1150;
  timeout_seq.update_state(make_ctx(1150));
  EXPECT_TRUE(t0.is_visible());
  EXPECT_EQ(warm_child.update_state_count, 2);
  EXPECT_TRUE(next_child.is_visible());
  EXPECT_EQ(next_child.update_state_count, 1);

  // 4. Transition finishing inside draw() immediately hides the outgoing child.
  MockElement x, y;
  SequenceElement finish_seq(nullptr, nullptr);
  finish_seq.set_transition(TransitionType::SLIDE_LEFT, 200);
  finish_seq.add_element(&x);
  finish_seq.add_element(&y);
  esphome::test::g_mock_millis = 2000;
  finish_seq.update_visibility(true);
  finish_seq.update_state(make_ctx(2000));
  finish_seq.update_visibility(true);
  finish_seq.next();
  EXPECT_TRUE(x.is_visible());
  EXPECT_TRUE(y.is_visible());
  int x_hides_before = x.hide_count;

  TestCanvas canvas(8, 4);
  finish_seq.draw(canvas, Rect<float>{0, 0, 8, 4}, make_ctx(2250));
  EXPECT_FALSE(x.is_visible());
  EXPECT_EQ(x.hide_count, x_hides_before + 1);
  EXPECT_TRUE(y.is_visible());
}

TEST(SelectTransition, OverrideAndSuppressTransitionViaMethodsAndActions) {
  auto make_fill = [](Color c) {
    return
        [c](Canvas& cnv, const Rect<float>& rect) { cnv.fill_rect(rect, c); };
  };
  const Color red(200, 0, 0);
  const Color green(0, 200, 0);
  const Color blue(0, 0, 200);
  const Rect<float> bounds{0, 0, 8, 4};

  // 1. go_to(index, NONE) and go_to(element, NONE) skip configured SLIDE_LEFT
  {
    MockElement a, b, c;
    a.draw_callback = make_fill(red);
    b.draw_callback = make_fill(green);
    c.draw_callback = make_fill(blue);

    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);
    seq.add_element(&c);
    seq.set_transition(TransitionType::SLIDE_LEFT, 200,
                       TransitionEasing::LINEAR, true);

    esphome::test::g_mock_millis = 1000;
    seq.update_visibility(true);
    seq.update_state(make_ctx(1000));
    seq.update_visibility(true);
    EXPECT_TRUE(a.is_visible());

    seq.go_to(1, TransitionType::NONE);
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(b.is_visible());
    TestCanvas canvas(8, 4);
    seq.draw(canvas, bounds, make_ctx(1050));
    EXPECT_EQ(canvas.get_pixel(0, 0), green);
    EXPECT_EQ(canvas.get_pixel(7, 0), green);

    seq.go_to(&c, TransitionType::NONE);
    EXPECT_FALSE(b.is_visible());
    EXPECT_TRUE(c.is_visible());
    canvas.clear();
    seq.draw(canvas, bounds, make_ctx(1100));
    EXPECT_EQ(canvas.get_pixel(0, 0), blue);
    EXPECT_EQ(canvas.get_pixel(7, 0), blue);

    // Mid-transition go_to(other, NONE) cancels transition & hides outgoing
    seq.go_to(0);  // starts SLIDE_LEFT from c (2) -> a (0)
    EXPECT_TRUE(c.is_visible());
    EXPECT_TRUE(a.is_visible());
    seq.go_to(1, TransitionType::NONE);
    EXPECT_FALSE(c.is_visible());
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(b.is_visible());

    // Mid-transition self-reselection go_to(current, NONE) cancels & hides
    // outgoing immediately
    seq.go_to(0);  // starts SLIDE_LEFT from b (1) -> a (0)
    EXPECT_TRUE(b.is_visible());
    EXPECT_TRUE(a.is_visible());
    seq.go_to(0, TransitionType::NONE);
    EXPECT_FALSE(b.is_visible());
    EXPECT_TRUE(a.is_visible());
  }

  // 2. Override SLIDE_LEFT with FADE, then default next() / prev() revert,
  //    and explicit prev(SLIDE_LEFT) is not reversed.
  {
    MockElement a, b;
    a.draw_callback = make_fill(Color(200, 0, 0));
    b.draw_callback = make_fill(Color(0, 200, 0));

    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);
    seq.set_transition(TransitionType::SLIDE_LEFT, 200,
                       TransitionEasing::LINEAR, true);

    esphome::test::g_mock_millis = 2000;
    seq.update_visibility(true);
    seq.update_state(make_ctx(2000));
    seq.update_visibility(true);

    // Override with FADE
    seq.next(TransitionType::FADE);
    esphome::test::g_mock_millis = 2100;
    TestCanvas canvas(8, 4);
    seq.draw(canvas, bounds, make_ctx(2100));
    Color mid = canvas.get_pixel(0, 0);
    EXPECT_GT(mid.r, 85);
    EXPECT_LT(mid.r, 165);
    EXPECT_GT(mid.g, 85);
    EXPECT_LT(mid.g, 165);

    // Finish FADE
    esphome::test::g_mock_millis = 2200;
    seq.update_state(make_ctx(2200));
    seq.update_visibility(true);
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(b.is_visible());

    // Default prev() reverts to SLIDE_LEFT reversed -> SLIDE_RIGHT
    seq.prev();
    esphome::test::g_mock_millis = 2300;
    canvas.clear();
    seq.draw(canvas, bounds, make_ctx(2300));
    EXPECT_EQ(canvas.get_pixel(0, 0), red);
    EXPECT_EQ(canvas.get_pixel(7, 0), green);

    // Finish transition
    esphome::test::g_mock_millis = 2400;
    seq.update_state(make_ctx(2400));
    seq.update_visibility(true);

    // Explicit prev(SLIDE_LEFT) honors SLIDE_LEFT instead of reversing
    seq.prev(TransitionType::SLIDE_LEFT);
    esphome::test::g_mock_millis = 2500;
    canvas.clear();
    seq.draw(canvas, bounds, make_ctx(2500));
    EXPECT_EQ(canvas.get_pixel(0, 0), red);
    EXPECT_EQ(canvas.get_pixel(7, 0), green);

    // Finish transition and verify next(NONE) skips transition
    esphome::test::g_mock_millis = 2600;
    seq.update_state(make_ctx(2600));
    seq.update_visibility(true);
    seq.next(TransitionType::NONE);
    EXPECT_FALSE(b.is_visible());
    EXPECT_TRUE(a.is_visible());
  }

  // 3. Element configured with no transition can be overridden with SLIDE_LEFT
  {
    MockElement a, b;
    a.draw_callback = make_fill(red);
    b.draw_callback = make_fill(blue);

    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);

    esphome::test::g_mock_millis = 3000;
    seq.update_visibility(true);
    seq.update_state(make_ctx(3000));
    seq.update_visibility(true);

    seq.next(TransitionType::SLIDE_LEFT);
    EXPECT_TRUE(a.is_visible());
    EXPECT_TRUE(b.is_visible());
    esphome::test::g_mock_millis = 3150;  // 50% of default 300ms
    TestCanvas canvas(8, 4);
    seq.draw(canvas, bounds, make_ctx(3150));
    EXPECT_EQ(canvas.get_pixel(0, 0), red);
    EXPECT_EQ(canvas.get_pixel(7, 0), blue);

    // Subsequent default next() returns to no transition
    esphome::test::g_mock_millis = 3300;
    seq.update_state(make_ctx(3300));
    seq.update_visibility(true);
    seq.next();
    EXPECT_FALSE(b.is_visible());
    EXPECT_TRUE(a.is_visible());
  }

  // 4. Actions: SelectNextAction, SelectPrevAction, SelectGoToAction,
  //    and RandomPushAction (clear + advance + transition: NONE)
  {
    MockElement a, b, c;
    a.draw_callback = make_fill(red);
    b.draw_callback = make_fill(green);
    c.draw_callback = make_fill(blue);

    RandomElement rnd(nullptr, nullptr);
    rnd.add_element(&a);
    rnd.add_element(&b);
    rnd.add_element(&c);
    rnd.set_transition(TransitionType::SLIDE_LEFT, 200,
                       TransitionEasing::LINEAR, true);

    esphome::test::g_mock_millis = 4000;
    rnd.update_visibility(true);
    rnd.go_to(0, TransitionType::NONE);
    EXPECT_TRUE(a.is_visible());

    RandomPushAction<> push_act(&rnd);
    push_act.set_clear(true);
    push_act.set_advance(true);
    push_act.set_transition(TransitionType::NONE);
    push_act.add_element(&b);
    push_act.add_element(&c);
    push_act.play();
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(b.is_visible());

    SelectNextAction<> next_act(&rnd);
    next_act.set_transition(TransitionType::NONE);
    next_act.play();
    EXPECT_FALSE(b.is_visible());
    EXPECT_TRUE(c.is_visible());

    SelectPrevAction<> prev_act(&rnd);
    prev_act.set_transition(TransitionType::NONE);
    prev_act.play();
    EXPECT_FALSE(c.is_visible());
    EXPECT_TRUE(b.is_visible());

    SelectGoToAction<> goto_idx(&rnd);
    goto_idx.set_index(0);
    goto_idx.set_transition(TransitionType::NONE);
    goto_idx.play();
    EXPECT_FALSE(b.is_visible());
    EXPECT_TRUE(a.is_visible());

    SelectGoToAction<> goto_ptr(&rnd);
    goto_ptr.set_element(&c);
    goto_ptr.set_transition(TransitionType::FADE);
    goto_ptr.play();
    EXPECT_TRUE(a.is_visible());
    EXPECT_TRUE(c.is_visible());
  }
}

TEST(SelectTransition, ExtendedModesAndEasings) {
  auto make_fill = [](Color c) {
    return
        [c](Canvas& canvas, const Rect<float>& b) { canvas.fill_rect(b, c); };
  };
  const Color red(200, 0, 0);
  const Color blue(0, 0, 200);
  const Rect<float> bounds{1, 1, 9, 7};
  const Rect<float> rect12{0, 0, 12, 12};

  // 1. All 33 new transition modes render cleanly at 0%, 25%, 50%, 75%, 100%,
  //    on odd bounds, under read_only == true, and never draw outside bounds.
  const TransitionType kNewModes[] = {
      TransitionType::FADE_BLACK,
      TransitionType::COVER_LEFT,
      TransitionType::COVER_RIGHT,
      TransitionType::COVER_UP,
      TransitionType::COVER_DOWN,
      TransitionType::REVEAL_LEFT,
      TransitionType::REVEAL_RIGHT,
      TransitionType::REVEAL_UP,
      TransitionType::REVEAL_DOWN,
      TransitionType::WIPE_UP_LEFT,
      TransitionType::WIPE_UP_RIGHT,
      TransitionType::WIPE_DOWN_LEFT,
      TransitionType::WIPE_DOWN_RIGHT,
      TransitionType::SPLIT_HORIZONTAL_OUT,
      TransitionType::SPLIT_HORIZONTAL_IN,
      TransitionType::SPLIT_VERTICAL_OUT,
      TransitionType::SPLIT_VERTICAL_IN,
      TransitionType::BLINDS_HORIZONTAL,
      TransitionType::BLINDS_VERTICAL,
      TransitionType::IRIS_OUT,
      TransitionType::IRIS_IN,
      TransitionType::DIAMOND_OUT,
      TransitionType::DIAMOND_IN,
      TransitionType::BOX_OUT,
      TransitionType::BOX_IN,
      TransitionType::CLOCK_CW,
      TransitionType::CLOCK_CCW,
      TransitionType::CHECKERBOARD,
      TransitionType::ZOOM_IN,
      TransitionType::ZOOM_OUT,
      TransitionType::FLIP_HORIZONTAL,
      TransitionType::FLIP_VERTICAL,
      TransitionType::PIXELATE,
  };
  for (TransitionType mode : kNewModes) {
    for (TransitionEasing easing :
         {TransitionEasing::LINEAR, TransitionEasing::EASE_IN_OUT_CUBIC,
          TransitionEasing::EASE_OUT_BACK}) {
      MockElement a, b;
      a.draw_callback = make_fill(red);
      b.draw_callback = make_fill(blue);
      SequenceElement seq(nullptr, nullptr);
      seq.add_element(&a);
      seq.add_element(&b);
      seq.set_transition(mode, 200, easing, true);

      esphome::test::g_mock_millis = 0;
      seq.update_visibility(true);
      seq.update_state(make_ctx(0));
      seq.update_visibility(true);
      seq.next();
      seq.update_visibility(true);

      TestCanvas canvas(16, 16);
      for (uint32_t t : {0u, 50u, 100u, 150u}) {
        canvas.clear();
        esphome::test::g_mock_millis = t;
        seq.draw(canvas, bounds, make_ctx(t, 0.016f, t == 50u));
        EXPECT_FALSE(canvas.has_pixels_outside(bounds));
      }
      esphome::test::g_mock_millis = 200;
      seq.update_state(make_ctx(200));
      seq.update_visibility(true);
      EXPECT_FALSE(a.is_visible());
      EXPECT_TRUE(b.is_visible());
    }
  }

  // Helper to render one transition step at t_ms on a 12x12 box.
  auto render_step = [&](TransitionType mode, uint32_t t_ms, bool use_prev,
                         TestCanvas& canvas) {
    MockElement a, b;
    a.draw_callback = make_fill(red);
    b.draw_callback = make_fill(blue);
    SequenceElement seq(nullptr, nullptr);
    seq.add_element(&a);
    seq.add_element(&b);
    seq.set_transition(mode, 200, TransitionEasing::LINEAR, true);
    esphome::test::g_mock_millis = 0;
    seq.update_visibility(true);
    seq.update_state(make_ctx(0));
    seq.update_visibility(true);
    if (use_prev) {
      seq.go_to(1, TransitionType::NONE);
      seq.prev();
    } else {
      seq.next();
    }
    seq.update_visibility(true);
    esphome::test::g_mock_millis = t_ms;
    seq.draw(canvas, rect12, make_ctx(t_ms));
  };

  // COVER_LEFT & REVEAL_LEFT at 50%
  {
    TestCanvas c_cover(12, 12), c_reveal(12, 12);
    render_step(TransitionType::COVER_LEFT, 100, false, c_cover);
    EXPECT_EQ(c_cover.get_pixel(0, 6), red);
    EXPECT_EQ(c_cover.get_pixel(11, 6), blue);
    render_step(TransitionType::REVEAL_LEFT, 100, false, c_reveal);
    EXPECT_EQ(c_reveal.get_pixel(0, 6), red);
    EXPECT_EQ(c_reveal.get_pixel(11, 6), blue);
  }

  // SPLIT_HORIZONTAL_OUT / IN & SPLIT_VERTICAL_OUT at 50%
  {
    TestCanvas c_out(12, 12), c_in(12, 12), c_vout(12, 12);
    render_step(TransitionType::SPLIT_HORIZONTAL_OUT, 100, false, c_out);
    EXPECT_EQ(c_out.get_pixel(5, 6), blue);
    EXPECT_EQ(c_out.get_pixel(0, 6), red);

    render_step(TransitionType::SPLIT_HORIZONTAL_IN, 100, false, c_in);
    EXPECT_EQ(c_in.get_pixel(0, 6), blue);
    EXPECT_EQ(c_in.get_pixel(5, 6), red);

    render_step(TransitionType::SPLIT_VERTICAL_OUT, 100, false, c_vout);
    EXPECT_EQ(c_vout.get_pixel(6, 5), blue);
    EXPECT_EQ(c_vout.get_pixel(6, 0), red);
  }

  // BLINDS_HORIZONTAL & BLINDS_VERTICAL show both outgoing and incoming pixels
  for (TransitionType bmode :
       {TransitionType::BLINDS_HORIZONTAL, TransitionType::BLINDS_VERTICAL}) {
    TestCanvas c_blinds(12, 12);
    render_step(bmode, 100, false, c_blinds);
    int reds = 0, blues = 0;
    for (int y = 0; y < 12; ++y) {
      for (int x = 0; x < 12; ++x) {
        if (c_blinds.get_pixel(x, y) == red) reds++;
        if (c_blinds.get_pixel(x, y) == blue) blues++;
      }
    }
    EXPECT_GT(reds, 0);
    EXPECT_GT(blues, 0);
  }

  // WIPE_DOWN_RIGHT & WIPE_UP_LEFT corners at 50%
  {
    TestCanvas c_dr(12, 12), c_ul(12, 12);
    render_step(TransitionType::WIPE_DOWN_RIGHT, 100, false, c_dr);
    EXPECT_EQ(c_dr.get_pixel(0, 0), blue);
    EXPECT_EQ(c_dr.get_pixel(11, 11), red);

    render_step(TransitionType::WIPE_UP_LEFT, 100, false, c_ul);
    EXPECT_EQ(c_ul.get_pixel(11, 11), blue);
    EXPECT_EQ(c_ul.get_pixel(0, 0), red);
  }

  // IRIS_OUT, IRIS_IN, DIAMOND_OUT, BOX_OUT at 50%
  {
    TestCanvas c_iris_out(12, 12), c_iris_in(12, 12), c_dia(12, 12),
        c_box(12, 12);
    render_step(TransitionType::IRIS_OUT, 100, false, c_iris_out);
    EXPECT_EQ(c_iris_out.get_pixel(6, 6), blue);
    EXPECT_EQ(c_iris_out.get_pixel(0, 0), red);

    render_step(TransitionType::IRIS_IN, 100, false, c_iris_in);
    EXPECT_EQ(c_iris_in.get_pixel(6, 6), red);
    EXPECT_EQ(c_iris_in.get_pixel(0, 0), blue);

    render_step(TransitionType::DIAMOND_OUT, 100, false, c_dia);
    EXPECT_EQ(c_dia.get_pixel(6, 6), blue);
    EXPECT_EQ(c_dia.get_pixel(0, 0), red);

    render_step(TransitionType::BOX_OUT, 100, false, c_box);
    EXPECT_EQ(c_box.get_pixel(6, 6), blue);
    EXPECT_EQ(c_box.get_pixel(0, 0), red);
  }

  // CLOCK_CW vs CLOCK_CCW at 50%: 3 o'clock (10, 6) vs 9 o'clock (1, 6)
  {
    TestCanvas c_cw(12, 12), c_ccw(12, 12);
    render_step(TransitionType::CLOCK_CW, 100, false, c_cw);
    EXPECT_EQ(c_cw.get_pixel(10, 6), blue);
    EXPECT_EQ(c_cw.get_pixel(1, 6), red);

    render_step(TransitionType::CLOCK_CCW, 100, false, c_ccw);
    EXPECT_EQ(c_ccw.get_pixel(1, 6), blue);
    EXPECT_EQ(c_ccw.get_pixel(10, 6), red);
  }

  // CHECKERBOARD shows both tiles at 50%
  {
    TestCanvas c_chk(12, 12);
    render_step(TransitionType::CHECKERBOARD, 100, false, c_chk);
    EXPECT_EQ(c_chk.get_pixel(1, 1), blue);
    EXPECT_EQ(c_chk.get_pixel(3, 0), red);
  }

  // FADE_BLACK: dimmed outgoing at 25%, black at 50%, dimmed incoming at 75%
  {
    TestCanvas c25(12, 12), c50(12, 12), c75(12, 12);
    render_step(TransitionType::FADE_BLACK, 50, false, c25);
    render_step(TransitionType::FADE_BLACK, 100, false, c50);
    render_step(TransitionType::FADE_BLACK, 150, false, c75);
    EXPECT_GT(c25.get_pixel(6, 6).r, 100);
    EXPECT_LT(c25.get_pixel(6, 6).r, 200);
    EXPECT_EQ(c50.get_pixel(6, 6), Color::BLACK);
    EXPECT_GT(c75.get_pixel(6, 6).b, 100);
    EXPECT_LT(c75.get_pixel(6, 6).b, 200);
  }

  // ZOOM_IN & ZOOM_OUT at 50%
  {
    TestCanvas c_zin(12, 12), c_zout(12, 12);
    render_step(TransitionType::ZOOM_IN, 100, false, c_zin);
    EXPECT_GT(c_zin.get_pixel(6, 6).b, 50);
    EXPECT_EQ(c_zin.get_pixel(0, 0), red);

    render_step(TransitionType::ZOOM_OUT, 100, false, c_zout);
    EXPECT_GT(c_zout.get_pixel(6, 6).r, 50);
    EXPECT_EQ(c_zout.get_pixel(0, 0), blue);
  }

  // FLIP_HORIZONTAL & FLIP_VERTICAL at 25% (dimmed card at center, black edge)
  {
    TestCanvas c_fh(12, 12), c_fv(12, 12);
    render_step(TransitionType::FLIP_HORIZONTAL, 50, false, c_fh);
    EXPECT_GT(c_fh.get_pixel(6, 6).r, 80);
    EXPECT_EQ(c_fh.get_pixel(0, 6), Color::BLACK);

    render_step(TransitionType::FLIP_VERTICAL, 50, false, c_fv);
    EXPECT_GT(c_fv.get_pixel(6, 6).r, 80);
    EXPECT_EQ(c_fv.get_pixel(6, 0), Color::BLACK);
  }

  // PIXELATE at 25% and 75%
  {
    TestCanvas c_p25(12, 12), c_p75(12, 12);
    render_step(TransitionType::PIXELATE, 50, false, c_p25);
    render_step(TransitionType::PIXELATE, 150, false, c_p75);
    EXPECT_EQ(c_p25.get_pixel(6, 6), red);
    EXPECT_EQ(c_p75.get_pixel(6, 6), blue);
  }

  // reverse_on_prev flips paired modes (going back b -> a renders a as red, b
  // as blue)
  {
    TestCanvas c_prev_w(12, 12), c_prev_iris(12, 12), c_prev_clk(12, 12),
        c_prev_split(12, 12), c_prev_cov(12, 12), c_prev_rev(12, 12),
        c_prev_zoom(12, 12);
    // WIPE_DOWN_RIGHT reversed -> WIPE_UP_LEFT (from bottom-right corner toward
    // top-left)
    render_step(TransitionType::WIPE_DOWN_RIGHT, 100, true, c_prev_w);
    EXPECT_EQ(c_prev_w.get_pixel(11, 11), red);
    EXPECT_EQ(c_prev_w.get_pixel(0, 0), blue);

    // IRIS_OUT reversed -> IRIS_IN (edge opens first, center stays outgoing
    // blue)
    render_step(TransitionType::IRIS_OUT, 100, true, c_prev_iris);
    EXPECT_EQ(c_prev_iris.get_pixel(0, 0), red);
    EXPECT_EQ(c_prev_iris.get_pixel(6, 6), blue);

    // CLOCK_CW reversed -> CLOCK_CCW (9 o'clock swept first)
    render_step(TransitionType::CLOCK_CW, 100, true, c_prev_clk);
    EXPECT_EQ(c_prev_clk.get_pixel(1, 6), red);
    EXPECT_EQ(c_prev_clk.get_pixel(10, 6), blue);

    // SPLIT_HORIZONTAL_OUT reversed -> SPLIT_HORIZONTAL_IN (edges incoming red,
    // center outgoing blue)
    render_step(TransitionType::SPLIT_HORIZONTAL_OUT, 100, true, c_prev_split);
    EXPECT_EQ(c_prev_split.get_pixel(0, 6), red);
    EXPECT_EQ(c_prev_split.get_pixel(5, 6), blue);

    // COVER_LEFT reversed -> COVER_RIGHT (left incoming red, right outgoing
    // blue)
    render_step(TransitionType::COVER_LEFT, 100, true, c_prev_cov);
    EXPECT_EQ(c_prev_cov.get_pixel(0, 6), red);
    EXPECT_EQ(c_prev_cov.get_pixel(11, 6), blue);

    // REVEAL_LEFT reversed -> REVEAL_RIGHT (left incoming red, right outgoing
    // blue)
    render_step(TransitionType::REVEAL_LEFT, 100, true, c_prev_rev);
    EXPECT_EQ(c_prev_rev.get_pixel(0, 6), red);
    EXPECT_EQ(c_prev_rev.get_pixel(11, 6), blue);

    // ZOOM_IN reversed -> ZOOM_OUT (corners incoming red, center outgoing blue)
    render_step(TransitionType::ZOOM_IN, 100, true, c_prev_zoom);
    EXPECT_EQ(c_prev_zoom.get_pixel(0, 0), red);
    EXPECT_GT(c_prev_zoom.get_pixel(6, 6).b, 50);
  }
}

TEST(SelectElementTests, ReentrantCallbacksDuringTransitionDrawSafe) {
  const Rect<float> bounds{0.0f, 0.0f, 16.0f, 16.0f};

  // 1. set_transition(NONE) inside to->draw() must not UAF active
  // TransitionRunner.
  {
    MockElement a, b;
    SequenceElement seq(nullptr, nullptr);
    a.draw_callback = [](Canvas& c, const Rect<float>& bnd) {
      c.fill_rect(bnd, Color(200, 0, 0));
    };
    b.draw_callback = [&](Canvas& c, const Rect<float>& bnd) {
      c.fill_rect(bnd, Color(0, 200, 0));
      seq.set_transition(TransitionType::NONE);
    };
    seq.add_element(&a);
    seq.add_element(&b);
    seq.set_transition(TransitionType::FADE, 200, TransitionEasing::LINEAR,
                       true);

    esphome::test::g_mock_millis = 0;
    seq.update_state(make_ctx(0));
    seq.update_visibility(true);
    seq.next();
    seq.update_visibility(true);

    TestCanvas canvas(16, 16);
    esphome::test::g_mock_millis = 100;
    seq.draw(canvas, bounds, make_ctx(100));
    EXPECT_GT(canvas.pixel_count_in(Rect<int>{0, 0, 16, 16}), 0);
  }

  // 2. on_complete() inside to->draw() during mask transition (WIPE_LEFT) must
  // not cancel/clear transition buffers mid-draw (composite_mask UB) and must
  // defer auto-advance cleanly until after draw returns.
  {
    SequenceElement seq(nullptr, nullptr);
    MockElement a(nullptr, &seq), b(nullptr, &seq), c(nullptr, &seq);
    a.draw_callback = [](Canvas& cnv, const Rect<float>& bnd) {
      cnv.fill_rect(bnd, Color(200, 0, 0));
    };
    b.draw_callback = [&](Canvas& cnv, const Rect<float>& bnd) {
      cnv.fill_rect(bnd, Color(0, 200, 0));
      b.on_complete();
    };
    c.draw_callback = [](Canvas& cnv, const Rect<float>& bnd) {
      cnv.fill_rect(bnd, Color(0, 0, 200));
    };
    seq.add_element(&a);
    seq.add_element(&b);
    seq.add_element(&c);
    seq.set_transition(TransitionType::WIPE_LEFT, 200, TransitionEasing::LINEAR,
                       true);
    int last_to = -1;
    seq.add_on_change_callback(
        [&](SelectElement*, int, int to_idx) { last_to = to_idx; });

    esphome::test::g_mock_millis = 0;
    seq.update_state(make_ctx(0));
    seq.update_visibility(true);
    seq.next();
    seq.update_visibility(true);

    TestCanvas canvas(16, 16);
    esphome::test::g_mock_millis = 100;
    seq.draw(canvas, bounds, make_ctx(100));
    EXPECT_EQ(last_to, 2);
    EXPECT_TRUE(c.is_visible());
  }
}

TEST(SelectElementTests, HideClearsAllChildrenWhenOnHideMutatesSelection) {
  SequenceElement seq(nullptr, nullptr);
  MockElement a(nullptr, &seq), b(nullptr, &seq);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.set_transition(TransitionType::FADE, 200, TransitionEasing::LINEAR, true);

  esphome::test::g_mock_millis = 0;
  seq.update_state(make_ctx(0));
  seq.update_visibility(true);
  seq.next();
  EXPECT_TRUE(a.is_visible());
  EXPECT_TRUE(b.is_visible());

  a.add_on_hide_callback([&](Element*) { seq.go_to(0); });
  seq.update_visibility(false);
  EXPECT_FALSE(seq.is_visible());
  EXPECT_FALSE(a.is_visible());
  EXPECT_FALSE(b.is_visible());
}

TEST(SelectElementTests, IgnoresNullChildren) {
  SequenceElement seq(nullptr, nullptr);
  seq.add_element(nullptr);
  EXPECT_FALSE(seq.is_active());
  EXPECT_EQ(seq.index_of(nullptr), -1);

  MockElement child(nullptr, &seq);
  seq.add_element(&child);
  EXPECT_EQ(seq.index_of(&child), 0);
  EXPECT_TRUE(seq.is_active());
}

TEST(SelectElementTests, UpdateStateRespectsReadOnly) {
  SequenceElement seq(nullptr, nullptr);
  MockElement a(nullptr, &seq), b(nullptr, &seq);
  seq.add_element(&a);
  seq.add_element(&b);
  seq.update_visibility(true);
  seq.update_state(make_ctx(0, 0.0f, false));
  EXPECT_TRUE(a.is_visible());
  EXPECT_FALSE(b.is_visible());

  a.active_ = false;
  seq.update_state(make_ctx(100, 0.0f, true));
  EXPECT_TRUE(a.is_visible());
  EXPECT_FALSE(b.is_visible());

  seq.update_state(make_ctx(100, 0.0f, false));
  EXPECT_FALSE(a.is_visible());
  EXPECT_TRUE(b.is_visible());
}

TEST(SelectElementTests, SetTransitionHidesActiveOutgoingAndSelfReselectEpoch) {
  SequenceElement sel(nullptr, nullptr);
  MockElement a(nullptr, &sel), b(nullptr, &sel), c(nullptr, &sel);
  sel.add_element(&a);
  sel.add_element(&b);
  sel.add_element(&c);
  sel.set_transition(TransitionType::SLIDE_LEFT, 200);
  sel.update_visibility(true);
  sel.go_to(0);
  sel.go_to(1);  // Starts transition from 0 -> 1; a and b are both visible.
  EXPECT_TRUE(a.is_visible());
  EXPECT_TRUE(b.is_visible());

  sel.set_transition(TransitionType::NONE, 0);
  EXPECT_FALSE(a.is_visible());

  // Re-entrant self-reselect where target's visibility update calls go_to(0)
  // must not fire stale on_change(1, 1).
  class RedirectOnShow : public MockElement {
   public:
    using MockElement::MockElement;
    SelectElement* target_sel = nullptr;
    void on_show() override {
      MockElement::on_show();
      if (target_sel != nullptr) {
        target_sel->go_to(0);
      }
    }
  };
  SequenceElement sel2(nullptr, nullptr);
  MockElement x(nullptr, &sel2);
  RedirectOnShow y(nullptr, &sel2);
  y.target_sel = &sel2;
  sel2.add_element(&x);
  sel2.add_element(&y);
  std::vector<std::pair<int, int>> c2;
  sel2.add_on_change_callback(
      [&](SelectElement*, int from, int to) { c2.emplace_back(from, to); });
  sel2.update_visibility(true);
  sel2.go_to(1);
  c2.clear();
  sel2.go_to(1);  // Self-reselect -> y.on_show() redirects to 0.
  ASSERT_TRUE(c2.size() == size_t(1));
  EXPECT_EQ(c2[0].first, 1);
  EXPECT_EQ(c2[0].second, 0);

  // NONE default transition with non-default duration/easing/reverse preserves
  // them for explicit action overrides.
  SequenceElement sel_ovr(nullptr, nullptr);
  MockElement o1(nullptr, &sel_ovr), o2(nullptr, &sel_ovr);
  o1.draw_callback = [](Canvas& cnv, const Rect<float>& bnd) {
    cnv.fill_rect(bnd, Color(255, 0, 0));
  };
  o2.draw_callback = [](Canvas& cnv, const Rect<float>& bnd) {
    cnv.fill_rect(bnd, Color(0, 255, 0));
  };
  sel_ovr.add_element(&o1);
  sel_ovr.add_element(&o2);
  sel_ovr.set_transition(TransitionType::NONE, 1000, TransitionEasing::LINEAR,
                         false);
  esphome::test::g_mock_millis = 0;
  sel_ovr.update_visibility(true);
  sel_ovr.go_to(0);
  sel_ovr.go_to(1, TransitionType::FADE);
  TestCanvas oc(8, 8);
  esphome::test::g_mock_millis = 500;  // 50% of 1000ms custom duration
  sel_ovr.draw(oc, Rect<float>{0, 0, 8, 8}, make_ctx(500));
  const Color mid = oc.get_pixel(4, 4);
  EXPECT_GT(mid.r, 50);
  EXPECT_GT(mid.g, 50);

  // RandomElement skips pushing duplicate consecutive history on queued same
  // index.
  RandomElement rnd(nullptr, nullptr);
  MockElement r0(nullptr, &rnd), r1(nullptr, &rnd);
  rnd.add_element(&r0);
  rnd.add_element(&r1);
  rnd.update_visibility(true);
  rnd.go_to(0);
  rnd.next();
  rnd.push(1);
  rnd.next();
  rnd.prev();
  EXPECT_TRUE(r0.is_visible());
  EXPECT_FALSE(r1.is_visible());
}

TEST(SelectElementTests, ResetOnHideResetsSequenceAndRerollsRandom) {
  // 1. SequenceElement with reset_on_hide=true restarts at child 0 after hide.
  SequenceElement seq(nullptr, nullptr);
  MockElement s0(nullptr, &seq), s1(nullptr, &seq);
  seq.add_element(&s0);
  seq.add_element(&s1);
  seq.set_reset_on_hide(true);
  EXPECT_TRUE(seq.get_reset_on_hide());

  seq.update_visibility(true);
  seq.update_state(make_ctx(0));
  seq.update_visibility(true);
  EXPECT_TRUE(s0.is_visible());
  EXPECT_FALSE(s1.is_visible());

  seq.next();
  EXPECT_FALSE(s0.is_visible());
  EXPECT_TRUE(s1.is_visible());

  // Hiding resets index to -1 and hides all children.
  seq.update_visibility(false);
  EXPECT_FALSE(s0.is_visible());
  EXPECT_FALSE(s1.is_visible());

  // Re-showing restarts cleanly at child 0.
  seq.update_visibility(true);
  seq.update_state(make_ctx(100));
  seq.update_visibility(true);
  EXPECT_TRUE(s0.is_visible());
  EXPECT_FALSE(s1.is_visible());

  // 2. SequenceElement with reset_on_hide=false (default) remembers child 1.
  SequenceElement keep(nullptr, nullptr);
  MockElement k0(nullptr, &keep), k1(nullptr, &keep);
  keep.add_element(&k0);
  keep.add_element(&k1);
  keep.update_visibility(true);
  keep.update_state(make_ctx(0));
  keep.next();
  keep.update_visibility(false);
  keep.update_visibility(true);
  keep.update_state(make_ctx(100));
  EXPECT_FALSE(k0.is_visible());
  EXPECT_TRUE(k1.is_visible());

  // 3. RandomElement with reset_on_hide=true records history and picks a fresh
  // child on re-show instead of staying pinned to the previous child.
  RandomElement rnd(nullptr, nullptr);
  MockElement r0(nullptr, &rnd), r1(nullptr, &rnd);
  rnd.add_element(&r0);
  rnd.add_element(&r1);
  rnd.set_reset_on_hide(true);

  rnd.update_visibility(true);
  rnd.go_to(0);
  EXPECT_TRUE(r0.is_visible());
  rnd.update_visibility(false);
  EXPECT_FALSE(r0.is_visible());

  // Because r0 was recorded in history on hide, r1 has lower history count (0)
  // and is guaranteed to be selected next.
  rnd.update_visibility(true);
  rnd.update_state(make_ctx(200));
  rnd.update_visibility(true);
  EXPECT_FALSE(r0.is_visible());
  EXPECT_TRUE(r1.is_visible());

  // 4. Re-entrant hide inside on_show with reset_on_hide=true increments
  // selection_epoch_ so outer go_to() does not fire a stale on_change.
  {
    SequenceElement re_seq(nullptr, nullptr);
    MockElement a(nullptr, &re_seq), b(nullptr, &re_seq);
    re_seq.add_element(&a);
    re_seq.add_element(&b);
    re_seq.set_reset_on_hide(true);
    std::vector<std::pair<int, int>> seq_changes;
    re_seq.add_on_change_callback([&](SelectElement*, int from, int to) {
      seq_changes.emplace_back(from, to);
    });
    b.add_on_show_callback([&](Element*) { re_seq.update_visibility(false); });

    re_seq.update_visibility(true);
    re_seq.go_to(0);
    seq_changes.clear();
    re_seq.go_to(1);
    EXPECT_TRUE(seq_changes.empty());
    EXPECT_FALSE(a.is_visible());
    EXPECT_FALSE(b.is_visible());

    re_seq.update_visibility(true);
    re_seq.update_state(make_ctx(300));
    EXPECT_TRUE(a.is_visible());
    EXPECT_FALSE(b.is_visible());
  }
  {
    RandomElement re_rnd(nullptr, nullptr);
    MockElement a(nullptr, &re_rnd), b(nullptr, &re_rnd);
    re_rnd.add_element(&a);
    re_rnd.add_element(&b);
    re_rnd.set_reset_on_hide(true);
    std::vector<std::pair<int, int>> rnd_changes;
    re_rnd.add_on_change_callback([&](SelectElement*, int from, int to) {
      rnd_changes.emplace_back(from, to);
    });
    b.add_on_show_callback([&](Element*) { re_rnd.update_visibility(false); });

    re_rnd.update_visibility(true);
    re_rnd.go_to(0);
    rnd_changes.clear();
    re_rnd.go_to(1);
    EXPECT_TRUE(rnd_changes.empty());
    EXPECT_FALSE(a.is_visible());
    EXPECT_FALSE(b.is_visible());

    // b was active when re_rnd hid, so b was recorded in history and re-show
    // picks a.
    re_rnd.update_visibility(true);
    re_rnd.update_state(make_ctx(400));
    EXPECT_TRUE(a.is_visible());
    EXPECT_FALSE(b.is_visible());
  }

  // 5. Self-reselection (go_to(current_index)) with reset_on_hide=true where
  // child on_hide or on_show hides the SelectElement must not re-show or emit
  // stale on_change(0, 0).
  {
    SequenceElement self_hide_seq(nullptr, nullptr);
    MockElement a(nullptr, &self_hide_seq), b(nullptr, &self_hide_seq);
    self_hide_seq.add_element(&a);
    self_hide_seq.add_element(&b);
    self_hide_seq.set_reset_on_hide(true);
    std::vector<std::pair<int, int>> changes;
    self_hide_seq.add_on_change_callback([&](SelectElement*, int from, int to) {
      changes.emplace_back(from, to);
    });
    bool armed = false;
    a.add_on_hide_callback([&](Element*) {
      if (armed) {
        armed = false;
        self_hide_seq.update_visibility(false);
      }
    });

    self_hide_seq.update_visibility(true);
    self_hide_seq.go_to(0);
    EXPECT_TRUE(a.is_visible());
    changes.clear();
    armed = true;
    self_hide_seq.go_to(0);
    EXPECT_FALSE(self_hide_seq.is_visible());
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(changes.empty());

    // Re-show restarts cleanly at child 0.
    self_hide_seq.update_visibility(true);
    self_hide_seq.update_state(make_ctx(500));
    EXPECT_TRUE(a.is_visible());
  }
  {
    SequenceElement self_show_seq(nullptr, nullptr);
    MockElement a(nullptr, &self_show_seq), b(nullptr, &self_show_seq);
    self_show_seq.add_element(&a);
    self_show_seq.add_element(&b);
    self_show_seq.set_reset_on_hide(true);
    std::vector<std::pair<int, int>> changes;
    self_show_seq.add_on_change_callback([&](SelectElement*, int from, int to) {
      changes.emplace_back(from, to);
    });
    bool armed = false;
    a.add_on_show_callback([&](Element*) {
      if (armed) {
        armed = false;
        self_show_seq.update_visibility(false);
      }
    });

    self_show_seq.update_visibility(true);
    self_show_seq.go_to(0);
    EXPECT_TRUE(a.is_visible());
    changes.clear();
    armed = true;
    self_show_seq.go_to(0);
    EXPECT_FALSE(self_show_seq.is_visible());
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(changes.empty());
  }
}

}  // namespace esphome::elements::test
