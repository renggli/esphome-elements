import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

from . import shared
from . import element
from . import element_registry
from . import geometry

CONF_ALL = "all"
CONF_BOTTOM = "bottom"
CONF_COUNT = "count"
CONF_DURATION = "duration"
CONF_ELEMENT = "element"
CONF_HORIZONTAL = "horizontal"
CONF_LEFT = "left"
CONF_MAX_DURATION = "max_duration"
CONF_MIN_DURATION = "min_duration"
CONF_RIGHT = "right"
CONF_TOP = "top"
CONF_VERTICAL = "vertical"

# Abstract Delegate Element

DelegateElement = shared.elements_ns.class_("DelegateElement", element.Element)

DELEGATE_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.Required(CONF_ELEMENT): element_registry.TYPED_ELEMENT_SCHEMA,
    }
)


async def delegate_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if conf := config.get(CONF_ELEMENT):
        typed_element = await element_registry.typed_element_to_code(
            conf, component, var
        )
        cg.add(var.set_element(typed_element))
    return var


# Timeout Element

TimeoutElement = shared.elements_ns.class_("TimeoutElement", DelegateElement)


def _validate_timeout(config):
    has_duration = CONF_DURATION in config
    has_min = CONF_MIN_DURATION in config
    has_max = CONF_MAX_DURATION in config
    if not (has_duration or has_min or has_max):
        raise cv.Invalid(
            f"At least one of '{CONF_DURATION}', '{CONF_MIN_DURATION}', or '{CONF_MAX_DURATION}' must be specified"
        )
    if has_duration and (has_min or has_max):
        raise cv.Invalid(
            f"'{CONF_DURATION}' cannot be combined with '{CONF_MIN_DURATION}' or '{CONF_MAX_DURATION}'"
        )
    if has_min and has_max and config[CONF_MIN_DURATION] > config[CONF_MAX_DURATION]:
        raise cv.Invalid(
            f"'{CONF_MIN_DURATION}' must be less than or equal to '{CONF_MAX_DURATION}'"
        )
    return config


TIMEOUT_ELEMENT_SCHEMA = cv.All(
    DELEGATE_ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(TimeoutElement),
            cv.Optional(CONF_DURATION): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MIN_DURATION): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MAX_DURATION): cv.positive_time_period_milliseconds,
        }
    ),
    _validate_timeout,
)


async def timeout_element_to_code(config, component, parent):
    var = await delegate_element_to_code(config, component, parent)
    if CONF_DURATION in config:
        cg.add(var.set_duration(config[CONF_DURATION]))
    if CONF_MIN_DURATION in config:
        cg.add(var.set_min_duration(config[CONF_MIN_DURATION]))
    if CONF_MAX_DURATION in config:
        cg.add(var.set_max_duration(config[CONF_MAX_DURATION]))
    return var


element_registry.register_element(
    "timeout", TIMEOUT_ELEMENT_SCHEMA, timeout_element_to_code
)


# Repeat Element

RepeatElement = shared.elements_ns.class_("RepeatElement", DelegateElement)

REPEAT_ELEMENT_SCHEMA = DELEGATE_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(RepeatElement),
        cv.Optional(CONF_COUNT, default=1): cv.int_range(min=1),
    }
)


async def repeat_element_to_code(config, component, parent):
    var = await delegate_element_to_code(config, component, parent)
    if CONF_COUNT in config:
        cg.add(var.set_count(config[CONF_COUNT]))
    return var


element_registry.register_element(
    "repeat", REPEAT_ELEMENT_SCHEMA, repeat_element_to_code
)


# Padding Element

PaddingElement = shared.elements_ns.class_("PaddingElement", DelegateElement)

PADDING_ELEMENT_SCHEMA = cv.All(
    DELEGATE_ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(PaddingElement),
            cv.Optional(CONF_ALL): cv.int_range(min=0),
            cv.Optional(CONF_HORIZONTAL): cv.int_range(min=0),
            cv.Optional(CONF_VERTICAL): cv.int_range(min=0),
            cv.Optional(CONF_TOP): cv.int_range(min=0),
            cv.Optional(CONF_RIGHT): cv.int_range(min=0),
            cv.Optional(CONF_BOTTOM): cv.int_range(min=0),
            cv.Optional(CONF_LEFT): cv.int_range(min=0),
        }
    ),
    cv.has_at_least_one_key(
        CONF_ALL,
        CONF_HORIZONTAL,
        CONF_VERTICAL,
        CONF_TOP,
        CONF_RIGHT,
        CONF_BOTTOM,
        CONF_LEFT,
    ),
)


async def padding_element_to_code(config, component, parent):
    var = await delegate_element_to_code(config, component, parent)
    base = config.get(CONF_ALL, 0)
    vert = config.get(CONF_VERTICAL, base)
    horiz = config.get(CONF_HORIZONTAL, base)
    top = config.get(CONF_TOP, vert)
    right = config.get(CONF_RIGHT, horiz)
    bottom = config.get(CONF_BOTTOM, vert)
    left = config.get(CONF_LEFT, horiz)
    cg.add(var.set_insets(geometry.insets_to_code(top, right, bottom, left)))
    return var


element_registry.register_element(
    "padding", PADDING_ELEMENT_SCHEMA, padding_element_to_code
)
