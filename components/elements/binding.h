#pragma once

#include <sys/time.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <numbers>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "color.h"
#include "mutex.h"
#include "smoothing.h"

namespace esphome::elements {

/// Piecewise-linear curve knot `(x, y)` stored in Flash.
struct CurvePoint {
  float x = 0.0f;
  float y = 0.0f;
};

/// Evaluates a piecewise-linear curve sorted by `x`, clamping outside range.
inline float eval_curve(const CurvePoint* pts, size_t count, float x) {
  if (!std::isfinite(x)) return NAN;
  if (pts == nullptr || count == 0) return x;
  if (count == 1 || x <= pts[0].x) return pts[0].y;
  if (x >= pts[count - 1].x) return pts[count - 1].y;
  for (size_t i = 1; i < count; ++i) {
    if (x <= pts[i].x) {
      const float dx = pts[i].x - pts[i - 1].x;
      if (!(dx > 0.0f)) return pts[i].y;
      const float t = (x - pts[i - 1].x) / dx;
      return pts[i - 1].y + (pts[i].y - pts[i - 1].y) * t;
    }
  }
  return pts[count - 1].y;
}

/// Periodic waveform kind for `FloatBinding` wave sources.
enum class WaveType : std::uint8_t {
  SINE,
  COSINE,
  TRIANGLE,
  RAMP,
  SQUARE,
};

/// Configuration for a periodic `FloatBinding` wave generator.
struct WaveConfig {
  WaveType type = WaveType::SINE;
  float min = 0.0f;
  float max = 1.0f;
  uint32_t period_ms = 1000;
  float phase = 0.0f;
  float duty_cycle = 0.5f;
  bool reset_on_show = false;
};

/// Evaluates a periodic `WaveConfig` at timestamp `now_ms`.
inline float eval_wave(const WaveConfig& cfg, uint32_t now_ms,
                       uint32_t start_ms = 0, bool has_start = false) {
  const uint32_t period = std::max<uint32_t>(1u, cfg.period_ms);
  uint32_t dt = 0;
  if (has_start) {
    const int32_t delta = static_cast<int32_t>(now_ms - start_ms);
    dt = delta > 0 ? static_cast<uint32_t>(delta) : 0u;
  } else if (!cfg.reset_on_show) {
    dt = now_ms;
  }
  const float base =
      static_cast<float>(dt % period) / static_cast<float>(period);
  const float phase_offset = std::isfinite(cfg.phase) ? cfg.phase : 0.0f;
  float u = std::fmod(base + phase_offset, 1.0f);
  if (u < 0.0f) u += 1.0f;
  if (u >= 1.0f) u = 0.0f;

  float w = 0.0f;
  switch (cfg.type) {
    case WaveType::SINE:
      w = 0.5f + 0.5f * std::sin(u * (2.0f * std::numbers::pi_v<float>));
      break;
    case WaveType::COSINE:
      w = 0.5f + 0.5f * std::cos(u * (2.0f * std::numbers::pi_v<float>));
      break;
    case WaveType::TRIANGLE:
      w = u < 0.5f ? (2.0f * u) : (2.0f * (1.0f - u));
      break;
    case WaveType::RAMP:
      w = u;
      break;
    case WaveType::SQUARE: {
      const float duty = std::isfinite(cfg.duty_cycle)
                             ? std::clamp(cfg.duty_cycle, 0.0f, 1.0f)
                             : 0.5f;
      w = u < duty ? 1.0f : 0.0f;
      break;
    }
  }
  const float lo = std::isfinite(cfg.min) ? cfg.min : 0.0f;
  const float hi = std::isfinite(cfg.max) ? cfg.max : 1.0f;
  return lo + (hi - lo) * w;
}

/// Reusable numeric value source with optional periodic wave, piecewise-linear
/// curve, and temporal smoothing.
class FloatBinding {
 public:
  void set_static(float value) {
    value_ = value;
    fn_ = nullptr;
    has_wave_ = false;
    has_wave_start_ = false;
    smoother_.reset();
  }

  void set_fn(std::function<float()> fn) {
    fn_ = std::move(fn);
    has_wave_ = false;
    has_wave_start_ = false;
    smoother_.reset();
  }

