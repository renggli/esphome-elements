import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor, text_sensor
from esphome.const import CONF_ID

from . import binding, color, element, element_registry, geometry, rectangle_element, shared

CONF_ALIGN = "align"
CONF_ANCHOR = "anchor"
CONF_BACKGROUND_COLOR = "background_color"
CONF_COLOR = "color"
CONF_COLOR_DIRECTION = "color_direction"
CONF_FONT = "font"
CONF_FONT_SIZE = "font_size"
CONF_ELLIPSIS = "ellipsis"
CONF_FONT = "font"
CONF_FONT_SIZE = "font_size"
CONF_FORMAT = "format"
CONF_GLOW_ALPHA = "glow_alpha"
CONF_GLOW_COLOR = "glow_color"
CONF_GLOW_RADIUS = "glow_radius"
CONF_LAMBDA = "lambda"
CONF_LETTER_SPACING = "letter_spacing"
CONF_LINE_SPACING = "line_spacing"
CONF_MAX_LINES = "max_lines"
CONF_OUTLINE_COLOR = "outline_color"
CONF_OUTLINE_WIDTH = "outline_width"
CONF_SCROLL_EDGE_FADE = "scroll_edge_fade"
CONF_SCROLL_GAP = "scroll_gap"
CONF_SCROLL_MODE = "scroll_mode"
CONF_SCROLL_OVERFLOW_ONLY = "scroll_overflow_only"
CONF_SCROLL_OVERFLOW_PAUSE = "scroll_overflow_pause"
CONF_SCROLL_PAUSE = "scroll_pause"
CONF_SCROLL_SPEED = "scroll_speed"
CONF_SCROLL_STYLE = "scroll_style"
CONF_SENSOR = "sensor"
CONF_TEXT = "text"
CONF_TEXT_SENSOR = "text_sensor"
CONF_WEIGHT = "weight"
CONF_WRAP = "wrap"


def validate_font_ref(value):
    if isinstance(value, str) and value.strip().lower() == "stroke":
        return "stroke"
    return cv.use_id(None)(value)

# Scroll & Wrap Modes

ScrollMode = shared.elements_ns.enum("ScrollMode", is_class=True)
ScrollStyle = shared.elements_ns.enum("ScrollStyle", is_class=True)
WrapMode = shared.elements_ns.enum("WrapMode", is_class=True)

SCROLL_MODE = {
    "NONE": ScrollMode.NONE,
    "LEFT_TO_RIGHT": ScrollMode.LEFT_TO_RIGHT,
    "RIGHT_TO_LEFT": ScrollMode.RIGHT_TO_LEFT,
    "BOTTOM_TO_TOP": ScrollMode.BOTTOM_TO_TOP,
    "TOP_TO_BOTTOM": ScrollMode.TOP_TO_BOTTOM,
}

SCROLL_STYLE = {
    "RESET": ScrollStyle.RESET,
    "MARQUEE": ScrollStyle.MARQUEE,
    "BOUNCE": ScrollStyle.BOUNCE,
}

WRAP_MODE = {
    "NONE": WrapMode.NONE,
    "WORD": WrapMode.WORD,
    "CHAR": WrapMode.CHAR,
}

# Text Element

TextElement = shared.elements_ns.class_("TextElement", element.Element)
TextElementRef = TextElement.operator("ref")


def _validate_text(config):
    sources = [
        k for k in (CONF_TEXT, CONF_LAMBDA, CONF_SENSOR, CONF_TEXT_SENSOR) if k in config
    ]
    if len(sources) > 1:
        raise cv.Invalid(
            f"At most one of '{CONF_TEXT}', '{CONF_LAMBDA}', '{CONF_SENSOR}', or '{CONF_TEXT_SENSOR}' may be specified"
        )
    if CONF_FORMAT in config and CONF_SENSOR not in config:
        raise cv.Invalid(f"'{CONF_FORMAT}' requires '{CONF_SENSOR}'")
    return config


