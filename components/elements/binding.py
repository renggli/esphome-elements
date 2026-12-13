import re

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, sensor, text_sensor
from esphome.const import CONF_ID, CONF_LAMBDA, CONF_STATE
from esphome.core import CORE, CoroPriority, coroutine_with_priority

from . import color, shared, smoothing

CONF_ABOVE = "above"
CONF_ALL = "all"
CONF_ANY = "any"
CONF_BELOW = "below"
CONF_BINARY_SENSOR = "binary_sensor"
CONF_CASES = "cases"
CONF_COLOR = "color"
CONF_COLOR_MAP = "color_map"
CONF_COLOR_MAPS = "color_maps"
CONF_COLOR_SCHEME = "color_scheme"
CONF_CURVE = "curve"
CONF_DEFAULT = "default"
CONF_FALLBACK = "fallback"
CONF_FORMAT = "format"
CONF_MAX = "max"
CONF_MIN = "min"
CONF_MODE = "mode"
CONF_NON_EMPTY = "non_empty"
CONF_NOT = "not"
CONF_SENSOR = "sensor"
CONF_SMOOTHING = "smoothing"
CONF_SOURCE = "source"
CONF_STOPS = "stops"
CONF_TEXT_SENSOR = "text_sensor"
CONF_VALUE = "value"

CurvePoint = shared.elements_ns.struct("CurvePoint")
FloatBinding = shared.elements_ns.class_("FloatBinding")
TextBinding = shared.elements_ns.class_("TextBinding")
ColorMapStop = shared.elements_ns.struct("ColorMapStop")
ColorMapCase = shared.elements_ns.struct("ColorMapCase")
ColorMap = shared.elements_ns.class_("ColorMap")
ColorBinding = shared.elements_ns.class_("ColorBinding")

COLOR_MAP_MODES = ("STEPPED", "INTERPOLATE")

_COLOR_STOP_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_VALUE): shared.finite_float,
        cv.Required(CONF_COLOR): color.COLOR_SCHEMA,
    }
)


def _validate_color_map(config):
    has_stops = CONF_STOPS in config
    has_scheme = CONF_COLOR_SCHEME in config
    has_cases = CONF_CASES in config
    count = int(has_stops) + int(has_scheme) + int(has_cases)
    if count != 1:
        raise cv.Invalid(
            f"ColorMap must specify exactly one of '{CONF_STOPS}', '{CONF_COLOR_SCHEME}', or '{CONF_CASES}'"
        )

    mode = config.get(CONF_MODE)
    if has_stops:
        if CONF_DEFAULT in config:
            raise cv.Invalid(
                f"'{CONF_DEFAULT}' is only supported on '{CONF_CASES}' color_maps"
            )
        if mode == "INTERPOLATE":
            raise cv.Invalid(
                f"'{CONF_STOPS}' cannot be combined with '{CONF_MODE}: interpolate'"
            )
        if CONF_MIN in config or CONF_MAX in config:
            raise cv.Invalid(f"'{CONF_MIN}' / '{CONF_MAX}' require '{CONF_COLOR_SCHEME}'")
    elif has_scheme:
        if CONF_DEFAULT in config:
            raise cv.Invalid(
                f"'{CONF_DEFAULT}' is only supported on '{CONF_CASES}' color_maps"
            )
        if mode == "STEPPED":
            raise cv.Invalid(
                f"'{CONF_COLOR_SCHEME}' cannot be combined with '{CONF_MODE}: stepped'"
            )
        if CONF_MIN not in config or CONF_MAX not in config:
            raise cv.Invalid(
                f"'{CONF_COLOR_SCHEME}' color_map requires both '{CONF_MIN}' and '{CONF_MAX}'"
            )
        if config[CONF_MAX] <= config[CONF_MIN]:
            raise cv.Invalid(
                f"'{CONF_MAX}' ({config[CONF_MAX]}) must be greater than '{CONF_MIN}' ({config[CONF_MIN]})"
            )
    elif has_cases:
        if mode is not None or CONF_MIN in config or CONF_MAX in config:
            raise cv.Invalid(
                f"'{CONF_CASES}' color_map cannot be combined with '{CONF_MODE}', '{CONF_MIN}', or '{CONF_MAX}'"
            )
        config.setdefault(CONF_DEFAULT, color.COLOR_SCHEMA("#ffffff"))
    return config


