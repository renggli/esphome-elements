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
  seq.update_visibility(true);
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
  MockDisplay disp(16, 16);
  seq.draw(disp, display::Rect(1, 2, 10, 10), make_ctx());
  ASSERT_TRUE(c.draw_bounds.size() == 1);
  EXPECT_EQ(c.draw_bounds[0], display::Rect(1, 2, 10, 10));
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
    return [c](display::Display& d, const display::Rect& b) {
      d.filled_rectangle(b.x, b.y, b.w, b.h, c);
    };
  };
  const Color red(200, 0, 0);
  const Color blue(0, 0, 200);
  const display::Rect bounds(2, 2, 8, 4);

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

    MockDisplay disp(16, 16);
    seq.next();
    seq.update_visibility(true);
    // Both outgoing and incoming stay visible during transition
    EXPECT_TRUE(a.is_visible());
    EXPECT_TRUE(b.is_visible());

    esphome::test::g_mock_millis = 100;  // 50%
    seq.update_state(make_ctx(100));
    seq.update_visibility(true);
    seq.draw(disp, bounds, make_ctx(100));
    EXPECT_EQ(disp.get_pixel(s.px_from_x, s.px_from_y), red);
    EXPECT_EQ(disp.get_pixel(s.px_to_x, s.px_to_y), blue);
    EXPECT_FALSE(disp.has_pixels_outside(bounds));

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

    MockDisplay disp(16, 16);
    esphome::test::g_mock_millis = 100;
    seq.draw(disp, bounds, make_ctx(100));
    ASSERT_TRUE(a.draw_bounds.size() == 1);
    ASSERT_TRUE(b.draw_bounds.size() == 1);
    EXPECT_EQ(a.draw_bounds[0], bounds);
    EXPECT_EQ(b.draw_bounds[0], bounds);
    EXPECT_FALSE(disp.has_pixels_outside(bounds));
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

    MockDisplay disp(16, 16);
    esphome::test::g_mock_millis = 100;  // 50% -> alpha ~128 -> ~(100,100,0)
    seq.draw(disp, bounds, make_ctx(100));
    Color mid = disp.get_pixel(bounds.x, bounds.y);
    EXPECT_GE(mid.r, 98);
    EXPECT_LE(mid.r, 102);
    EXPECT_GE(mid.g, 98);
    EXPECT_LE(mid.g, 102);
    EXPECT_FALSE(disp.has_pixels_outside(bounds));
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

    MockDisplay disp(16, 16);
    esphome::test::g_mock_millis =
        100;  // 50% -> half Bayer pixels blue, half red
    seq.draw(disp, bounds, make_ctx(100));
    int reds = 0, blues = 0;
    for (int y = bounds.y; y < bounds.y2(); y++) {
      for (int x = bounds.x; x < bounds.x2(); x++) {
        if (disp.get_pixel(x, y) == red) reds++;
        if (disp.get_pixel(x, y) == blue) blues++;
      }
    }
    EXPECT_GT(reds, 0);
    EXPECT_GT(blues, 0);
    EXPECT_EQ(reds + blues, bounds.w * bounds.h);
  }
}

