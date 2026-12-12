#include "component.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <new>
#include <utility>

#include "element.h"
#include "esphome/components/display/display.h"

#ifdef USE_LIGHT
#include "esphome/components/light/addressable_light.h"
#endif

#ifdef USE_WEBSERVER
#include "web_server.h"
#endif

namespace esphome::elements {

static const char* const ELEMENT_COMPONENT_TAG = "elements.component";

ElementComponent::ElementComponent() {
  brightness_.set_static(0.5f);
  brightness_.set_range_span(1.0f);
}

int ElementComponent::get_width() const {
  return display_ != nullptr ? display_->get_width() : light_width_;
}

int ElementComponent::get_height() const {
  return display_ != nullptr ? display_->get_height() : light_height_;
}

void ElementComponent::set_light(light::LightState* light_state) {
  auto guard = lock();
  light_state_ = light_state;
#ifdef USE_LIGHT
  light_ =
      light_state_ != nullptr
          ? static_cast<light::AddressableLight*>(light_state_->get_output())
          : nullptr;
#else
  light_ = nullptr;
#endif
}

void ElementComponent::set_light_dimensions(int width, int height) {
  auto guard = lock();
  light_width_ = std::max(0, width);
  light_height_ = std::max(0, height);
}

void ElementComponent::set_update_interval(uint32_t interval_ms) {
  auto guard = lock();
  update_interval_ms_ = interval_ms;
}

void ElementComponent::set_pixel_mapper(std::function<int(int, int)> mapper) {
  auto guard = lock();
  pixel_mapper_ = std::move(mapper);
}

void ElementComponent::set_dither_mode(DitherMode mode) {
  auto guard = lock();
  dither_mode_ = mode;
}

void ElementComponent::set_color_balance(float r, float g, float b) {
  auto guard = lock();
  color_balance_[0] = std::isfinite(r) ? std::clamp(r, 0.0f, 1.0f) : 1.0f;
  color_balance_[1] = std::isfinite(g) ? std::clamp(g, 0.0f, 1.0f) : 1.0f;
  color_balance_[2] = std::isfinite(b) ? std::clamp(b, 0.0f, 1.0f) : 1.0f;
}

void ElementComponent::set_linear_lut(const LinearLut* lut) {
  auto guard = lock();
  lut_ = lut != nullptr ? lut : &LinearLut::srgb_2_2();
}

void ElementComponent::set_brightness(float brightness) {
  auto guard = lock();
  const float safe_b =
      std::isfinite(brightness) ? std::clamp(brightness, 0.0f, 1.0f) : 0.5f;
  brightness_.set_static(safe_b);
  brightness_.set_range_span(1.0f);
}

void ElementComponent::set_brightness_fn(std::function<float()> fn) {
  auto guard = lock();
  brightness_.set_fn(std::move(fn));
  brightness_.set_range_span(1.0f);
}

void ElementComponent::set_brightness_curve(const CurvePoint* pts,
                                            size_t count) {
  auto guard = lock();
  brightness_.set_curve(pts, count);
}

void ElementComponent::set_brightness_smoothing(const SmoothingConfig& cfg) {
  auto guard = lock();
  brightness_.set_smoothing(cfg);
  brightness_.set_range_span(1.0f);
}

void ElementComponent::set_brightness_scale(float scale) {
  auto guard = lock();
  brightness_scale_ =
      std::isfinite(scale) ? std::clamp(scale, 0.0f, 1.0f) : 0.0f;
}

void ElementComponent::setup() {
  // If we have a display, setup automatic drawing. Otherwise users with a
  // direct AddressableLight run via loop(), or manually call `draw(...)`.
#ifdef USE_LIGHT
  if (light_state_ != nullptr) {
    light_ = static_cast<light::AddressableLight*>(light_state_->get_output());
    if (light_ != nullptr) {
      light_->set_effect_active(true);
    }
  }
#endif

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
  } else if (light_state_ == nullptr) {
    ESP_LOGW(ELEMENT_COMPONENT_TAG,
             "No display or light setup, drawing needs to be manually called.");
  }

#ifdef USE_WEBSERVER
  web_handler_ = register_web_server_handler(this);
#endif

