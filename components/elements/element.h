#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

#include "binding.h"
#include "canvas.h"
#include "component.h"
#include "esphome/core/automation.h"
#include "esphome/core/helpers.h"

namespace esphome::elements {

/// Returns wrap-safe elapsed milliseconds from `start` to `now` (0 if behind).
inline uint32_t elapsed_ms(uint32_t now, uint32_t start) {
  const int32_t delta = static_cast<int32_t>(now - start);
  return delta > 0 ? static_cast<uint32_t>(delta) : 0u;
}

/// Per-frame execution context passed through update_state() and draw().
struct FrameContext {
  uint32_t frame_time = 0;
  float dt = 0.0f;
  bool read_only = false;
};

/// Abstract superclass of all elements.
class Element : protected LockedAccessMixin<Element> {
  friend class LockedAccessMixin<Element>;

 public:
  Element(ElementComponent* component, Element* parent)
      : component_(component), parent_(parent) {}
  virtual ~Element() = default;

  /// Returns the type name of this element as a string.
  virtual const char* get_type_name() const = 0;

  /// Returns the parent element of this element, if any.
  Element* get_parent() const { return parent_; }

  /// Returns the component of this element, if any.
  ElementComponent* get_component() const { return component_; }

  /// Abstract method that dumps this element's configuration.
  virtual void dump_config(int level);

  /// Helper to indent and log the dump configuration from `dump_config`.
  static void dump_config(int level, const char* format, ...)
      __attribute__((format(printf, 2, 3)));

  /// Abstract method that draws this element into `bounds` on `canvas`.
  virtual void draw(Canvas& canvas, const Rect<float>& bounds,
                    const FrameContext& ctx) = 0;

  /// Property of an element indicating if it wants to be shown. Parents
  /// might decide to skip the display of the element if it returns false.
  bool is_active() {
    return with_lock_([this]() -> bool {
      if (condition_ && !(*condition_)(*this)) return false;
      return is_active_self();
    });
  }

  /// Subclass-specific activeness check evaluated after any `when` condition.
  virtual bool is_active_self() { return true; }

  /// Sets an optional predicate gating `is_active()`.
  void set_condition(std::function<bool(Element&)> condition) {
    with_lock_([&] {
      if (condition) {
        condition_ = std::make_unique<std::function<bool(Element&)>>(
            std::move(condition));
      } else {
        condition_.reset();
      }
    });
  }

  /// Returns true if this element can naturally fire `on_complete`.
  virtual bool can_complete() const { return false; }

  /// Property indicating if this element is currently visible (drawn by its
  /// parent).
  bool is_visible() const { return get_locked_(visible_); }

  /// Called before drawing each frame to let elements update their internal
  /// state (e.g. which child to display). Must not fire any events.
  virtual void update_state(const FrameContext& ctx) {}

  /// Recursively updates visible_ and fires on_show/on_hide as needed.
  /// Called by ElementComponent before draw, after update_state.
  virtual void update_visibility(bool now_visible);

  /// Register a callback that is called when the element is about to be shown.
  void add_on_show_callback(std::function<void(Element*)>&& callback) {
    on_show_callbacks_.add(std::move(callback));
  }

  /// Called when the element transitions from hidden to visible.
  virtual void on_show();

  /// Register a callback that is called when the element is about to be hidden.
  void add_on_hide_callback(std::function<void(Element*)>&& callback) {
    on_hide_callbacks_.add(std::move(callback));
  }

  /// Called when the element transitions from visible to hidden.
  virtual void on_hide();

  /// Register a callback for when the element has finished displaying.
  void add_on_complete_callback(std::function<void(Element*)>&& callback) {
    on_complete_callbacks_.add(std::move(callback));
  }

  /// Called when the element has finished displaying.
  virtual void on_complete();

  /// Called when a direct child finishes displaying.
  virtual void on_child_complete(Element* child) {}

 protected:
  ElementLockGuard lock_component_() const {
    return component_ != nullptr ? component_->lock()
                                 : ElementLockGuard(nullptr);
  }
  ElementLockGuard lock_guard_() const { return lock_component_(); }

  ElementComponent* component_;
  Element* parent_;

  /// True while this element is drawn by the component tree.
  bool visible_ = false;
  std::unique_ptr<std::function<bool(Element&)>> condition_;

  LazyCallbackManager<void(Element*)> on_show_callbacks_;
  LazyCallbackManager<void(Element*)> on_hide_callbacks_;
  LazyCallbackManager<void(Element*)> on_complete_callbacks_;
};

class ElementShowTrigger : public Trigger<Element&> {
 public:
  explicit ElementShowTrigger(Element* parent) {
    parent->add_on_show_callback(
        [this](Element* element) { trigger(*element); });
  }
};

class ElementHideTrigger : public Trigger<Element&> {
 public:
  explicit ElementHideTrigger(Element* parent) {
    parent->add_on_hide_callback(
        [this](Element* element) { trigger(*element); });
  }
};

class ElementCompleteTrigger : public Trigger<Element&> {
 public:
  explicit ElementCompleteTrigger(Element* parent) {
    parent->add_on_complete_callback(
        [this](Element* element) { trigger(*element); });
  }
};

}  // namespace esphome::elements
