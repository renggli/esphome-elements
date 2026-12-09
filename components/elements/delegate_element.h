#pragma once

#include "element.h"
#include "geometry.h"

namespace esphome::elements {

/// Element that delegates drawing to exactly one child element.
class DelegateElement : public Element {
 public:
  using Element::Element;

  void set_element(Element* element) {
    auto guard = lock_component_();
    element_ = element;
  }

  void dump_config(int level) override;

  bool is_active() override;
  bool can_complete() const override;
  void update_visibility(bool now_visible) override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;
  void on_child_complete(Element* child) override;

 protected:
  Element* element_ = nullptr;
};

/// Element that fires on_complete based on configurable time bounds and child
/// completion.
class TimeoutElement : public DelegateElement {
 public:
  using DelegateElement::DelegateElement;

  const char* get_type_name() const override { return "timeout"; }

  bool can_complete() const override;

  void set_duration(uint32_t duration_ms) {
    auto guard = lock_component_();
    min_duration_ms_ = duration_ms;
    max_duration_ms_ = duration_ms;
  }
  void set_min_duration(uint32_t min_duration_ms) {
    auto guard = lock_component_();
    min_duration_ms_ = min_duration_ms;
  }
  void set_max_duration(uint32_t max_duration_ms) {
    auto guard = lock_component_();
    max_duration_ms_ = max_duration_ms;
  }

  void update_state(const FrameContext& ctx) override;
  void on_show() override;
  void on_child_complete(Element* child) override;

 protected:
  uint32_t min_duration_ms_ = 0;
  uint32_t max_duration_ms_ = 0;
  uint32_t start_time_ = 0;
};

/// Element that fires on_complete after its child completes `count` times.
class RepeatElement : public DelegateElement {
 public:
  using DelegateElement::DelegateElement;

  const char* get_type_name() const override { return "repeat"; }

  void set_count(uint32_t count) {
    auto guard = lock_component_();
    count_ = count;
  }

  void on_show() override;
  void on_child_complete(Element* child) override;

 protected:
  uint32_t count_ = 1;
  uint32_t completed_count_ = 0;
};

/// Element that insets the drawing area of its child element.
class PaddingElement : public DelegateElement {
 public:
  using DelegateElement::DelegateElement;

  const char* get_type_name() const override { return "padding"; }

  void set_insets(Insets insets) {
    auto guard = lock_component_();
    insets_ = insets;
  }

  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  Insets insets_;
};

}  // namespace esphome::elements
