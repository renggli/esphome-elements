#include "element.h"
#include "mocks/test_helpers.h"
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

}  // namespace esphome::elements::test