TEST(SelectTransition, ReverseOnPrevInterruptAndHideCancel) {
  MockElement a, b, c;
  a.draw_callback = [](display::Display& d, const display::Rect& rect) {
    d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, Color(200, 0, 0));
  };
  b.draw_callback = [](display::Display& d, const display::Rect& rect) {
    d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, Color(0, 200, 0));
  };
  c.draw_callback = [](display::Display& d, const display::Rect& rect) {
    d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, Color(0, 0, 200));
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
  MockDisplay disp(8, 4);
  seq.draw(disp, display::Rect(0, 0, 8, 4), make_ctx(100));
  EXPECT_EQ(disp.get_pixel(0, 0), Color(200, 0, 0));
  EXPECT_EQ(disp.get_pixel(7, 0), Color(0, 200, 0));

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
  a.draw_callback = [](display::Display& d, const display::Rect& rect) {
    d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, Color(200, 0, 0));
  };
  b.draw_callback = [](display::Display& d, const display::Rect& rect) {
    d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, Color(0, 200, 0));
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
  MockDisplay disp(8, 4);
  seq.draw(disp, display::Rect(0, 0, 8, 4), make_ctx(0u));
  EXPECT_EQ(disp.get_pixel(0, 0), Color(200, 0, 0));
  EXPECT_EQ(disp.get_pixel(7, 0), Color(0, 200, 0));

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
  MockDisplay ro_disp(8, 4);
  zero_seq.draw(ro_disp, display::Rect(0, 0, 8, 4), make_ctx(1000, 0.0f, true));
  EXPECT_EQ(ro_disp.get_pixel(0, 0), Color(0, 200, 0));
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
  screen0.draw_callback = [](display::Display& d, const display::Rect& rect) {
    d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, Color(10, 20, 30));
  };
  MockElement nested_leaf(nullptr, nullptr, true, true);
  nested_leaf.draw_callback = [](display::Display& d,
                                 const display::Rect& rect) {
    d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, Color(200, 100, 50));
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
  MockDisplay disp(8, 4);
  parent_seq.draw(disp, display::Rect(0, 0, 8, 4), make_ctx(150));
  EXPECT_TRUE(nested_leaf.is_visible());
  EXPECT_EQ(disp.get_pixel(0, 0), Color(200, 100, 50));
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

  MockDisplay disp(8, 4);
  finish_seq.draw(disp, display::Rect(0, 0, 8, 4), make_ctx(2250));
  EXPECT_FALSE(x.is_visible());
  EXPECT_EQ(x.hide_count, x_hides_before + 1);
  EXPECT_TRUE(y.is_visible());
}

TEST(SelectTransition, OverrideAndSuppressTransitionViaMethodsAndActions) {
  auto make_fill = [](Color c) {
    return [c](display::Display& d, const display::Rect& rect) {
      d.filled_rectangle(rect.x, rect.y, rect.w, rect.h, c);
    };
  };
  const Color red(200, 0, 0);
  const Color green(0, 200, 0);
  const Color blue(0, 0, 200);
  const display::Rect bounds(0, 0, 8, 4);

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
    MockDisplay disp(8, 4);
    seq.draw(disp, bounds, make_ctx(1050));
    EXPECT_EQ(disp.get_pixel(0, 0), green);
    EXPECT_EQ(disp.get_pixel(7, 0), green);

    seq.go_to(&c, TransitionType::NONE);
    EXPECT_FALSE(b.is_visible());
    EXPECT_TRUE(c.is_visible());
    disp.clear();
    seq.draw(disp, bounds, make_ctx(1100));
    EXPECT_EQ(disp.get_pixel(0, 0), blue);
    EXPECT_EQ(disp.get_pixel(7, 0), blue);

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
    MockDisplay disp(8, 4);
    seq.draw(disp, bounds, make_ctx(2100));
    Color mid = disp.get_pixel(0, 0);
    EXPECT_GE(mid.r, 98);
    EXPECT_LE(mid.r, 102);
    EXPECT_GE(mid.g, 98);
    EXPECT_LE(mid.g, 102);

    // Finish FADE
    esphome::test::g_mock_millis = 2200;
    seq.update_state(make_ctx(2200));
    seq.update_visibility(true);
    EXPECT_FALSE(a.is_visible());
    EXPECT_TRUE(b.is_visible());

    // Default prev() reverts to SLIDE_LEFT reversed -> SLIDE_RIGHT
    seq.prev();
    esphome::test::g_mock_millis = 2300;
    disp.clear();
    seq.draw(disp, bounds, make_ctx(2300));
    EXPECT_EQ(disp.get_pixel(0, 0), red);
    EXPECT_EQ(disp.get_pixel(7, 0), green);

    // Finish transition
    esphome::test::g_mock_millis = 2400;
    seq.update_state(make_ctx(2400));
    seq.update_visibility(true);

    // Explicit prev(SLIDE_LEFT) honors SLIDE_LEFT instead of reversing
    seq.prev(TransitionType::SLIDE_LEFT);
    esphome::test::g_mock_millis = 2500;
    disp.clear();
    seq.draw(disp, bounds, make_ctx(2500));
    EXPECT_EQ(disp.get_pixel(0, 0), red);
    EXPECT_EQ(disp.get_pixel(7, 0), green);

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
    MockDisplay disp(8, 4);
    seq.draw(disp, bounds, make_ctx(3150));
    EXPECT_EQ(disp.get_pixel(0, 0), red);
    EXPECT_EQ(disp.get_pixel(7, 0), blue);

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

}  // namespace esphome::elements::test