COLOR_MAP_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_ID): cv.declare_id(ColorMap),
            cv.Optional(CONF_MODE): cv.one_of(*COLOR_MAP_MODES, upper=True),
            cv.Optional(CONF_STOPS): cv.All(
                cv.ensure_list(_COLOR_STOP_SCHEMA), cv.Length(min=1)
            ),
            cv.Optional(CONF_MIN): shared.finite_float,
            cv.Optional(CONF_MAX): shared.finite_float,
            cv.Optional(CONF_COLOR_SCHEME): color.COLOR_SCHEME_SCHEMA,
            cv.Optional(CONF_CASES): cv.All(
                cv.Schema({cv.string_strict: color.COLOR_SCHEMA}),
                cv.Length(min=1),
            ),
            cv.Optional(CONF_DEFAULT): color.COLOR_SCHEMA,
        }
    ),
    _validate_color_map,
)


_CURVE_TABLE_COUNTER = 0
_COLOR_MAP_TABLE_COUNTER = 0


async def color_map_to_code(config):
    global _COLOR_MAP_TABLE_COUNTER
    _COLOR_MAP_TABLE_COUNTER += 1
    idx = _COLOR_MAP_TABLE_COUNTER

    if CONF_STOPS in config:
        stops = sorted(config[CONF_STOPS], key=lambda s: s[CONF_VALUE])
        inits = [
            cg.StructInitializer(
                ColorMapStop,
                ("value", float(s[CONF_VALUE])),
                ("color", cg.ArrayInitializer(*color.resolve_color_tuple(s[CONF_COLOR]))),
            )
            for s in stops
        ]
        arr_id = f"__elements_cmap_stops_{idx}"
        cg.add_global(
            cg.RawStatement(
                f"static const esphome::elements::ColorMapStop {arr_id}[] PROGMEM = "
                f"{{{', '.join(str(x) for x in inits)}}};"
            )
        )
        return cg.new_Pvariable(
            config[CONF_ID],
            cg.RawExpression(arr_id),
            len(stops),
        )

    if CONF_COLOR_SCHEME in config:
        scheme = await color.color_scheme_to_code(config[CONF_COLOR_SCHEME])
        return cg.new_Pvariable(
            config[CONF_ID],
            scheme,
            float(config[CONF_MIN]),
            float(config[CONF_MAX]),
        )

    cases = list(config[CONF_CASES].items())
    inits = [
        cg.StructInitializer(
            ColorMapCase,
            ("key", k),
            ("color", cg.ArrayInitializer(*color.resolve_color_tuple(c))),
        )
        for k, c in cases
    ]
    arr_id = f"__elements_cmap_cases_{idx}"
    cg.add_global(
        cg.RawStatement(
            f"static const esphome::elements::ColorMapCase {arr_id}[] PROGMEM = "
            f"{{{', '.join(str(x) for x in inits)}}};"
        )
    )
    default_col = await color.color_to_code(config[CONF_DEFAULT])
    return cg.new_Pvariable(
        config[CONF_ID],
        cg.RawExpression(arr_id),
        len(cases),
        default_col,
    )


def _validate_curve(value):
    pts = cv.ensure_list(
        cv.All(cv.ensure_list(shared.finite_float), cv.Length(min=2, max=2))
    )(value)
    if len(pts) < 2:
        raise cv.Invalid(f"'{CONF_CURVE}' must have at least 2 [x, y] points")
    for i in range(1, len(pts)):
        if pts[i][0] <= pts[i - 1][0]:
            raise cv.Invalid(
                f"'{CONF_CURVE}' x-values must be strictly increasing (got {pts[i - 1][0]} then {pts[i][0]})"
            )
    return [(float(x), float(y)) for x, y in pts]


CURVE_SCHEMA = _validate_curve


def curve_to_code(pts):
    global _CURVE_TABLE_COUNTER
    _CURVE_TABLE_COUNTER += 1
    arr_id = f"__elements_curve_{_CURVE_TABLE_COUNTER}"
    inits = [
        cg.StructInitializer(CurvePoint, ("x", x), ("y", y)) for x, y in pts
    ]
    cg.add_global(
        cg.RawStatement(
            f"static const esphome::elements::CurvePoint {arr_id}[] PROGMEM = "
            f"{{{', '.join(str(p) for p in inits)}}};"
        )
    )
    return cg.RawExpression(arr_id), len(pts)