TEXT_ELEMENT_SCHEMA = cv.All(
    element.ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(TextElement),
            cv.Required(CONF_FONT): validate_font_ref,
            cv.Optional(CONF_TEXT): cv.string,
            cv.Optional(CONF_LAMBDA): cv.returning_lambda,
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_FORMAT): cv.string,
            cv.Optional(CONF_TEXT_SENSOR): cv.use_id(text_sensor.TextSensor),
            cv.Optional(CONF_COLOR, default="#ffffff"): binding.color_binding_schema(
                allow_scheme=True
            ),
            cv.Optional(CONF_COLOR_DIRECTION, default="HORIZONTAL"): cv.enum(
                rectangle_element.GRADIENT_DIRECTION, upper=True, space="_"
            ),
            cv.Optional(CONF_BACKGROUND_COLOR): color.COLOR_SCHEMA,
            cv.Optional(CONF_FONT_SIZE): shared.finite_float_range(min=1.0),
            cv.Optional(CONF_WEIGHT): cv.float_range(min=-4.0, max=4.0),
            cv.Optional(CONF_LETTER_SPACING): cv.float_range(min=-8.0, max=16.0),
            cv.Optional(CONF_OUTLINE_COLOR): color.COLOR_SCHEMA,
            cv.Optional(CONF_OUTLINE_WIDTH): cv.float_range(min=0.0, max=8.0),
            cv.Optional(CONF_GLOW_COLOR): color.COLOR_SCHEMA,
            cv.Optional(CONF_GLOW_RADIUS): cv.float_range(min=0.0, max=16.0),
            cv.Optional(CONF_GLOW_ALPHA): cv.float_range(min=0.0, max=1.0),
            cv.Optional(CONF_ANCHOR, default={}): geometry.anchor_schema(),
            cv.Optional(CONF_ALIGN, default="CENTER"): cv.enum(
                geometry.ALIGN, upper=True, space="_"
            ),
            cv.Optional(CONF_WRAP, default="NONE"): cv.enum(
                WRAP_MODE, upper=True, space="_"
            ),
            cv.Optional(CONF_LINE_SPACING, default=0.0): shared.finite_float,
            cv.Optional(CONF_MAX_LINES): cv.int_range(min=1),
            cv.Optional(CONF_ELLIPSIS, default=False): cv.boolean,
            cv.Optional(CONF_SCROLL_MODE): cv.enum(SCROLL_MODE, upper=True, space="_"),
            cv.Optional(CONF_SCROLL_STYLE, default="RESET"): cv.enum(
                SCROLL_STYLE, upper=True, space="_"
            ),
            cv.Optional(CONF_SCROLL_SPEED): shared.finite_float_range(min=0.0),
            cv.Optional(CONF_SCROLL_GAP, default=8.0): shared.finite_float_range(min=0.0),
            cv.Optional(CONF_SCROLL_PAUSE): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_SCROLL_EDGE_FADE, default=0.0): shared.finite_float_range(
                min=0.0
            ),
            cv.Optional(CONF_SCROLL_OVERFLOW_ONLY, default=False): cv.boolean,
            cv.Optional(
                CONF_SCROLL_OVERFLOW_PAUSE
            ): cv.positive_time_period_milliseconds,
        }
    ),
    _validate_text,
)


