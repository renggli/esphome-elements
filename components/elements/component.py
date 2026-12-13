import esphome.automation as automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import display, light
from esphome.const import (
    CONF_BRIGHTNESS,
    CONF_HEIGHT,
    CONF_ID,
    CONF_LIGHT,
    CONF_OFFSET,
    CONF_PIXEL_MAPPER,
    CONF_STATE,
    CONF_UPDATE_INTERVAL,
    CONF_WIDTH,
)
from esphome.core import CORE, CoroPriority, coroutine_with_priority

from . import (
    binding,
    color,
    element_registry,
    font as elements_font,
    icon_element,
    shared,
    transition,
)

CONF_BRIGHTNESS_SCALE = "brightness_scale"
CONF_COLOR_MAPS = binding.CONF_COLOR_MAPS
CONF_ELEMENT = "element"
CONF_DISPLAY = "display"
CONF_ENABLED = "enabled"
CONF_ORDER = "order"
CONF_ORIGIN = "origin"
CONF_PANELS = "panels"
CONF_PIXEL_MAP = "pixel_map"
CONF_SCALE = "scale"
CONF_SDF_FONTS = "sdf_fonts"
CONF_SDF_ICONS = icon_element.CONF_SDF_ICONS
CONF_ENABLE_TRANSITION = "enable_transition"
CONF_DISABLE_TRANSITION = "disable_transition"
CONF_TRANSITION = "transition"
CONF_TRANSITION_DURATION = "transition_duration"
CONF_TRANSITION_EASING = "transition_easing"
CONF_DITHER = "dither"
CONF_COLOR_BALANCE = "color_balance"
CONF_GAMMA = "gamma"
CONF_X = "x"
CONF_Y = "y"

DitherMode = shared.elements_ns.enum("DitherMode", is_class=True)
DITHER_MODE = {
    "NONE": DitherMode.NONE,
    "SPATIAL": DitherMode.SPATIAL,
    "TEMPORAL": DitherMode.TEMPORAL,
}

PowerState = shared.elements_ns.enum("PowerState", is_class=True)
POWER_STATE = {
    "DISABLED": PowerState.DISABLED,
    "ENABLING": PowerState.ENABLING,
    "ENABLED": PowerState.ENABLED,
    "DISABLING": PowerState.DISABLING,
}

PIXEL_MAP_ORDER = (
    "ROW_PROGRESSIVE",
    "ROW_SERPENTINE",
    "COLUMN_PROGRESSIVE",
    "COLUMN_SERPENTINE",
)

PIXEL_MAP_ORIGIN = (
    "TOP_LEFT",
    "TOP_RIGHT",
    "BOTTOM_LEFT",
    "BOTTOM_RIGHT",
)

_UNMAPPED_PIXEL = 0xFFFF
_MAX_PIXEL_INDEX = 0xFFFE
_PIXEL_MAP_TABLE_COUNTER = 0

PIXEL_MAP_PANEL_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_X): cv.int_range(min=0),
        cv.Required(CONF_Y): cv.int_range(min=0),
        cv.Required(CONF_WIDTH): cv.positive_int,
        cv.Required(CONF_HEIGHT): cv.positive_int,
        cv.Optional(CONF_ORDER): cv.one_of(*PIXEL_MAP_ORDER, upper=True, space="_"),
        cv.Optional(CONF_ORIGIN): cv.one_of(*PIXEL_MAP_ORIGIN, upper=True, space="_"),
        cv.Optional(CONF_OFFSET): cv.int_range(min=0),
    }
)

PIXEL_MAP_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_ORDER, default="ROW_PROGRESSIVE"): cv.one_of(
            *PIXEL_MAP_ORDER, upper=True, space="_"
        ),
        cv.Optional(CONF_ORIGIN, default="TOP_LEFT"): cv.one_of(
            *PIXEL_MAP_ORIGIN, upper=True, space="_"
        ),
        cv.Optional(CONF_PANELS): cv.All(
            cv.ensure_list(PIXEL_MAP_PANEL_SCHEMA), cv.Length(min=1)
        ),
    }
)