  void set_wave(const WaveConfig& cfg) {
    wave_ = cfg;
    if (wave_.period_ms == 0) wave_.period_ms = 1;
    fn_ = nullptr;
    has_wave_ = true;
    has_wave_start_ = false;
    smoother_.reset();
  }

  void set_curve(const CurvePoint* pts, size_t count) {
    curve_ = pts;
    curve_count_ = count;
  }

  void set_smoothing(const SmoothingConfig& cfg) { smoother_.configure(cfg); }

  void set_range_span(float span) { smoother_.set_range_span(span); }

  void on_show(float seed = NAN) {
    if (has_wave_ && wave_.reset_on_show) {
      has_wave_start_ = false;
    }
    smoother_.on_show(seed);
  }

  /// Anchors and rolls forward wave timing so multi-week uptimes never wrap
  /// or jump across 32-bit `millis()` rollover. Must not be called in
  /// `read_only` draws.
  void advance_wave(uint32_t now_ms) {
    if (!has_wave_) return;
    const uint32_t period = std::max<uint32_t>(1u, wave_.period_ms);
    if (!has_wave_start_) {
      wave_start_ms_ =
          wave_.reset_on_show ? now_ms : (now_ms - (now_ms % period));
      has_wave_start_ = true;
      return;
    }
    const int32_t delta = static_cast<int32_t>(now_ms - wave_start_ms_);
    if (delta > 0 && static_cast<uint32_t>(delta) >= period) {
      wave_start_ms_ += (static_cast<uint32_t>(delta) / period) * period;
    }
  }

  void reset_smoothing() { smoother_.reset(); }

  bool is_dynamic() const { return static_cast<bool>(fn_) || has_wave_; }
  bool has_wave() const { return has_wave_; }
  bool has_smoothing() const { return smoother_.enabled(); }

  float eval_raw_at(uint32_t now_ms) const {
    float v;
    if (has_wave_) {
      v = eval_wave(wave_, now_ms, wave_start_ms_, has_wave_start_);
    } else if (fn_) {
      v = fn_();
    } else {
      v = value_;
    }
    if (curve_ != nullptr && curve_count_ > 0) {
      return eval_curve(curve_, curve_count_, v);
    }
    return v;
  }

  float eval_raw() const { return eval_raw_at(has_wave_ ? millis() : 0u); }

  float eval(float dt, uint32_t now_ms, bool read_only) {
    if (!read_only) {
      advance_wave(now_ms);
    }
    return smoother_.update(eval_raw_at(now_ms), dt, read_only);
  }

  float eval(float dt, bool read_only) {
    return eval(dt, has_wave_ ? millis() : 0u, read_only);
  }

  float current_smoothed_at(uint32_t now_ms) const {
    return smoother_.is_initialized() ? smoother_.current()
                                      : eval_raw_at(now_ms);
  }

  float current_smoothed() const {
    return current_smoothed_at(has_wave_ ? millis() : 0u);
  }

 private:
  float value_ = 0.0f;
  std::function<float()> fn_;
  WaveConfig wave_{};
  uint32_t wave_start_ms_ = 0;
  bool has_wave_ = false;
  bool has_wave_start_ = false;
  const CurvePoint* curve_ = nullptr;
  size_t curve_count_ = 0;
  ValueSmoother smoother_{};
};

/// Reusable text value source (static string or dynamic provider).
class TextBinding {
 public:
  void set_static(std::string text) {
    text_ = std::move(text);
    fn_ = nullptr;
  }

  void set_fn(std::function<std::string()> fn) {
    fn_ = std::move(fn);
    std::string().swap(text_);
  }

  bool is_dynamic() const { return static_cast<bool>(fn_); }

  std::string eval() const { return fn_ ? fn_() : text_; }

  const std::string& static_text() const { return text_; }

 private:
  std::string text_;
  std::function<std::string()> fn_;
};

/// Threshold stop for a stepped `ColorMap`.
struct ColorMapStop {
  float value = 0.0f;
  Color color = Color(255, 255, 255, 0);
};

/// Key/value entry for a string-matched `ColorMap`.
struct ColorMapCase {
  const char* key = "";
  Color color = Color(255, 255, 255, 0);
};

/// Flash-backed mapping from numeric values or string keys to `Color`.
class ColorMap {
 public:
  enum class Mode : std::uint8_t {
    STEPPED,
    INTERPOLATE,
    CASES,
  };

