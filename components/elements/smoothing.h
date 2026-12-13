#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "fast_math.h"

namespace esphome::elements {

/// Temporal smoothing strategy for `FloatBinding` and animated properties.
enum class SmoothingMode : std::uint8_t {
  NONE,
  EXPONENTIAL,
  LINEAR,
  SPRING,
};

/// Configuration for `ValueSmoother`.
struct SmoothingConfig {
  SmoothingMode mode = SmoothingMode::NONE;
  float duration_s = 0.35f;
  bool snap_on_show = true;
};

/// Frame-rate-independent `float`-only value smoother supporting exponential
/// decay, linear slew, and critically damped spring dynamics.
class ValueSmoother {
 public:
  void configure(const SmoothingConfig& cfg) {
    cfg_ = cfg;
    if (!std::isfinite(cfg_.duration_s) || cfg_.duration_s < 0.0f) {
      cfg_.duration_s = 0.0f;
    }
  }

  const SmoothingConfig& config() const { return cfg_; }
  bool enabled() const {
    return cfg_.mode != SmoothingMode::NONE && cfg_.duration_s > 0.0f;
  }

  void set_range_span(float span) {
    span_ = (std::isfinite(span) && span > 0.0f) ? span : 1.0f;
  }

  void reset() {
    initialized_ = false;
    current_ = 0.0f;
    velocity_ = 0.0f;
  }

  void on_show(float seed = NAN) {
    if (cfg_.snap_on_show) {
      reset();
      return;
    }
    if (std::isfinite(seed)) {
      current_ = seed;
      velocity_ = 0.0f;
      initialized_ = true;
    } else {
      reset();
    }
  }

  /// Advances smoothing toward `target` over `dt` seconds.
  /// When `read_only` is true, returns the current smoothed value without
  /// mutating internal state.
  float update(float target, float dt, bool read_only) {
    if (!std::isfinite(target)) {
      if (!read_only) {
        reset();
      }
      return NAN;
    }

    if (read_only) {
      return initialized_ ? current_ : target;
    }

    if (!enabled() || !initialized_) {
      current_ = target;
      velocity_ = 0.0f;
      initialized_ = true;
      return current_;
    }

    if (!std::isfinite(dt) || !(dt > 0.0f)) {
      return current_;
    }

    const float eps = 1e-4f * std::max(1.0f, span_);
    switch (cfg_.mode) {
      case SmoothingMode::NONE:
        current_ = target;
        velocity_ = 0.0f;
        break;

      case SmoothingMode::EXPONENTIAL: {
        // Time constant tau = duration_s / 3 so ~95% settles within duration_s.
        const float tau = std::max(1e-4f, cfg_.duration_s * (1.0f / 3.0f));
        const float k = 1.0f - fast_exp_neg(dt / tau);
        current_ += (target - current_) * k;
        if (std::abs(target - current_) <= eps) {
          current_ = target;
        }
        velocity_ = 0.0f;
        break;
      }

      case SmoothingMode::LINEAR: {
        const float max_step = (span_ / cfg_.duration_s) * dt;
        const float diff = target - current_;
        if (std::abs(diff) <= max_step) {
          current_ = target;
        } else {
          current_ += (diff > 0.0f ? max_step : -max_step);
        }
        velocity_ = 0.0f;
        break;
      }

      case SmoothingMode::SPRING: {
        // Critically damped 2nd-order harmonic oscillator (zeta = 1),
        // settling within ~1.8% by `duration_s` (`omega = 4 / duration_s`).
        const float omega = 4.0f / std::max(1e-4f, cfg_.duration_s);
        const float x0 = current_ - target;
        const float v0 = velocity_;
        const float c1 = v0 + omega * x0;
        const float e = fast_exp_neg(omega * dt);
        if (e == 0.0f) {
          current_ = target;
          velocity_ = 0.0f;
        } else {
          const float x1 = (x0 + c1 * dt) * e;
          const float v1 = (v0 - c1 * omega * dt) * e;
          if (std::abs(x1) <= eps && std::abs(v1) <= eps * omega) {
            current_ = target;
            velocity_ = 0.0f;
          } else {
            current_ = target + x1;
            velocity_ = v1;
          }
        }
        break;
      }
    }
    return current_;
  }

  bool is_initialized() const { return initialized_; }
  float current() const { return current_; }

 private:
  SmoothingConfig cfg_{};
  float span_ = 1.0f;
  float current_ = 0.0f;
  float velocity_ = 0.0f;
  bool initialized_ = false;
};

}  // namespace esphome::elements
