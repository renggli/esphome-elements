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

/// Procedural animated weather icon element for Home Assistant conditions.
class WeatherElement : public Element {
 public:
  using Element::Element;

  const char* get_type_name() const override { return "weather"; }

  void set_condition(WeatherCondition condition) {
    auto guard = lock_component_();
    condition_binding_.set_static("");
    condition_ = condition;
    condition_forces_night_ = (condition == WeatherCondition::CLEAR_NIGHT);
  }

  void set_condition(const std::string& condition) {
    auto guard = lock_component_();
    condition_binding_.set_static("");
    const ParsedWeatherCondition parsed =
        parse_weather_condition_detail(condition);
    condition_ = parsed.condition;
    condition_forces_night_ = parsed.force_night;
  }

  void set_condition_fn(std::function<std::string()> fn) {
    auto guard = lock_component_();
    condition_binding_.set_fn(std::move(fn));
  }

  void clear_condition() {
    auto guard = lock_component_();
    condition_binding_.set_static("");
    condition_ = WeatherCondition::NONE;
    condition_forces_night_ = false;
  }

  void set_night(bool night) {
    auto guard = lock_component_();
    night_fn_ = nullptr;
    night_ = night;
  }

  void set_night_fn(std::function<bool()> fn) {
    auto guard = lock_component_();
    night_fn_ = std::move(fn);
  }

  void set_speed(float speed) {
    auto guard = lock_component_();
    speed_ = std::max(0.0f, speed);
  }

  WeatherCondition get_condition() const { return condition_; }
  bool is_night() const { return night_ || condition_forces_night_; }

  bool is_active_self() override;
  void on_show() override;
  void update_state(const FrameContext& ctx) override;
  void draw(Canvas& canvas, const Rect<float>& bounds,
            const FrameContext& ctx) override;

 protected:
  WeatherCondition condition_ = WeatherCondition::NONE;
  bool night_ = false;
  bool condition_forces_night_ = false;
  TextBinding condition_binding_{};
  std::function<bool()> night_fn_;
  float speed_ = 1.0f;
  uint32_t start_time_ = 0;
};

}  // namespace esphome::elements
