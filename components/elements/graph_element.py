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
)

CONF_BACKGROUND = "background"
CONF_COLOR_DIRECTION = "color_direction"
CONF_CURVE = "curve"
CONF_DURATION = "duration"
CONF_FILL_ALPHA = "fill_alpha"
CONF_GRID_COLOR = "grid_color"
CONF_LINE_WIDTH = "line_width"
CONF_MAX = "max"
CONF_MAX_SAMPLES = "max_samples"
CONF_MIN = "min"
CONF_MIN_SPAN = "min_span"
CONF_SAMPLE_INTERVAL = "sample_interval"
CONF_SHOW_CURRENT_DOT = "show_current_dot"
CONF_STYLE = "style"

GraphStyle = shared.elements_ns.enum("GraphStyle", is_class=True)
GRAPH_STYLE = {
    "LINE": GraphStyle.LINE,
    "AREA": GraphStyle.AREA,
    "BARS": GraphStyle.BARS,
}

GraphElement = shared.elements_ns.class_("GraphElement", element.Element)
GraphElementRef = GraphElement.operator("ref")


def _validate_graph(config):
    sources = [k for k in (CONF_VALUE, CONF_LAMBDA, CONF_SENSOR) if k in config]
    if len(sources) > 1:
        raise cv.Invalid(
            f"At most one of '{CONF_VALUE}', '{CONF_LAMBDA}', or '{CONF_SENSOR}' may be specified"
        )
    has_min = CONF_MIN in config
    has_max = CONF_MAX in config
    if has_min != has_max:
        raise cv.Invalid(
            f"'{CONF_MIN}' and '{CONF_MAX}' must both be specified together for fixed scaling"
        )
    if has_min and has_max and config[CONF_MAX] <= config[CONF_MIN]:
        raise cv.Invalid(
            f"'{CONF_MAX}' ({config[CONF_MAX]}) must be greater than '{CONF_MIN}' ({config[CONF_MIN]})"
        )
    if CONF_DURATION in config and CONF_MAX_SAMPLES in config:
        raise cv.Invalid(
            f"Specify at most one of '{CONF_DURATION}' or '{CONF_MAX_SAMPLES}'"
        )
    return config


GRAPH_ELEMENT_SCHEMA = cv.All(
    element.ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(GraphElement),
            cv.Optional(CONF_VALUE): shared.finite_float,
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_LAMBDA): cv.returning_lambda,
            cv.Optional(CONF_CURVE): binding.CURVE_SCHEMA,
            cv.Optional(
                CONF_SAMPLE_INTERVAL, default="60s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MAX_SAMPLES): cv.int_range(min=2, max=256),
            cv.Optional(CONF_DURATION): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MIN): shared.finite_float,
            cv.Optional(CONF_MAX): shared.finite_float,
            cv.Optional(CONF_MIN_SPAN, default=1.0): shared.finite_float_range(
                min=0.0, min_included=False
            ),
            cv.Optional(CONF_STYLE, default="LINE"): cv.enum(
                GRAPH_STYLE, upper=True
            ),
            cv.Optional(CONF_LINE_WIDTH, default=1.25): shared.finite_float_range(
                min=0.1, max=8.0
            ),
            cv.Optional(CONF_FILL_ALPHA, default=0.35): shared.finite_float_range(
                min=0.0, max=1.0
            ),
            cv.Optional(CONF_SHOW_CURRENT_DOT, default=True): cv.boolean,
            cv.Optional(CONF_BACKGROUND): color.COLOR_SCHEMA,
            cv.Optional(CONF_GRID_COLOR): color.COLOR_SCHEMA,
            cv.Optional(CONF_COLOR, default="#00e5ff"): binding.color_binding_schema(
                allow_scheme=True
            ),
            cv.Optional(CONF_COLOR_DIRECTION, default="VERTICAL"): cv.enum(
                rectangle_element.GRADIENT_DIRECTION, upper=True
            ),
        }
    ),
    _validate_graph,
)


async def graph_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if CONF_VALUE in config:
        cg.add(var.set_value(config[CONF_VALUE]))
    if CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        cg.add(var.set_value_fn(binding.sensor_float_lambda(sens)))
    if conf := config.get(CONF_LAMBDA):
        lam = await cg.process_lambda(
            conf, [(GraphElementRef, "element")], return_type=cg.float_
        )
        cg.add(var.set_lambda(lam))
    if conf := config.get(CONF_CURVE):
        arr_expr, count = binding.curve_to_code(conf)
        cg.add(var.set_value_curve(arr_expr, count))

    interval_ms = int(config[CONF_SAMPLE_INTERVAL].total_milliseconds)
    cg.add(var.set_sample_interval(interval_ms))
    if CONF_MAX_SAMPLES in config:
        max_samples = int(config[CONF_MAX_SAMPLES])
    elif CONF_DURATION in config:
        dur_ms = int(config[CONF_DURATION].total_milliseconds)
        max_samples = max(2, min(256, dur_ms // max(1, interval_ms)))
    else:
        max_samples = 32
    if max_samples != 32:
        cg.add(var.set_max_samples(max_samples))

    if CONF_MIN in config and CONF_MAX in config:
        cg.add(var.set_min(config[CONF_MIN]))
        cg.add(var.set_max(config[CONF_MAX]))
    if (min_span := config[CONF_MIN_SPAN]) != 1.0:
        cg.add(var.set_min_span(min_span))
    if (style := config[CONF_STYLE]) != "LINE":
        cg.add(var.set_style(GRAPH_STYLE[style]))
    if (lw := config[CONF_LINE_WIDTH]) != 1.25:
        cg.add(var.set_line_width(lw))
    if (fa := config[CONF_FILL_ALPHA]) != 0.35:
        cg.add(var.set_fill_alpha(fa))
    if not config[CONF_SHOW_CURRENT_DOT]:
        cg.add(var.set_show_current_dot(False))
    if bg := config.get(CONF_BACKGROUND):
        cg.add(var.set_background_color(await color.color_to_code(bg)))
    if grid := config.get(CONF_GRID_COLOR):
        cg.add(var.set_grid_color(await color.color_to_code(grid)))

    await binding.apply_color_binding(
        config[CONF_COLOR],
        var.set_color,
        var.set_color_scheme,
        var.set_color_map,
        lambda src: cg.RawExpression(
            f"esphome::elements::bind_color_source({var}->color_binding(), {src})"
        ),
    )
    if (cdir := config[CONF_COLOR_DIRECTION]) != "VERTICAL":
        cg.add(var.set_color_direction(rectangle_element.GRADIENT_DIRECTION[cdir]))
    return var


element_registry.register_element("graph", GRAPH_ELEMENT_SCHEMA, graph_element_to_code)
