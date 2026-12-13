import esphome.automation as automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import display, light
from esphome.const import (
    CONF_BRIGHTNESS,
    CONF_HEIGHT,
    CONF_ID,
    CONF_LIGHT,
    CONF_PIXEL_MAPPER,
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

CONF_COLOR_MAPS = binding.CONF_COLOR_MAPS
CONF_ELEMENT = "element"
CONF_DISPLAY = "display"
CONF_ENABLED = "enabled"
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

DitherMode = shared.elements_ns.enum("DitherMode", is_class=True)
DITHER_MODE = {
    "NONE": DitherMode.NONE,
    "SPATIAL": DitherMode.SPATIAL,
    "TEMPORAL": DitherMode.TEMPORAL,
}


def _validate_brightness(value):
    if not isinstance(value, dict):
        return {binding.CONF_VALUE: float(cv.percentage(value))}
    if binding.CONF_VALUE in value:
        updated = dict(value)
        updated[binding.CONF_VALUE] = float(cv.percentage(value[binding.CONF_VALUE]))
        return binding.FLOAT_BINDING_SCHEMA(updated)
    return binding.FLOAT_BINDING_SCHEMA(value)


LIGHT_OUTPUT_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.use_id(light.AddressableLightState),
        cv.Required(CONF_WIDTH): cv.positive_int,
        cv.Required(CONF_HEIGHT): cv.positive_int,
        cv.Optional(
            CONF_UPDATE_INTERVAL, default="20ms"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_PIXEL_MAPPER): cv.returning_lambda,
        cv.Optional(CONF_DITHER, default="NONE"): cv.enum(
            DITHER_MODE, upper=True
        ),
        cv.Optional(CONF_COLOR_BALANCE, default=[1.0, 1.0, 1.0]): cv.All(
            cv.ensure_list(cv.percentage), cv.Length(min=3, max=3)
        ),
        cv.Optional(CONF_BRIGHTNESS, default=0.5): _validate_brightness,
        cv.Optional(CONF_GAMMA, default=2.8): shared.finite_float_range(
            min=0.5, max=4.0
        ),
    }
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
