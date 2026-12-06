#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

#include "component.h"
#include "esphome/components/display/display.h"
#include "esphome/core/automation.h"
#include "esphome/core/helpers.h"

namespace esphome::elements {

/// Fixed-capacity buffer backed by ESPHome's RAMAllocator<T> so large
/// frame-sized buffers prefer PSRAM when available and fail cleanly on OOM.
template <typename T>
class RAMBuffer {
  static_assert(std::is_trivially_copyable_v<T>);

 public:
  RAMBuffer() = default;
  ~RAMBuffer() { reset(); }

  RAMBuffer(const RAMBuffer&) = delete;
  RAMBuffer& operator=(const RAMBuffer&) = delete;

  RAMBuffer(RAMBuffer&& other) noexcept
      : data_(other.data_), size_(other.size_) {
    other.data_ = nullptr;
    other.size_ = 0;
  }

  RAMBuffer& operator=(RAMBuffer&& other) noexcept {
    if (this != &other) {
      reset();
      data_ = other.data_;
      size_ = other.size_;
      other.data_ = nullptr;
      other.size_ = 0;
    }
    return *this;
  }

  /// Allocate storage for `count` uninitialized elements, returning false on
  /// allocation failure.
  bool resize(size_t count) {
    if (count == 0) {
      reset();
      return true;
    }
    if (count == size_ && data_ != nullptr) return true;
    reset();
    data_ = allocator_.allocate(count);
    if (data_ == nullptr) return false;
    size_ = count;
    return true;
  }

  bool assign(size_t count, const T& value) {
    if (!resize(count)) return false;
    fill(value);
    return true;
  }

  void reset() {
    if (data_ != nullptr) {
      allocator_.deallocate(data_, size_);
      data_ = nullptr;
      size_ = 0;
    }
  }

  void swap(RAMBuffer& other) noexcept {
    std::swap(data_, other.data_);
    std::swap(size_, other.size_);
  }

  void zero() {
    if (data_ != nullptr && size_ > 0) {
      std::memset(data_, 0, size_ * sizeof(T));
    }
  }

  void fill(const T& value) {
    if (data_ != nullptr && size_ > 0) {
      std::fill_n(data_, size_, value);
    }
  }

  T* data() { return data_; }
  const T* data() const { return data_; }
  size_t size() const { return size_; }
  bool empty() const { return size_ == 0; }
  T& operator[](size_t i) { return data_[i]; }
  const T& operator[](size_t i) const { return data_[i]; }

 protected:
  RAMAllocator<T> allocator_;
  T* data_ = nullptr;
  size_t size_ = 0;
};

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
class Element {
 public:
  Element(ElementComponent* component, Element* parent)
      : component_(component), parent_(parent) {}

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

  /// Abstract method that draws this element into `bounds` on `display`.
  virtual void draw(display::Display& display, const display::Rect& bounds,
                    const FrameContext& ctx) = 0;

  /// Property of an element indicating if it wants to be shown. Parents
  /// might decide to skip the display of the element if it returns false.
  virtual bool is_active() { return true; }

  /// Returns true if this element can naturally fire `on_complete`.
  virtual bool can_complete() const { return false; }

  /// Property indicating if this element is currently visible (drawn by its
  /// parent).
  bool is_visible() const { return visible_; }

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

  ElementComponent* component_;
  Element* parent_;

  /// True while this element is drawn by the component tree.
  bool visible_ = false;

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