def build_pixel_map_lut(width, height, pixel_map_cfg):
    default_order = pixel_map_cfg[CONF_ORDER]
    default_origin = pixel_map_cfg[CONF_ORIGIN]
    panels = pixel_map_cfg.get(CONF_PANELS)
    if panels is None:
        panels = [
            {
                CONF_X: 0,
                CONF_Y: 0,
                CONF_WIDTH: width,
                CONF_HEIGHT: height,
                CONF_ORDER: default_order,
                CONF_ORIGIN: default_origin,
                CONF_OFFSET: 0,
            }
        ]

    lut = [_UNMAPPED_PIXEL] * (width * height)
    running_offset = 0
    for idx, panel in enumerate(panels):
        px = panel[CONF_X]
        py = panel[CONF_Y]
        pw = panel[CONF_WIDTH]
        ph = panel[CONF_HEIGHT]
        if px + pw > width or py + ph > height:
            raise cv.Invalid(
                f"pixel_map panel {idx} ({px},{py} {pw}x{ph}) exceeds display bounds ({width}x{height})"
            )
        order = panel.get(CONF_ORDER, default_order)
        origin = panel.get(CONF_ORIGIN, default_origin)
        offset = panel.get(CONF_OFFSET, running_offset)
        max_idx = offset + pw * ph - 1
        if max_idx > _MAX_PIXEL_INDEX:
            raise cv.Invalid(
                f"pixel_map panel {idx} LED index {max_idx} exceeds uint16_t limit ({_MAX_PIXEL_INDEX})"
            )
        for ly in range(ph):
            for lx in range(pw):
                ux = (pw - 1 - lx) if origin.endswith("RIGHT") else lx
                uy = (ph - 1 - ly) if origin.startswith("BOTTOM") else ly
                if order == "ROW_PROGRESSIVE":
                    local = uy * pw + ux
                elif order == "ROW_SERPENTINE":
                    local = uy * pw + ((pw - 1 - ux) if (uy % 2 == 1) else ux)
                elif order == "COLUMN_PROGRESSIVE":
                    local = ux * ph + uy
                else:  # COLUMN_SERPENTINE
                    local = ux * ph + ((ph - 1 - uy) if (ux % 2 == 1) else uy)
                flat = (py + ly) * width + (px + lx)
                if lut[flat] != _UNMAPPED_PIXEL:
                    raise cv.Invalid(
                        f"pixel_map panel {idx} overlaps pixel ({px + lx}, {py + ly})"
                    )
                lut[flat] = offset + local
        running_offset = offset + pw * ph
    return lut


def pixel_map_to_code(width, height, pixel_map_cfg):
    global _PIXEL_MAP_TABLE_COUNTER
    _PIXEL_MAP_TABLE_COUNTER += 1
    lut = build_pixel_map_lut(width, height, pixel_map_cfg)
    arr_id = f"__elements_pixel_map_{_PIXEL_MAP_TABLE_COUNTER}"
    entries = ", ".join(str(v) for v in lut)
    cg.add_global(
        cg.RawStatement(
            f"static const uint16_t {arr_id}[] PROGMEM = {{{entries}}};"
        )
    )
    return cg.RawExpression(arr_id), len(lut)


def _validate_brightness(value):
    if isinstance(value, cv.Lambda):
        return binding.FLOAT_BINDING_SCHEMA(value)
    if not isinstance(value, dict):
        return {binding.CONF_VALUE: float(cv.percentage(value))}
    if binding.CONF_VALUE in value:
        updated = dict(value)
        updated[binding.CONF_VALUE] = float(cv.percentage(value[binding.CONF_VALUE]))
        return binding.FLOAT_BINDING_SCHEMA(updated)
    return binding.FLOAT_BINDING_SCHEMA(value)


def _validate_light_output(config):
    if CONF_PIXEL_MAPPER in config and CONF_PIXEL_MAP in config:
        raise cv.Invalid(
            f"'{CONF_PIXEL_MAP}' and '{CONF_PIXEL_MAPPER}' cannot be used together"
        )
    if CONF_PIXEL_MAP in config:
        build_pixel_map_lut(
            config[CONF_WIDTH], config[CONF_HEIGHT], config[CONF_PIXEL_MAP]
        )
    return config


