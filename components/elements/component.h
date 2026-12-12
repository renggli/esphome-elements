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
class ElementComponent : public Component {
 public:
  ElementComponent();
  void setup() override;
  void loop() override;
  void dump_config() override;

  /// Returns an RAII guard locking access to this component's element tree.
  ElementLockGuard lock() const { return ElementLockGuard(&lock_); }

  /// The target display component.
  void set_display(display::Display* display) { display_ = display; }
  display::Display* get_display() const { return display_; }

  /// Direct AddressableLight output configuration.
  void set_light(light::LightState* light_state);
  light::LightState* get_light() const { return light_state_; }
  void set_light_dimensions(int width, int height);
  void set_update_interval(uint32_t interval_ms);
  void set_pixel_mapper(std::function<int(int, int)> mapper);
  void set_dither_mode(DitherMode mode);
  DitherMode get_dither_mode() const {
    auto guard = lock();
    return dither_mode_;
  }
  void set_color_balance(float r, float g, float b);
  void set_linear_lut(const LinearLut* lut);
  const LinearLut* get_linear_lut() const {
    auto guard = lock();
    return lut_;
  }
  FloatBinding& brightness_binding() { return brightness_; }
  void set_brightness(float brightness);
  void set_brightness_fn(std::function<float()> fn);
  void set_brightness_curve(const CurvePoint* pts, size_t count);
  void set_brightness_smoothing(const SmoothingConfig& cfg);
  void set_brightness_scale(float scale);
  float get_brightness_scale() const {
    auto guard = lock();
    return brightness_scale_;
  }

  /// Active target dimensions (from either `display_` or direct `light:`).
  int get_width() const;
  int get_height() const;

  /// The root element to be displayed.
  void set_root(Element* root) { root_ = root; }
  Element* get_root() const { return root_; }

  /// Enable or disable updates and drawing for this component.
  void set_enabled(bool enabled,
                   std::optional<TransitionType> transition = std::nullopt);
  bool is_enabled() const { return enabled_.load(std::memory_order_acquire); }
  PowerState power_state() const {
    auto guard = lock();
    return power_state_;
  }

  /// Configure component-level enable/disable visual transitions.
  void set_enable_transition(TransitionType type);
  TransitionType get_enable_transition() const {
    auto guard = lock();
    return enable_transition_;
  }
  void set_disable_transition(TransitionType type);
  TransitionType get_disable_transition() const {
    auto guard = lock();
    return disable_transition_;
  }
  void set_transition_duration(uint32_t duration_ms);
  uint32_t get_transition_duration() const {
    auto guard = lock();
    return transition_duration_ms_;
  }
  void set_transition_easing(TransitionEasing easing);
  TransitionEasing get_transition_easing() const {
    auto guard = lock();
    return transition_easing_;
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
  FrameContext make_frame_context_(bool read_only);
  void finish_disable_locked_(uint32_t now);
  void clear_light_locked_();
  void flush_to_light_locked_(const Surface& src, float brightness);
  float effective_brightness_locked_(float dt);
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
  DitherMode dither_mode_ = DitherMode::NONE;
  uint8_t dither_phase_ = 0;
  float color_balance_[3] = {1.0f, 1.0f, 1.0f};
  const LinearLut* lut_ = &LinearLut::srgb_2_2();
  FloatBinding brightness_;
  float brightness_scale_ = 1.0f;
  Surface surface_;
  SurfacePool pool_;
  std::unique_ptr<TransitionRunner> transition_;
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
  mutable ElementMutex lock_;
#ifdef USE_WEBSERVER
  ElementComponentHandler* web_handler_ = nullptr;
  std::vector<uint16_t> capture_buf_;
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

}  // namespace esphome::elements
