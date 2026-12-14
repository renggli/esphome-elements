#include "delegate_element.h"
#include "mocks/test_helpers.h"
#include "test_framework.h"

namespace esphome::elements::test {

class TestDelegateElement : public DelegateElement {
 public:
  using DelegateElement::DelegateElement;
  const char* get_type_name() const override { return "test_delegate"; }
};

TEST(DelegateElement, NullSafetyAndForwarding) {
  TestDelegateElement empty(nullptr, nullptr);
  TestCanvas canvas(20, 20);
  EXPECT_FALSE(empty.is_active());
  EXPECT_FALSE(empty.can_complete());
  empty.update_state(make_ctx());
  empty.update_visibility(true);
  empty.draw(canvas, Rect<float>{0, 0, 20, 20}, make_ctx());
  empty.dump_config(0);

  MockElement child(nullptr, nullptr, true, true);
  TestDelegateElement del(nullptr, nullptr);
  del.set_element(&child);
  int completed = 0;
  del.add_on_complete_callback([&](Element*) { completed++; });

  EXPECT_TRUE(del.is_active());
  EXPECT_TRUE(del.can_complete());
  del.update_visibility(true);
  del.update_state(make_ctx());
  del.draw(canvas, Rect<float>{1, 2, 10, 12}, make_ctx());
  EXPECT_EQ(child.update_state_count, 1);
  ASSERT_TRUE(child.draw_bounds.size() == 1);
  EXPECT_EQ(child.draw_bounds[0], (Rect<float>{1, 2, 10, 12}));

  del.on_child_complete(&child);
  EXPECT_EQ(completed, 1);
}

TEST(TimeoutElement, DurationMinMaxAndHiddenSuppression) {
  MockElement non_completable(nullptr, nullptr, true, false);
  TimeoutElement fixed(nullptr, nullptr);
  fixed.set_element(&non_completable);
  fixed.set_duration(100);
  int completed = 0;
  fixed.add_on_complete_callback([&](Element*) { completed++; });

  EXPECT_TRUE(fixed.can_complete());
  // Hidden suppression
  esphome::test::g_mock_millis = 500;
  fixed.update_state(make_ctx(500));
  EXPECT_EQ(completed, 0);

  // Show at t=500 -> completes at t=600
  fixed.update_visibility(true);
  esphome::test::g_mock_millis = 599;
  fixed.update_state(make_ctx(599));
  EXPECT_EQ(completed, 0);
  esphome::test::g_mock_millis = 600;
  fixed.update_state(make_ctx(600));
  EXPECT_EQ(completed, 1);

  // Min duration with completable child: child blocked before min, allowed
  // after
  MockElement completable(nullptr, nullptr, true, true);
  TimeoutElement bounded(nullptr, nullptr);
  bounded.set_element(&completable);
  bounded.set_min_duration(100);
  bounded.set_max_duration(300);
  int bounded_done = 0;
  bounded.add_on_complete_callback([&](Element*) { bounded_done++; });
  esphome::test::g_mock_millis = 0;
  bounded.update_visibility(true);

  esphome::test::g_mock_millis = 50;
  bounded.on_child_complete(&completable);
  EXPECT_EQ(bounded_done, 0);

  esphome::test::g_mock_millis = 120;
  bounded.on_child_complete(&completable);
  EXPECT_EQ(bounded_done, 1);

  // Max duration fires even if child hasn't completed
  esphome::test::g_mock_millis = 420;
  bounded.update_state(make_ctx(420));
  EXPECT_EQ(bounded_done, 2);

  // Min duration with non-completable child falls back to min_duration as limit
  TimeoutElement min_only(nullptr, nullptr);
  min_only.set_element(&non_completable);
  min_only.set_min_duration(50);
  int min_done = 0;
  min_only.add_on_complete_callback([&](Element*) { min_done++; });
  esphome::test::g_mock_millis = 0;
  min_only.update_visibility(true);
  esphome::test::g_mock_millis = 50;
  min_only.update_state(make_ctx(50));
  EXPECT_EQ(min_done, 1);
}

TEST(RepeatElement, CountsAndResetsOnShow) {
  MockElement child(nullptr, nullptr, true, true);
  RepeatElement rep(nullptr, nullptr);
  rep.set_element(&child);
  rep.set_count(3);
  int completed = 0;
  rep.add_on_complete_callback([&](Element*) { completed++; });

  rep.update_visibility(true);
  rep.on_child_complete(&child);
  rep.on_child_complete(&child);
  EXPECT_EQ(completed, 0);
  rep.on_child_complete(&child);
  EXPECT_EQ(completed, 1);

  // Partial count resets on re-show
  rep.on_child_complete(&child);
  rep.update_visibility(false);
  rep.update_visibility(true);
  rep.on_child_complete(&child);
  rep.on_child_complete(&child);
  EXPECT_EQ(completed, 1);
  rep.on_child_complete(&child);
  EXPECT_EQ(completed, 2);
}

TEST(PaddingElement, InsetsCollapseAndNestedPadding) {
  MockElement child;
  PaddingElement inner_pad(nullptr, nullptr);
  inner_pad.set_element(&child);
  inner_pad.set_insets({.top = 1, .right = 2, .bottom = 1, .left = 2});

  PaddingElement outer_pad(nullptr, nullptr);
  outer_pad.set_element(&inner_pad);
  outer_pad.set_insets({.top = 2, .right = 3, .bottom = 2, .left = 3});

  TestCanvas canvas(32, 32);
  outer_pad.draw(canvas, Rect<float>{0, 0, 20, 12}, make_ctx());
  ASSERT_TRUE(child.draw_bounds.size() == 1);
  EXPECT_EQ(child.draw_bounds[0], (Rect<float>{5, 3, 10, 6}));

  // Collapse when insets consume all space
  child.draw_bounds.clear();
  outer_pad.draw(canvas, Rect<float>{0, 0, 6, 4}, make_ctx());
  EXPECT_EQ(child.draw_bounds.size(), size_t(0));
}

TEST(TimeoutElement, MillisRollover) {
  MockElement non_completable(nullptr, nullptr, true, false);
  TimeoutElement timeout(nullptr, nullptr);
  timeout.set_element(&non_completable);
  timeout.set_duration(100);
  int completed = 0;
  timeout.add_on_complete_callback([&](Element*) { completed++; });

  esphome::test::g_mock_millis = 0xFFFFFFCEu;  // UINT32_MAX - 49
  timeout.update_visibility(true);

  timeout.update_state(make_ctx(0xFFFFFFC0u));  // behind start -> 0ms
  timeout.update_state(make_ctx(49u));          // 99ms elapsed
  EXPECT_EQ(completed, 0);

  esphome::test::g_mock_millis = 50u;
  timeout.update_state(make_ctx(50u));  // 100ms elapsed across wraparound
  EXPECT_EQ(completed, 1);

  MockElement completable(nullptr, nullptr, true, true);
  TimeoutElement min_t(nullptr, nullptr);
  min_t.set_element(&completable);
  min_t.set_min_duration(100);
  int min_done = 0;
  min_t.add_on_complete_callback([&](Element*) { min_done++; });
  esphome::test::g_mock_millis = 0xFFFFFFCEu;
  min_t.update_visibility(true);
  esphome::test::g_mock_millis = 49u;
  min_t.on_child_complete(&completable);
  EXPECT_EQ(min_done, 0);
  esphome::test::g_mock_millis = 50u;
  min_t.on_child_complete(&completable);
  EXPECT_EQ(min_done, 1);
}

TEST(TimeoutElement, MinDurationSurvivesHalfRangeRollover) {
  MockElement completable(nullptr, nullptr, true, true);
  TimeoutElement timeout(nullptr, nullptr);
  timeout.set_element(&completable);
  timeout.set_min_duration(100);
  timeout.set_max_duration(0);
  int done = 0;
  timeout.add_on_complete_callback([&](Element*) { ++done; });

  esphome::test::g_mock_millis = 0;
  timeout.update_visibility(true);
  timeout.update_state(make_ctx(0x40000000u));
  timeout.update_state(make_ctx(0x80000100u));

  esphome::test::g_mock_millis = 0x80000100u;
  timeout.on_child_complete(&completable);
  EXPECT_EQ(done, 1);
}

TEST(DelegateElement, SelfCycleSwapSyncAndPaddingOverflowSafety) {
  RepeatElement del(nullptr, nullptr);
  del.set_element(&del);
  del.update_visibility(true);
  TestCanvas tc(8, 8);
  del.update_state(make_ctx(0));
  del.draw(tc, Rect<float>{0, 0, 8, 8}, make_ctx(0));

  MockElement a(nullptr, &del), b(nullptr, &del);
  del.set_element(&a);
  EXPECT_TRUE(a.is_visible());
  del.set_element(&b);
  EXPECT_FALSE(a.is_visible());
  EXPECT_TRUE(b.is_visible());

  PaddingElement pad(nullptr, nullptr);
  MockElement child;
  pad.set_element(&child);
  pad.set_insets({.top = 0,
                  .right = std::numeric_limits<int>::max(),
                  .bottom = 0,
                  .left = 10});
  pad.draw(tc, Rect<float>{0, 0, 8, 8}, make_ctx(0));
  pad.draw(tc, Rect<float>{0, 0, NAN, 8}, make_ctx(0));
  EXPECT_EQ(child.draw_bounds.size(), size_t(0));

  RepeatElement zero_rep(nullptr, nullptr);
  MockElement rep_child(nullptr, &zero_rep);
  zero_rep.set_element(&rep_child);
  zero_rep.set_count(0);
  int rep_done = 0;
  zero_rep.add_on_complete_callback([&](Element*) { ++rep_done; });
  zero_rep.update_visibility(true);
  zero_rep.on_child_complete(&rep_child);
  EXPECT_EQ(rep_done, 1);
}

}  // namespace esphome::elements::test