  auto guard = lock();
  setup_done_ = true;
  if (power_state_ == PowerState::DISABLED) {
    clear_light_locked_();
    if (background_updaters_.empty()) {
      this->disable_loop();
    }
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

void ElementComponent::clear_light_locked_() {
#ifdef USE_LIGHT
  if (light_ == nullptr) return;
  const int total = light_->size();
  bool dirty = false;
  for (int idx = 0; idx < total; ++idx) {
    auto view = (*light_)[idx];
    if (view.get_raw() != Color::BLACK) {
      view.set_raw(Color::BLACK);
      dirty = true;
    }
  }
  if (dirty) {
    light_->schedule_show();
  }
#endif
}

float ElementComponent::effective_brightness_locked_(float dt) {
  const float b = brightness_.eval(dt, false);
  const float safe_b = std::isfinite(b) ? std::clamp(b, 0.0f, 1.0f) : 0.5f;
  return std::clamp(safe_b * brightness_scale_, 0.0f, 1.0f);
}

void ElementComponent::flush_to_light_locked_(const Surface& src,
                                              float brightness) {
#ifdef USE_LIGHT
  if (light_ == nullptr || light_width_ <= 0 || light_height_ <= 0) return;
  const float safe_b =
      std::isfinite(brightness) ? std::clamp(brightness, 0.0f, 1.0f) : 0.0f;
  if (safe_b <= 0.0f || !src.valid() ||
      src.format() != Surface::Format::RGB888) {
    clear_light_locked_();
    return;
  }

  static constexpr uint8_t kBayer4x4[4][4] = {
      {0, 8, 2, 10},
      {12, 4, 14, 6},
      {3, 11, 1, 9},
      {15, 7, 13, 5},
  };
  // Phase order (0, 128, 64, 192) ensures 50% fractional values alternate
  // ON/OFF on every frame (25 Hz at 50 FPS) instead of two-on/two-off (12.5
  // Hz).
  static constexpr uint8_t kTemporal4[4] = {0u, 128u, 64u, 192u};

  const LinearLut* lut = lut_ != nullptr ? lut_ : &LinearLut::srgb_2_2();
  // Map perceptual brightness through the active gamma LUT so `brightness: 0.5`
  // matches ESPHome's perceptual `color_correct: 50%` (`(value * b)^gamma`)
  // and Home Assistant brightness sliders dim evenly.
  const float b_idx = safe_b * 255.0f;
  const int i0 = std::clamp(static_cast<int>(b_idx), 0, 255);
  const int i1 = std::min(i0 + 1, 255);
  const float t = b_idx - static_cast<float>(i0);
  const float lin_b = (static_cast<float>(lut->to_linear[i0]) * (1.0f - t) +
                       static_cast<float>(lut->to_linear[i1]) * t) /
                      65535.0f;

  uint32_t gain_q16[3];
  for (int c = 0; c < 3; ++c) {
    const float bal = std::clamp(color_balance_[c], 0.0f, 1.0f);
    gain_q16[c] = static_cast<uint32_t>(std::lround(lin_b * bal * 65536.0f));
  }
  const int w = std::min(light_width_, src.width());
  const int h = std::min(light_height_, src.height());
  const int total = light_->size();
  const DitherMode mode = dither_mode_;
  const uint8_t phase_offset =
      (mode == DitherMode::TEMPORAL) ? kTemporal4[dither_phase_ & 3u] : 0u;

  auto quantize = [lut, &gain_q16, mode](uint8_t srgb, int c,
                                         uint8_t spatial_thr,
                                         uint8_t temporal_thr) -> uint8_t {
    const uint32_t lin = lut->to_linear[srgb];
    if (lin == 0u || gain_q16[c] == 0u) return 0u;
    const uint32_t scaled = (lin * gain_q16[c]) >> 16;
    const uint32_t q8 = (scaled * 255u + 128u) >> 8;
    if (mode == DitherMode::NONE) {
      return static_cast<uint8_t>(std::min<uint32_t>(255u, (q8 + 128u) >> 8));
    }
    const uint32_t integer = q8 >> 8;
    const uint32_t frac = q8 & 0xFFu;
    // Keep 0 <-> 1 dark-pixel transitions strictly spatial so dim LEDs do not
    // strobe 0 <-> 1 in temporal mode.
    const uint8_t thr = (mode == DitherMode::SPATIAL || integer == 0u)
                            ? spatial_thr
                            : temporal_thr;
    return static_cast<uint8_t>(
        std::min<uint32_t>(255u, integer + (frac > thr ? 1u : 0u)));
  };

  bool dirty = false;
  for (int y = 0; y < h; ++y) {
    const uint8_t* row = src.row_ptr(y);
    const uint8_t* bayer_row = kBayer4x4[y & 3];
    for (int x = 0; x < w; ++x) {
      const int idx =
          pixel_mapper_ ? pixel_mapper_(x, y) : (y * light_width_ + x);
      if (idx < 0 || idx >= total) continue;
      const uint8_t spatial_thr =
          static_cast<uint8_t>(bayer_row[x & 3] * 16u + 8u);
      const uint8_t temporal_thr =
          static_cast<uint8_t>(spatial_thr + phase_offset);
      const uint8_t sr = row[x * 3 + 0];
      const uint8_t sg = row[x * 3 + 1];
      const uint8_t sb = row[x * 3 + 2];
      const Color raw(quantize(sr, 0, spatial_thr, temporal_thr),
                      quantize(sg, 1, spatial_thr, temporal_thr),
                      quantize(sb, 2, spatial_thr, temporal_thr), 0);
      auto view = (*light_)[idx];
      if (view.get_raw() != raw) {
        view.set_raw(raw);
        dirty = true;
      }
    }
  }
  if (mode == DitherMode::TEMPORAL) {
    dither_phase_ = static_cast<uint8_t>((dither_phase_ + 1u) & 3u);
  }
  if (dirty) {
    light_->schedule_show();
  }
#else
  (void)src;
  (void)brightness;
#endif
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
  const int w = get_width();
  const int h = get_height();
  if (web_handler_ != nullptr && w > 0 && h > 0) {
    web_handler_->push_black_frame(w, h, now);
  }
  capture_buf_.clear();
  capture_buf_.shrink_to_fit();
#else
  (void)now;
#endif
  if (setup_done_) {
    clear_light_locked_();
    if (display_ != nullptr) {
      display_->clear();
    }
  }
  surface_.reset();
  pool_.shrink();
  has_loop_time_ = false;
  has_draw_time_ = false;
  has_light_draw_time_ = false;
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
    if (power_state_ == PowerState::DISABLED) {
      has_light_draw_time_ = false;
      brightness_.on_show();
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
  if (power_state_ == PowerState::DISABLED) return;

#ifdef USE_LIGHT
  if (display_ == nullptr && light_ != nullptr && light_width_ > 0 &&
      light_height_ > 0 &&
      (!has_light_draw_time_ ||
       (now - last_light_draw_time_) >= update_interval_ms_)) {
    last_light_draw_time_ = now;
    has_light_draw_time_ = true;
    const FrameContext draw_ctx = make_frame_context_(false);
    if (surface_.resize(light_width_, light_height_, Surface::Format::RGB888)) {
      draw_to_surface_locked_(surface_, pool_, draw_ctx);
      if (power_state_ == PowerState::DISABLED) return;
      const float eff_bright = effective_brightness_locked_(draw_ctx.dt);
      flush_to_light_locked_(surface_, eff_bright);
#ifdef USE_WEBSERVER
      if (web_handler_ != nullptr && web_handler_->wants_frame(now)) {
        const size_t pixels = static_cast<size_t>(light_width_) *
                              static_cast<size_t>(light_height_);
        capture_buf_.resize(pixels);
        surface_.copy_rgb565_to(capture_buf_.data());
        web_handler_->publish_frame(capture_buf_.data(), light_width_,
                                    light_height_, now);
      }
#endif
    }
  }
#endif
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
  Canvas canvas(target, &pool, lut_);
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