  constexpr ColorMap(const ColorMapStop* stops, size_t count)
      : mode_(Mode::STEPPED), stops_(stops), count_(count) {}

  constexpr ColorMap(const ColorScheme* scheme, float min_val, float max_val)
      : mode_(Mode::INTERPOLATE),
        scheme_(scheme),
        min_(min_val),
        max_(max_val) {}

  constexpr ColorMap(const ColorMapCase* cases, size_t count,
                     Color default_color)
      : mode_(Mode::CASES),
        cases_(cases),
        count_(count),
        default_color_(default_color) {}

  Mode mode() const { return mode_; }

  Color eval(float value) const {
    switch (mode_) {
      case Mode::STEPPED: {
        if (stops_ == nullptr || count_ == 0) return Color::BLACK;
        if (!std::isfinite(value)) return stops_[0].color;
        for (size_t i = 0; i < count_; ++i) {
          if (value <= stops_[i].value) return stops_[i].color;
        }
        return stops_[count_ - 1].color;
      }
      case Mode::INTERPOLATE: {
        if (scheme_ == nullptr) return Color::BLACK;
        if (!std::isfinite(value) || !(max_ > min_)) {
          return scheme_->get_color(0.0f);
        }
        const float t = (value - min_) / (max_ - min_);
        return scheme_->get_color(t);
      }
      case Mode::CASES:
        return default_color_;
    }
    return Color::BLACK;
  }

  Color eval(std::string_view key) const {
    if (mode_ == Mode::CASES) {
      if (cases_ != nullptr) {
        for (size_t i = 0; i < count_; ++i) {
          if (cases_[i].key != nullptr && key == cases_[i].key) {
            return cases_[i].color;
          }
        }
      }
      return default_color_;
    }
    return eval(NAN);
  }

 private:
  Mode mode_ = Mode::STEPPED;
  const ColorMapStop* stops_ = nullptr;
  const ColorScheme* scheme_ = nullptr;
  const ColorMapCase* cases_ = nullptr;
  size_t count_ = 0;
  float min_ = 0.0f;
  float max_ = 1.0f;
  Color default_color_ = Color(255, 255, 255, 0);
};

/// Reusable color/paint binding supporting solid `Color`, `ColorScheme`,
/// and dynamic `ColorMap` lookup.
class ColorBinding {
 public:
  enum class Kind : std::uint8_t {
    NONE,
    COLOR,
    SCHEME,
    MAP,
  };

  void clear() {
    kind_ = Kind::NONE;
    scheme_ = nullptr;
    map_ = nullptr;
    float_src_ = nullptr;
    text_src_ = nullptr;
  }

  void set_color(Color color) {
    kind_ = Kind::COLOR;
    color_ = color;
    scheme_ = nullptr;
    map_ = nullptr;
  }

  void set_scheme(const ColorScheme* scheme) {
    if (scheme == nullptr) {
      clear();
      return;
    }
    kind_ = Kind::SCHEME;
    scheme_ = scheme;
    map_ = nullptr;
  }

  void set_map(const ColorMap* map) {
    if (map == nullptr) {
      clear();
      return;
    }
    kind_ = Kind::MAP;
    map_ = map;
    scheme_ = nullptr;
  }

  void set_float_source(std::function<float()> fn) {
    float_src_ = std::move(fn);
  }

  void set_text_source(std::function<std::string()> fn) {
    text_src_ = std::move(fn);
  }

  bool has_value() const { return kind_ != Kind::NONE; }
  Kind kind() const { return kind_; }
  Color static_color() const { return color_; }
  const ColorScheme* scheme() const {
    return kind_ == Kind::SCHEME ? scheme_ : nullptr;
  }
  const ColorMap* map() const { return kind_ == Kind::MAP ? map_ : nullptr; }

  Color resolve_color(float fallback_float = NAN,
                      std::string_view fallback_text = {}) const {
    switch (kind_) {
      case Kind::NONE:
        return Color::BLACK;
      case Kind::COLOR:
        return color_;
      case Kind::SCHEME:
        return scheme_ != nullptr ? scheme_->get_color(0.0f) : Color::BLACK;
      case Kind::MAP: {
        if (map_ == nullptr) return Color::BLACK;
        if (map_->mode() == ColorMap::Mode::CASES) {
          if (text_src_) {
            return map_->eval(text_src_());
          }
          return map_->eval(fallback_text);
        }
        const float v = float_src_ ? float_src_() : fallback_float;
        return map_->eval(v);
      }
    }
    return Color::BLACK;
  }