LIGHT_OUTPUT_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_ID): cv.use_id(light.AddressableLightState),
            cv.Required(CONF_WIDTH): cv.positive_int,
            cv.Required(CONF_HEIGHT): cv.positive_int,
            cv.Optional(
                CONF_UPDATE_INTERVAL, default="20ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_PIXEL_MAPPER): cv.returning_lambda,
            cv.Optional(CONF_PIXEL_MAP): PIXEL_MAP_SCHEMA,
            cv.Optional(CONF_DITHER, default="NONE"): cv.enum(
                DITHER_MODE, upper=True
            ),
            cv.Optional(CONF_COLOR_BALANCE, default=[1.0, 1.0, 1.0]): cv.All(
                cv.ensure_list(cv.percentage), cv.Length(min=3, max=3)
            ),
            cv.Optional(CONF_BRIGHTNESS, default=0.5): _validate_brightness,
            cv.Optional(CONF_BRIGHTNESS_SCALE, default=1.0): _validate_brightness,
            cv.Optional(CONF_GAMMA, default=2.8): shared.finite_float_range(
                min=0.5, max=4.0
            ),
        }
    ),
    _validate_light_output,
)

# Element Component

ElementComponent = shared.elements_ns.class_("ElementComponent", cg.Component)

ELEMENT_COMPONENT_SCHEMA = cv.All(
    cv.COMPONENT_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(ElementComponent),
            cv.Optional(CONF_DISPLAY): cv.use_id(display.Display),
            cv.Optional(CONF_LIGHT): LIGHT_OUTPUT_SCHEMA,
            cv.Optional(CONF_ENABLED, default=True): cv.boolean,
            cv.Optional(
                CONF_ENABLE_TRANSITION, default="NONE"
            ): transition.TRANSITION_TYPE_VALIDATOR,
            cv.Optional(
                CONF_DISABLE_TRANSITION
            ): transition.TRANSITION_TYPE_VALIDATOR,
            cv.Optional(
                CONF_TRANSITION_DURATION, default="300ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_TRANSITION_EASING, default="EASE_IN_OUT"
            ): transition.TRANSITION_EASING_VALIDATOR,
            cv.Optional(CONF_SDF_FONTS, default=[]): cv.ensure_list(
                elements_font.SDF_FONT_SCHEMA
            ),
            cv.Optional(CONF_SDF_ICONS, default=[]): cv.ensure_list(
                icon_element.SDF_ICON_SCHEMA
            ),
            cv.Optional(CONF_COLOR_MAPS, default=[]): cv.ensure_list(
                binding.COLOR_MAP_SCHEMA
            ),
            cv.Required(CONF_ELEMENT): element_registry.TYPED_ELEMENT_SCHEMA,
        }
    ),
    cv.has_at_most_one_key(CONF_DISPLAY, CONF_LIGHT),
)


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _build_pixel_mapper(pixel_mapper, var):
    mapper_lam = await cg.process_lambda(
        pixel_mapper,
        [(cg.int_, "x"), (cg.int_, "y")],
        return_type=cg.int_,
    )
    cg.add(var.set_pixel_mapper(mapper_lam))


async def element_component_to_code(config):
    var = cg.new_Pvariable(config.get(CONF_ID))
    await cg.register_component(var, config)

    for sdf_cfg in config.get(CONF_SDF_FONTS, []):
        await elements_font.sdf_font_to_code(sdf_cfg)
    for icon_cfg in config.get(CONF_SDF_ICONS, []):
        await icon_element.sdf_icon_to_code(icon_cfg)
    for cmap_cfg in config.get(CONF_COLOR_MAPS, []):
        await binding.color_map_to_code(cmap_cfg)
    if conf := config.get(CONF_DISPLAY):
        value = await cg.get_variable(conf)
        cg.add(var.set_display(value))
    if light_cfg := config.get(CONF_LIGHT):
        light_var = await cg.get_variable(light_cfg[CONF_ID])
        cg.add(var.set_light(light_var))
        cg.add(
            var.set_light_dimensions(
                light_cfg[CONF_WIDTH], light_cfg[CONF_HEIGHT]
            )
        )
        cg.add(var.set_update_interval(light_cfg[CONF_UPDATE_INTERVAL]))
        if pixel_mapper := light_cfg.get(CONF_PIXEL_MAPPER):
            CORE.add_job(_build_pixel_mapper, pixel_mapper, var)
        elif pixel_map := light_cfg.get(CONF_PIXEL_MAP):
            lut_expr, lut_len = pixel_map_to_code(
                light_cfg[CONF_WIDTH], light_cfg[CONF_HEIGHT], pixel_map
            )
            cg.add(var.set_pixel_map_lut(lut_expr, lut_len))
        cg.add(var.set_dither_mode(light_cfg[CONF_DITHER]))
        bal = light_cfg[CONF_COLOR_BALANCE]
        cg.add(
            var.set_color_balance(float(bal[0]), float(bal[1]), float(bal[2]))
        )
        cg.add(var.set_linear_lut(color.linear_lut_to_code(light_cfg[CONF_GAMMA])))
        await binding.apply_float_binding(
            light_cfg[CONF_BRIGHTNESS],
            f"{var}->brightness_binding()",
            set_static_fn=var.set_brightness,
        )
        bs_cfg = light_cfg[CONF_BRIGHTNESS_SCALE]
        if bs_cfg != {binding.CONF_VALUE: 1.0}:
            await binding.apply_float_binding(
                bs_cfg,
                f"{var}->brightness_scale_binding()",
                set_static_fn=var.set_brightness_scale,
            )
    cg.add(var.set_transition_duration(config[CONF_TRANSITION_DURATION]))
    cg.add(var.set_transition_easing(config[CONF_TRANSITION_EASING]))
    cg.add(var.set_enable_transition(config[CONF_ENABLE_TRANSITION]))
    if CONF_DISABLE_TRANSITION in config:
        cg.add(var.set_disable_transition(config[CONF_DISABLE_TRANSITION]))
    if not config.get(CONF_ENABLED, True):
        cg.add(var.set_enabled(False))
    if conf := config.get(CONF_ELEMENT):
        value = await element_registry.typed_element_to_code(conf, var, shared.nullptr)
        cg.add(var.set_root(value))


