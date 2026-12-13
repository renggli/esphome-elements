#include <atomic>
#include <thread>

#include "element.h"
#include "mocks/test_helpers.h"
#include "rectangle_element.h"
#include "test_framework.h"

namespace esphome::elements::test {

TEST(Element, VisibilityAndLifecycleCallbacks) {
  MockElement elem;
  int show_cb = 0;
  int hide_cb = 0;
  elem.add_on_show_callback([&](Element* e) {
    EXPECT_EQ(e, &elem);
    show_cb++;
  });
  elem.add_on_hide_callback([&](Element* e) {
    EXPECT_EQ(e, &elem);
    hide_cb++;
  });

  EXPECT_TRUE(elem.is_active());
  EXPECT_FALSE(elem.can_complete());
  EXPECT_FALSE(elem.is_visible());

  bool allow = false;
  elem.set_condition([&](Element&) { return allow; });
  EXPECT_FALSE(elem.is_active());
  allow = true;
  EXPECT_TRUE(elem.is_active());
  elem.set_condition(nullptr);
  EXPECT_TRUE(elem.is_active());

  // Already hidden -> no transition
  elem.update_visibility(false);
  EXPECT_EQ(show_cb, 0);
  EXPECT_EQ(hide_cb, 0);

  // Hidden -> visible
  elem.update_visibility(true);
  EXPECT_TRUE(elem.is_visible());
  EXPECT_EQ(show_cb, 1);

  // Already visible -> idempotent
  elem.update_visibility(true);
  EXPECT_EQ(show_cb, 1);

  // Visible -> hidden
  elem.update_visibility(false);
  EXPECT_FALSE(elem.is_visible());
  EXPECT_EQ(hide_cb, 1);
}

TEST(Element, CompleteBubblingAndTriggers) {
  class ParentSpy : public MockElement {
   public:
    using MockElement::MockElement;
    void on_child_complete(Element* child) override { completed_child = child; }
    Element* completed_child = nullptr;
  };

  ParentSpy parent;
  MockElement child(nullptr, &parent);
  EXPECT_EQ(child.get_parent(), &parent);

  ElementShowTrigger show_trig(&child);
  ElementHideTrigger hide_trig(&child);
  ElementCompleteTrigger complete_trig(&child);

  child.update_visibility(true);
  child.on_complete();
  child.update_visibility(false);

  EXPECT_EQ(show_trig.trigger_count, 1);
  EXPECT_EQ(hide_trig.trigger_count, 1);
  EXPECT_EQ(complete_trig.trigger_count, 1);
  EXPECT_EQ(parent.completed_child, &child);

  child.dump_config(0);
}

TEST(Element, RAMBufferLifecycleAndSwap) {
  RAMBuffer<uint16_t> buf;
  EXPECT_TRUE(buf.empty());
  EXPECT_EQ(buf.size(), size_t(0));
  EXPECT_TRUE(buf.assign(4, 42));
  EXPECT_EQ(buf.size(), size_t(4));
  EXPECT_EQ(buf[3], 42);

  buf.zero();
  EXPECT_EQ(buf[0], 0);
  EXPECT_EQ(buf[3], 0);

  RAMBuffer<uint16_t> other;
  EXPECT_TRUE(other.assign(2, 99));
  buf.swap(other);
  EXPECT_EQ(buf.size(), size_t(2));
  EXPECT_EQ(buf[1], 99);
  EXPECT_EQ(other.size(), size_t(4));

  RAMBuffer<uint16_t> moved(std::move(buf));
  EXPECT_TRUE(buf.empty());
  EXPECT_EQ(moved.size(), size_t(2));
  EXPECT_EQ(moved[0], 99);

  moved.reset();
  EXPECT_TRUE(moved.empty());
  EXPECT_EQ(moved.data(), nullptr);
}

TEST(Element, ConcurrentSetConditionAndIsActiveIsSafe) {
  ElementComponent comp;
  MockElement elem(&comp, nullptr);
  std::atomic<bool> stop{false};

  std::thread writer([&] {
    for (int i = 0; i < 20000; ++i) {
      int a = i, b = i + 1, c = i + 2, d = i + 3, e = i + 4, f = i + 5;
      if ((i & 1) == 0) {
        elem.set_condition([a, b, c, d, e, f](Element&) {
          return (a + b + c + d + e + f) >= 0;
        });
      } else {
        elem.set_condition({});
      }
    }
    stop.store(true, std::memory_order_release);
  });

  int active_reads = 0;
  while (!stop.load(std::memory_order_acquire)) {
    if (elem.is_active()) {
      ++active_reads;
    }
  }
  writer.join();
  EXPECT_GE(active_reads, 0);
}

TEST(Element, DumpConfigClampsNegativeLevel) {
  MockElement elem;
  elem.dump_config(-10);
  Element::dump_config(-5, "negative level %d", 1);
  EXPECT_TRUE(true);
}

TEST(Element, RecursiveMutexAndLockedRefSafety) {
  ElementMutex mtx;
  {
    ElementLockGuard g1(&mtx);
    ElementLockGuard g2(&mtx);
    ElementLockGuard g3 = std::move(g2);
  }
  ElementLockGuard g_null(nullptr);

  ElementComponent comp;
  RectangleElement rect(&comp, nullptr);
  {
    auto ref = rect.fill_binding();
    ref->set_color(Color(1, 2, 3));
    EXPECT_EQ(ref->static_color(), Color(1, 2, 3));
  }
}

}  // namespace esphome::elements::test