  Paint resolve_paint(GradientDirection dir, const Rect<float>& bounds,
                      float fallback_float = NAN,
                      std::string_view fallback_text = {}) const {
    switch (kind_) {
      case Kind::NONE:
        return Paint();
      case Kind::COLOR:
        return Paint::solid(color_);
      case Kind::SCHEME:
        return Paint::gradient(scheme_, dir, bounds);
      case Kind::MAP:
        return Paint::solid(resolve_color(fallback_float, fallback_text));
    }
    return Paint();
  }

 private:
  Kind kind_ = Kind::NONE;
  Color color_ = Color::WHITE;
  const ColorScheme* scheme_ = nullptr;
  const ColorMap* map_ = nullptr;
  std::function<float()> float_src_;
  std::function<std::string()> text_src_;
};

/// Binds any ESPHome `sensor::Sensor*`, `number::Number*`,
/// `text_sensor::TextSensor*`, or `text::Text*` as the source of a
/// `ColorBinding` without pulling entity headers into `binding.h`.
template <typename SourceT>
inline void bind_color_source(ColorBinding& binding, SourceT* source) {
  if constexpr (std::is_convertible_v<decltype(source->state), float>) {
    binding.set_float_source([source]() -> float {
      return (source != nullptr && source->has_state())
                 ? static_cast<float>(source->state)
                 : NAN;
    });
  } else if constexpr (std::is_convertible_v<decltype(source->state),
                                             std::string>) {
    binding.set_text_source([source]() -> std::string {
      return (source != nullptr && source->has_state())
                 ? std::string(source->state)
                 : std::string();
    });
  }
}

template <typename SourceT>
inline void bind_color_source(LockedRef<ColorBinding> binding,
                              SourceT* source) {
  bind_color_source(*binding, source);
}

/// ASCII case transform for `TextBinding`.
enum class TextCase : std::uint8_t {
  NONE,
  UPPER,
  LOWER,
};

/// Applies ASCII case conversion without corrupting UTF-8 multi-byte sequences.
inline std::string apply_text_case(std::string text, TextCase mode) {
  if (mode == TextCase::UPPER) {
    for (char& c : text) {
      if (c >= 'a' && c <= 'z') c = static_cast<char>(c - ('a' - 'A'));
    }
  } else if (mode == TextCase::LOWER) {
    for (char& c : text) {
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
  }
  return text;
}

/// Formats a finite `float` with `fmt` (returns empty string if non-finite).
inline std::string format_sensor_value(const char* fmt, float value) {
  if (fmt == nullptr || !std::isfinite(value)) return {};
  char buf[48];
  const int n = std::snprintf(buf, sizeof(buf), fmt, value);
  if (n <= 0) return {};
  const size_t len = std::min(static_cast<size_t>(n), sizeof(buf) - 1);
  return std::string(buf, len);
}

/// Formats an `ESPTime` using `strftime`, pre-expanding portable unpadded
/// specifiers (`%-d`, `%-m`, `%-H`, `%-I`, `%-M`, `%-S`) for ESP-IDF newlib
/// compatibility, with optional fallback when invalid and ASCII case transform.
/// Templated on `ESPTimeT` to avoid pulling `real_time_clock.h` into
/// `binding.h`.
template <typename ESPTimeT>
inline std::string format_time_value(ESPTimeT time, const char* fmt,
                                     const char* fallback = "",
                                     TextCase text_case = TextCase::NONE) {
  if (!time.is_valid()) {
    return fallback != nullptr ? std::string(fallback) : std::string();
  }
  if (fmt == nullptr || *fmt == '\0') return {};

  std::string expanded;
  bool has_remaining_spec = false;
  for (size_t i = 0; fmt[i] != '\0';) {
    if (fmt[i] == '%') {
      if (fmt[i + 1] == '%') {
        expanded += "%%";
        has_remaining_spec = true;
        i += 2;
        continue;
      }
      if (fmt[i + 1] == '-' && fmt[i + 2] != '\0') {
        switch (fmt[i + 2]) {
          case 'd':
            expanded += std::to_string(time.day_of_month);
            i += 3;
            continue;
          case 'm':
            expanded += std::to_string(time.month);
            i += 3;
            continue;
          case 'H':
            expanded += std::to_string(time.hour);
            i += 3;
            continue;
          case 'I': {
            const int h12 = (time.hour % 12 == 0) ? 12 : (time.hour % 12);
            expanded += std::to_string(h12);
            i += 3;
            continue;
          }
          case 'M':
            expanded += std::to_string(time.minute);
            i += 3;
            continue;
          case 'S':
            expanded += std::to_string(time.second);
            i += 3;
            continue;
          default:
            break;
        }
      }
      has_remaining_spec = true;
    }
    expanded.push_back(fmt[i++]);
  }

  std::string out = has_remaining_spec ? time.strftime(expanded) : expanded;
  return apply_text_case(std::move(out), text_case);
}

/// Resolves fractional seconds in `[0, 60)` from `ESPTime` + `gettimeofday()`.
template <typename ESPTimeT>
inline float resolve_smooth_seconds(const ESPTimeT& time, const timeval& tv) {
  long usec = tv.tv_usec;
  if (time.timestamp > 0) {
    if (tv.tv_sec > time.timestamp) {
      usec = 999999L;
    } else if (tv.tv_sec < time.timestamp) {
      usec = 0L;
    }
  }
  usec = std::clamp(usec, 0L, 999999L);
  const float base = static_cast<float>(time.second);
  const float next_sec = static_cast<float>(time.second + 1);
  const float result = base + static_cast<float>(usec) / 1000000.0f;
  return result < next_sec ? result : std::nextafter(next_sec, base);
}

/// Numeric component extracted from a `time::RealTimeClock`.
enum class TimePart : std::uint8_t {
  SECOND,
  MINUTE,
  HOUR,
  HOUR_12,
  DAY_OF_MONTH,
  DAY_OF_WEEK,
  MONTH,
  DAY_PROGRESS,
};

/// Extracts `part` from `time` (returning `NAN` when invalid).
template <typename ESPTimeT>
inline float resolve_time_part(const ESPTimeT& time, const timeval& tv,
                               TimePart part, bool smooth = false) {
  if (!time.is_valid()) return NAN;
  const float sec = smooth ? resolve_smooth_seconds(time, tv)
                           : static_cast<float>(time.second);
  switch (part) {
    case TimePart::SECOND:
      return sec;
    case TimePart::MINUTE:
      return static_cast<float>(time.minute) + (smooth ? sec / 60.0f : 0.0f);
    case TimePart::HOUR:
      return static_cast<float>(time.hour) +
             (smooth ? (static_cast<float>(time.minute) + sec / 60.0f) / 60.0f
                     : 0.0f);
    case TimePart::HOUR_12:
      return static_cast<float>(time.hour % 12) +
             (smooth ? (static_cast<float>(time.minute) + sec / 60.0f) / 60.0f
                     : 0.0f);
    case TimePart::DAY_OF_MONTH:
      return static_cast<float>(time.day_of_month);
    case TimePart::DAY_OF_WEEK:
      return static_cast<float>(time.day_of_week);
    case TimePart::MONTH:
      return static_cast<float>(time.month);
    case TimePart::DAY_PROGRESS: {
      const float secs_in_day = static_cast<float>(time.hour) * 3600.0f +
                                static_cast<float>(time.minute) * 60.0f + sec;
      return std::clamp(secs_in_day / 86400.0f, 0.0f, 1.0f);
    }
  }
  return NAN;
}

/// Reads `part` from an ESPHome `RealTimeClock*` (returning `NAN` if invalid).
/// Templated on `ClockT` to avoid pulling `real_time_clock.h` into `binding.h`.
template <typename ClockT>
inline float read_time_part(ClockT* clock, TimePart part, bool smooth = false) {
  if (clock == nullptr) return NAN;
  const auto now = clock->now();
  if (!now.is_valid()) return NAN;
  timeval tv{};
  if (smooth) {
    gettimeofday(&tv, nullptr);
  }
  return resolve_time_part(now, tv, part, smooth);
}

inline float read_time_part(std::nullptr_t, TimePart, bool = false) {
  return NAN;
}

}  // namespace esphome::elements
