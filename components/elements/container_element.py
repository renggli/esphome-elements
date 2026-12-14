import esphome.config_validation as cv
import esphome.codegen as cg
from esphome.const import CONF_ID, CONF_TYPE

from . import binding, element, element_registry, geometry, shared

CONF_ELEMENTS = "elements"
CONF_ELEMENT = "element"
CONF_ACTIVE_MODE = "active_mode"
CONF_COMPLETE_MODE = "complete_mode"
CONF_DIRECTION = "direction"
CONF_GAP = "gap"
CONF_JUSTIFY_CONTENT = "justify_content"
CONF_COLLAPSE_INACTIVE = "collapse_inactive"
CONF_BLEND_MODE = "blend_mode"
CONF_ALPHA = "alpha"
CONF_WIDTH = "width"
CONF_HEIGHT = "height"
CONF_ANCHOR = "anchor"
CONF_ALIGN = "align"
CONF_OFFSET = "offset"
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

def _container_schema(cls, child_validator, extra_fields=None):
    fields = {
        cv.GenerateID(CONF_ID): cv.declare_id(cls),
        cv.Required(CONF_ELEMENTS): cv.All(
            cv.ensure_list(child_validator),
            cv.Length(min=1),
        ),
        cv.Optional(CONF_ACTIVE_MODE): cv.enum(ACTIVE_MODE, upper=True, space="_"),
        cv.Optional(CONF_COMPLETE_MODE): cv.enum(COMPLETE_MODE, upper=True, space="_"),
    }
    if extra_fields:
        fields.update(extra_fields)
    return element.ELEMENT_SCHEMA.extend(fields)


def _apply_container_modes(config, var):
    if conf := config.get(CONF_ACTIVE_MODE):
        cg.add(var.set_active_mode(conf))
    if CONF_COMPLETE_MODE in config:
        cg.add(var.set_complete_mode(config[CONF_COMPLETE_MODE]))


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


_OVERLAY_ANCHOR_FRACTIONS = {
    "TOP_LEFT": (0.0, 0.0),
    "TOP_CENTER": (0.5, 0.0),
    "TOP_RIGHT": (1.0, 0.0),
    "CENTER_LEFT": (0.0, 0.5),
    "CENTER": (0.5, 0.5),
    "CENTER_RIGHT": (1.0, 0.5),
    "BOTTOM_LEFT": (0.0, 1.0),
    "BOTTOM_CENTER": (0.5, 1.0),
    "BOTTOM_RIGHT": (1.0, 1.0),
    "TOP": (0.5, 0.0),
    "BOTTOM": (0.5, 1.0),
    "LEFT": (0.0, 0.5),
    "RIGHT": (1.0, 0.5),
}

_OVERLAY_CARDINAL_DEFAULT_ALIGN = {
    "TOP": "TOP_CENTER",
    "BOTTOM": "BOTTOM_CENTER",
    "LEFT": "CENTER_LEFT",
    "RIGHT": "CENTER_RIGHT",
}