async def text_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if (conf := config.get(CONF_FONT)) == "stroke":
        cg.add(
            var.set_font(
                cg.RawExpression("&esphome::elements::StrokeFont::instance()")
            )
        )
    elif conf is not None:
        value = await cg.get_variable(conf)
        cg.add(var.set_font(value))
    if CONF_TEXT in config:
        cg.add(var.set_text(config[CONF_TEXT]))
    if conf := config.get(CONF_LAMBDA):
        value = await cg.process_lambda(
            conf,
            [(TextElementRef, "element")],
            return_type=cg.std_string,
        )
        cg.add(var.set_lambda(value))
    if CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        fmt = config.get(CONF_FORMAT, "%.1f")
        fmt_lit = cg.safe_exp(fmt)
        cg.add(
            var.set_text_fn(
                cg.RawExpression(
                    f"[]() -> std::string {{ return ({sens})->has_state() ? esphome::elements::format_sensor_value({fmt_lit}, static_cast<float>(({sens})->state)) : std::string(); }}"
                )
            )
        )
        cg.add(var.set_color_float_source(binding.sensor_float_lambda(sens)))
    if CONF_TEXT_SENSOR in config:
        ts = await cg.get_variable(config[CONF_TEXT_SENSOR])
        cg.add(
            var.set_text_fn(
                cg.RawExpression(
                    f"[]() -> std::string {{ return ({ts})->has_state() ? ({ts})->state : std::string(); }}"
                )
            )
        )
    if conf := config.get(CONF_COLOR):
        if binding.is_color_map_binding(conf):
            await binding.apply_color_binding(
                conf,
                var.set_color,
                var.set_color_scheme,
                var.set_color_map,
                lambda src: cg.RawExpression(
                    f"esphome::elements::bind_color_source({var}->color_binding(), {src})"
                ),
            )
        elif color.is_solid_static_scheme(conf):
            cg.add(var.set_color(await color.color_to_code(conf[color.CONF_COLOR])))
        else:
            cg.add(var.set_color_scheme(await color.color_scheme_to_code(conf)))
    if (conf := config.get(CONF_COLOR_DIRECTION)) and conf != "HORIZONTAL":
        cg.add(var.set_color_direction(rectangle_element.GRADIENT_DIRECTION[conf]))
    if conf := config.get(CONF_BACKGROUND_COLOR):
        value = await color.color_to_code(conf)
        cg.add(var.set_background_color(value))
    if (conf := config.get(CONF_FONT_SIZE)) is not None:
        cg.add(var.set_font_size(conf))
    if (conf := config.get(CONF_WEIGHT)) is not None:
        cg.add(var.set_weight(conf))
    if (conf := config.get(CONF_LETTER_SPACING)) is not None:
        cg.add(var.set_letter_spacing(conf))
    if conf := config.get(CONF_OUTLINE_COLOR):
        cg.add(var.set_outline_color(await color.color_to_code(conf)))
    if (conf := config.get(CONF_OUTLINE_WIDTH)) is not None:
        cg.add(var.set_outline_width(conf))
    if conf := config.get(CONF_GLOW_COLOR):
        cg.add(var.set_glow_color(await color.color_to_code(conf)))
    if (conf := config.get(CONF_GLOW_RADIUS)) is not None:
        cg.add(var.set_glow_radius(conf))
    if (conf := config.get(CONF_GLOW_ALPHA)) is not None:
        cg.add(var.set_glow_alpha(conf))
    if conf := config.get(CONF_ANCHOR):
        value = await geometry.anchor_to_code(conf)
        cg.add(var.set_anchor(value))
    if conf := config.get(CONF_ALIGN):
        cg.add(var.set_align(conf))
    if (conf := config.get(CONF_WRAP)) and str(conf) != str(WrapMode.NONE):
        cg.add(var.set_wrap(conf))
    if (conf := config.get(CONF_LINE_SPACING)) is not None and conf != 0.0:
        cg.add(var.set_line_spacing(conf))
    if (conf := config.get(CONF_MAX_LINES)) is not None:
        cg.add(var.set_max_lines(conf))
    if config.get(CONF_ELLIPSIS):
        cg.add(var.set_ellipsis(True))
    if conf := config.get(CONF_SCROLL_MODE):
        cg.add(var.set_scroll_mode(conf))
    if (conf := config.get(CONF_SCROLL_STYLE)) and str(conf) != str(ScrollStyle.RESET):
        cg.add(var.set_scroll_style(conf))
    if (conf := config.get(CONF_SCROLL_SPEED)) is not None:
        cg.add(var.set_scroll_speed(conf))
    if (conf := config.get(CONF_SCROLL_GAP)) is not None and conf != 8.0:
        cg.add(var.set_scroll_gap(conf))
    if (conf := config.get(CONF_SCROLL_PAUSE)) and conf.total_milliseconds > 0:
        cg.add(var.set_scroll_pause(conf))
    if (conf := config.get(CONF_SCROLL_EDGE_FADE)) is not None and conf > 0.0:
        cg.add(var.set_scroll_edge_fade(conf))
    if config.get(CONF_SCROLL_OVERFLOW_ONLY):
        cg.add(var.set_scroll_overflow_only(True))
    if (conf := config.get(CONF_SCROLL_OVERFLOW_PAUSE)) and conf.total_milliseconds > 0:
        cg.add(var.set_scroll_overflow_pause(conf))
    return var


element_registry.register_element("text", TEXT_ELEMENT_SCHEMA, text_element_to_code)
