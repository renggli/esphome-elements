#pragma once

#include "esphome/core/hal.h"

#if !(defined(USE_ESP8266) || defined(USE_RP2) || defined(USE_ESP32) || \
      defined(USE_LIBRETINY))
#include <mutex>
#endif

namespace esphome::elements {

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

}  // namespace esphome::elements
