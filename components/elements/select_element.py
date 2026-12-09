import esphome.config_validation as cv
import esphome.codegen as cg
import esphome.automation as automation
from esphome.const import CONF_CLEAR, CONF_ID, CONF_INDEX, CONF_TRIGGER_ID
from esphome.core import CORE, CoroPriority, coroutine_with_priority

from . import shared
from . import element
from . import element_registry

CONF_ON_CHANGE = "on_change"
CONF_ELEMENTS = "elements"
CONF_ELEMENT = "element"
CONF_ADVANCE = "advance"
CONF_AUTO_ADVANCE = "auto_advance"
CONF_TRANSITION = "transition"
CONF_TRANSITION_DURATION = "transition_duration"
CONF_TRANSITION_EASING = "transition_easing"
CONF_REVERSE_ON_PREV = "reverse_on_prev"

TransitionType = shared.elements_ns.enum("TransitionType", is_class=True)

TRANSITION_TYPE = {
    "NONE": TransitionType.NONE,
    "FADE": TransitionType.FADE,
    "DISSOLVE": TransitionType.DISSOLVE,
    "SLIDE_LEFT": TransitionType.SLIDE_LEFT,
    "SLIDE_RIGHT": TransitionType.SLIDE_RIGHT,
    "SLIDE_UP": TransitionType.SLIDE_UP,
    "SLIDE_DOWN": TransitionType.SLIDE_DOWN,
    "WIPE_LEFT": TransitionType.WIPE_LEFT,
    "WIPE_RIGHT": TransitionType.WIPE_RIGHT,
    "WIPE_UP": TransitionType.WIPE_UP,
    "WIPE_DOWN": TransitionType.WIPE_DOWN,
}

TransitionEasing = shared.elements_ns.enum("TransitionEasing", is_class=True)

TRANSITION_EASING = {
    "LINEAR": TransitionEasing.LINEAR,
    "EASE_IN": TransitionEasing.EASE_IN,
    "EASE_OUT": TransitionEasing.EASE_OUT,
    "EASE_IN_OUT": TransitionEasing.EASE_IN_OUT,
}

# Abstract Select Element

SelectElement = shared.elements_ns.class_("SelectElement", element.Element)
SelectElementRef = SelectElement.operator("ref")
SelectElementChangeTrigger = shared.elements_ns.class_(
    "SelectElementChangeTrigger",
    automation.Trigger.template(SelectElementRef, cg.int_, cg.int_),
)

SELECT_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.Required(CONF_ELEMENTS): cv.All(
            cv.ensure_list(element_registry.TYPED_ELEMENT_SCHEMA),
            cv.Length(min=1),
        ),
        cv.Optional(CONF_TRANSITION, default="NONE"): cv.enum(
            TRANSITION_TYPE, upper=True, space="_"
        ),
        cv.Optional(
            CONF_TRANSITION_DURATION, default="300ms"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_TRANSITION_EASING, default="EASE_IN_OUT"): cv.enum(
            TRANSITION_EASING, upper=True, space="_"
        ),
        cv.Optional(CONF_REVERSE_ON_PREV, default=True): cv.boolean,
        cv.Optional(CONF_ON_CHANGE): automation.validate_automation(
            {
                cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(
                    SelectElementChangeTrigger
                ),
            }
        ),
    }
)


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _build_select_automations(config, var):
    for conf in config.get(CONF_ON_CHANGE, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
        await automation.build_automation(
            trigger,
            [
                (SelectElementRef, "element"),
                (cg.int_, "from_index"),
                (cg.int_, "to_index"),
            ],
            conf,
        )


async def select_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if elements_configs := config.get(CONF_ELEMENTS):
        for conf in elements_configs:
            element_var = await element_registry.typed_element_to_code(
                conf, component, var
            )
            cg.add(var.add_element(element_var))
    if not config.get(CONF_AUTO_ADVANCE, True):
        cg.add(var.set_auto_advance(False))
    if config.get(CONF_TRANSITION, "NONE") != "NONE":
        cg.add(
            var.set_transition(
                config[CONF_TRANSITION],
                config[CONF_TRANSITION_DURATION],
                config[CONF_TRANSITION_EASING],
                config[CONF_REVERSE_ON_PREV],
            )
        )
    if CONF_ON_CHANGE in config:
        CORE.add_job(_build_select_automations, config, var)
    return var


SELECT_STEP_ACTION_SCHEMA = automation.maybe_simple_id(
    {
        cv.Required(CONF_ID): cv.use_id(SelectElement),
        cv.Optional(CONF_TRANSITION): cv.enum(
            TRANSITION_TYPE, upper=True, space="_"
        ),
    }
)


async def _select_step_action_to_code(config, action_id, template_arg):
    paren = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, paren)
    if CONF_TRANSITION in config:
        cg.add(var.set_transition(config[CONF_TRANSITION]))
    return var


