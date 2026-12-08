#pragma once

#include "esphome/components/display/display.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"

#if !(defined(USE_ESP8266) || defined(USE_RP2) || defined(USE_ESP32) || \
      defined(USE_LIBRETINY))
#include <mutex>
#endif

#ifdef USE_WEBSERVER
#include "esphome/components/web_server_base/web_server_base.h"
#endif

namespace esphome::elements {

class Element;
struct FrameContext;

/// Recursive mutex protecting ElementComponent tree state across tasks.
class ElementMutex {
 public:
#if defined(USE_ESP8266) || defined(USE_RP2)
  ElementMutex() = default;
  ~ElementMutex() = default;
  void lock() {}
  void unlock() {}
#elif defined(USE_ESP32) || defined(USE_LIBRETINY)
  ElementMutex() : handle_(xSemaphoreCreateRecursiveMutex()) {}
  ~ElementMutex() {
    if (handle_ != nullptr) vSemaphoreDelete(handle_);
  }
  void lock() {
    if (handle_ != nullptr) xSemaphoreTakeRecursive(handle_, portMAX_DELAY);
  }
  void unlock() {
    if (handle_ != nullptr) xSemaphoreGiveRecursive(handle_);
  }

 private:
  SemaphoreHandle_t handle_ = nullptr;
#else
  ElementMutex() = default;
  ~ElementMutex() = default;
  void lock() { mutex_.lock(); }
  void unlock() { mutex_.unlock(); }

 private:
  std::recursive_mutex mutex_;
#endif

 public:
  ElementMutex(const ElementMutex&) = delete;
  ElementMutex& operator=(const ElementMutex&) = delete;
};

/// RAII lock guard for ElementMutex (no-op when `mutex` is nullptr).
class ElementLockGuard {
 public:
  explicit ElementLockGuard(ElementMutex* mutex) : mutex_(mutex) {
    if (mutex_ != nullptr) mutex_->lock();
  }
  ~ElementLockGuard() {
    if (mutex_ != nullptr) mutex_->unlock();
  }

  ElementLockGuard(const ElementLockGuard&) = delete;
  ElementLockGuard& operator=(const ElementLockGuard&) = delete;

 private:
  ElementMutex* mutex_;
};

/// The ESPHome component that displays elements.
class ElementComponent : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;

  /// Returns an RAII guard locking access to this component's element tree.
  ElementLockGuard lock() const { return ElementLockGuard(&lock_); }

  /// The target display component.
  void set_display(display::Display* display) { display_ = display; }
  display::Display* get_display() const { return display_; }

  /// The root element to be displayed.
  void set_root(Element* root) { root_ = root; }
  Element* get_root() const { return root_; }

  /// Enable or disable updates and drawing for this component.
  void set_enabled(bool enabled);
  bool is_enabled() const { return enabled_; }

  /// Draws the element onto the provided display.
  void draw(display::Display& display, bool read_only = false);
  /// Draws the element onto the provided display using an explicit frame
  /// context.
  void draw(display::Display& display, const FrameContext& ctx);

 protected:
  void draw_locked_(display::Display& display, const FrameContext& ctx);

  Element* root_ = nullptr;
  display::Display* display_ = nullptr;
  bool enabled_ = true;
  bool setup_done_ = false;
  uint32_t last_loop_time_ = 0;
  bool has_loop_time_ = false;
  uint32_t last_draw_time_ = 0;
  bool has_draw_time_ = false;
  mutable ElementMutex lock_;

#ifdef USE_WEBSERVER
  friend class ElementComponentHandler;
#endif
};

template <typename... Ts>
class ElementEnableAction : public Action<Ts...> {
 public:
  explicit ElementEnableAction(ElementComponent* component)
      : component_(component) {}
  void play(const Ts&... x) override { component_->set_enabled(true); }

 protected:
  ElementComponent* component_;
};

template <typename... Ts>
class ElementDisableAction : public Action<Ts...> {
 public:
  explicit ElementDisableAction(ElementComponent* component)
      : component_(component) {}
  void play(const Ts&... x) override { component_->set_enabled(false); }

 protected:
  ElementComponent* component_;
};

#ifdef USE_WEBSERVER
class ElementComponentHandler : public AsyncWebHandler {
 public:
#ifdef USE_PSRAM
  static constexpr int MAX_BMP_DIMENSION = 512;
#else
  static constexpr int MAX_BMP_DIMENSION = 128;
#endif
  static constexpr int MAX_BMP_PIXELS = MAX_BMP_DIMENSION * MAX_BMP_DIMENSION;

  ElementComponentHandler(ElementComponent* component)
      : component_(component) {}

  bool canHandle(AsyncWebServerRequest* request) const override;
  void handleRequest(AsyncWebServerRequest* request) override;

 protected:
  ElementComponent* component_;
};
#endif

}  // namespace esphome::elements
