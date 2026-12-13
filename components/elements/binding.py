import re

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, number, sensor, text, text_sensor, time
from esphome.const import CONF_ID, CONF_LAMBDA, CONF_STATE, CONF_TYPE
from esphome.core import CORE, CoroPriority, coroutine_with_priority

from . import color, shared, smoothing

CONF_ABOVE = "above"
CONF_ALL = "all"
CONF_ANY = "any"
CONF_BELOW = "below"
CONF_BINARY_SENSOR = "binary_sensor"
CONF_CASE = "case"
CONF_CASES = "cases"
CONF_COLOR = "color"
CONF_COLOR_MAP = "color_map"
CONF_COLOR_MAPS = "color_maps"
CONF_COLOR_SCHEME = "color_scheme"
CONF_CURVE = "curve"
CONF_DEFAULT = "default"
CONF_DUTY_CYCLE = "duty_cycle"
CONF_FALLBACK = "fallback"
CONF_FORMAT = "format"
CONF_HAS_STATE = "has_state"
CONF_MAX = "max"
CONF_MIN = "min"
CONF_MODE = "mode"
CONF_NON_EMPTY = "non_empty"
CONF_NOT = "not"
CONF_NUMBER = "number"
CONF_PART = "part"
CONF_PERIOD = "period"
CONF_PHASE = "phase"
CONF_RESET_ON_SHOW = "reset_on_show"
CONF_SENSOR = "sensor"
CONF_SMOOTH = "smooth"
CONF_SMOOTHING = "smoothing"
CONF_SOURCE = "source"
CONF_STOPS = "stops"
CONF_TEXT_ENTITY = "text_entity"
CONF_TEXT_SENSOR = "text_sensor"
CONF_TIME = "time"
CONF_VALUE = "value"
CONF_WAVE = "wave"

CurvePoint = shared.elements_ns.struct("CurvePoint")
WaveType = shared.elements_ns.enum("WaveType", is_class=True)
WaveConfig = shared.elements_ns.struct("WaveConfig")
TextCase = shared.elements_ns.enum("TextCase", is_class=True)
TimePart = shared.elements_ns.enum("TimePart", is_class=True)
FloatBinding = shared.elements_ns.class_("FloatBinding")
TextBinding = shared.elements_ns.class_("TextBinding")
ColorMapStop = shared.elements_ns.struct("ColorMapStop")
ColorMapCase = shared.elements_ns.struct("ColorMapCase")
ColorMap = shared.elements_ns.class_("ColorMap")
ColorBinding = shared.elements_ns.class_("ColorBinding")

TEXT_CASE = {
    "NONE": TextCase.NONE,
    "UPPER": TextCase.UPPER,
    "LOWER": TextCase.LOWER,
}

TIME_PART = {
    "SECOND": TimePart.SECOND,
    "MINUTE": TimePart.MINUTE,
    "HOUR": TimePart.HOUR,
    "HOUR_12": TimePart.HOUR_12,
    "DAY_OF_MONTH": TimePart.DAY_OF_MONTH,
    "DAY_OF_WEEK": TimePart.DAY_OF_WEEK,
    "MONTH": TimePart.MONTH,
    "DAY_PROGRESS": TimePart.DAY_PROGRESS,
}

WAVE_TYPE = {
    "SINE": WaveType.SINE,
    "COSINE": WaveType.COSINE,
    "TRIANGLE": WaveType.TRIANGLE,
    "RAMP": WaveType.RAMP,
    "SQUARE": WaveType.SQUARE,
}

TIME_FLOAT_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.use_id(time.RealTimeClock),
        cv.Required(CONF_PART): cv.enum(TIME_PART, upper=True, space="_"),
        cv.Optional(CONF_SMOOTH, default=False): cv.boolean,
    }
)

WAVE_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_TYPE, default="SINE"): cv.enum(
            WAVE_TYPE, upper=True, space="_"
        ),
        cv.Optional(CONF_MIN, default=0.0): shared.finite_float,
        cv.Optional(CONF_MAX, default=1.0): shared.finite_float,
        cv.Optional(CONF_PERIOD, default="1000ms"): shared.positive_time_period_ms(
            1, max_ms=0x7FFFFFFF
        ),
        cv.Optional(CONF_PHASE, default=0.0): shared.finite_float,
        cv.Optional(CONF_DUTY_CYCLE, default=0.5): shared.finite_float_range(
            min=0.0, max=1.0
        ),
        cv.Optional(CONF_RESET_ON_SHOW, default=False): cv.boolean,
    }
)

