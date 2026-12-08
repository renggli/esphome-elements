import esphome.automation as automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import display

from . import shared
from . import element_registry

CONF_ELEMENT = "element"
CONF_DISPLAY = "display"
CONF_ENABLED = "enabled"

# Element Component

ElementComponent = shared.elements_ns.class_("ElementComponent", cg.Component)

ELEMENT_COMPONENT_SCHEMA = cv.COMPONENT_SCHEMA.extend(
    {
        cv.GenerateID(): cv.declare_id(ElementComponent),
        cv.Optional(CONF_DISPLAY): cv.use_id(display.Display),
        cv.Optional(CONF_ENABLED, default=True): cv.boolean,
        cv.Required(CONF_ELEMENT): element_registry.TYPED_ELEMENT_SCHEMA,
    }
)


async def element_component_to_code(config):
    var = cg.new_Pvariable(config.get(CONF_ID))
    await cg.register_component(var, config)

    if conf := config.get(CONF_DISPLAY):
        value = await cg.get_variable(conf)
        cg.add(var.set_display(value))
    if not config.get(CONF_ENABLED, True):
        cg.add(var.set_enabled(False))
    if conf := config.get(CONF_ELEMENT):
        value = await element_registry.typed_element_to_code(conf, var, shared.nullptr)
        cg.add(var.set_root(value))


ELEMENT_COMPONENT_ACTION_SCHEMA = automation.maybe_simple_id(
    {
        cv.Required(CONF_ID): cv.use_id(ElementComponent),
    }
)


@automation.register_action(
    "elements.enable",
    shared.elements_ns.class_("ElementEnableAction", automation.Action),
    ELEMENT_COMPONENT_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_enable_to_code(config, action_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    return cg.new_Pvariable(action_id, template_arg, paren)


@automation.register_action(
    "elements.disable",
    shared.elements_ns.class_("ElementDisableAction", automation.Action),
    ELEMENT_COMPONENT_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_disable_to_code(config, action_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    return cg.new_Pvariable(action_id, template_arg, paren)
