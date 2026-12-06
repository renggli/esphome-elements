import esphome.config_validation as cv
import esphome.codegen as cg
from esphome.const import CONF_ID

from . import shared
from . import element
from . import element_registry

CONF_ELEMENTS = "elements"
CONF_ELEMENT = "element"
CONF_ACTIVE_MODE = "active_mode"
CONF_COMPLETE_MODE = "complete_mode"
CONF_DIRECTION = "direction"
CONF_GAP = "gap"
CONF_JUSTIFY_CONTENT = "justify_content"
CONF_COLLAPSE_INACTIVE = "collapse_inactive"
CONF_BLEND_MODE = "blend_mode"
CONF_OPACITY = "opacity"
CONF_FLEX = "flex"
CONF_FLEX_GROW = "flex_grow"
CONF_FLEX_SHRINK = "flex_shrink"
CONF_FLEX_BASIS = "flex_basis"

# Active Mode

ActiveMode = shared.elements_ns.enum("ActiveMode", is_class=True)

ACTIVE_MODE = {
    "ALWAYS": ActiveMode.ALWAYS,
    "ANY": ActiveMode.ANY,
    "ALL": ActiveMode.ALL,
    "NEVER": ActiveMode.NEVER,
}

# Complete Mode

CompleteMode = shared.elements_ns.enum("CompleteMode", is_class=True)

COMPLETE_MODE = {
    "ALL": CompleteMode.ALL,
    "ANY": CompleteMode.ANY,
    "NEVER": CompleteMode.NEVER,
}

# Flex Enums & Item

FlexDirection = shared.elements_ns.enum("FlexDirection", is_class=True)

FLEX_DIRECTION = {
    "ROW": FlexDirection.ROW,
    "COLUMN": FlexDirection.COLUMN,
}

JustifyContent = shared.elements_ns.enum("JustifyContent", is_class=True)

JUSTIFY_CONTENT = {
    "START": JustifyContent.START,
    "CENTER": JustifyContent.CENTER,
    "END": JustifyContent.END,
    "SPACE_BETWEEN": JustifyContent.SPACE_BETWEEN,
    "SPACE_AROUND": JustifyContent.SPACE_AROUND,
    "SPACE_EVENLY": JustifyContent.SPACE_EVENLY,
}

FlexItem = shared.elements_ns.class_("FlexItem")

# Abstract Container Element

ContainerElement = shared.elements_ns.class_("ContainerElement", element.Element)

CONTAINER_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.Required(CONF_ELEMENTS): cv.All(
            cv.ensure_list(element_registry.TYPED_ELEMENT_SCHEMA),
            cv.Length(min=1),
        ),
        cv.Optional(CONF_ACTIVE_MODE): cv.enum(ACTIVE_MODE, upper=True, space="_"),
        cv.Optional(CONF_COMPLETE_MODE): cv.enum(COMPLETE_MODE, upper=True, space="_"),
    }
)


async def container_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if elements_configs := config.get(CONF_ELEMENTS):
        for conf in elements_configs:
            element_var = await element_registry.typed_element_to_code(
                conf, component, var
            )
            cg.add(var.add_element(element_var))
    if conf := config.get(CONF_ACTIVE_MODE):
        cg.add(var.set_active_mode(conf))
    if CONF_COMPLETE_MODE in config:
        cg.add(var.set_complete_mode(config[CONF_COMPLETE_MODE]))
    return var


# Overlay Element

BlendMode = shared.elements_ns.enum("BlendMode", is_class=True)

BLEND_MODE = {
    "NORMAL": BlendMode.NORMAL,
    "ADD": BlendMode.ADD,
    "SCREEN": BlendMode.SCREEN,
    "MULTIPLY": BlendMode.MULTIPLY,
    "LIGHTEN": BlendMode.LIGHTEN,
    "DARKEN": BlendMode.DARKEN,
}

OverlayItem = shared.elements_ns.class_("OverlayItem")


def _validate_overlay_child(value):
    if not isinstance(value, dict):
        return element_registry.TYPED_ELEMENT_SCHEMA(value)

    child = dict(value)
    blend_mode = child.pop(CONF_BLEND_MODE, "NORMAL")
    opacity = child.pop(CONF_OPACITY, 1.0)

    blend_mode = cv.enum(BLEND_MODE, upper=True, space="_")(blend_mode)
    opacity = cv.float_range(min=0.0, max=1.0)(opacity)
    validated_child = element_registry.TYPED_ELEMENT_SCHEMA(child)

    return {
        CONF_ELEMENT: validated_child,
        CONF_BLEND_MODE: blend_mode,
        CONF_OPACITY: opacity,
    }


OverlayElement = shared.elements_ns.class_("OverlayElement", ContainerElement)

OVERLAY_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(OverlayElement),
        cv.Required(CONF_ELEMENTS): cv.All(
            cv.ensure_list(_validate_overlay_child),
            cv.Length(min=1),
        ),
        cv.Optional(CONF_ACTIVE_MODE): cv.enum(ACTIVE_MODE, upper=True, space="_"),
        cv.Optional(CONF_COMPLETE_MODE): cv.enum(COMPLETE_MODE, upper=True, space="_"),
    }
)