ELEMENT_COMPONENT_ACTION_SCHEMA = automation.maybe_simple_id(
    {
        cv.Required(CONF_ID): cv.use_id(ElementComponent),
        cv.Optional(CONF_TRANSITION): cv.templatable(
            transition.TRANSITION_TYPE_VALIDATOR
        ),
    }
)


async def _elements_power_action_to_code(config, action_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, paren)
    if CONF_TRANSITION in config:
        template_ = await cg.templatable(
            config[CONF_TRANSITION], args, transition.TransitionType
        )
        cg.add(var.set_transition(template_))
    return var


@automation.register_action(
    "elements.enable",
    shared.elements_ns.class_("ElementEnableAction", automation.Action),
    ELEMENT_COMPONENT_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_enable_to_code(config, action_id, template_arg, args):
    return await _elements_power_action_to_code(config, action_id, template_arg, args)


@automation.register_action(
    "elements.disable",
    shared.elements_ns.class_("ElementDisableAction", automation.Action),
    ELEMENT_COMPONENT_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_disable_to_code(config, action_id, template_arg, args):
    return await _elements_power_action_to_code(config, action_id, template_arg, args)


def _validate_scale_value(value):
    return shared.finite_float_range(min=0.0, max=1.0)(cv.percentage(value))


ELEMENT_SET_BRIGHTNESS_SCALE_ACTION_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.use_id(ElementComponent),
        cv.Required(CONF_SCALE): cv.templatable(_validate_scale_value),
    }
)


@automation.register_action(
    "elements.set_brightness_scale",
    shared.elements_ns.class_("ElementSetBrightnessScaleAction", automation.Action),
    ELEMENT_SET_BRIGHTNESS_SCALE_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_set_brightness_scale_to_code(config, action_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, paren)
    template_ = await cg.templatable(config[CONF_SCALE], args, cg.float_)
    cg.add(var.set_scale(template_))
    return var


ELEMENT_IS_ENABLED_CONDITION_SCHEMA = automation.maybe_simple_id(
    {
        cv.Required(CONF_ID): cv.use_id(ElementComponent),
    }
)


@automation.register_condition(
    "elements.is_enabled",
    shared.elements_ns.class_("ElementIsEnabledCondition", automation.Condition),
    ELEMENT_IS_ENABLED_CONDITION_SCHEMA,
)
async def elements_is_enabled_to_code(config, condition_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    return cg.new_Pvariable(condition_id, template_arg, paren)


ELEMENT_POWER_STATE_CONDITION_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.use_id(ElementComponent),
        cv.Required(CONF_STATE): cv.enum(POWER_STATE, upper=True),
    }
)


@automation.register_condition(
    "elements.power_state",
    shared.elements_ns.class_("ElementPowerStateCondition", automation.Condition),
    ELEMENT_POWER_STATE_CONDITION_SCHEMA,
)
async def elements_power_state_to_code(config, condition_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(condition_id, template_arg, paren)
    cg.add(var.set_state(config[CONF_STATE]))
    return var
