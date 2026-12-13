#pragma once

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "esphome/core/log.h"

#ifndef PROGMEM
#define PROGMEM
#endif

#ifndef HOT
#define HOT
#endif

#ifndef progmem_read_byte
#define progmem_read_byte(addr) (*(addr))
#endif

namespace esphome {
namespace test {
extern uint32_t g_mock_random_state;
extern std::deque<uint32_t> g_mock_random_queue;
extern int g_mock_ram_alloc_fail_after;
}  // namespace test

template <typename T>
class LazyCallbackManager;

template <typename... Args>
class LazyCallbackManager<void(Args...)> {
 public:
  void add(std::function<void(Args...)>&& cb) {
    callbacks_.push_back(std::move(cb));
  }
  void call(Args... args) const {
    for (const auto& cb : callbacks_) {
      cb(args...);
    }
  }

 private:
  std::vector<std::function<void(Args...)>> callbacks_;
};

template <typename T>
class RAMAllocator {
 public:
  T* allocate(size_t size) {
    if (size == 0) return nullptr;
    if (test::g_mock_ram_alloc_fail_after == 0) return nullptr;
    if (test::g_mock_ram_alloc_fail_after > 0) {
      test::g_mock_ram_alloc_fail_after--;
    }
    if (size > std::numeric_limits<size_t>::max() / sizeof(T)) return nullptr;
    void* ptr = std::malloc(size * sizeof(T));
    if (ptr != nullptr) {
      std::memset(ptr, 0xCD, size * sizeof(T));
    }
    return static_cast<T*>(ptr);
  }
  void deallocate(T* ptr, size_t /*size*/) { std::free(ptr); }
};

inline uint32_t random_uint32() {
  if (!test::g_mock_random_queue.empty()) {
    uint32_t val = test::g_mock_random_queue.front();
    test::g_mock_random_queue.pop_front();
    return val;
  }
  uint32_t x = test::g_mock_random_state;
  if (x == 0) x = 1;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  test::g_mock_random_state = x;
  return x;
}

template <typename T>
std::optional<T> parse_number(const char* str) {
  if (str == nullptr || *str == '\0') return std::nullopt;
  char* end = nullptr;
  errno = 0;
  if constexpr (std::is_unsigned_v<T>) {
    if (*str == '-') return std::nullopt;
    unsigned long long val = std::strtoull(str, &end, 10);
    if (end == str || *end != '\0' || errno == ERANGE) return std::nullopt;
    if (val > static_cast<unsigned long long>(std::numeric_limits<T>::max())) {
      return std::nullopt;
    }
    return static_cast<T>(val);
  } else {
    long long val = std::strtoll(str, &end, 10);
    if (end == str || *end != '\0' || errno == ERANGE) return std::nullopt;
    if (val < static_cast<long long>(std::numeric_limits<T>::min()) ||
        val > static_cast<long long>(std::numeric_limits<T>::max())) {
      return std::nullopt;
    }
    return static_cast<T>(val);
  }
}

inline void hsv_to_rgb(int hue, float saturation, float value, float& red,
                       float& green, float& blue) {
  float chroma = value * saturation;
  float hue_prime = std::fmod(hue / 60.0f, 6.0f);
  float intermediate =
      chroma * (1.0f - std::fabs(std::fmod(hue_prime, 2.0f) - 1.0f));
  float delta = value - chroma;
  if (0 <= hue_prime && hue_prime < 1) {
    red = chroma;
    green = intermediate;
    blue = 0;
  } else if (1 <= hue_prime && hue_prime < 2) {
    red = intermediate;
    green = chroma;
    blue = 0;
  } else if (2 <= hue_prime && hue_prime < 3) {
    red = 0;
    green = chroma;
    blue = intermediate;
  } else if (3 <= hue_prime && hue_prime < 4) {
    red = 0;
    green = intermediate;
    blue = chroma;
  } else if (4 <= hue_prime && hue_prime < 5) {
    red = intermediate;
    green = 0;
    blue = chroma;
  } else if (5 <= hue_prime && hue_prime < 6) {
    red = chroma;
    green = 0;
    blue = intermediate;
  } else {
    red = green = blue = 0;
  }
  red += delta;
  green += delta;
  blue += delta;
}

}  // namespace esphome