_FLOAT_SOURCE_KEYS = (
    CONF_VALUE,
    CONF_SENSOR,
    CONF_NUMBER,
    CONF_TIME,
    CONF_WAVE,
    CONF_LAMBDA,
)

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


def _float_source_fields(*, include_smoothing=True):
    fields = {
        cv.Optional(CONF_VALUE): shared.finite_float,
        cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
        cv.Optional(CONF_NUMBER): cv.use_id(number.Number),
        cv.Optional(CONF_TIME): TIME_FLOAT_SCHEMA,
        cv.Optional(CONF_WAVE): WAVE_SCHEMA,
        cv.Optional(CONF_LAMBDA): cv.returning_lambda,
        cv.Optional(CONF_CURVE): CURVE_SCHEMA,
    }
    if include_smoothing:
        fields[cv.Optional(CONF_SMOOTHING)] = smoothing.SMOOTHING_SCHEMA
    return fields


def _validate_float_binding(value):
    if isinstance(value, cv.Lambda):
        return {CONF_LAMBDA: value}
    if not isinstance(value, dict):
        return {CONF_VALUE: shared.finite_float(value)}

    cfg = cv.Schema(_float_source_fields())(value)
    sources = [k for k in _FLOAT_SOURCE_KEYS if k in cfg]
    if len(sources) != 1:
        keys_str = ", ".join(f"'{k}'" for k in _FLOAT_SOURCE_KEYS)
        raise cv.Invalid(
            f"Float binding must specify exactly one of {keys_str}"
        )
    return cfg


FLOAT_BINDING_SCHEMA = _validate_float_binding


def flat_float_source_schema(*, default_min=None, default_max=None, include_smoothing=True):
    fields = _float_source_fields(include_smoothing=include_smoothing)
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
    sources = [k for k in _FLOAT_SOURCE_KEYS if k in config]
    if len(sources) > 1:
        keys_str = ", ".join(f"'{k}'" for k in _FLOAT_SOURCE_KEYS)
        raise cv.Invalid(f"At most one of {keys_str} may be specified")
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


def _apply_ascii_case(text_str, text_case):
    if text_case == "UPPER":
        return "".join(
            chr(ord(c) - 32) if "a" <= c <= "z" else c for c in text_str
        )
    if text_case == "LOWER":
        return "".join(
            chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in text_str
        )
    return text_str


def _wrap_case_expr(expr, text_case):
    if text_case == "NONE":
        return expr
    return f"esphome::elements::apply_text_case({expr}, esphome::elements::TextCase::{text_case})"


def text_sensor_lambda(ts_var, fallback="", text_case="NONE"):
    val_expr = _wrap_case_expr(f"({ts_var})->state", text_case)
    if not fallback:
        return cg.RawExpression(
            f"[]() -> std::string {{ return ({ts_var})->has_state() ? {val_expr} : std::string(); }}"
        )
    fb_lit = cg.safe_exp(fallback)
    return cg.RawExpression(
        f"[]() -> std::string {{ return ({ts_var})->has_state() && !({ts_var})->state.empty() ? {val_expr} : std::string({fb_lit}); }}"
    )


def sensor_text_lambda(sens_var, fmt="%.1f", fallback="", text_case="NONE"):
    fmt_lit = cg.safe_exp(fmt)
    fb_expr = f"std::string({cg.safe_exp(fallback)})" if fallback else "std::string()"
    formatted = _wrap_case_expr(
        f"esphome::elements::format_sensor_value({fmt_lit}, static_cast<float>(({sens_var})->state))",
        text_case,
    )
    return cg.RawExpression(
        f"[]() -> std::string {{ return ({sens_var})->has_state() && std::isfinite(static_cast<float>(({sens_var})->state)) ? {formatted} : {fb_expr}; }}"
    )


