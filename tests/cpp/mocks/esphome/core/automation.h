#pragma once

#include <functional>
#include <optional>
#include <utility>

namespace esphome {

template <typename... Ts>
class Trigger {
 public:
  virtual ~Trigger() = default;
  void trigger(const Ts&... args) {
    trigger_count++;
    if (on_trigger) on_trigger(args...);
  }

  int trigger_count = 0;
  std::function<void(const Ts&...)> on_trigger;
};

template <typename... Ts>
class Action {
 public:
  virtual ~Action() = default;
  virtual void play(const Ts&... args) = 0;
};

template <typename... Ts>
class Condition {
 public:
  virtual ~Condition() = default;
  virtual bool check(const Ts&... args) = 0;
};

template <typename T, typename... Ts>
class TemplatableValue {
 public:
  TemplatableValue() = default;
  TemplatableValue(T val) : value_(std::move(val)) {}
  TemplatableValue(std::function<T(Ts...)> fn) : fn_(std::move(fn)) {}

  void operator=(T val) {
    value_ = std::move(val);
    fn_ = nullptr;
  }
  void operator=(std::function<T(Ts...)> fn) {
    fn_ = std::move(fn);
    value_.reset();
  }

  bool has_value() const {
    return value_.has_value() || static_cast<bool>(fn_);
  }

  T value(Ts... x) const {
    if (fn_) return fn_(x...);
    return *value_;
  }

 private:
  std::optional<T> value_;
  std::function<T(Ts...)> fn_;
};

#define TEMPLATABLE_VALUE(type, name)    \
 protected:                              \
  TemplatableValue<type, Ts...> name##_; \
                                         \
 public:                                 \
  template <typename V>                  \
  void set_##name(V name) {              \
    this->name##_ = std::move(name);     \
  }

}  // namespace esphome
