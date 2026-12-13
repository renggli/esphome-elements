#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "binding.h"
#include "canvas.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "mutex.h"
#include "transition.h"

namespace esphome::light {
class AddressableLight;
class LightState;
}  // namespace esphome::light

namespace esphome::elements {

class Element;
struct FrameContext;
#ifdef USE_WEBSERVER
class ElementComponentHandler;
#endif

/// Dither mode applied in direct `AddressableLight` output mode.
enum class DitherMode : std::uint8_t { NONE, SPATIAL, TEMPORAL };

/// Lifecycle state for Component-level enable/disable transitions.
enum class PowerState : std::uint8_t { DISABLED, ENABLING, ENABLED, DISABLING };

/// The ESPHome component that displays elements.
class ElementComponent : public Component,
                         protected LockedAccessMixin<ElementComponent> {
  friend class LockedAccessMixin<ElementComponent>;

 public:
  ElementComponent();
  void setup() override;
  void loop() override;
  void dump_config() override;

  /// Returns an RAII guard locking access to this component's element tree.
  ElementLockGuard lock() const { return ElementLockGuard(&lock_); }

  /// The target display component.
  void set_display(display::Display* display) {
    set_locked_(display_, display);
  }
  display::Display* get_display() const { return get_locked_(display_); }

  /// Direct AddressableLight output configuration.
  void set_light(light::LightState* light_state);
  light::LightState* get_light() const { return get_locked_(light_state_); }
  void set_light_dimensions(int width, int height) {
    with_lock_([&] {
      light_width_ = std::max(0, width);
      light_height_ = std::max(0, height);
    });
  }
  void set_update_interval(uint32_t interval_ms) {
    set_locked_(update_interval_ms_, interval_ms);
  }
  /// Sentinel stored in `pixel_map_lut_` for unmapped display coordinates.
  static constexpr uint16_t kUnmappedPixel = 0xFFFFu;

  void set_pixel_mapper(std::function<int(int, int)> mapper) {
    with_lock_([&] {
      pixel_mapper_ = std::move(mapper);
      pixel_map_lut_ = nullptr;
      pixel_map_lut_size_ = 0;
    });
  }
  void set_pixel_map_lut(const uint16_t* lut, size_t count) {
    with_lock_([&] {
      pixel_map_lut_ = lut;
      pixel_map_lut_size_ = lut != nullptr ? count : 0;
      pixel_mapper_ = nullptr;
    });
  }
  void set_dither_mode(DitherMode mode) { set_locked_(dither_mode_, mode); }
  DitherMode get_dither_mode() const { return get_locked_(dither_mode_); }
  void set_color_balance(float r, float g, float b) {
    with_lock_([&] {
      color_balance_[0] = clamp_finite(r, 0.0f, 1.0f, 1.0f);
      color_balance_[1] = clamp_finite(g, 0.0f, 1.0f, 1.0f);
      color_balance_[2] = clamp_finite(b, 0.0f, 1.0f, 1.0f);
    });
  }
  void set_linear_lut(const LinearLut* lut) {
    set_locked_(lut_, lut != nullptr ? lut : &LinearLut::srgb_2_2());
  }
  const LinearLut* get_linear_lut() const { return get_locked_(lut_); }
  LockedRef<FloatBinding> brightness_binding() {
    return lock_ref_(brightness_);
  }
  void set_brightness(float brightness) {
    with_lock_([&] {
      brightness_.set_static(clamp_finite(brightness, 0.0f, 1.0f, 0.5f));
      brightness_.set_range_span(1.0f);
    });
  }
  LockedRef<FloatBinding> brightness_scale_binding() {
    return lock_ref_(brightness_scale_);
  }
  void set_brightness_scale(float scale) {
    with_lock_([&] {
      brightness_scale_.set_static(clamp_finite(scale, 0.0f, 1.0f, 0.0f));
      brightness_scale_.set_range_span(1.0f);
    });
  }
  float get_brightness_scale() const {
    return with_lock_([&] {
      const float s = brightness_scale_.current_smoothed();
      return std::isfinite(s) ? std::clamp(s, 0.0f, 1.0f) : 1.0f;
    });
  }

  /// Active target dimensions (from either `display_` or direct `light:`).
  int get_width() const;
  int get_height() const;

  /// The root element to be displayed.
  void set_root(Element* root) { set_locked_(root_, root); }
  Element* get_root() const { return get_locked_(root_); }

  /// Enable or disable updates and drawing for this component.
  void set_enabled(bool enabled,
                   std::optional<TransitionType> transition = std::nullopt);
  bool is_enabled() const { return enabled_.load(std::memory_order_acquire); }
  PowerState power_state() const { return get_locked_(power_state_); }

  /// Configure component-level enable/disable visual transitions.
  void set_enable_transition(TransitionType type) {
    with_lock_([&] {
      enable_transition_ = type;
      if (!has_disable_transition_) {
        disable_transition_ = reverse_transition(type);
      }
    });
  }
  TransitionType get_enable_transition() const {
    return get_locked_(enable_transition_);
  }
  void set_disable_transition(TransitionType type) {
    with_lock_([&] {
      has_disable_transition_ = true;
      disable_transition_ = type;
    });
  }
  TransitionType get_disable_transition() const {
    return get_locked_(disable_transition_);
  }
  void set_transition_duration(uint32_t duration_ms) {
    with_lock_([&] {
      transition_duration_ms_ = duration_ms;
      if (transition_ != nullptr) {
        transition_->set_duration(duration_ms);
      }
    });
  }
  uint32_t get_transition_duration() const {
    return get_locked_(transition_duration_ms_);
  }
  void set_transition_easing(TransitionEasing easing) {
    with_lock_([&] {
      transition_easing_ = easing;
      if (transition_ != nullptr) {
        transition_->set_easing(easing);
      }
    });
  }
  TransitionEasing get_transition_easing() const {
    return get_locked_(transition_easing_);
  }

  /// Registers a callback invoked every `loop()` with current `millis()`.
  void add_background_updater(std::function<void(uint32_t)> fn);

  /// Draws the element onto the provided display.
  void draw(display::Display& display, bool read_only = false);
  /// Draws the element onto the provided display using an explicit frame
  /// context.
  void draw(display::Display& display, const FrameContext& ctx);

  /// Draws the element directly into an offscreen Surface.
  void draw(Surface& target, bool read_only = false);
  /// Draws the element into an offscreen Surface using an explicit context.
  void draw(Surface& target, const FrameContext& ctx);

 protected:
  ElementLockGuard lock_guard_() const { return lock(); }
  FrameContext make_frame_context_(bool read_only);
  bool keep_loop_enabled_locked_() const;
  void finish_disable_locked_(uint32_t now);
  void clear_light_locked_();
  void flush_to_light_locked_(const Surface& src, float brightness);
  float effective_brightness_locked_(float dt, uint32_t now_ms);
  void draw_to_surface_locked_(Surface& target, SurfacePool& pool,
                               const FrameContext& ctx);
  void draw_locked_(display::Display& display, const FrameContext& ctx);

  Element* root_ = nullptr;
  display::Display* display_ = nullptr;
  light::LightState* light_state_ = nullptr;
  light::AddressableLight* light_ = nullptr;
  int light_width_ = 0;
  int light_height_ = 0;
  uint32_t update_interval_ms_ = 20;
  uint32_t last_light_draw_time_ = 0;
  bool has_light_draw_time_ = false;
  std::function<int(int, int)> pixel_mapper_;
  const uint16_t* pixel_map_lut_ = nullptr;
  size_t pixel_map_lut_size_ = 0;
  DitherMode dither_mode_ = DitherMode::NONE;
  uint8_t dither_phase_ = 0;
  float color_balance_[3] = {1.0f, 1.0f, 1.0f};
  const LinearLut* lut_ = &LinearLut::srgb_2_2();
  FloatBinding brightness_;
  FloatBinding brightness_scale_;
  Surface surface_;
  SurfacePool pool_;
  std::shared_ptr<TransitionRunner> transition_;
  TransitionType enable_transition_ = TransitionType::NONE;
  TransitionType disable_transition_ = TransitionType::NONE;
  bool has_disable_transition_ = false;
  uint32_t transition_duration_ms_ = 300;
  TransitionEasing transition_easing_ = TransitionEasing::EASE_IN_OUT;
  PowerState power_state_ = PowerState::ENABLED;
  std::atomic<bool> enabled_{true};
  std::vector<std::function<void(uint32_t)>> background_updaters_;
  bool setup_done_ = false;
  uint32_t last_loop_time_ = 0;
  bool has_loop_time_ = false;
  uint32_t last_draw_time_ = 0;
  bool has_draw_time_ = false;
  int draw_depth_ = 0;
  bool pending_disable_cleanup_ = false;
  uint32_t pending_disable_time_ = 0;
  mutable ElementMutex lock_;
#ifdef USE_WEBSERVER
  ElementComponentHandler* web_handler_ = nullptr;
  RAMBuffer<uint16_t> capture_buf_;
#endif
};

template <typename... Ts>
class ElementEnableAction : public Action<Ts...> {
 public:
  explicit ElementEnableAction(ElementComponent* component)
      : component_(component) {}
  TEMPLATABLE_VALUE(TransitionType, transition)
  void play(const Ts&... x) override {
    if (this->transition_.has_value()) {
      component_->set_enabled(true, this->transition_.value(x...));
    } else {
      component_->set_enabled(true);
    }
  }