def _validate_float_binding(value):
    if isinstance(value, cv.Lambda):
        return {CONF_LAMBDA: value}
    if not isinstance(value, dict):
        return {CONF_VALUE: shared.finite_float(value)}

    cfg = cv.Schema(
        {
            cv.Optional(CONF_VALUE): shared.finite_float,
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_LAMBDA): cv.returning_lambda,
            cv.Optional(CONF_CURVE): CURVE_SCHEMA,
            cv.Optional(CONF_SMOOTHING): smoothing.SMOOTHING_SCHEMA,
        }
    )(value)
    sources = [k for k in (CONF_VALUE, CONF_SENSOR, CONF_LAMBDA) if k in cfg]
    if len(sources) != 1:
        raise cv.Invalid(
            f"Float binding must specify exactly one of '{CONF_VALUE}', '{CONF_SENSOR}', or '{CONF_LAMBDA}'"
        )
    return cfg


FLOAT_BINDING_SCHEMA = _validate_float_binding


def flat_float_source_schema(*, default_min=None, default_max=None, include_smoothing=True):
    fields = {
        cv.Optional(CONF_VALUE): shared.finite_float,
        cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
        cv.Optional(CONF_LAMBDA): cv.returning_lambda,
        cv.Optional(CONF_CURVE): CURVE_SCHEMA,
    }
    if include_smoothing:
        fields[cv.Optional(CONF_SMOOTHING)] = smoothing.SMOOTHING_SCHEMA
    if default_min is not None:
        fields[cv.Optional(CONF_MIN, default=default_min)] = shared.finite_float
    else:
        fields[cv.Optional(CONF_MIN)] = shared.finite_float
    if default_max is not None:
        fields[cv.Optional(CONF_MAX, default=default_max)] = shared.finite_float
    else:
        fields[cv.Optional(CONF_MAX)] = shared.finite_float
    return fields


def validate_flat_chart_range(config, *, require_paired_range=False):
    sources = [k for k in (CONF_VALUE, CONF_LAMBDA, CONF_SENSOR) if k in config]
    if len(sources) > 1:
        raise cv.Invalid(
            f"At most one of '{CONF_VALUE}', '{CONF_LAMBDA}', or '{CONF_SENSOR}' may be specified"
        )
    has_min = CONF_MIN in config
    has_max = CONF_MAX in config
    if require_paired_range and has_min != has_max:
        raise cv.Invalid(
            f"'{CONF_MIN}' and '{CONF_MAX}' must both be specified together for fixed scaling"
        )
    if has_min and has_max and config[CONF_MAX] <= config[CONF_MIN]:
        raise cv.Invalid(
            f"'{CONF_MAX}' ({config[CONF_MAX]}) must be greater than '{CONF_MIN}' ({config[CONF_MIN]})"
        )
    return config


def sensor_float_lambda(sensor_var):
    return cg.RawExpression(
        f"[]() -> float {{ return ({sensor_var})->has_state() ? static_cast<float>(({sensor_var})->state) : NAN; }}"
    )


def text_sensor_lambda(ts_var, fallback=""):
    if not fallback:
        return cg.RawExpression(
            f"[]() -> std::string {{ return ({ts_var})->has_state() ? ({ts_var})->state : std::string(); }}"
        )
    fb_lit = cg.safe_exp(fallback)
    return cg.RawExpression(
        f"[]() -> std::string {{ return ({ts_var})->has_state() && !({ts_var})->state.empty() ? ({ts_var})->state : std::string({fb_lit}); }}"
    )


def sensor_text_lambda(sens_var, fmt="%.1f", fallback=""):
    fmt_lit = cg.safe_exp(fmt)
    fb_expr = f"std::string({cg.safe_exp(fallback)})" if fallback else "std::string()"
    return cg.RawExpression(
        f"[]() -> std::string {{ return ({sens_var})->has_state() ? esphome::elements::format_sensor_value({fmt_lit}, static_cast<float>(({sens_var})->state)) : {fb_expr}; }}"
    )


_FLOAT_FMT_TOKEN_RE = re.compile(
    r"%(?:%|[-+ #0]*(?:\d+)?(?:\.\d*)?[fFeEgGaA])"
)


