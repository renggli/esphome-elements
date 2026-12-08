#include "component.h"

#include <algorithm>
#include <cstdint>
#ifdef USE_WEBSERVER
#include <cstring>
#endif

#include "display.h"
#include "element.h"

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
      it.clear();
      draw(it);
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
  if (!enabled_) {
    this->disable_loop();
  }
}

void ElementComponent::set_enabled(bool enabled) {
  auto guard = lock();
  if (enabled_ == enabled) return;
  enabled_ = enabled;
  if (!enabled_) {
    if (root_ != nullptr) {
      root_->update_visibility(false);
    }
#ifdef USE_WEBSERVER
    if (web_handler_ != nullptr && display_ != nullptr) {
      web_handler_->push_black_frame(display_->get_width(),
                                     display_->get_height(), millis());
    }
    capture_buf_.clear();
    capture_buf_.shrink_to_fit();
#endif
    has_loop_time_ = false;
    has_draw_time_ = false;
    if (setup_done_) {
      this->disable_loop();
    }
  } else {
    if (setup_done_) {
      this->enable_loop();
    }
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
  if (!enabled_ || root_ == nullptr) return;
  float dt = has_loop_time_
                 ? static_cast<float>(now - last_loop_time_) / 1000.0f
                 : 0.0f;
  dt = std::clamp(dt, 0.0f, 0.25f);
  last_loop_time_ = now;
  has_loop_time_ = true;

  FrameContext ctx{.frame_time = now, .dt = dt, .read_only = false};
  root_->update_visibility(true);
  if (!enabled_) return;
  root_->update_state(ctx);
  if (!enabled_) return;
  root_->update_visibility(true);
}

void ElementComponent::draw(display::Display& display, bool read_only) {
  auto guard = lock();
  if (!enabled_) return;
  if (read_only) {
    FrameContext ctx{
        .frame_time = has_draw_time_ ? last_draw_time_ : millis(),
        .dt = 0.0f,
        .read_only = true,
    };
    draw_locked_(display, ctx);
    return;
  }
  const uint32_t now = millis();
  float dt = has_draw_time_
                 ? static_cast<float>(now - last_draw_time_) / 1000.0f
                 : 0.0f;
  dt = std::clamp(dt, 0.0f, 0.25f);
  last_draw_time_ = now;
  has_draw_time_ = true;

  FrameContext ctx{.frame_time = now, .dt = dt, .read_only = false};
  draw_locked_(display, ctx);
}

void ElementComponent::draw(display::Display& display,
                            const FrameContext& ctx) {
  auto guard = lock();
  draw_locked_(display, ctx);
}

void ElementComponent::draw_locked_(display::Display& display,
                                    const FrameContext& ctx) {
  if (!enabled_ || root_ == nullptr) return;
  if (!ctx.read_only && !root_->is_visible()) {
    root_->update_visibility(true);
    if (!enabled_) return;
    root_->update_state(ctx);
    if (!enabled_) return;
    root_->update_visibility(true);
    if (!enabled_) return;
  }
  const int width = display.get_width();
  const int height = display.get_height();
  display::Rect bounds(0, 0, static_cast<int16_t>(width),
                       static_cast<int16_t>(height));
#ifdef USE_WEBSERVER
  if (!ctx.read_only && web_handler_ != nullptr && width > 0 && height > 0 &&
      web_handler_->wants_frame(ctx.frame_time)) {
    const size_t count =
        static_cast<size_t>(width) * static_cast<size_t>(height);
    capture_buf_.resize(count);
    std::memset(capture_buf_.data(), 0, count * sizeof(uint16_t));
    CaptureDisplay capture(display, capture_buf_.data(), width, height);
    root_->draw(capture, bounds, ctx);
    web_handler_->publish_frame(capture_buf_.data(), width, height,
                                ctx.frame_time);
    return;
  }
#endif
  root_->draw(display, bounds, ctx);
}

}  // namespace esphome::elements
