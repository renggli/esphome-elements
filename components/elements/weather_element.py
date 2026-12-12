import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

from . import binding, element, element_registry, shared

CONF_CONDITION = "condition"
CONF_NIGHT = "night"
CONF_SPEED = "speed"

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
    if binding.CONF_VALUE in cfg:
        return {
            binding.CONF_VALUE: _CONDITION_ENUM(
                _normalize_condition(cfg[binding.CONF_VALUE])
            )
        }
    return cfg


def _validate_weather_night(value):
    if isinstance(value, bool):
        return value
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
        cg.add(var.set_night_fn(await binding.bool_condition_to_code(night_cfg)))
    if (speed := config.get(CONF_SPEED, 1.0)) != 1.0:
        cg.add(var.set_speed(speed))
    return var


element_registry.register_element(
    "weather", WEATHER_ELEMENT_SCHEMA, weather_element_to_code
)