def validate_float_format(value):
    value = cv.string(value)
    specs = 0
    idx = 0
    while idx < len(value):
        pos = value.find("%", idx)
        if pos == -1:
            break
        m = _FLOAT_FMT_TOKEN_RE.match(value, pos)
        if m is None:
            raise cv.Invalid(
                f"Invalid float format specifier at index {pos} in '{value}'"
            )
        if m.group(0) != "%%":
            specs += 1
        idx = m.end()
    if specs > 1:
        raise cv.Invalid(
            f"Format string may contain at most one float specifier: '{value}'"
        )
    return value


def _validate_text_binding(value):
    if isinstance(value, cv.Lambda):
        return {CONF_LAMBDA: value}
    if not isinstance(value, dict):
        return {CONF_VALUE: cv.string(value)}

    cfg = cv.Schema(
        {
            cv.Optional(CONF_VALUE): cv.string,
            cv.Optional(CONF_TEXT_SENSOR): cv.use_id(text_sensor.TextSensor),
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_FORMAT): validate_float_format,
            cv.Optional(CONF_LAMBDA): cv.returning_lambda,
            cv.Optional(CONF_FALLBACK): cv.string,
        }
    )(value)
    sources = [
        k for k in (CONF_VALUE, CONF_TEXT_SENSOR, CONF_SENSOR, CONF_LAMBDA) if k in cfg
    ]
    if len(sources) != 1:
        raise cv.Invalid(
            f"Text binding must specify exactly one of '{CONF_VALUE}', '{CONF_TEXT_SENSOR}', '{CONF_SENSOR}', or '{CONF_LAMBDA}'"
        )
    if CONF_FORMAT in cfg and CONF_SENSOR not in cfg:
        raise cv.Invalid(f"'{CONF_FORMAT}' requires '{CONF_SENSOR}'")
    if CONF_FALLBACK in cfg and CONF_SENSOR not in cfg and CONF_TEXT_SENSOR not in cfg:
        raise cv.Invalid(
            f"'{CONF_FALLBACK}' requires '{CONF_SENSOR}' or '{CONF_TEXT_SENSOR}'"
        )
    return cfg


TEXT_BINDING_SCHEMA = _validate_text_binding


async def apply_text_binding(
    config,
    set_static_fn,
    set_fn_fn,
    set_float_source_fn=None,
    set_lambda_fn=None,
    lambda_args=(),
):
    if CONF_VALUE in config:
        cg.add(set_static_fn(config[CONF_VALUE]))
    elif CONF_TEXT_SENSOR in config:
        ts = await cg.get_variable(config[CONF_TEXT_SENSOR])
        cg.add(set_fn_fn(text_sensor_lambda(ts, config.get(CONF_FALLBACK, ""))))
    elif CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        cg.add(
            set_fn_fn(
                sensor_text_lambda(
                    sens,
                    config.get(CONF_FORMAT, "%.1f"),
                    config.get(CONF_FALLBACK, ""),
                )
            )
        )
        if set_float_source_fn is not None:
            cg.add(set_float_source_fn(sensor_float_lambda(sens)))
    elif CONF_LAMBDA in config:
        target_fn = set_lambda_fn if set_lambda_fn is not None else set_fn_fn
        CORE.add_job(
            _apply_text_lambda_job, config[CONF_LAMBDA], lambda_args, target_fn
        )


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _apply_text_lambda_job(lam_cfg, lambda_args, set_fn):
    lam = await cg.process_lambda(
        lam_cfg,
        list(lambda_args),
        return_type=cg.std_string,
    )
    cg.add(set_fn(lam))


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _apply_float_lambda_job(lam_cfg, lambda_args, set_lambda_fn, proxies):
    lam = await cg.process_lambda(
        lam_cfg,
        list(lambda_args),
        return_type=cg.float_,
    )
    if set_lambda_fn is not None:
        cg.add(set_lambda_fn(lam))
    else:
        for proxy in proxies:
            cg.add(proxy.set_fn(lam))


