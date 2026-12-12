#include "component.h"

#include <algorithm>
#include <cstdint>
#include <new>
#include <utility>

#include "element.h"
#include "esphome/components/display/display.h"

#ifdef USE_WEBSERVER
#include "web_server.h"
#endif

namespace esphome::elements {

static const char* const ELEMENT_COMPONENT_TAG = "elements.component";

void ElementComponent::setup() {
  // If we have a display, setup automatic drawing. Otherwise users need to
  // manually call `Elements::draw(Display&)` with the desired display as
  // argument.
  if (display_ != nullptr) {
    display::display_writer_t writer = [this](display::Display& it) {
      auto guard = lock();
      if (power_state_ == PowerState::DISABLED) {
        it.clear();
      } else {
        draw_locked_(it, make_frame_context_(false));
      }
    };
    display_->show_page(new display::DisplayPage(writer));
  } else {
    ESP_LOGW(ELEMENT_COMPONENT_TAG,
             "No display setup, drawing needs to be manually called.");
  }

#ifdef USE_WEBSERVER
  web_handler_ = register_web_server_handler(this);
#endif

  auto guard = lock();
  setup_done_ = true;
  if (power_state_ == PowerState::DISABLED && background_updaters_.empty()) {
    this->disable_loop();
  }
}

void ElementComponent::set_enable_transition(TransitionType type) {
  auto guard = lock();
  enable_transition_ = type;
  if (!has_disable_transition_) {
    disable_transition_ = reverse_transition(type);
  }
}

void ElementComponent::set_disable_transition(TransitionType type) {
  auto guard = lock();
  has_disable_transition_ = true;
  disable_transition_ = type;
}

void ElementComponent::set_transition_duration(uint32_t duration_ms) {
  auto guard = lock();
  transition_duration_ms_ = duration_ms;
  if (transition_ != nullptr) {
    transition_->set_duration(duration_ms);
  }
}

void ElementComponent::set_transition_easing(TransitionEasing easing) {
  auto guard = lock();
  transition_easing_ = easing;
  if (transition_ != nullptr) {
    transition_->set_easing(easing);
  }
}

void ElementComponent::add_background_updater(
    std::function<void(uint32_t)> fn) {
  if (!fn) return;
  auto guard = lock();
  background_updaters_.push_back(std::move(fn));
  if (setup_done_) {
    this->enable_loop();
  }
}

void ElementComponent::finish_disable_locked_(uint32_t now) {
  power_state_ = PowerState::DISABLED;
  enabled_.store(false, std::memory_order_release);
  if (transition_ != nullptr) {
    transition_->cancel();
    transition_.reset();
  }
  if (root_ != nullptr) {
    root_->update_visibility(false);
  }
#ifdef USE_WEBSERVER
  if (web_handler_ != nullptr && display_ != nullptr) {
    web_handler_->push_black_frame(display_->get_width(),
                                   display_->get_height(), now);
  }
  capture_buf_.clear();
  capture_buf_.shrink_to_fit();
#else
  (void)now;
#endif
  if (setup_done_ && display_ != nullptr) {
    display_->clear();
  }
  surface_.reset();
  pool_.shrink();
  has_loop_time_ = false;
  has_draw_time_ = false;
  if (setup_done_ && background_updaters_.empty()) {
    this->disable_loop();
  }
}

void ElementComponent::set_enabled(bool enabled,
                                   std::optional<TransitionType> transition) {
  auto guard = lock();
  if (enabled) {
    if (power_state_ == PowerState::ENABLED) {
      return;
    }
    if (power_state_ == PowerState::ENABLING && !transition.has_value()) {
      return;
    }
    const TransitionType mode = transition.value_or(enable_transition_);
    const bool suppress =
        !setup_done_ || root_ == nullptr || mode == TransitionType::NONE;
    power_state_ = PowerState::ENABLING;
    enabled_.store(true, std::memory_order_release);
    if (setup_done_) {
      this->enable_loop();
    }
    if (suppress) {
      if (transition_ != nullptr) {
        transition_->cancel();
        transition_.reset();
      }
      power_state_ = PowerState::ENABLED;
      return;
    }
    if (!transition_) {
      transition_ =
          std::unique_ptr<TransitionRunner>(new (std::nothrow) TransitionRunner(
              enable_transition_, transition_duration_ms_, transition_easing_,
              true));
    } else {
      transition_->configure(enable_transition_, transition_duration_ms_,
                             transition_easing_, true);
    }
    if (transition_ != nullptr) {
      transition_->start(-1, false, mode);
    } else {
      power_state_ = PowerState::ENABLED;
    }
    return;
  }

  if (power_state_ == PowerState::DISABLED) {
    return;
  }
  const TransitionType mode = transition.value_or(disable_transition_);
  const bool immediate =
      !setup_done_ || root_ == nullptr || mode == TransitionType::NONE;
  if (power_state_ == PowerState::DISABLING && !immediate &&
      !transition.has_value()) {
    return;
  }
  enabled_.store(false, std::memory_order_release);
  if (immediate) {
    finish_disable_locked_(millis());
    return;
  }
  power_state_ = PowerState::DISABLING;
  if (!transition_) {
    transition_ =
        std::unique_ptr<TransitionRunner>(new (std::nothrow) TransitionRunner(
            disable_transition_, transition_duration_ms_, transition_easing_,
            true));
  } else {
    transition_->configure(disable_transition_, transition_duration_ms_,
                           transition_easing_, true);
  }
  if (transition_ != nullptr) {
    transition_->start(-1, false, mode);
  } else {
    finish_disable_locked_(millis());
  }
}

void ElementComponent::dump_config() {
  auto guard = lock();
  ESP_LOGCONFIG(ELEMENT_COMPONENT_TAG, "Elements Component");
  if (root_ == nullptr) return;
  root_->dump_config(0);
}

void ElementComponent::loop() {
  auto guard = lock();
  const uint32_t now = millis();
#ifdef USE_WEBSERVER
  if (web_handler_ != nullptr) {
    web_handler_->poll(now);
    if (!web_handler_->has_clients() && !capture_buf_.empty()) {
      capture_buf_.clear();
      capture_buf_.shrink_to_fit();
    }
  }
#endif
  for (const auto& updater : background_updaters_) {
    updater(now);
  }
  if (power_state_ == PowerState::DISABLED || root_ == nullptr) return;

  if (transition_ != nullptr) {
    const bool was_active = transition_->is_active();
    transition_->update(now);
    if (was_active && !transition_->is_active()) {
      if (power_state_ == PowerState::ENABLING) {
        power_state_ = PowerState::ENABLED;
        transition_.reset();
      } else if (power_state_ == PowerState::DISABLING) {
        finish_disable_locked_(now);
        return;
      }
    }
  }

  float dt = has_loop_time_
                 ? static_cast<float>(now - last_loop_time_) / 1000.0f
                 : 0.0f;
  dt = std::clamp(dt, 0.0f, 0.25f);
  last_loop_time_ = now;
  has_loop_time_ = true;

  FrameContext ctx{.frame_time = now, .dt = dt, .read_only = false};
  root_->update_visibility(true);
  if (power_state_ == PowerState::DISABLED) return;
  root_->update_state(ctx);
  if (power_state_ == PowerState::DISABLED) return;
  root_->update_visibility(true);
}

FrameContext ElementComponent::make_frame_context_(bool read_only) {
  if (read_only) {
    return FrameContext{
        .frame_time = has_draw_time_ ? last_draw_time_ : millis(),
        .dt = 0.0f,
        .read_only = true,
    };
  }
  const uint32_t now = millis();
  float dt = has_draw_time_
                 ? static_cast<float>(now - last_draw_time_) / 1000.0f
                 : 0.0f;
  dt = std::clamp(dt, 0.0f, 0.25f);
  last_draw_time_ = now;
  has_draw_time_ = true;
  return FrameContext{.frame_time = now, .dt = dt, .read_only = false};
}

void ElementComponent::draw(display::Display& display, bool read_only) {
  auto guard = lock();
  if (power_state_ == PowerState::DISABLED) return;
  draw_locked_(display, make_frame_context_(read_only));
}

void ElementComponent::draw(display::Display& display,
                            const FrameContext& ctx) {
  auto guard = lock();
  draw_locked_(display, ctx);
}

void ElementComponent::draw(Surface& target, bool read_only) {
  auto guard = lock();
  if (power_state_ == PowerState::DISABLED || !target.valid() ||
      root_ == nullptr) {
    return;
  }
  SurfacePool local_pool;
  SurfacePool& active_pool = read_only ? local_pool : pool_;
  draw_to_surface_locked_(target, active_pool, make_frame_context_(read_only));
}

void ElementComponent::draw(Surface& target, const FrameContext& ctx) {
  auto guard = lock();
  if (power_state_ == PowerState::DISABLED || !target.valid() ||
      root_ == nullptr) {
    return;
  }
  SurfacePool local_pool;
  SurfacePool& active_pool = ctx.read_only ? local_pool : pool_;
  draw_to_surface_locked_(target, active_pool, ctx);
}

void ElementComponent::draw_to_surface_locked_(Surface& target,
                                               SurfacePool& pool,
                                               const FrameContext& ctx) {
  if (power_state_ == PowerState::DISABLED || root_ == nullptr ||
      !target.valid()) {
    return;
  }
  if (!ctx.read_only && transition_ != nullptr) {
    const bool was_active = transition_->is_active();
    transition_->update(ctx.frame_time);
    if (was_active && !transition_->is_active()) {
      if (power_state_ == PowerState::ENABLING) {
        power_state_ = PowerState::ENABLED;
        transition_.reset();
      } else if (power_state_ == PowerState::DISABLING) {
        target.clear({0, 0, 0, 255});
        finish_disable_locked_(ctx.frame_time);
        return;
      }
    }
  }
  if (!ctx.read_only && !root_->is_visible()) {
    root_->update_visibility(true);
    if (power_state_ == PowerState::DISABLED) return;
    root_->update_state(ctx);
    if (power_state_ == PowerState::DISABLED) return;
    root_->update_visibility(true);
    if (power_state_ == PowerState::DISABLED) return;
  }
  target.clear({0, 0, 0, 255});
  Canvas canvas(target, &pool);
  const Rect<float> bounds{0.0f, 0.0f, static_cast<float>(target.width()),
                           static_cast<float>(target.height())};
  if (transition_ != nullptr && transition_->is_active() &&
      (power_state_ == PowerState::ENABLING ||
       power_state_ == PowerState::DISABLING)) {
    Element* from = power_state_ == PowerState::ENABLING ? nullptr : root_;
    Element* to = power_state_ == PowerState::ENABLING ? root_ : nullptr;
    transition_->draw(from, to, canvas, bounds, ctx);
    return;
  }
  root_->draw(canvas, bounds, ctx);
}

void ElementComponent::draw_locked_(display::Display& display,
                                    const FrameContext& ctx) {
  if (power_state_ == PowerState::DISABLED || root_ == nullptr) return;
  const int width = display.get_width();
  const int height = display.get_height();
  if (width <= 0 || height <= 0) return;

  const size_t pixels =
      static_cast<size_t>(width) * static_cast<size_t>(height);
  const Surface::Format fmt =
      pixels <= 4096u ? Surface::Format::RGB888 : Surface::Format::RGB565;

  Surface local_surface;
  SurfacePool local_pool;
  Surface* target = ctx.read_only ? &local_surface : &surface_;
  SurfacePool* active_pool = ctx.read_only ? &local_pool : &pool_;
  if (!target->resize(width, height, fmt)) return;

  draw_to_surface_locked_(*target, *active_pool, ctx);
  if (power_state_ == PowerState::DISABLED) {
    display.clear();
    return;
  }
  target->flush_to(display);

#ifdef USE_WEBSERVER
  if (!ctx.read_only && web_handler_ != nullptr &&
      web_handler_->wants_frame(ctx.frame_time)) {
    capture_buf_.resize(pixels);
    target->copy_rgb565_to(capture_buf_.data());
    web_handler_->publish_frame(capture_buf_.data(), width, height,
                                ctx.frame_time);
  }
#endif
}

}  // namespace esphome::elements
