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
  seq.update_state();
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
  seq.draw(disp, display::Rect(1, 2, 10, 10));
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
  prio.update_state();
  prio.update_visibility(true);
  EXPECT_FALSE(a.is_visible());
  EXPECT_TRUE(b.is_visible());
  EXPECT_TRUE(prio.can_complete());

  // Child completion bubbles instead of advancing
  prio.on_child_complete(&b);
  EXPECT_EQ(completed, 1);

  // Higher priority becomes active
  a.active_ = true;
  prio.update_state();
  prio.update_visibility(true);
  EXPECT_TRUE(a.is_visible());
  EXPECT_FALSE(prio.can_complete());

  // None active -> fallback -1
  a.active_ = false;
  b.active_ = false;
  c.active_ = false;
  prio.update_state();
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

  seq.update_state();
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

}  // namespace esphome::elements::test