async def apply_float_binding(
    config,
    binding_expr,
    lambda_args=(),
    set_static_fn=None,
    set_lambda_fn=None,
):
    binding_exprs = (
        [binding_expr] if isinstance(binding_expr, str) else list(binding_expr)
    )
    proxies = [cg.MockObj(expr, "->") for expr in binding_exprs]

    if CONF_VALUE in config:
        val = float(config[CONF_VALUE])
        if set_static_fn is not None:
            cg.add(set_static_fn(val))
        else:
            for proxy in proxies:
                cg.add(proxy.set_static(val))
    elif CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        fn_expr = sensor_float_lambda(sens)
        for proxy in proxies:
            cg.add(proxy.set_fn(fn_expr))
    elif CONF_LAMBDA in config:
        CORE.add_job(
            _apply_float_lambda_job,
            config[CONF_LAMBDA],
            lambda_args,
            set_lambda_fn,
            proxies,
        )

    if CONF_CURVE in config:
        arr_expr, count = curve_to_code(config[CONF_CURVE])
        for proxy in proxies:
            cg.add(proxy.set_curve(arr_expr, count))
    if CONF_SMOOTHING in config:
        sm_expr = smoothing.smoothing_to_code(config[CONF_SMOOTHING])
        for proxy in proxies:
            cg.add(proxy.set_smoothing(sm_expr))


_COLOR_MAP_REF_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_COLOR_MAP): cv.use_id(ColorMap),
        cv.Optional(CONF_SOURCE): cv.use_id(None),
    }
)


def color_binding_schema():
    def validator(value):
        if isinstance(value, dict) and CONF_COLOR_MAP in value:
            return _COLOR_MAP_REF_SCHEMA(value)
        return color.COLOR_SCHEME_SCHEMA(value)

    return validator


def is_color_map_binding(config):
    return isinstance(config, dict) and CONF_COLOR_MAP in config


async def apply_color_binding(config, binding_expr):
    proxy = cg.MockObj(binding_expr, "->")
    if is_color_map_binding(config):
        cmap = await cg.get_variable(config[CONF_COLOR_MAP])
        cg.add(proxy.set_map(cmap))
        if CONF_SOURCE in config:
            src = await cg.get_variable(config[CONF_SOURCE])
            cg.add(
                cg.RawExpression(
                    f"esphome::elements::bind_color_source({binding_expr}, {src})"
                )
            )
        return

    if color.is_solid_static_scheme(config):
        cg.add(proxy.set_color(await color.color_to_code(config[color.CONF_COLOR])))
        return

    cg.add(proxy.set_scheme(await color.color_scheme_to_code(config)))


def _validate_condition(value):
    if isinstance(value, cv.Lambda):
        return {CONF_LAMBDA: value}
    if not isinstance(value, dict):
        return {CONF_BINARY_SENSOR: cv.use_id(binary_sensor.BinarySensor)(value), CONF_STATE: True}

    if CONF_LAMBDA in value:
        return cv.Schema({cv.Required(CONF_LAMBDA): cv.returning_lambda})(value)
    if CONF_ALL in value:
        return cv.Schema(
            {
                cv.Required(CONF_ALL): cv.All(
                    cv.ensure_list(_validate_condition), cv.Length(min=1)
                )
            }
        )(value)
    if CONF_ANY in value:
        return cv.Schema(
            {
                cv.Required(CONF_ANY): cv.All(
                    cv.ensure_list(_validate_condition), cv.Length(min=1)
                )
            }
        )(value)
    if CONF_NOT in value:
        return cv.Schema({cv.Required(CONF_NOT): _validate_condition})(value)
    if CONF_BINARY_SENSOR in value:
        return cv.Schema(
            {
                cv.Required(CONF_BINARY_SENSOR): cv.use_id(binary_sensor.BinarySensor),
                cv.Optional(CONF_STATE, default=True): cv.boolean,
            }
        )(value)
    if CONF_SENSOR in value:
        cfg = cv.All(
            cv.Schema(
                {
                    cv.Required(CONF_SENSOR): cv.use_id(sensor.Sensor),
                    cv.Optional(CONF_ABOVE): shared.finite_float,
                    cv.Optional(CONF_BELOW): shared.finite_float,
                }
            ),
            cv.has_at_least_one_key(CONF_ABOVE, CONF_BELOW),
        )(value)
        if CONF_ABOVE in cfg and CONF_BELOW in cfg and cfg[CONF_ABOVE] >= cfg[CONF_BELOW]:
            raise cv.Invalid(
                f"'{CONF_ABOVE}' ({cfg[CONF_ABOVE]}) must be < '{CONF_BELOW}' ({cfg[CONF_BELOW]})"
            )
        return cfg
    if CONF_TEXT_SENSOR in value:
        return cv.All(
            cv.Schema(
                {
                    cv.Required(CONF_TEXT_SENSOR): cv.use_id(text_sensor.TextSensor),
                    cv.Optional(CONF_STATE): cv.string,
                    cv.Optional(CONF_NON_EMPTY): cv.boolean,
                }
            ),
            cv.has_at_least_one_key(CONF_STATE, CONF_NON_EMPTY),
        )(value)

    raise cv.Invalid(
        f"Invalid condition: expected binary_sensor ID, lambda, or dict with one of "
        f"'{CONF_BINARY_SENSOR}', '{CONF_SENSOR}', '{CONF_TEXT_SENSOR}', '{CONF_ALL}', '{CONF_ANY}', '{CONF_NOT}'"
    )


