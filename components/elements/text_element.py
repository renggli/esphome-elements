import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import font, time
from esphome.const import CONF_ID

from . import shared
from . import element
from . import element_registry
from . import color
from . import geometry
from . import rectangle_element

CONF_ALIGN = "align"
CONF_ANCHOR = "anchor"
CONF_BACKGROUND_COLOR = "background_color"
CONF_COLOR = "color"
CONF_COLOR_DIRECTION = "color_direction"
CONF_COLOR_SCHEME = "color_scheme"
CONF_FONT = "font"
CONF_FONT_SIZE = "font_size"
CONF_FORMAT = "format"
CONF_GLOW_ALPHA = "glow_alpha"
CONF_GLOW_COLOR = "glow_color"
CONF_GLOW_RADIUS = "glow_radius"
CONF_LAMBDA = "lambda"
CONF_LETTER_SPACING = "letter_spacing"
CONF_OUTLINE_COLOR = "outline_color"
CONF_OUTLINE_WIDTH = "outline_width"
CONF_SCROLL_MODE = "scroll_mode"
CONF_SCROLL_OVERFLOW_ONLY = "scroll_overflow_only"
CONF_SCROLL_OVERFLOW_PAUSE = "scroll_overflow_pause"
CONF_SCROLL_SPEED = "scroll_speed"
CONF_TEXT = "text"
CONF_TIME = "time"
CONF_WEIGHT = "weight"


def validate_font_ref(value):
    if isinstance(value, str) and value.strip().lower() == "stroke":
        return "stroke"
    return cv.use_id(None)(value)

# Scroll Mode

ScrollMode = shared.elements_ns.enum("ScrollMode", is_class=True)

SCROLL_MODE = {
    "NONE": ScrollMode.NONE,
    "LEFT_TO_RIGHT": ScrollMode.LEFT_TO_RIGHT,
    "RIGHT_TO_LEFT": ScrollMode.RIGHT_TO_LEFT,
    "BOTTOM_TO_TOP": ScrollMode.BOTTOM_TO_TOP,
    "TOP_TO_BOTTOM": ScrollMode.TOP_TO_BOTTOM,
}

# Abstract Text Element

TextElement = shared.elements_ns.class_("TextElement", element.Element)

TEXT_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.Required(CONF_FONT): validate_font_ref,
        cv.Optional(CONF_COLOR, default="#ffffff"): color.COLOR_SCHEMA,
        cv.Optional(CONF_COLOR_SCHEME): color.COLOR_SCHEME_SCHEMA,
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
        cv.Optional(CONF_SCROLL_MODE): cv.enum(SCROLL_MODE, upper=True, space="_"),
        cv.Optional(CONF_SCROLL_SPEED): shared.finite_float_range(min=0.0),
        cv.Optional(CONF_SCROLL_OVERFLOW_ONLY, default=False): cv.boolean,
        cv.Optional(CONF_SCROLL_OVERFLOW_PAUSE): cv.positive_time_period_milliseconds,
    }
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
    if conf := config.get(CONF_COLOR):
        value = await color.color_to_code(conf)
        cg.add(var.set_color(value))
    if conf := config.get(CONF_COLOR_SCHEME):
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
    if conf := config.get(CONF_SCROLL_MODE):
        cg.add(var.set_scroll_mode(conf))
    if (conf := config.get(CONF_SCROLL_SPEED)) is not None:
        cg.add(var.set_scroll_speed(conf))
    if config.get(CONF_SCROLL_OVERFLOW_ONLY):
        cg.add(var.set_scroll_overflow_only(True))
    if (conf := config.get(CONF_SCROLL_OVERFLOW_PAUSE)) and conf.total_milliseconds > 0:
        cg.add(var.set_scroll_overflow_pause(conf))
    return var


# Static Text Element

StaticTextElement = shared.elements_ns.class_("StaticTextElement", TextElement)

STATIC_TEXT_ELEMENT_SCHEMA = TEXT_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(StaticTextElement),
        cv.Optional(CONF_TEXT): cv.string,
    }
)


async def static_text_element_to_code(config, component, parent):
    var = await text_element_to_code(config, component, parent)
    if conf := config.get(CONF_TEXT):
        cg.add(var.set_text(conf))
    return var


element_registry.register_element(
    "static_text", STATIC_TEXT_ELEMENT_SCHEMA, static_text_element_to_code
)

# Dynamic Text Element

DynamicTextElement = shared.elements_ns.class_("DynamicTextElement", TextElement)
DynamicTextRef = DynamicTextElement.operator("ref")

DYNAMIC_TEXT_ELEMENT_SCHEMA = TEXT_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(DynamicTextElement),
        cv.Required(CONF_LAMBDA): cv.returning_lambda,
    }
)


async def dynamic_text_element_to_code(config, component, parent):
    var = await text_element_to_code(config, component, parent)
    if conf := config.get(CONF_LAMBDA):
        value = await cg.process_lambda(
            conf,
            [(DynamicTextRef, "element")],
            return_type=cg.std_string,
        )
        cg.add(var.set_lambda(value))
    return var


element_registry.register_element(
    "dynamic_text", DYNAMIC_TEXT_ELEMENT_SCHEMA, dynamic_text_element_to_code
)

# Time Text Element

TimeTextElement = shared.elements_ns.class_("TimeTextElement", TextElement)

TIME_TEXT_ELEMENT_SCHEMA = TEXT_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(TimeTextElement),
        cv.Required(CONF_TIME): cv.use_id(time.RealTimeClock),
        cv.Optional(CONF_FORMAT, default="%H:%M:%S"): cv.string,
    }
)


async def time_text_element_to_code(config, component, parent):
    var = await text_element_to_code(config, component, parent)
    if conf := config.get(CONF_TIME):
        value = await cg.get_variable(conf)
        cg.add(var.set_time(value))
    if conf := config.get(CONF_FORMAT):
        cg.add(var.set_format(conf))
    return var


element_registry.register_element(
    "time_text", TIME_TEXT_ELEMENT_SCHEMA, time_text_element_to_code
)
