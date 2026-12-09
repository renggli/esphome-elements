#include "component.h"

#include <algorithm>
#include <cstdint>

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
      if (!enabled_.load(std::memory_order_acquire)) {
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
  if (!enabled_.load(std::memory_order_acquire)) {
    this->disable_loop();
  }
}

void ElementComponent::set_enabled(bool enabled) {
  auto guard = lock();
  if (enabled_.load(std::memory_order_relaxed) == enabled) return;
  enabled_.store(enabled, std::memory_order_release);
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
    surface_.reset();
    pool_.shrink();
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
  if (!enabled_) return;
  draw_locked_(display, make_frame_context_(read_only));
}

void ElementComponent::draw(display::Display& display,
                            const FrameContext& ctx) {
  auto guard = lock();
  draw_locked_(display, ctx);
}

void ElementComponent::draw(Surface& target, bool read_only) {
  auto guard = lock();
  if (!enabled_ || !target.valid() || root_ == nullptr) return;
  SurfacePool local_pool;
  SurfacePool& active_pool = read_only ? local_pool : pool_;
  draw_to_surface_locked_(target, active_pool, make_frame_context_(read_only));
}

void ElementComponent::draw(Surface& target, const FrameContext& ctx) {
  auto guard = lock();
  if (!enabled_ || !target.valid() || root_ == nullptr) return;
  SurfacePool local_pool;
  SurfacePool& active_pool = ctx.read_only ? local_pool : pool_;
  draw_to_surface_locked_(target, active_pool, ctx);
}

void ElementComponent::draw_to_surface_locked_(Surface& target,
                                               SurfacePool& pool,
                                               const FrameContext& ctx) {
  if (!enabled_ || root_ == nullptr || !target.valid()) return;
  if (!ctx.read_only && !root_->is_visible()) {
    root_->update_visibility(true);
    if (!enabled_) return;
    root_->update_state(ctx);
    if (!enabled_) return;
    root_->update_visibility(true);
    if (!enabled_) return;
  }
  target.clear({0, 0, 0, 255});
  Canvas canvas(target, &pool);
  root_->draw(canvas,
              Rect<float>{0.0f, 0.0f, static_cast<float>(target.width()),
                          static_cast<float>(target.height())},
              ctx);
}

void ElementComponent::draw_locked_(display::Display& display,
                                    const FrameContext& ctx) {
  if (!enabled_ || root_ == nullptr) return;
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
  if (!enabled_) return;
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