CONDITION_SCHEMA = _validate_condition


async def _condition_expr(config, with_element: bool = True):
    if CONF_ALL in config:
        parts = [
            await _condition_expr(c, with_element=with_element)
            for c in config[CONF_ALL]
        ]
        return "(" + " && ".join(parts) + ")"
    if CONF_ANY in config:
        parts = [
            await _condition_expr(c, with_element=with_element)
            for c in config[CONF_ANY]
        ]
        return "(" + " || ".join(parts) + ")"
    if CONF_NOT in config:
        inner = await _condition_expr(config[CONF_NOT], with_element=with_element)
        return f"(!{inner})"
    if CONF_BINARY_SENSOR in config:
        bs = await cg.get_variable(config[CONF_BINARY_SENSOR])
        expected = "true" if config.get(CONF_STATE, True) else "false"
        return f"(({bs})->has_state() && ({bs})->state == {expected})"
    if CONF_SENSOR in config:
        sens = await cg.get_variable(config[CONF_SENSOR])
        checks = [f"({sens})->has_state()", f"std::isfinite(({sens})->state)"]
        if CONF_ABOVE in config:
            checks.append(f"({sens})->state > {float(config[CONF_ABOVE])}f")
        if CONF_BELOW in config:
            checks.append(f"({sens})->state < {float(config[CONF_BELOW])}f")
        return "(" + " && ".join(checks) + ")"
    if CONF_TEXT_SENSOR in config:
        ts = await cg.get_variable(config[CONF_TEXT_SENSOR])
        checks = [f"({ts})->has_state()"]
        if CONF_STATE in config:
            lit = cg.safe_exp(config[CONF_STATE])
            checks.append(f"({ts})->state == {lit}")
        if CONF_NON_EMPTY in config:
            if config[CONF_NON_EMPTY]:
                checks.append(f"!({ts})->state.empty()")
            else:
                checks.append(f"({ts})->state.empty()")
        return "(" + " && ".join(checks) + ")"
    if CONF_LAMBDA in config:
        if not with_element:
            lam = await cg.process_lambda(
                config[CONF_LAMBDA],
                [],
                return_type=cg.bool_,
            )
            return f"(({lam})())"
        lam = await cg.process_lambda(
            config[CONF_LAMBDA],
            [(shared.ElementRef, "element")],
            return_type=cg.bool_,
        )
        return f"(({lam})(element))"
    return "true"


async def condition_to_code(config):
    if CONF_LAMBDA in config:
        return await cg.process_lambda(
            config[CONF_LAMBDA],
            [(shared.ElementRef, "element")],
            return_type=cg.bool_,
        )
    expr = await _condition_expr(config)
    return cg.RawExpression(
        f"[](esphome::elements::Element& element) -> bool {{ (void) element; return {expr}; }}"
    )


async def bool_condition_expr(config):
    if CONF_LAMBDA in config:
        lam = await cg.process_lambda(config[CONF_LAMBDA], [], return_type=cg.bool_)
        return f"({lam})()"
    return await _condition_expr(config, with_element=False)


async def bool_condition_to_code(config):
    if CONF_LAMBDA in config:
        return await cg.process_lambda(config[CONF_LAMBDA], [], return_type=cg.bool_)
    expr = await _condition_expr(config, with_element=False)
    return cg.RawExpression(f"[]() -> bool {{ return {expr}; }}")
