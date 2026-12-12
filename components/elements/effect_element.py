import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_DURATION, CONF_ID

from . import binding
from . import delegate_element
from . import element_registry
from . import geometry
from . import shared
from . import transition

CONF_ANGLE = "angle"
CONF_DUTY_CYCLE = "duty_cycle"
CONF_EASING = "easing"
CONF_EFFECT = "effect"
CONF_FILTER = "filter"
CONF_MAX_ALPHA = "max_alpha"
CONF_MIN_ALPHA = "min_alpha"
CONF_OFFSET_X = "offset_x"
CONF_OFFSET_Y = "offset_y"
CONF_PERIOD = "period"
CONF_PIVOT = "pivot"
CONF_SCALE = "scale"
CONF_SCALE_X = "scale_x"
CONF_SCALE_Y = "scale_y"

# Effect Element

EffectElement = shared.elements_ns.class_(
    "EffectElement", delegate_element.DelegateElement
)
EffectType = shared.elements_ns.enum("EffectType", is_class=True)

EFFECT_TYPE = {
    "PULSE": EffectType.PULSE,
    "BLINK": EffectType.BLINK,
    "FADE_IN": EffectType.FADE_IN,
    "FADE_OUT": EffectType.FADE_OUT,
}


def _validate_effect(config):
    if config[CONF_MIN_ALPHA] > config[CONF_MAX_ALPHA]:
        raise cv.Invalid(
            f"'{CONF_MIN_ALPHA}' ({config[CONF_MIN_ALPHA]}) must be <= '{CONF_MAX_ALPHA}' ({config[CONF_MAX_ALPHA]})"
        )
    return config


EFFECT_ELEMENT_SCHEMA = cv.All(
    delegate_element.DELEGATE_ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(EffectElement),
            cv.Optional(CONF_EFFECT, default="PULSE"): cv.enum(
                EFFECT_TYPE, upper=True, space="_"
            ),
            cv.Optional(
                CONF_PERIOD, default="2000ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MIN_ALPHA, default=0.0): shared.finite_float_range(
                min=0.0, max=1.0
            ),
            cv.Optional(CONF_MAX_ALPHA, default=1.0): shared.finite_float_range(
                min=0.0, max=1.0
            ),
            cv.Optional(CONF_DUTY_CYCLE, default=0.5): shared.finite_float_range(
                min=0.0, max=1.0
            ),
            cv.Optional(
                CONF_DURATION, default="500ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_EASING, default="EASE_IN_OUT"): cv.enum(
                transition.TRANSITION_EASING, upper=True, space="_"
            ),
        }
    ),
    _validate_effect,
)


async def effect_element_to_code(config, component, parent):
    var = await delegate_element.delegate_element_to_code(config, component, parent)
    cg.add(var.set_effect(config[CONF_EFFECT]))
    if config[CONF_PERIOD].total_milliseconds != 2000:
        cg.add(var.set_period(config[CONF_PERIOD]))
    if config[CONF_MIN_ALPHA] != 0.0:
        cg.add(var.set_min_alpha(config[CONF_MIN_ALPHA]))
    if config[CONF_MAX_ALPHA] != 1.0:
        cg.add(var.set_max_alpha(config[CONF_MAX_ALPHA]))
    if config[CONF_DUTY_CYCLE] != 0.5:
        cg.add(var.set_duty_cycle(config[CONF_DUTY_CYCLE]))
    if config[CONF_DURATION].total_milliseconds != 500:
        cg.add(var.set_duration(config[CONF_DURATION]))
    if str(config[CONF_EASING]) != str(transition.TransitionEasing.EASE_IN_OUT):
        cg.add(var.set_easing(config[CONF_EASING]))
    return var


element_registry.register_element(
    "effect", EFFECT_ELEMENT_SCHEMA, effect_element_to_code
)


# Transform Element

TransformElement = shared.elements_ns.class_(
    "TransformElement", delegate_element.DelegateElement
)
FilterMode = shared.elements_ns.enum("FilterMode", is_class=True)

FILTER_MODE = {
    "NEAREST": FilterMode.NEAREST,
    "BILINEAR": FilterMode.BILINEAR,
}


def _validate_transform(config):
    if CONF_SCALE in config and (
        CONF_SCALE_X in config or CONF_SCALE_Y in config
    ):
        raise cv.Invalid(
            f"'{CONF_SCALE}' cannot be combined with '{CONF_SCALE_X}' or '{CONF_SCALE_Y}'"
        )
    return config


TRANSFORM_ELEMENT_SCHEMA = cv.All(
    delegate_element.DELEGATE_ELEMENT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_ID): cv.declare_id(TransformElement),
            cv.Optional(CONF_PIVOT): geometry.anchor_schema(),
            cv.Optional(CONF_OFFSET_X): binding.FLOAT_BINDING_SCHEMA,
            cv.Optional(CONF_OFFSET_Y): binding.FLOAT_BINDING_SCHEMA,
            cv.Optional(CONF_SCALE): binding.FLOAT_BINDING_SCHEMA,
            cv.Optional(CONF_SCALE_X): binding.FLOAT_BINDING_SCHEMA,
            cv.Optional(CONF_SCALE_Y): binding.FLOAT_BINDING_SCHEMA,
            cv.Optional(CONF_ANGLE): binding.FLOAT_BINDING_SCHEMA,
            cv.Optional(CONF_FILTER, default="BILINEAR"): cv.enum(
                FILTER_MODE, upper=True, space="_"
            ),
        }
    ),
    _validate_transform,
)


async def transform_element_to_code(config, component, parent):
    var = await delegate_element.delegate_element_to_code(config, component, parent)
    if CONF_PIVOT in config:
        anchor = await geometry.anchor_to_code(config[CONF_PIVOT])
        cg.add(var.set_pivot(anchor))
    if CONF_OFFSET_X in config:
        await binding.apply_float_binding(
            config[CONF_OFFSET_X],
            var.set_offset_x,
            var.set_offset_x_fn,
            var.set_offset_x_curve,
            var.set_offset_x_smoothing,
        )
    if CONF_OFFSET_Y in config:
        await binding.apply_float_binding(
            config[CONF_OFFSET_Y],
            var.set_offset_y,
            var.set_offset_y_fn,
            var.set_offset_y_curve,
            var.set_offset_y_smoothing,
        )
    if CONF_SCALE in config:
        await binding.apply_float_binding(
            config[CONF_SCALE],
            var.set_scale,
            var.set_scale_fn,
            var.set_scale_curve,
            var.set_scale_smoothing,
        )
    if CONF_SCALE_X in config:
        await binding.apply_float_binding(
            config[CONF_SCALE_X],
            var.set_scale_x,
            var.set_scale_x_fn,
            var.set_scale_x_curve,
            var.set_scale_x_smoothing,
        )
    if CONF_SCALE_Y in config:
        await binding.apply_float_binding(
            config[CONF_SCALE_Y],
            var.set_scale_y,
            var.set_scale_y_fn,
            var.set_scale_y_curve,
            var.set_scale_y_smoothing,
        )
    if CONF_ANGLE in config:
        await binding.apply_float_binding(
            config[CONF_ANGLE],
            var.set_angle,
            var.set_angle_fn,
            var.set_angle_curve,
            var.set_angle_smoothing,
        )
    if str(config[CONF_FILTER]) != str(FilterMode.BILINEAR):
        cg.add(var.set_filter(config[CONF_FILTER]))
    return var


element_registry.register_element(
    "transform", TRANSFORM_ELEMENT_SCHEMA, transform_element_to_code
)
