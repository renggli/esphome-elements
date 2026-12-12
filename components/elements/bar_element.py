import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import CONF_ID

from . import binding, color, element, element_registry, rectangle_element, shared, smoothing

CONF_BACKGROUND = "background"
CONF_BORDER_RADIUS = "border_radius"
CONF_CURVE = "curve"
CONF_DIRECTION = "direction"
CONF_FILL = "fill"
CONF_FILL_DIRECTION = "fill_direction"
CONF_GAP = "gap"
CONF_LAMBDA = "lambda"
CONF_MAX = "max"
CONF_MIN = "min"
CONF_REVERSE = "reverse"
CONF_SEGMENTS = "segments"
CONF_SENSOR = "sensor"
CONF_SMOOTHING = "smoothing"
CONF_TIP_COLOR = "tip_color"
CONF_TIP_WIDTH = "tip_width"
CONF_VALUE = "value"

BarDirection = shared.elements_ns.enum("BarDirection", is_class=True)

BAR_DIRECTION = {
    "HORIZONTAL": BarDirection.HORIZONTAL,
    "VERTICAL": BarDirection.VERTICAL,
}

BarElement = shared.elements_ns.class_("BarElement", element.Element)
BarElementRef = BarElement.operator("ref")


def _validate_bar(config):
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


BAR_ELEMENT_SCHEMA = cv.All(
    element.ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(BarElement),
            cv.Optional(CONF_VALUE): shared.finite_float,
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_LAMBDA): cv.returning_lambda,
            cv.Optional(CONF_CURVE): binding.CURVE_SCHEMA,
            cv.Optional(CONF_SMOOTHING): smoothing.SMOOTHING_SCHEMA,
            cv.Optional(CONF_MIN, default=0.0): shared.finite_float,
            cv.Optional(CONF_MAX, default=1.0): shared.finite_float,
            cv.Optional(CONF_DIRECTION, default="HORIZONTAL"): cv.enum(
                BAR_DIRECTION, upper=True
            ),
            cv.Optional(CONF_REVERSE, default=False): cv.boolean,
            cv.Optional(CONF_FILL, default="#ffffff"): binding.color_binding_schema(
                allow_scheme=True
            ),
            cv.Optional(CONF_FILL_DIRECTION): cv.enum(
                rectangle_element.GRADIENT_DIRECTION, upper=True
            ),
            cv.Optional(CONF_BACKGROUND): binding.color_binding_schema(
                allow_scheme=True
            ),
            cv.Optional(CONF_SEGMENTS, default=0): cv.int_range(min=0, max=64),
            cv.Optional(CONF_GAP, default=1): cv.int_range(min=0),
            cv.Optional(CONF_TIP_COLOR): color.COLOR_SCHEMA,
            cv.Optional(CONF_TIP_WIDTH, default=2.0): shared.finite_float_range(min=0.0),
            cv.Optional(CONF_BORDER_RADIUS, default=0): cv.int_range(min=0),
        }
    ),
    _validate_bar,
)


async def bar_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if CONF_VALUE in config:
        cg.add(var.set_value(config[CONF_VALUE]))
    if CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        cg.add(var.set_value_fn(binding.sensor_float_lambda(sens)))
    if conf := config.get(CONF_LAMBDA):
        value = await cg.process_lambda(
            conf,
            [(BarElementRef, "element")],
            return_type=cg.float_,
        )
        cg.add(var.set_lambda(value))
    if conf := config.get(CONF_CURVE):
        arr_expr, count = binding.curve_to_code(conf)
        cg.add(var.set_value_curve(arr_expr, count))
    if conf := config.get(CONF_SMOOTHING):
        cg.add(var.set_smoothing(smoothing.smoothing_to_code(conf)))
    if (min_val := config[CONF_MIN]) != 0.0:
        cg.add(var.set_min(min_val))
    if (max_val := config[CONF_MAX]) != 1.0:
        cg.add(var.set_max(max_val))
    if (direction := config[CONF_DIRECTION]) != "HORIZONTAL":
        cg.add(var.set_direction(BAR_DIRECTION[direction]))
    if config[CONF_REVERSE]:
        cg.add(var.set_reverse(True))
    if conf := config.get(CONF_FILL):
        await binding.apply_color_binding(
            conf,
            var.set_fill_color,
            var.set_fill_scheme,
            var.set_fill_map,
            lambda src: cg.RawExpression(
                f"esphome::elements::bind_color_source({var}->fill_binding(), {src})"
            ),
        )
    fill_dir = config.get(CONF_FILL_DIRECTION)
    if fill_dir is None and direction == "VERTICAL":
        fill_dir = "VERTICAL"
    if fill_dir is not None and fill_dir != "HORIZONTAL":
        cg.add(var.set_fill_direction(rectangle_element.GRADIENT_DIRECTION[fill_dir]))
    if conf := config.get(CONF_BACKGROUND):
        await binding.apply_color_binding(
            conf,
            var.set_background_color,
            var.set_background_scheme,
            var.set_background_map,
            lambda src: cg.RawExpression(
                f"esphome::elements::bind_color_source({var}->background_binding(), {src})"
            ),
        )
    if (segments := config[CONF_SEGMENTS]) != 0:
        cg.add(var.set_segments(segments))
    if (gap := config[CONF_GAP]) != 1:
        cg.add(var.set_gap(gap))
    if conf := config.get(CONF_TIP_COLOR):
        cg.add(var.set_tip_color(await color.color_to_code(conf)))
    if (tip_width := config[CONF_TIP_WIDTH]) != 2.0:
        cg.add(var.set_tip_width(tip_width))
    if (border_radius := config[CONF_BORDER_RADIUS]) != 0:
        cg.add(var.set_border_radius(border_radius))
    return var


element_registry.register_element("bar", BAR_ELEMENT_SCHEMA, bar_element_to_code)
