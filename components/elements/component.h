#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "canvas.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "mutex.h"
#include "transition.h"

namespace esphome::elements {

class Element;
struct FrameContext;
#ifdef USE_WEBSERVER
class ElementComponentHandler;
#endif

/// Lifecycle state for Component-level enable/disable transitions.
enum class PowerState : std::uint8_t { DISABLED, ENABLING, ENABLED, DISABLING };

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
  void draw_to_surface_locked_(Surface& target, SurfacePool& pool,
                               const FrameContext& ctx);
  void draw_locked_(display::Display& display, const FrameContext& ctx);

  Element* root_ = nullptr;
  display::Display* display_ = nullptr;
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