def time_text_lambda(clock_var, fmt="%H:%M", fallback="", text_case="NONE"):
    fmt_lit = cg.safe_exp(fmt)
    fb_lit = cg.safe_exp(fallback)
    if text_case != "NONE":
        return cg.RawExpression(
            f"[]() -> std::string {{ return esphome::elements::format_time_value(({clock_var})->now(), {fmt_lit}, {fb_lit}, esphome::elements::TextCase::{text_case}); }}"
        )
    if fallback:
        return cg.RawExpression(
            f"[]() -> std::string {{ return esphome::elements::format_time_value(({clock_var})->now(), {fmt_lit}, {fb_lit}); }}"
        )
    return cg.RawExpression(
        f"[]() -> std::string {{ return esphome::elements::format_time_value(({clock_var})->now(), {fmt_lit}); }}"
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


_TEXT_SOURCE_KEYS = (
    CONF_VALUE,
    CONF_TEXT_SENSOR,
    CONF_TEXT_ENTITY,
    CONF_SENSOR,
    CONF_NUMBER,
    CONF_TIME,
    CONF_LAMBDA,
)


def _validate_text_binding(value):
    if isinstance(value, cv.Lambda):
        return {CONF_LAMBDA: value}
    if not isinstance(value, dict):
        return {CONF_VALUE: cv.string(value)}

    cfg = cv.Schema(
        {
            cv.Optional(CONF_VALUE): cv.string,
            cv.Optional(CONF_TEXT_SENSOR): cv.use_id(text_sensor.TextSensor),
            cv.Optional(CONF_TEXT_ENTITY): cv.use_id(text.Text),
            cv.Optional(CONF_SENSOR): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_NUMBER): cv.use_id(number.Number),
            cv.Optional(CONF_TIME): cv.use_id(time.RealTimeClock),
            cv.Optional(CONF_FORMAT): cv.string,
            cv.Optional(CONF_LAMBDA): cv.returning_lambda,
            cv.Optional(CONF_FALLBACK): cv.string,
            cv.Optional(CONF_CASE, default="NONE"): cv.enum(
                TEXT_CASE, upper=True
            ),
        }
    )(value)
    sources = [k for k in _TEXT_SOURCE_KEYS if k in cfg]
    if len(sources) != 1:
        keys_str = ", ".join(f"'{k}'" for k in _TEXT_SOURCE_KEYS)
        raise cv.Invalid(
            f"Text binding must specify exactly one of {keys_str}"
        )
    if CONF_FORMAT in cfg:
        if CONF_SENSOR in cfg or CONF_NUMBER in cfg:
            cfg[CONF_FORMAT] = validate_float_format(cfg[CONF_FORMAT])
        elif CONF_TIME not in cfg:
            raise cv.Invalid(
                f"'{CONF_FORMAT}' requires '{CONF_SENSOR}', '{CONF_NUMBER}', or '{CONF_TIME}'"
            )
    if CONF_FALLBACK in cfg and not any(
        k in cfg
        for k in (CONF_SENSOR, CONF_NUMBER, CONF_TEXT_SENSOR, CONF_TEXT_ENTITY, CONF_TIME)
    ):
        raise cv.Invalid(
            f"'{CONF_FALLBACK}' requires '{CONF_SENSOR}', '{CONF_NUMBER}', "
            f"'{CONF_TEXT_SENSOR}', '{CONF_TEXT_ENTITY}', or '{CONF_TIME}'"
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
    text_case = config.get(CONF_CASE, "NONE")
    if CONF_VALUE in config:
        val = config[CONF_VALUE]
        if isinstance(val, str) and text_case != "NONE":
            val = _apply_ascii_case(val, text_case)
        cg.add(set_static_fn(val))
    elif CONF_TEXT_SENSOR in config or CONF_TEXT_ENTITY in config:
        key = CONF_TEXT_SENSOR if CONF_TEXT_SENSOR in config else CONF_TEXT_ENTITY
        ts = await cg.get_variable(config[key])
        cg.add(
            set_fn_fn(
                text_sensor_lambda(ts, config.get(CONF_FALLBACK, ""), text_case)
            )
        )
    elif CONF_SENSOR in config or CONF_NUMBER in config:
        key = CONF_SENSOR if CONF_SENSOR in config else CONF_NUMBER
        sens = await cg.get_variable(config[key])
        cg.add(
            set_fn_fn(
                sensor_text_lambda(
                    sens,
                    config.get(CONF_FORMAT, "%.1f"),
                    config.get(CONF_FALLBACK, ""),
                    text_case,
                )
            )
        )
        if set_float_source_fn is not None:
            cg.add(set_float_source_fn(sensor_float_lambda(sens)))
    elif CONF_TIME in config:
        clock = await cg.get_variable(config[CONF_TIME])
        cg.add(
            set_fn_fn(
                time_text_lambda(
                    clock,
                    config.get(CONF_FORMAT, "%H:%M"),
                    config.get(CONF_FALLBACK, ""),
                    text_case,
                )
            )
        )
    elif CONF_LAMBDA in config:
        target_fn = set_lambda_fn if set_lambda_fn is not None else set_fn_fn
        CORE.add_job(
            _apply_text_lambda_job,
            config[CONF_LAMBDA],
            lambda_args,
            target_fn,
            text_case,
        )


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _apply_text_lambda_job(lam_cfg, lambda_args, set_fn, text_case="NONE"):
    lam = await cg.process_lambda(
        lam_cfg,
        list(lambda_args),
        return_type=cg.std_string,
    )
    if text_case != "NONE":
        params = ", ".join(f"{t} {n}" for t, n in lambda_args)
        args = ", ".join(n for _, n in lambda_args)
        wrapped = _wrap_case_expr(f"({lam})({args})", text_case)
        cg.add(
            set_fn(
                cg.RawExpression(f"[]({params}) -> std::string {{ return {wrapped}; }}")
            )
        )
    else:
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
    elif CONF_SENSOR in config or CONF_NUMBER in config:
        key = CONF_SENSOR if CONF_SENSOR in config else CONF_NUMBER
        sens = await cg.get_variable(config[key])
        fn_expr = sensor_float_lambda(sens)
        for proxy in proxies:
            cg.add(proxy.set_fn(fn_expr))
    elif CONF_TIME in config:
        t_cfg = config[CONF_TIME]
        clock = await cg.get_variable(t_cfg[CONF_ID])
        part = TIME_PART[t_cfg[CONF_PART]]
        smooth = "true" if t_cfg[CONF_SMOOTH] else "false"
        fn_expr = cg.RawExpression(
            f"[]() -> float {{ return esphome::elements::read_time_part({clock}, {part}, {smooth}); }}"
        )
        for proxy in proxies:
            cg.add(proxy.set_fn(fn_expr))
    elif CONF_WAVE in config:
        w_cfg = config[CONF_WAVE]
        wave_struct = cg.StructInitializer(
            WaveConfig,
            ("type", WAVE_TYPE[w_cfg[CONF_TYPE]]),
            ("min", float(w_cfg[CONF_MIN])),
            ("max", float(w_cfg[CONF_MAX])),
            ("period_ms", int(w_cfg[CONF_PERIOD].total_milliseconds)),
            ("phase", float(w_cfg[CONF_PHASE])),
            ("duty_cycle", float(w_cfg[CONF_DUTY_CYCLE])),
            ("reset_on_show", bool(w_cfg[CONF_RESET_ON_SHOW])),
        )
        for proxy in proxies:
            cg.add(proxy.set_wave(wave_struct))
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


def _validate_numeric_condition(value, key, cls):
    cfg = cv.All(
        cv.Schema(
            {
                cv.Required(key): cv.use_id(cls),
                cv.Optional(CONF_ABOVE): shared.finite_float,
                cv.Optional(CONF_BELOW): shared.finite_float,
                cv.Optional(CONF_HAS_STATE): cv.boolean,
            }
        ),
        cv.has_at_least_one_key(CONF_ABOVE, CONF_BELOW, CONF_HAS_STATE),
    )(value)
    if cfg.get(CONF_HAS_STATE) is False and (
        CONF_ABOVE in cfg or CONF_BELOW in cfg
    ):
        raise cv.Invalid(
            f"'{CONF_HAS_STATE}: false' cannot be combined with '{CONF_ABOVE}' or '{CONF_BELOW}'"
        )
    if CONF_ABOVE in cfg and CONF_BELOW in cfg and cfg[CONF_ABOVE] >= cfg[CONF_BELOW]:
        raise cv.Invalid(
            f"'{CONF_ABOVE}' ({cfg[CONF_ABOVE]}) must be < '{CONF_BELOW}' ({cfg[CONF_BELOW]})"
        )
    return cfg


def _validate_string_condition(value, key, cls):
    cfg = cv.All(
        cv.Schema(
            {
                cv.Required(key): cv.use_id(cls),
                cv.Optional(CONF_STATE): cv.string,
                cv.Optional(CONF_NON_EMPTY): cv.boolean,
                cv.Optional(CONF_HAS_STATE): cv.boolean,
            }
        ),
        cv.has_at_least_one_key(CONF_STATE, CONF_NON_EMPTY, CONF_HAS_STATE),
    )(value)
    if cfg.get(CONF_HAS_STATE) is False and (
        CONF_STATE in cfg or CONF_NON_EMPTY in cfg
    ):
        raise cv.Invalid(
            f"'{CONF_HAS_STATE}: false' cannot be combined with '{CONF_STATE}' or '{CONF_NON_EMPTY}'"
        )
    return cfg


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
        cfg = cv.Schema(
            {
                cv.Required(CONF_BINARY_SENSOR): cv.use_id(binary_sensor.BinarySensor),
                cv.Optional(CONF_STATE): cv.boolean,
                cv.Optional(CONF_HAS_STATE): cv.boolean,
            }
        )(value)
        if cfg.get(CONF_HAS_STATE) is False and CONF_STATE in cfg:
            raise cv.Invalid(
                f"'{CONF_HAS_STATE}: false' cannot be combined with '{CONF_STATE}'"
            )
        if CONF_STATE not in cfg and CONF_HAS_STATE not in cfg:
            cfg[CONF_STATE] = True
        return cfg
    if CONF_SENSOR in value:
        return _validate_numeric_condition(value, CONF_SENSOR, sensor.Sensor)
    if CONF_NUMBER in value:
        return _validate_numeric_condition(value, CONF_NUMBER, number.Number)
    if CONF_TEXT_SENSOR in value:
        return _validate_string_condition(
            value, CONF_TEXT_SENSOR, text_sensor.TextSensor
        )
    if CONF_TEXT_ENTITY in value:
        return _validate_string_condition(value, CONF_TEXT_ENTITY, text.Text)

    raise cv.Invalid(
        f"Invalid condition: expected binary_sensor ID, lambda, or dict with one of "
        f"'{CONF_BINARY_SENSOR}', '{CONF_SENSOR}', '{CONF_NUMBER}', "
        f"'{CONF_TEXT_SENSOR}', '{CONF_TEXT_ENTITY}', '{CONF_ALL}', '{CONF_ANY}', '{CONF_NOT}'"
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
        if config.get(CONF_HAS_STATE) is False:
            return f"(!({bs})->has_state())"
        checks = [f"({bs})->has_state()"]
        if CONF_STATE in config:
            expected = "true" if config[CONF_STATE] else "false"
            checks.append(f"({bs})->state == {expected}")
        return "(" + " && ".join(checks) + ")"
    if CONF_SENSOR in config or CONF_NUMBER in config:
        key = CONF_SENSOR if CONF_SENSOR in config else CONF_NUMBER
        sens = await cg.get_variable(config[key])
        if config.get(CONF_HAS_STATE) is False:
            return f"(!(({sens})->has_state() && std::isfinite(({sens})->state)))"
        checks = [f"({sens})->has_state()", f"std::isfinite(({sens})->state)"]
        if CONF_ABOVE in config:
            checks.append(f"({sens})->state > {float(config[CONF_ABOVE])}f")
        if CONF_BELOW in config:
            checks.append(f"({sens})->state < {float(config[CONF_BELOW])}f")
        return "(" + " && ".join(checks) + ")"
    if CONF_TEXT_SENSOR in config or CONF_TEXT_ENTITY in config:
        key = CONF_TEXT_SENSOR if CONF_TEXT_SENSOR in config else CONF_TEXT_ENTITY
        ts = await cg.get_variable(config[key])
        if config.get(CONF_HAS_STATE) is False:
            return f"(!({ts})->has_state())"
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