@automation.register_action(
    "elements.next",
    shared.elements_ns.class_("SelectNextAction", automation.Action),
    SELECT_STEP_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_next_to_code(config, action_id, template_arg, args):
    return await _select_step_action_to_code(config, action_id, template_arg)


@automation.register_action(
    "elements.prev",
    shared.elements_ns.class_("SelectPrevAction", automation.Action),
    SELECT_STEP_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_prev_to_code(config, action_id, template_arg, args):
    return await _select_step_action_to_code(config, action_id, template_arg)


SELECT_GO_TO_ACTION_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_ID): cv.use_id(SelectElement),
            cv.Optional(CONF_INDEX): cv.templatable(cv.int_),
            cv.Optional(CONF_ELEMENT): cv.use_id(element.Element),
            cv.Optional(CONF_TRANSITION): cv.enum(
                TRANSITION_TYPE, upper=True, space="_"
            ),
        }
    ),
    cv.has_exactly_one_key(CONF_INDEX, CONF_ELEMENT),
)


@automation.register_action(
    "elements.go_to",
    shared.elements_ns.class_("SelectGoToAction", automation.Action),
    SELECT_GO_TO_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_go_to_to_code(config, action_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, paren)
    if CONF_INDEX in config:
        template_ = await cg.templatable(config[CONF_INDEX], args, cg.int_)
        cg.add(var.set_index(template_))
    if CONF_ELEMENT in config:
        elem = await cg.get_variable(config[CONF_ELEMENT])
        cg.add(var.set_element(elem))
    if CONF_TRANSITION in config:
        cg.add(var.set_transition(config[CONF_TRANSITION]))
    return var


# Priority Element

PriorityElement = shared.elements_ns.class_("PriorityElement", SelectElement)

PRIORITY_ELEMENT_SCHEMA = SELECT_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(PriorityElement),
    }
)

element_registry.register_element(
    "priority", PRIORITY_ELEMENT_SCHEMA, select_element_to_code
)

# Random Element

RandomElement = shared.elements_ns.class_("RandomElement", SelectElement)

RANDOM_ELEMENT_SCHEMA = SELECT_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(RandomElement),
        cv.Optional(CONF_AUTO_ADVANCE, default=True): cv.boolean,
    }
)

element_registry.register_element(
    "random", RANDOM_ELEMENT_SCHEMA, select_element_to_code
)

RANDOM_PUSH_ACTION_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.use_id(RandomElement),
        cv.Optional(CONF_CLEAR, default=False): cv.boolean,
        cv.Optional(CONF_ADVANCE, default=False): cv.boolean,
        cv.Optional(CONF_TRANSITION): cv.enum(
            TRANSITION_TYPE, upper=True, space="_"
        ),
        cv.Optional(CONF_ELEMENT): cv.use_id(element.Element),
        cv.Optional(CONF_ELEMENTS, default=[]): cv.ensure_list(
            cv.use_id(element.Element)
        ),
    }
)


@automation.register_action(
    "elements.push",
    shared.elements_ns.class_("RandomPushAction", automation.Action),
    RANDOM_PUSH_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_push_to_code(config, action_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    var = cg.new_Pvariable(action_id, template_arg, paren)
    if config[CONF_CLEAR]:
        cg.add(var.set_clear(True))
    if config[CONF_ADVANCE]:
        cg.add(var.set_advance(True))
    if CONF_TRANSITION in config:
        cg.add(var.set_transition(config[CONF_TRANSITION]))
    if CONF_ELEMENT in config:
        elem = await cg.get_variable(config[CONF_ELEMENT])
        cg.add(var.add_element(elem))
    for elem_id in config.get(CONF_ELEMENTS, []):
        elem = await cg.get_variable(elem_id)
        cg.add(var.add_element(elem))
    return var


RANDOM_CLEAR_QUEUE_ACTION_SCHEMA = automation.maybe_simple_id(
    {
        cv.Required(CONF_ID): cv.use_id(RandomElement),
    }
)


@automation.register_action(
    "elements.clear_queue",
    shared.elements_ns.class_("RandomClearQueueAction", automation.Action),
    RANDOM_CLEAR_QUEUE_ACTION_SCHEMA,
    synchronous=True,
)
async def elements_clear_queue_to_code(config, action_id, template_arg, args):
    paren = await cg.get_variable(config[CONF_ID])
    return cg.new_Pvariable(action_id, template_arg, paren)

# Sequence Element

SequenceElement = shared.elements_ns.class_("SequenceElement", SelectElement)

SEQUENCE_ELEMENT_SCHEMA = SELECT_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(SequenceElement),
        cv.Optional(CONF_AUTO_ADVANCE, default=True): cv.boolean,
    }
)

element_registry.register_element(
    "sequence", SEQUENCE_ELEMENT_SCHEMA, select_element_to_code
)
