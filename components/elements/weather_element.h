#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#include "element.h"

namespace esphome::elements {

/// Official Home Assistant weather condition states.
enum class WeatherCondition : uint8_t {
  NONE = 0,
  CLEAR_NIGHT,
  CLOUDY,
  EXCEPTIONAL,
  FOG,
  HAIL,
  LIGHTNING,
  LIGHTNING_RAINY,
  PARTLYCLOUDY,
  POURING,
  RAINY,
  SNOWY,
  SNOWY_RAINY,
  SUNNY,
  WINDY,
  WINDY_VARIANT,
};

/// Result of parsing a weather condition string, including whether the string
/// itself implies night rendering (e.g. "clear-night" or "partlycloudy-night").
struct ParsedWeatherCondition {
  WeatherCondition condition = WeatherCondition::NONE;
  bool force_night = false;
};

/// Parses a Home Assistant weather condition string (case-insensitive, `-` or
/// `_`, leading/trailing ASCII whitespace ignored). Unknown or empty values
/// return `WeatherCondition::NONE`.
ParsedWeatherCondition parse_weather_condition_detail(std::string_view state);
WeatherCondition parse_weather_condition(std::string_view state);

/// Parses an ISO-8601 timestamp (e.g. "2026-12-07T16:38:45+00:00" or "...Z")
/// into Unix epoch seconds (UTC). Returns 0 if invalid.
int64_t parse_iso8601_utc(std::string_view iso);

/// Returns whether `now_epoch + offset_sec` falls during night based on
/// Home Assistant's `sun.sun` `next_rising` and `next_setting` epochs.
/// Returns `fallback_is_night` when any timestamp is missing/invalid.
bool is_weather_night_at(int64_t now_epoch, int64_t next_rising,
                         int64_t next_setting, int32_t offset_sec = 0,
                         bool fallback_is_night = false);

/// Procedural animated weather icon element for Home Assistant conditions.
class WeatherElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "weather"; }

  using Element::set_condition;

  void set_condition(WeatherCondition condition) {
    with_lock_([&] {
      condition_binding_.set_static("");
      condition_ = condition;
      condition_forces_night_ = (condition == WeatherCondition::CLEAR_NIGHT);
      state_cached_ = false;
    });
  }

  void set_condition(const std::string& condition) {
    with_lock_([&] {
      condition_binding_.set_static("");
      const ParsedWeatherCondition parsed =
          parse_weather_condition_detail(condition);
      condition_ = parsed.condition;
      condition_forces_night_ = parsed.force_night;
      state_cached_ = false;
    });
  }

  void set_condition_fn(std::function<std::string()> fn) {
    with_lock_([&] {
      condition_binding_.set_fn(std::move(fn));
      state_cached_ = false;
    });
  }

  void clear_condition() {
    with_lock_([&] {
      condition_binding_.set_static("");
      condition_ = WeatherCondition::NONE;
      condition_forces_night_ = false;
      state_cached_ = false;
    });
  }

  void set_night(bool night) {
    with_lock_([&] {
      night_fn_ = nullptr;
      night_ = night;
      state_cached_ = false;
    });
  }

  void set_night_fn(std::function<bool()> fn) {
    with_lock_([&] {
      night_fn_ = std::move(fn);
      state_cached_ = false;
    });
  }

  void set_speed(float speed) {
    set_locked_(speed_, min_finite(speed, 0.0f, 1.0f));
  }

  WeatherCondition get_condition() const { return get_locked_(condition_); }
  bool is_night() const {
    return with_lock_([&] { return night_ || condition_forces_night_; });
  }

  bool is_active_self() override;
  void on_show() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  void refresh_dynamic_state_(uint32_t frame_time);

  WeatherCondition condition_ = WeatherCondition::NONE;
  bool night_ = false;
  bool condition_forces_night_ = false;
  TextBinding condition_binding_{};
  std::function<bool()> night_fn_;
  float speed_ = 1.0f;
  uint32_t start_time_ = 0;
  uint32_t last_frame_time_ = 0;
  uint64_t elapsed_ms_accum_ = 0;
  uint32_t state_cache_frame_ = 0;
  bool state_cached_ = false;
};

}  // namespace esphome::elements
