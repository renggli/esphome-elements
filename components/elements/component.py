import esphome.automation as automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import display

from . import (
    binding,
    element_registry,
    font as elements_font,
    shared,
    transition,
)

CONF_COLOR_MAPS = binding.CONF_COLOR_MAPS
CONF_ELEMENT = "element"
CONF_DISPLAY = "display"
CONF_ENABLED = "enabled"
CONF_SDF_FONTS = "sdf_fonts"
CONF_ENABLE_TRANSITION = "enable_transition"
CONF_DISABLE_TRANSITION = "disable_transition"
CONF_TRANSITION = "transition"
CONF_TRANSITION_DURATION = "transition_duration"
CONF_TRANSITION_EASING = "transition_easing"

# Element Component

ElementComponent = shared.elements_ns.class_("ElementComponent", cg.Component)

ELEMENT_COMPONENT_SCHEMA = cv.COMPONENT_SCHEMA.extend(
    {
        cv.GenerateID(): cv.declare_id(ElementComponent),
        cv.Optional(CONF_DISPLAY): cv.use_id(display.Display),
        cv.Optional(CONF_ENABLED, default=True): cv.boolean,
        cv.Optional(
            CONF_ENABLE_TRANSITION, default="NONE"
        ): transition.TRANSITION_TYPE_VALIDATOR,
        cv.Optional(CONF_DISABLE_TRANSITION): transition.TRANSITION_TYPE_VALIDATOR,
        cv.Optional(
            CONF_TRANSITION_DURATION, default="300ms"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(
            CONF_TRANSITION_EASING, default="EASE_IN_OUT"
        ): transition.TRANSITION_EASING_VALIDATOR,
        cv.Optional(CONF_SDF_FONTS, default=[]): cv.ensure_list(
            elements_font.SDF_FONT_SCHEMA
        ),
        cv.Optional(CONF_COLOR_MAPS, default=[]): cv.ensure_list(
            binding.COLOR_MAP_SCHEMA
        ),
        cv.Required(CONF_ELEMENT): element_registry.TYPED_ELEMENT_SCHEMA,
    }
)


async def element_component_to_code(config):
    var = cg.new_Pvariable(config.get(CONF_ID))
    await cg.register_component(var, config)

    for sdf_cfg in config.get(CONF_SDF_FONTS, []):
        await elements_font.sdf_font_to_code(sdf_cfg)
    for cmap_cfg in config.get(CONF_COLOR_MAPS, []):
        await binding.color_map_to_code(cmap_cfg)
    if conf := config.get(CONF_DISPLAY):
        value = await cg.get_variable(conf)
        cg.add(var.set_display(value))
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