def _validate_overlay_child(value):
    if not isinstance(value, dict):
        return element_registry.TYPED_ELEMENT_SCHEMA(value)

    child = dict(value)
    blend_mode = child.pop(CONF_BLEND_MODE, "NORMAL")
    alpha = child.pop(CONF_ALPHA, 1.0)
    width = child.pop(CONF_WIDTH, None)
    height = child.pop(CONF_HEIGHT, None)
    offset_raw = child.pop(CONF_OFFSET, None)
    child_type = str(child.get(CONF_TYPE, "")).lower()
    has_box = (
        any(x is not None for x in (width, height, offset_raw))
        or isinstance(child.get(CONF_ANCHOR), str)
    )
    use_overlay_placement = has_box or child_type not in ("text", "image", "icon")
    anchor_raw = child.pop(CONF_ANCHOR, None) if use_overlay_placement else None
    align_raw = child.pop(CONF_ALIGN, None) if use_overlay_placement else None

    blend_mode = cv.enum(BLEND_MODE, upper=True, space="_")(blend_mode)
    if isinstance(alpha, (dict, cv.Lambda)):
        alpha_cfg = binding.FLOAT_BINDING_SCHEMA(alpha)
        if (
            binding.CONF_VALUE in alpha_cfg
            and binding.CONF_CURVE not in alpha_cfg
            and binding.CONF_SMOOTHING not in alpha_cfg
        ):
            alpha_cfg[binding.CONF_VALUE] = shared.finite_float_range(
                min=0.0, max=1.0
            )(alpha_cfg[binding.CONF_VALUE])
    else:
        alpha_cfg = {
            binding.CONF_VALUE: shared.finite_float_range(min=0.0, max=1.0)(alpha)
        }

    has_placement = use_overlay_placement and any(
        x is not None for x in (width, height, anchor_raw, align_raw, offset_raw)
    )
    if width is not None:
        width = cv.int_range(min=1)(width)
    if height is not None:
        height = cv.int_range(min=1)(height)

    anchor_cfg = None
    default_align = "TOP_LEFT"
    if anchor_raw is not None:
        if isinstance(anchor_raw, str):
            preset = cv.one_of(*_OVERLAY_ANCHOR_FRACTIONS, upper=True, space="_")(
                anchor_raw
            )
            fx, fy = _OVERLAY_ANCHOR_FRACTIONS[preset]
            anchor_cfg = {
                geometry.CONF_OFFSET: {geometry.CONF_POINT_X: 0, geometry.CONF_POINT_Y: 0},
                geometry.CONF_FRACTION: {geometry.CONF_POINT_X: fx, geometry.CONF_POINT_Y: fy},
            }
            if preset in _OVERLAY_CARDINAL_DEFAULT_ALIGN:
                default_align = _OVERLAY_CARDINAL_DEFAULT_ALIGN[preset]
            elif preset in geometry.IMAGE_ALIGN:
                default_align = preset
        else:
            anchor_cfg = geometry.anchor_schema(fraction_x=0.0, fraction_y=0.0)(
                anchor_raw
            )
    elif has_placement:
        anchor_cfg = geometry.anchor_schema(fraction_x=0.0, fraction_y=0.0)({})

    if offset_raw is not None:
        off = geometry.point_schema(0, 0, cv.int_)(offset_raw)
        anchor_cfg[geometry.CONF_OFFSET] = {
            geometry.CONF_POINT_X: anchor_cfg[geometry.CONF_OFFSET][geometry.CONF_POINT_X]
            + off[geometry.CONF_POINT_X],
            geometry.CONF_POINT_Y: anchor_cfg[geometry.CONF_OFFSET][geometry.CONF_POINT_Y]
            + off[geometry.CONF_POINT_Y],
        }

    align = (
        cv.enum(geometry.IMAGE_ALIGN, upper=True, space="_")(align_raw)
        if align_raw is not None
        else default_align
    )

    validated_child = element_registry.TYPED_ELEMENT_SCHEMA(child)

    res = {
        CONF_ELEMENT: validated_child,
        CONF_BLEND_MODE: blend_mode,
        CONF_ALPHA: alpha_cfg,
        "has_placement": has_placement,
    }
    if has_placement:
        res[CONF_WIDTH] = width or 0
        res[CONF_HEIGHT] = height or 0
        res[CONF_ANCHOR] = anchor_cfg
        res[CONF_ALIGN] = align
    return res


OverlayElement = shared.elements_ns.class_("OverlayElement", ContainerElement)

OVERLAY_ELEMENT_SCHEMA = _container_schema(OverlayElement, _validate_overlay_child)


async def overlay_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    for idx, conf in enumerate(config.get(CONF_ELEMENTS, [])):
        element_var = await element_registry.typed_element_to_code(
            conf[CONF_ELEMENT], component, var
        )
        blend_mode = conf[CONF_BLEND_MODE]
        alpha_cfg = conf[CONF_ALPHA]
        is_static_alpha = (
            binding.CONF_VALUE in alpha_cfg
            and binding.CONF_CURVE not in alpha_cfg
            and binding.CONF_SMOOTHING not in alpha_cfg
        )
        static_alpha = (
            float(alpha_cfg[binding.CONF_VALUE]) if is_static_alpha else 1.0
        )
        has_placement = conf.get("has_placement", False)
        if blend_mode == "NORMAL" and static_alpha >= 1.0 and not has_placement:
            cg.add(var.add_element(element_var))
        else:
            fields = [
                ("blend_mode", blend_mode),
                ("alpha", static_alpha),
            ]
            if has_placement:
                fields.extend(
                    [
                        ("width", conf[CONF_WIDTH]),
                        ("height", conf[CONF_HEIGHT]),
                        ("anchor", await geometry.anchor_to_code(conf[CONF_ANCHOR])),
                        ("align", geometry.IMAGE_ALIGN[conf[CONF_ALIGN]]),
                        ("has_placement", True),
                    ]
                )
            item = cg.StructInitializer(OverlayItem, *fields)
            cg.add(var.add_element(element_var, item))
        if not is_static_alpha:
            await binding.apply_float_binding(
                alpha_cfg,
                f"{var}->alpha_binding({idx})",
            )
    _apply_container_modes(config, var)
    return var


element_registry.register_element(
    "overlay", OVERLAY_ELEMENT_SCHEMA, overlay_element_to_code
)

# Flex Element (and horizontal / vertical shorthands)

FlexElement = shared.elements_ns.class_("FlexElement", ContainerElement)

_FLEX_GROW_VALIDATOR = shared.finite_float_range(min=0.0)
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


FLEX_BASE_SCHEMA = _container_schema(
    FlexElement,
    _validate_flex_child,
    {
        cv.Optional(CONF_GAP, default=0): cv.int_range(min=0),
        cv.Optional(CONF_JUSTIFY_CONTENT, default="START"): cv.enum(
            JUSTIFY_CONTENT, upper=True, space="_"
        ),
        cv.Optional(CONF_COLLAPSE_INACTIVE, default=True): cv.boolean,
    },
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
    _apply_container_modes(config, var)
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
