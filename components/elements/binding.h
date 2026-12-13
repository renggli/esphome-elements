#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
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

/// Reusable numeric value source with optional piecewise-linear curve and
/// temporal smoothing.
class FloatBinding {
 public:
  void set_static(float value) {
    value_ = value;
    fn_ = nullptr;
    smoother_.reset();
  }

  void set_fn(std::function<float()> fn) {
    fn_ = std::move(fn);
    smoother_.reset();
  }

  void set_curve(const CurvePoint* pts, size_t count) {
    curve_ = pts;
    curve_count_ = count;
  }

  void set_smoothing(const SmoothingConfig& cfg) { smoother_.configure(cfg); }

  void set_range_span(float span) { smoother_.set_range_span(span); }

  void on_show(float seed = NAN) { smoother_.on_show(seed); }

  void reset_smoothing() { smoother_.reset(); }

  bool is_dynamic() const { return static_cast<bool>(fn_); }
  bool has_smoothing() const { return smoother_.enabled(); }

  float eval_raw() const {
    const float v = fn_ ? fn_() : value_;
    if (curve_ != nullptr && curve_count_ > 0) {
      return eval_curve(curve_, curve_count_, v);
    }
    return v;
  }

  float eval(float dt, bool read_only) {
    return smoother_.update(eval_raw(), dt, read_only);
  }

  float current_smoothed() const {
    return smoother_.is_initialized() ? smoother_.current() : eval_raw();
  }

 private:
  float value_ = 0.0f;
  std::function<float()> fn_;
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

/// Binds any ESPHome `sensor::Sensor*` or `text_sensor::TextSensor*` as the
/// source of a `ColorBinding` without pulling sensor headers into `binding.h`.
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

/// Formats a finite `float` with `fmt` (returns empty string if non-finite).
inline std::string format_sensor_value(const char* fmt, float value) {
  if (fmt == nullptr || !std::isfinite(value)) return {};
  char buf[48];
  const int n = std::snprintf(buf, sizeof(buf), fmt, value);
  if (n <= 0) return {};
  const size_t len = std::min(static_cast<size_t>(n), sizeof(buf) - 1);
  return std::string(buf, len);
}

}  // namespace esphome::elements
