import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import time
from esphome.const import CONF_ID

from . import color, element, element_registry, shared

CONF_BACKGROUND_COLOR = "background_color"
CONF_BORDER_COLOR = "border_color"
CONF_BORDER_WIDTH = "border_width"
CONF_CENTER_COLOR = "center_color"
CONF_CENTER_RADIUS = "center_radius"
CONF_COLOR = "color"
CONF_END = "end"
CONF_HOUR_HAND = "hour_hand"
CONF_HOUR_MARKERS = "hour_markers"
CONF_MINUTE_HAND = "minute_hand"
CONF_MINUTE_MARKERS = "minute_markers"
CONF_PAUSE = "pause"
CONF_QUARTER_MARKERS = "quarter_markers"
CONF_SECOND_HAND = "second_hand"
CONF_SMOOTH = "smooth"
CONF_START = "start"
CONF_TIME = "time"
CONF_TIP_RADIUS = "tip_radius"
CONF_TIP_WIDTH = "tip_width"
CONF_VISIBLE = "visible"
CONF_WIDTH = "width"

# Clock options

ClockOptions = shared.elements_ns.class_("ClockOptions")


def _validate_pause(value):
    period = cv.positive_time_period_milliseconds(value)
    if period.total_milliseconds > 30000:
        raise cv.Invalid(
            f"'{CONF_PAUSE}' must be at most 30000ms (got {period.total_milliseconds}ms)"
        )
    return period


def clock_options_schema(
    start,
    end,
    default_color,
    width=0.05,
    tip_width=None,
    tip_radius=None,
    visible=True,
    smooth=None,
    pause=None,
):
    default_tip_width = width if tip_width is None else tip_width

    def _resolve_tip_width(config):
        if isinstance(config, dict) and CONF_WIDTH in config and CONF_TIP_WIDTH not in config:
            config = dict(config)
            config[CONF_TIP_WIDTH] = config[CONF_WIDTH]
        return config

    fields = {
        cv.Optional(CONF_START, default=start): shared.finite_float_range(-1, 1),
        cv.Optional(CONF_END, default=end): shared.finite_float_range(-1, 1),
        cv.Optional(CONF_WIDTH, default=width): shared.finite_float_range(0, 1),
        cv.Optional(CONF_TIP_WIDTH, default=default_tip_width): shared.finite_float_range(0, 1),
        cv.Optional(CONF_COLOR, default=default_color): color.COLOR_SCHEMA,
        cv.Optional(CONF_VISIBLE, default=visible): cv.boolean,
    }
    if tip_radius is not None:
        fields[cv.Optional(CONF_TIP_RADIUS, default=tip_radius)] = shared.finite_float_range(0, 1)
    if smooth is not None:
        fields[cv.Optional(CONF_SMOOTH, default=smooth)] = cv.boolean
    if pause is not None:
        fields[cv.Optional(CONF_PAUSE, default=pause)] = _validate_pause
    return cv.All(_resolve_tip_width, cv.Schema(fields))


async def clock_options_to_code(config):
    pause = config.get(CONF_PAUSE)
    pause_ms = int(pause.total_milliseconds) if pause is not None else 0
    return cg.StructInitializer(
        ClockOptions,
        (CONF_START, config.get(CONF_START)),
        (CONF_END, config.get(CONF_END)),
        (CONF_WIDTH, config.get(CONF_WIDTH)),
        (CONF_TIP_WIDTH, config.get(CONF_TIP_WIDTH)),
        (CONF_TIP_RADIUS, config.get(CONF_TIP_RADIUS, 0.0)),
        (CONF_COLOR, await color.color_to_code(config.get(CONF_COLOR))),
        (CONF_VISIBLE, config.get(CONF_VISIBLE)),
        (CONF_SMOOTH, config.get(CONF_SMOOTH) or False),
        ("pause_ms", pause_ms),
    )


# Clock Element

ClockElement = shared.elements_ns.class_("ClockElement", element.Element)

CLOCK_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(ClockElement),
        cv.Required(CONF_TIME): cv.use_id(time.RealTimeClock),
        cv.Optional(CONF_BACKGROUND_COLOR): color.COLOR_SCHEMA,
        cv.Optional(CONF_BORDER_COLOR): color.COLOR_SCHEMA,
        cv.Optional(CONF_BORDER_WIDTH, default=0.04): shared.finite_float_range(0, 1),
        cv.Optional(CONF_CENTER_COLOR): color.COLOR_SCHEMA,
        cv.Optional(CONF_CENTER_RADIUS, default=0.055): shared.finite_float_range(0, 1),
        cv.Optional(CONF_MINUTE_MARKERS, default={}): clock_options_schema(
            0.88, 0.96, "#cccccc", width=0.025, visible=False
        ),
        cv.Optional(CONF_HOUR_MARKERS, default={}): clock_options_schema(
            0.72, 0.96, "#ffffff", width=0.070
        ),
        cv.Optional(CONF_QUARTER_MARKERS, default={}): clock_options_schema(
            0.72, 0.96, "#ffffff", width=0.070
        ),
        cv.Optional(CONF_SECOND_HAND, default={}): clock_options_schema(
            -0.30,
            0.65,
            "#e51919",
            width=0.032,
            tip_width=0.028,
            tip_radius=0.105,
            smooth=True,
            pause="1500ms",
        ),
        cv.Optional(CONF_MINUTE_HAND, default={}): clock_options_schema(
            -0.24, 0.90, "#ffffff", width=0.095, tip_width=0.062, smooth=False
        ),
        cv.Optional(CONF_HOUR_HAND, default={}): clock_options_schema(
            -0.22, 0.62, "#ffffff", width=0.115, tip_width=0.085, smooth=True
        ),
    }
)


async def clock_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if conf := config.get(CONF_TIME):
        value = await cg.get_variable(conf)
        cg.add(var.set_time(value))
    if conf := config.get(CONF_BACKGROUND_COLOR):
        cg.add(var.set_background_color(await color.color_to_code(conf)))
    if conf := config.get(CONF_BORDER_COLOR):
        cg.add(var.set_border_color(await color.color_to_code(conf)))
    if (border_width := config.get(CONF_BORDER_WIDTH, 0.04)) != 0.04:
        cg.add(var.set_border_width(border_width))
    if conf := config.get(CONF_CENTER_COLOR):
        cg.add(var.set_center_color(await color.color_to_code(conf)))
    if (center_radius := config.get(CONF_CENTER_RADIUS, 0.055)) != 0.055:
        cg.add(var.set_center_radius(center_radius))
    for key in [
        CONF_MINUTE_MARKERS,
        CONF_HOUR_MARKERS,
        CONF_QUARTER_MARKERS,
        CONF_SECOND_HAND,
        CONF_MINUTE_HAND,
        CONF_HOUR_HAND,
    ]:
        if conf := config.get(key):
            value = await clock_options_to_code(conf)
            cg.add(getattr(var, "set_" + key)(value))
    return var


element_registry.register_element("clock", CLOCK_ELEMENT_SCHEMA, clock_element_to_code)
