import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

from . import element, element_registry, shared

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

def _normalize_condition(value):
    if isinstance(value, str):
        value = value.strip().replace("-", "_")
    return value


WeatherElement = shared.elements_ns.class_("WeatherElement", element.Element)

WEATHER_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(WeatherElement),
        cv.Optional(CONF_CONDITION): cv.All(
            _normalize_condition,
            cv.enum(WEATHER_CONDITIONS, upper=True, space="_"),
        ),
        cv.Optional(CONF_NIGHT, default=False): cv.boolean,
        cv.Optional(CONF_SPEED, default=1.0): shared.finite_float_range(min=0.0),
    }
)


async def weather_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if (conf := config.get(CONF_CONDITION)) is not None:
        cg.add(var.set_condition(conf))
    if config.get(CONF_NIGHT, False):
        cg.add(var.set_night(True))
    if (speed := config.get(CONF_SPEED, 1.0)) != 1.0:
        cg.add(var.set_speed(speed))
    return var


element_registry.register_element(
    "weather", WEATHER_ELEMENT_SCHEMA, weather_element_to_code
)
