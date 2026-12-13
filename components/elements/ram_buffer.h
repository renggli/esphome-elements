#pragma once

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

#include "esphome/core/helpers.h"

namespace esphome::elements {

/// Capacity-retaining buffer backed by ESPHome's `RAMAllocator<T>` so large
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
      : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
  }

  RAMBuffer& operator=(RAMBuffer&& other) noexcept {
    if (this != &other) {
      reset();
      data_ = other.data_;
      size_ = other.size_;
      capacity_ = other.capacity_;
      other.data_ = nullptr;
      other.size_ = 0;
      other.capacity_ = 0;
    }
    return *this;
  }

  /// Ensures storage for at least `count` elements, reusing existing capacity
  /// when sufficient and returning false on allocation failure.
  bool resize(size_t count) {
    if (count == 0) {
      size_ = 0;
      return true;
    }
    if (count > std::numeric_limits<size_t>::max() / sizeof(T)) {
      return false;
    }
    if (count <= capacity_ && data_ != nullptr) {
      size_ = count;
      return true;
    }
    reset();
    data_ = allocator_.allocate(count);
    if (data_ == nullptr) return false;
    size_ = count;
    capacity_ = count;
    return true;
  }

  bool assign(size_t count, const T& value) {
    if (!resize(count)) return false;
    fill(value);
    return true;
  }

  void reset() {
    if (data_ != nullptr) {
      allocator_.deallocate(data_, capacity_);
      data_ = nullptr;
      size_ = 0;
      capacity_ = 0;
    }
  }

  void swap(RAMBuffer& other) noexcept {
    std::swap(data_, other.data_);
    std::swap(size_, other.size_);
    std::swap(capacity_, other.capacity_);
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
  size_t capacity() const { return capacity_; }
  bool empty() const { return size_ == 0; }
  T& operator[](size_t i) { return data_[i]; }
  const T& operator[](size_t i) const { return data_[i]; }

 protected:
  RAMAllocator<T> allocator_;
  T* data_ = nullptr;
  size_t size_ = 0;
  size_t capacity_ = 0;
};

}  // namespace esphome::elements