 protected:
  ElementComponent* component_;
};

template <typename... Ts>
class ElementDisableAction : public Action<Ts...> {
 public:
  explicit ElementDisableAction(ElementComponent* component)
      : component_(component) {}
  TEMPLATABLE_VALUE(TransitionType, transition)
  void play(const Ts&... x) override {
    if (this->transition_.has_value()) {
      component_->set_enabled(false, this->transition_.value(x...));
    } else {
      component_->set_enabled(false);
    }
  }

 protected:
  ElementComponent* component_;
};

template <typename... Ts>
class ElementSetBrightnessScaleAction : public Action<Ts...> {
 public:
  explicit ElementSetBrightnessScaleAction(ElementComponent* component)
      : component_(component) {}
  TEMPLATABLE_VALUE(float, scale)
  void play(const Ts&... x) override {
    component_->set_brightness_scale(this->scale_.value(x...));
  }

 protected:
  ElementComponent* component_;
};

template <typename... Ts>
class ElementIsEnabledCondition : public Condition<Ts...> {
 public:
  explicit ElementIsEnabledCondition(ElementComponent* component)
      : component_(component) {}
  bool check(const Ts&... x) override { return component_->is_enabled(); }

 protected:
  ElementComponent* component_;
};

template <typename... Ts>
class ElementPowerStateCondition : public Condition<Ts...> {
 public:
  explicit ElementPowerStateCondition(ElementComponent* component)
      : component_(component) {}
  void set_state(PowerState state) { state_ = state; }
  bool check(const Ts&... x) override {
    return component_->power_state() == state_;
  }

 protected:
  ElementComponent* component_;
  PowerState state_{PowerState::ENABLED};
};

}  // namespace esphome::elements
