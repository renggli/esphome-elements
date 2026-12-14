import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor, time
from esphome.const import CONF_ID
from esphome.core import CORE, CoroPriority, coroutine_with_priority

from . import binding, element, element_registry, shared

CONF_CONDITION = "condition"
CONF_FALLBACK = "fallback"
CONF_NEXT_RISING = "next_rising"
CONF_NEXT_SETTING = "next_setting"
CONF_NIGHT = "night"
CONF_OFFSET = "offset"
CONF_SPEED = "speed"
CONF_TIME = "time"

WeatherCondition = shared.elements_ns.enum("WeatherCondition", is_class=True)

WEATHER_CONDITIONS = {
    "CLEAR_NIGHT": WeatherCondition.CLEAR_NIGHT,
    "CLOUDY": WeatherCondition.CLOUDY,
    "EXCEPTIONAL": WeatherCondition.EXCEPTIONAL,
    "FOG": WeatherCondition.FOG,
    "HAIL": WeatherCondition.HAIL,
    "LIGHTNING": WeatherCondition.LIGHTNING,
    "LIGHTNING_RAINY": WeatherCondition.LIGHTNING_RAINY,
    "PARTLYCLOUDY": WeatherCondition.PARTLYCLOUDY,
    "PARTLY_CLOUDY": WeatherCondition.PARTLYCLOUDY,
    "POURING": WeatherCondition.POURING,
    "RAINY": WeatherCondition.RAINY,
    "SNOWY": WeatherCondition.SNOWY,
    "SNOWY_RAINY": WeatherCondition.SNOWY_RAINY,
    "SUNNY": WeatherCondition.SUNNY,
    "WINDY": WeatherCondition.WINDY,
    "WINDY_VARIANT": WeatherCondition.WINDY_VARIANT,
}

_CONDITION_ENUM = cv.enum(WEATHER_CONDITIONS, upper=True, space="_")


def _normalize_condition(value):
    if isinstance(value, str):
        value = value.strip().replace("-", "_")
    return value


def _validate_weather_condition(value):
    cfg = binding.TEXT_BINDING_SCHEMA(value)
    if any(
        k in cfg
        for k in (
            binding.CONF_SENSOR,
            binding.CONF_NUMBER,
            binding.CONF_TIME,
            binding.CONF_FORMAT,
        )
    ):
        raise cv.Invalid(
            "Weather 'condition' does not support 'sensor', 'number', 'time', or 'format'"
        )
    if binding.CONF_VALUE in cfg:
        return {
            binding.CONF_VALUE: _CONDITION_ENUM(
                _normalize_condition(cfg[binding.CONF_VALUE])
            )
        }
    return cfg


def _validate_sun_offset(value):
    period = cv.positive_time_period_seconds(value)
    if period.total_seconds > 86400:
        raise cv.Invalid(
            f"'{CONF_OFFSET}' must be at most 24h (got {period.total_seconds}s)"
        )
    return period


_SUN_NIGHT_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_TIME): cv.use_id(time.RealTimeClock),
        cv.Required(CONF_NEXT_RISING): cv.use_id(text_sensor.TextSensor),
        cv.Required(CONF_NEXT_SETTING): cv.use_id(text_sensor.TextSensor),
        cv.Optional(CONF_OFFSET, default="0s"): _validate_sun_offset,
        cv.Optional(CONF_FALLBACK): binding.CONDITION_SCHEMA,
    }
)


def _validate_weather_night(value):
    if isinstance(value, bool):
        return value
    if isinstance(value, dict) and any(
        k in value
        for k in (CONF_TIME, CONF_NEXT_RISING, CONF_NEXT_SETTING, CONF_OFFSET)
    ):
        return _SUN_NIGHT_SCHEMA(value)
    try:
        return cv.boolean(value)
    except cv.Invalid:
        return binding.CONDITION_SCHEMA(value)


WeatherElement = shared.elements_ns.class_("WeatherElement", element.Element)

WEATHER_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(WeatherElement),
        cv.Optional(CONF_CONDITION): _validate_weather_condition,
        cv.Optional(CONF_NIGHT, default=False): _validate_weather_night,
        cv.Optional(CONF_SPEED, default=1.0): shared.finite_float_range(min=0.0),
    }
)


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _build_weather_night(night_cfg, var):
    if isinstance(night_cfg, dict) and CONF_TIME in night_cfg:
        time_var = await cg.get_variable(night_cfg[CONF_TIME])
        rising_var = await cg.get_variable(night_cfg[CONF_NEXT_RISING])
        setting_var = await cg.get_variable(night_cfg[CONF_NEXT_SETTING])
        offset_sec = int(night_cfg[CONF_OFFSET].total_seconds)
        fallback_expr = (
            await binding.bool_condition_expr(night_cfg[CONF_FALLBACK])
            if CONF_FALLBACK in night_cfg
            else "false"
        )
        cg.add(
            var.set_night_fn(
                cg.RawExpression(
                    "[]() -> bool {\n"
                    f"  const auto now = ({time_var})->now();\n"
                    "  const int64_t now_epoch = now.is_valid() ? "
                    "static_cast<int64_t>(now.timestamp) : 0;\n"
                    f"  const int64_t rising = ({rising_var})->has_state() ? "
                    f"esphome::elements::parse_iso8601_utc(({rising_var})->state) : 0;\n"
                    f"  const int64_t setting = ({setting_var})->has_state() ? "
                    f"esphome::elements::parse_iso8601_utc(({setting_var})->state) : 0;\n"
                    "  return esphome::elements::is_weather_night_at("
                    f"now_epoch, rising, setting, {offset_sec}, {fallback_expr});\n"
                    "}"
                )
            )
        )
    else:
        cg.add(var.set_night_fn(await binding.bool_condition_to_code(night_cfg)))


async def weather_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if (conf := config.get(CONF_CONDITION)) is not None:
        await binding.apply_text_binding(
            conf, var.set_condition, var.set_condition_fn
        )
    night_cfg = config.get(CONF_NIGHT, False)
    if isinstance(night_cfg, bool):
        if night_cfg:
            cg.add(var.set_night(True))
    else:
        CORE.add_job(_build_weather_night, night_cfg, var)
    if (speed := config.get(CONF_SPEED, 1.0)) != 1.0:
        cg.add(var.set_speed(speed))
    return var


element_registry.register_element(
    "weather", WEATHER_ELEMENT_SCHEMA, weather_element_to_code
)