async def overlay_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    for conf in config.get(CONF_ELEMENTS, []):
        element_var = await element_registry.typed_element_to_code(
            conf[CONF_ELEMENT], component, var
        )
        blend_mode = conf[CONF_BLEND_MODE]
        opacity = int(round(conf[CONF_OPACITY] * 255))
        if blend_mode == "NORMAL" and opacity == 255:
            cg.add(var.add_element(element_var))
        else:
            item = cg.StructInitializer(
                OverlayItem,
                ("blend_mode", blend_mode),
                ("opacity", opacity),
            )
            cg.add(var.add_element(element_var, item))
    if conf := config.get(CONF_ACTIVE_MODE):
        cg.add(var.set_active_mode(conf))
    if CONF_COMPLETE_MODE in config:
        cg.add(var.set_complete_mode(config[CONF_COMPLETE_MODE]))
    return var


element_registry.register_element(
    "overlay", OVERLAY_ELEMENT_SCHEMA, overlay_element_to_code
)

# Flex Element (and horizontal / vertical shorthands)

FlexElement = shared.elements_ns.class_("FlexElement", ContainerElement)

_FLEX_GROW_VALIDATOR = cv.float_range(min=0.0)
_FLEX_BASIS_VALIDATOR = cv.int_range(min=0)


def _validate_flex_child(value):
    if not isinstance(value, dict):
        return element_registry.TYPED_ELEMENT_SCHEMA(value)

    child = dict(value)
    flex = child.pop(CONF_FLEX, None)
    flex_grow = child.pop(CONF_FLEX_GROW, None)
    flex_shrink = child.pop(CONF_FLEX_SHRINK, None)
    flex_basis = child.pop(CONF_FLEX_BASIS, None)

    if flex is not None and flex_grow is not None:
        raise cv.Invalid(f"'{CONF_FLEX}' cannot be combined with '{CONF_FLEX_GROW}'")

    if flex is not None:
        flex = _FLEX_GROW_VALIDATOR(flex)
    if flex_grow is not None:
        flex_grow = _FLEX_GROW_VALIDATOR(flex_grow)
    if flex_shrink is not None:
        flex_shrink = _FLEX_GROW_VALIDATOR(flex_shrink)
    if flex_basis is not None:
        flex_basis = _FLEX_BASIS_VALIDATOR(flex_basis)

    validated_child = element_registry.TYPED_ELEMENT_SCHEMA(child)

    basis = 0 if flex_basis is None else flex_basis
    shrink = 1.0 if flex_shrink is None else flex_shrink
    if flex is not None:
        grow = flex
    elif flex_grow is not None:
        grow = flex_grow
    else:
        grow = 0.0 if flex_basis is not None else 1.0

    return {
        CONF_ELEMENT: validated_child,
        CONF_FLEX_GROW: grow,
        CONF_FLEX_SHRINK: shrink,
        CONF_FLEX_BASIS: basis,
    }


FLEX_BASE_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(FlexElement),
        cv.Required(CONF_ELEMENTS): cv.All(
            cv.ensure_list(_validate_flex_child),
            cv.Length(min=1),
        ),
        cv.Optional(CONF_ACTIVE_MODE): cv.enum(ACTIVE_MODE, upper=True, space="_"),
        cv.Optional(CONF_COMPLETE_MODE): cv.enum(COMPLETE_MODE, upper=True, space="_"),
        cv.Optional(CONF_GAP, default=0): cv.int_range(min=0),
        cv.Optional(CONF_JUSTIFY_CONTENT, default="START"): cv.enum(
            JUSTIFY_CONTENT, upper=True, space="_"
        ),
        cv.Optional(CONF_COLLAPSE_INACTIVE, default=True): cv.boolean,
    }
)

FLEX_ELEMENT_SCHEMA = FLEX_BASE_SCHEMA.extend(
    {
        cv.Optional(CONF_DIRECTION, default="ROW"): cv.enum(
            FLEX_DIRECTION, upper=True, space="_"
        ),
    }
)


async def _flex_element_to_code(config, component, parent, direction):
    var = await element.element_to_code(config, component, parent)
    for conf in config.get(CONF_ELEMENTS, []):
        element_var = await element_registry.typed_element_to_code(
            conf[CONF_ELEMENT], component, var
        )
        item = cg.StructInitializer(
            FlexItem,
            ("grow", conf[CONF_FLEX_GROW]),
            ("shrink", conf[CONF_FLEX_SHRINK]),
            ("basis", conf[CONF_FLEX_BASIS]),
        )
        cg.add(var.add_element(element_var, item))
    if conf := config.get(CONF_ACTIVE_MODE):
        cg.add(var.set_active_mode(conf))
    if CONF_COMPLETE_MODE in config:
        cg.add(var.set_complete_mode(config[CONF_COMPLETE_MODE]))
    cg.add(var.set_direction(direction))
    if (gap := config.get(CONF_GAP, 0)) > 0:
        cg.add(var.set_gap(gap))
    if CONF_JUSTIFY_CONTENT in config:
        cg.add(var.set_justify_content(config[CONF_JUSTIFY_CONTENT]))
    if not config.get(CONF_COLLAPSE_INACTIVE, True):
        cg.add(var.set_collapse_inactive(False))
    return var


async def flex_element_to_code(config, component, parent):
    return await _flex_element_to_code(
        config, component, parent, config[CONF_DIRECTION]
    )


async def horizontal_element_to_code(config, component, parent):
    return await _flex_element_to_code(config, component, parent, FlexDirection.ROW)


async def vertical_element_to_code(config, component, parent):
    return await _flex_element_to_code(config, component, parent, FlexDirection.COLUMN)


element_registry.register_element("flex", FLEX_ELEMENT_SCHEMA, flex_element_to_code)
element_registry.register_element(
    "horizontal", FLEX_BASE_SCHEMA, horizontal_element_to_code
)
element_registry.register_element(
    "vertical", FLEX_BASE_SCHEMA, vertical_element_to_code
)
