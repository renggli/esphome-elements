#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "esphome/core/color.h"
#include "esphome/core/component.h"

namespace esphome::light {

class LightState;

class LightOutput {
 public:
  virtual ~LightOutput() = default;
};

class LightState : public Component {
 public:
  explicit LightState(LightOutput* output = nullptr) : output_(output) {}

  void set_output(LightOutput* output) { output_ = output; }
  LightOutput* get_output() const { return output_; }

 protected:
  LightOutput* output_{nullptr};
};

class AddressableLightState final : public LightState {
 public:
  using LightState::LightState;
};

class ESPColorView {
 public:
  ESPColorView(std::vector<Color>* raw_pixels, int32_t index)
      : raw_pixels_(raw_pixels), index_(index) {}

  Color get_raw() const {
    if (raw_pixels_ == nullptr || index_ < 0 ||
        static_cast<size_t>(index_) >= raw_pixels_->size()) {
      return Color::BLACK;
    }
    return (*raw_pixels_)[static_cast<size_t>(index_)];
  }

  void set_raw(Color raw_color) {
    if (raw_pixels_ == nullptr || index_ < 0 ||
        static_cast<size_t>(index_) >= raw_pixels_->size()) {
      return;
    }
    (*raw_pixels_)[static_cast<size_t>(index_)] = raw_color;
  }

 private:
  std::vector<Color>* raw_pixels_;
  int32_t index_;
};

class AddressableLight : public LightOutput, public Component {
 public:
  explicit AddressableLight(int32_t size = 0)
      : raw_pixels_(static_cast<size_t>(std::max<int32_t>(0, size)),
                    Color::BLACK) {}

  void resize(int32_t size) {
    raw_pixels_.assign(static_cast<size_t>(std::max<int32_t>(0, size)),
                       Color::BLACK);
  }

  virtual int32_t size() const {
    return static_cast<int32_t>(raw_pixels_.size());
  }

  ESPColorView operator[](int32_t index) {
    const int32_t idx = index < 0 ? size() + index : index;
    return ESPColorView(&raw_pixels_, idx);
  }

  ESPColorView get(int32_t index) { return (*this)[index]; }

  bool is_effect_active() const { return effect_active_; }
  void set_effect_active(bool effect_active) { effect_active_ = effect_active; }

  void schedule_show() { ++show_count_; }

  Color raw_pixel(int32_t index) const {
    if (index < 0 || static_cast<size_t>(index) >= raw_pixels_.size()) {
      return Color::BLACK;
    }
    return raw_pixels_[static_cast<size_t>(index)];
  }

  int show_count() const { return show_count_; }
  void reset_show_count() { show_count_ = 0; }

 protected:
  std::vector<Color> raw_pixels_;
  bool effect_active_{false};
  int show_count_{0};
};

}  // namespace esphome::light
