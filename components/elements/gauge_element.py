import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import CONF_COLOR, CONF_ID, CONF_LAMBDA, CONF_SENSOR, CONF_VALUE

from . import (
    binding,
    color,
    element,
    element_registry,
    rectangle_element,
    shared,
    smoothing,
)

CONF_CAP = "cap"
CONF_COLOR_DIRECTION = "color_direction"
CONF_CURVE = "curve"
CONF_MAX = "max"
CONF_MIN = "min"
CONF_NEEDLE = "needle"
CONF_NEEDLE_COLOR = "needle_color"
CONF_SMOOTHING = "smoothing"
CONF_START_ANGLE = "start_angle"
CONF_SWEEP_ANGLE = "sweep_angle"
CONF_THICKNESS = "thickness"
CONF_TICK_COLOR = "tick_color"
CONF_TICKS = "ticks"
CONF_TRACK_COLOR = "track_color"

LineCap = shared.elements_ns.enum("LineCap", is_class=True)
LINE_CAP = {
    "ROUND": LineCap.ROUND,
    "BUTT": LineCap.BUTT,
}

GaugeElement = shared.elements_ns.class_("GaugeElement", element.Element)
GaugeElementRef = GaugeElement.operator("ref")


def _validate_gauge(config):
    sources = [k for k in (CONF_VALUE, CONF_LAMBDA, CONF_SENSOR) if k in config]
    if len(sources) > 1:
        raise cv.Invalid(
            f"At most one of '{CONF_VALUE}', '{CONF_LAMBDA}', or '{CONF_SENSOR}' may be specified"
        )
    if config[CONF_MAX] <= config[CONF_MIN]:
        raise cv.Invalid(
            f"'{CONF_MAX}' ({config[CONF_MAX]}) must be greater than '{CONF_MIN}' ({config[CONF_MIN]})"
        )
    return config


GAUGE_ELEMENT_SCHEMA = cv.All(
    element.ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(GaugeElement),
            cv.Optional(CONF_VALUE): shared.finite_float,
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_LAMBDA): cv.returning_lambda,
            cv.Optional(CONF_CURVE): binding.CURVE_SCHEMA,
            cv.Optional(CONF_SMOOTHING): smoothing.SMOOTHING_SCHEMA,
            cv.Optional(CONF_MIN, default=0.0): shared.finite_float,
            cv.Optional(CONF_MAX, default=100.0): shared.finite_float,
            cv.Optional(CONF_START_ANGLE, default=135.0): shared.finite_float,
            cv.Optional(CONF_SWEEP_ANGLE, default=270.0): shared.finite_float_range(
                min=1.0, max=360.0
            ),
            cv.Optional(CONF_THICKNESS, default=3.0): shared.finite_float_range(
                min=0.0, min_included=False
            ),
            cv.Optional(CONF_COLOR, default="#00e5ff"): binding.color_binding_schema(
                allow_scheme=True
            ),
            cv.Optional(CONF_COLOR_DIRECTION, default="HORIZONTAL"): cv.enum(
                rectangle_element.GRADIENT_DIRECTION, upper=True
            ),
            cv.Optional(CONF_TRACK_COLOR, default="#1a1d24"): cv.Any(
                None, color.COLOR_SCHEMA
            ),
            cv.Optional(CONF_CAP, default="ROUND"): cv.enum(LINE_CAP, upper=True),
            cv.Optional(CONF_NEEDLE, default=False): cv.boolean,
            cv.Optional(CONF_NEEDLE_COLOR, default="#ffffff"): color.COLOR_SCHEMA,
            cv.Optional(CONF_TICKS, default=0): cv.int_range(min=0, max=24),
            cv.Optional(CONF_TICK_COLOR, default="#666677"): color.COLOR_SCHEMA,
        }
    ),
    _validate_gauge,
)


async def gauge_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if CONF_VALUE in config:
        cg.add(var.set_value(config[CONF_VALUE]))
    if CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        cg.add(var.set_value_fn(binding.sensor_float_lambda(sens)))
    if conf := config.get(CONF_LAMBDA):
        lam = await cg.process_lambda(
            conf, [(GaugeElementRef, "element")], return_type=cg.float_
        )
        cg.add(var.set_lambda(lam))
    if conf := config.get(CONF_CURVE):
        arr_expr, count = binding.curve_to_code(conf)
        cg.add(var.set_value_curve(arr_expr, count))
    if conf := config.get(CONF_SMOOTHING):
        cg.add(var.set_smoothing(smoothing.smoothing_to_code(conf)))
    if (min_val := config[CONF_MIN]) != 0.0:
        cg.add(var.set_min(min_val))
    if (max_val := config[CONF_MAX]) != 100.0:
        cg.add(var.set_max(max_val))
    if (start_a := config[CONF_START_ANGLE]) != 135.0:
        cg.add(var.set_start_angle(start_a))
    if (sweep_a := config[CONF_SWEEP_ANGLE]) != 270.0:
        cg.add(var.set_sweep_angle(sweep_a))
    if (thick := config[CONF_THICKNESS]) != 3.0:
        cg.add(var.set_thickness(thick))
    await binding.apply_color_binding(
        config[CONF_COLOR],
        var.set_color,
        var.set_color_scheme,
        var.set_color_map,
        lambda src: cg.RawExpression(
            f"esphome::elements::bind_color_source({var}->color_binding(), {src})"
        ),
    )
    if (cdir := config[CONF_COLOR_DIRECTION]) != "HORIZONTAL":
        cg.add(var.set_color_direction(rectangle_element.GRADIENT_DIRECTION[cdir]))
    track = config.get(CONF_TRACK_COLOR)
    if track is None:
        cg.add(var.set_track_color(cg.RawExpression("std::nullopt")))
    else:
        cg.add(var.set_track_color(await color.color_to_code(track)))
    if (cap := config[CONF_CAP]) != "ROUND":
        cg.add(var.set_cap(LINE_CAP[cap]))
    if config[CONF_NEEDLE]:
        cg.add(var.set_needle(True))
        cg.add(var.set_needle_color(await color.color_to_code(config[CONF_NEEDLE_COLOR])))
    if (ticks := config[CONF_TICKS]) > 0:
        cg.add(var.set_ticks(ticks))
        cg.add(var.set_tick_color(await color.color_to_code(config[CONF_TICK_COLOR])))
    return var


element_registry.register_element("gauge", GAUGE_ELEMENT_SCHEMA, gauge_element_to_code)
