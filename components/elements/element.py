import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.automation as automation
from esphome.const import CONF_ID, CONF_TRIGGER_ID
from esphome.core import CORE, CoroPriority, coroutine_with_priority

from . import binding, shared

CONF_ON_SHOW = "on_show"
CONF_ON_HIDE = "on_hide"
CONF_ON_COMPLETE = "on_complete"
CONF_WHEN = "when"

# Abstract Element
Element = shared.elements_ns.class_("Element")

ElementShowTrigger = shared.elements_ns.class_(
    "ElementShowTrigger", automation.Trigger.template(shared.ElementRef)
)
ElementHideTrigger = shared.elements_ns.class_(
    "ElementHideTrigger", automation.Trigger.template(shared.ElementRef)
)
ElementCompleteTrigger = shared.elements_ns.class_(
    "ElementCompleteTrigger", automation.Trigger.template(shared.ElementRef)
)

ELEMENT_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_ON_SHOW): automation.validate_automation(
            {
                cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(ElementShowTrigger),
            }
        ),
        cv.Optional(CONF_ON_HIDE): automation.validate_automation(
            {
                cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(ElementHideTrigger),
            }
        ),
        cv.Optional(CONF_ON_COMPLETE): automation.validate_automation(
            {
                cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(ElementCompleteTrigger),
            }
        ),
        cv.Optional(CONF_WHEN): binding.CONDITION_SCHEMA,
    }
)


_TRIGGER_KEYS = (CONF_ON_SHOW, CONF_ON_HIDE, CONF_ON_COMPLETE)


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _build_element_condition(config, var):
    cg.add(var.set_condition(await binding.condition_to_code(config[CONF_WHEN])))


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _build_element_automations(config, var):
    for key in _TRIGGER_KEYS:
        for conf in config.get(key, []):
            trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
            await automation.build_automation(
                trigger, [(shared.ElementRef, "element")], conf
            )


async def element_to_code(config, component, parent):
    var = cg.new_Pvariable(config.get(CONF_ID), component, parent)
    if CONF_WHEN in config:
        CORE.add_job(_build_element_condition, config, var)
    if any(key in config for key in _TRIGGER_KEYS):
        CORE.add_job(_build_element_automations, config, var)
    return var
