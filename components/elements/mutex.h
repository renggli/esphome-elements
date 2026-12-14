#pragma once

#include <utility>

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
  ElementMutex() {
#if defined(configSUPPORT_STATIC_ALLOCATION) && configSUPPORT_STATIC_ALLOCATION
    handle_ = xSemaphoreCreateRecursiveMutexStatic(&storage_);
#else
    handle_ = xSemaphoreCreateRecursiveMutex();
#endif
  }
  ~ElementMutex() {
#if !(defined(configSUPPORT_STATIC_ALLOCATION) && \
      configSUPPORT_STATIC_ALLOCATION)
    if (handle_ != nullptr) vSemaphoreDelete(handle_);
#endif
  }
  void lock() {
    if (handle_ != nullptr) xSemaphoreTakeRecursive(handle_, portMAX_DELAY);
  }
  void unlock() {
    if (handle_ != nullptr) xSemaphoreGiveRecursive(handle_);
  }

 private:
#if defined(configSUPPORT_STATIC_ALLOCATION) && configSUPPORT_STATIC_ALLOCATION
  StaticSemaphore_t storage_{};
#endif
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
  ElementLockGuard(ElementLockGuard&& other) noexcept : mutex_(other.mutex_) {
    other.mutex_ = nullptr;
  }
  ~ElementLockGuard() {
    if (mutex_ != nullptr) mutex_->unlock();
  }

  ElementLockGuard(const ElementLockGuard&) = delete;
  ElementLockGuard& operator=(const ElementLockGuard&) = delete;
  ElementLockGuard& operator=(ElementLockGuard&&) = delete;

 private:
  ElementMutex* mutex_;
};

/// Move-only RAII handle granting locked mutable access to a member sub-object
/// for the lifetime of the expression (e.g. `el->color_binding()->set_map(m)`).
template <typename T>
class LockedRef {
 public:
  LockedRef(ElementLockGuard&& guard, T& ref)
      : guard_(std::move(guard)), ref_(ref) {}
  T* operator->() { return &ref_; }
  T& operator*() { return ref_; }

 private:
  ElementLockGuard guard_;
  T& ref_;
};

/// Zero-size CRTP mixin providing uniform locked accessor helpers to both
/// `ElementComponent` and `Element`.
template <typename Derived>
class LockedAccessMixin {
 protected:
  template <typename T, typename U>
  void set_locked_(T& member, U&& value) {
    auto guard = static_cast<const Derived*>(this)->lock_guard_();
    member = std::forward<U>(value);
  }

  template <typename T>
  T get_locked_(const T& member) const {
    auto guard = static_cast<const Derived*>(this)->lock_guard_();
    return member;
  }

  template <typename Fn>
  decltype(auto) with_lock_(Fn&& fn) const {
    auto guard = static_cast<const Derived*>(this)->lock_guard_();
    return std::forward<Fn>(fn)();
  }

  template <typename Fn>
  decltype(auto) with_lock_(Fn&& fn) {
    auto guard = static_cast<const Derived*>(this)->lock_guard_();
    return std::forward<Fn>(fn)();
  }

  template <typename T>
  LockedRef<T> lock_ref_(T& member) {
    return LockedRef<T>(static_cast<const Derived*>(this)->lock_guard_(),
                        member);
  }
};

}  // namespace esphome::elements
