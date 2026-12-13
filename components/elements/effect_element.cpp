#include "effect_element.h"

#include <memory>
#include <numbers>

#include "fast_math.h"

namespace esphome::elements {

namespace {

class ScopedPooledSurface {
 public:
  ScopedPooledSurface(SurfacePool* pool, int w, int h) : pool_(pool) {
    if (pool_ != nullptr) {
      pool_surf_ = pool_->acquire(w, h);
    }
    if (pool_surf_ == nullptr) {
      owned_ = std::unique_ptr<Surface>(new (std::nothrow) Surface());
      if (owned_ && !owned_->resize(w, h, Surface::Format::RGBA8888_PREMUL)) {
        owned_.reset();
      }
      surface_ = owned_.get();
    } else {
      surface_ = pool_surf_;
    }
    if (surface_ != nullptr) {
      surface_->clear({0, 0, 0, 0});
    }
  }

  ~ScopedPooledSurface() {
    if (pool_ != nullptr && pool_surf_ != nullptr) {
      pool_->release(pool_surf_);
    }
  }

  Surface* get() const { return surface_; }

 private:
  SurfacePool* pool_ = nullptr;
  Surface* pool_surf_ = nullptr;
  std::unique_ptr<Surface> owned_;
  Surface* surface_ = nullptr;
};

}  // namespace

// ---------------------------------------------------------------------------
// EffectElement
// ---------------------------------------------------------------------------

bool EffectElement::can_complete() const {
  if (effect_ == EffectType::FADE_IN || effect_ == EffectType::FADE_OUT) {
    return true;
  }
  return DelegateElement::can_complete();
}

void EffectElement::on_show() {
  has_start_time_ = false;
  completed_ = false;
  DelegateElement::on_show();
}

void EffectElement::on_hide() {
  has_start_time_ = false;
  completed_ = false;
  DelegateElement::on_hide();
}

void EffectElement::update_state(const FrameContext& ctx) {
  DelegateElement::update_state(ctx);
  if (!this->visible_ || ctx.read_only) return;
  if (!has_start_time_) {
    start_time_ = ctx.frame_time;
    has_start_time_ = true;
  }
  if (effect_ == EffectType::PULSE || effect_ == EffectType::BLINK) {
    const uint32_t p = period_ms_ > 0 ? period_ms_ : 1u;
    const uint32_t dt = elapsed_ms(ctx.frame_time, start_time_);
    if (dt >= p) {
      start_time_ += (dt / p) * p;
    }
  }
  if ((effect_ == EffectType::FADE_IN || effect_ == EffectType::FADE_OUT) &&
      !completed_) {
    if (duration_ms_ == 0 ||
        elapsed_ms(ctx.frame_time, start_time_) >= duration_ms_) {
      completed_ = true;
      on_complete();
    }
  }
}

float EffectElement::compute_alpha_(uint32_t now) const {
  const uint32_t dt = has_start_time_ ? elapsed_ms(now, start_time_) : 0u;
  switch (effect_) {
    case EffectType::PULSE: {
      const uint32_t p = period_ms_ > 0 ? period_ms_ : 1u;
      const float phase = (static_cast<float>(dt % p) / static_cast<float>(p)) *
                          (2.0f * std::numbers::pi_v<float>);
      const float t = std::clamp(0.5f - 0.5f * fast_cos(phase), 0.0f, 1.0f);
      return std::clamp(min_alpha_ + (max_alpha_ - min_alpha_) * t, 0.0f, 1.0f);
    }
    case EffectType::BLINK: {
      const uint32_t p = period_ms_ > 0 ? period_ms_ : 1u;
      const float frac = static_cast<float>(dt % p) / static_cast<float>(p);
      return std::clamp(frac < duty_cycle_ ? max_alpha_ : min_alpha_, 0.0f,
                        1.0f);
    }
    case EffectType::FADE_IN:
    case EffectType::FADE_OUT: {
      if (completed_) {
        return std::clamp(
            effect_ == EffectType::FADE_IN ? max_alpha_ : min_alpha_, 0.0f,
            1.0f);
      }
      const float raw_t = duration_ms_ > 0
                              ? std::clamp(static_cast<float>(dt) /
                                               static_cast<float>(duration_ms_),
                                           0.0f, 1.0f)
                              : 1.0f;
      const float eased = std::clamp(apply_easing(easing_, raw_t), 0.0f, 1.0f);
      const float a0 = effect_ == EffectType::FADE_IN ? min_alpha_ : max_alpha_;
      const float a1 = effect_ == EffectType::FADE_IN ? max_alpha_ : min_alpha_;
      return std::clamp(a0 + (a1 - a0) * eased, 0.0f, 1.0f);
    }
  }
  return 1.0f;
}

void EffectElement::draw(Canvas& canvas, const Rect<float>& bounds,
                         const FrameContext& ctx) {
  if (element_ == nullptr || bounds.empty() || !canvas.is_visible(bounds)) {
    return;
  }
  if (!ctx.read_only && !has_start_time_) {
    start_time_ = ctx.frame_time;
    has_start_time_ = true;
  }
  const float alpha = compute_alpha_(ctx.frame_time);
  if (!(alpha > 0.0f)) return;
  if (alpha >= 1.0f) {
    element_->draw(canvas, bounds, ctx);
    return;
  }
  auto layer = canvas.push_layer(bounds, alpha, BlendMode::NORMAL);
  if (!layer.is_empty()) {
    element_->draw(canvas, bounds, ctx);
  }
}

// ---------------------------------------------------------------------------
// TransformElement
// ---------------------------------------------------------------------------

void TransformElement::on_show() {
  offset_x_.on_show(0.0f);
  offset_y_.on_show(0.0f);
  scale_x_.on_show(1.0f);
  scale_y_.on_show(1.0f);
  angle_.on_show(0.0f);
  has_last_frame_time_ = false;
  DelegateElement::on_show();
}

void TransformElement::on_hide() {
  has_last_frame_time_ = false;
  DelegateElement::on_hide();
}

void TransformElement::update_bindings_(float dt_s, uint32_t frame_time,
                                        bool read_only) {
  offset_x_.eval(dt_s, frame_time, read_only);
  offset_y_.eval(dt_s, frame_time, read_only);
  scale_x_.eval(dt_s, frame_time, read_only);
  if (!uniform_scale_) {
    scale_y_.eval(dt_s, frame_time, read_only);
  }
  angle_.eval(dt_s, frame_time, read_only);
}

void TransformElement::update_state(const FrameContext& ctx) {
  DelegateElement::update_state(ctx);
  if (ctx.read_only) return;
  const float dt_s =
      has_last_frame_time_
          ? static_cast<float>(elapsed_ms(ctx.frame_time, last_frame_time_)) *
                0.001f
          : 0.0f;
  last_frame_time_ = ctx.frame_time;
  has_last_frame_time_ = true;
  update_bindings_(dt_s, ctx.frame_time, false);
}

void TransformElement::draw(Canvas& canvas, const Rect<float>& bounds,
                            const FrameContext& ctx) {
  if (element_ == nullptr || canvas.is_empty() || bounds.empty() ||
      !std::isfinite(bounds.w) || !std::isfinite(bounds.h)) {
    return;
  }

  if (!ctx.read_only &&
      (!has_last_frame_time_ || last_frame_time_ != ctx.frame_time)) {
    const float dt_s =
        has_last_frame_time_
            ? static_cast<float>(elapsed_ms(ctx.frame_time, last_frame_time_)) *
                  0.001f
            : 0.0f;
    last_frame_time_ = ctx.frame_time;
    has_last_frame_time_ = true;
    update_bindings_(dt_s, ctx.frame_time, false);
  }
  const float ox =
      finite_or(offset_x_.current_smoothed_at(ctx.frame_time), 0.0f);
  const float oy =
      finite_or(offset_y_.current_smoothed_at(ctx.frame_time), 0.0f);
  const float sx =
      finite_or(scale_x_.current_smoothed_at(ctx.frame_time), 1.0f);
  const float sy =
      uniform_scale_
          ? sx
          : finite_or(scale_y_.current_smoothed_at(ctx.frame_time), 1.0f);
  const float angle_deg =
      finite_or(angle_.current_smoothed_at(ctx.frame_time), 0.0f);

  // Zero-allocation fast path when unscaled and unrotated.
  if (std::abs(sx - 1.0f) < 1e-4f && std::abs(sy - 1.0f) < 1e-4f &&
      std::abs(angle_deg) < 1e-4f) {
    auto xf = canvas.push_translate(ox, oy);
    element_->draw(canvas, bounds, ctx);
    return;
  }

  if (std::abs(sx) < 1e-4f || std::abs(sy) < 1e-4f) return;
  if (bounds.w > 16384.0f || bounds.h > 16384.0f) return;

  const int bw = static_cast<int>(std::ceil(bounds.w));
  const int bh = static_cast<int>(std::ceil(bounds.h));
  if (bw <= 0 || bh <= 0) return;

  ScopedPooledSurface pooled(canvas.pool(), bw, bh);
  if (pooled.get() == nullptr) return;

  Canvas child_canvas(*pooled.get(), canvas.pool(), canvas.lut());
  {
    auto xf = child_canvas.push_translate(-bounds.x, -bounds.y);
    element_->draw(child_canvas, bounds, ctx);
  }

  const Vec2 pivot_global = pivot_.get_float(bounds);
  const Vec2 pivot_local{pivot_global.x - bounds.x, pivot_global.y - bounds.y};
  const float angle_rad = angle_deg * (std::numbers::pi_v<float> / 180.0f);
  canvas.draw_surface_transformed(*pooled.get(), bounds, pivot_local,
                                  Vec2{ox, oy}, sx, sy, angle_rad, filter_);
}

}  // namespace esphome::elements
