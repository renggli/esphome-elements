import colorsys
import logging
import re

import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.core as core
from esphome.components import color
from esphome.const import CONF_COLOR, CONF_ID
from . import shared

_LOGGER = logging.getLogger(__name__)

CONF_CS_FROM = "from"
CONF_CS_HUE_OFFSET = "hue_offset"
CONF_CS_MIN_BRIGHTNESS = "min_brightness"
CONF_CS_SATURATION_SCALE = "saturation_scale"
CONF_CS_SCHEME = "scheme"
CONF_CS_SCHEMES = "schemes"
CONF_CS_STEPS = "steps"
CONF_CS_SWEEP = "sweep"
CONF_CS_TO = "to"
CONF_CS_VALUE_SCALE = "value_scale"
CONF_CS_FRACTION = "fraction"

# ---------------------------------------------------------------------------
# Color parsing
# ---------------------------------------------------------------------------


_HEX_COLOR_RE = re.compile(
    r"[0-9a-fA-F]{3}|[0-9a-fA-F]{4}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8}"
)


def _color_validation(value):
    if not isinstance(value, str) or not value.startswith("#"):
        raise cv.Invalid("Invalid value for hex color")
    value = value[1:]
    if not _HEX_COLOR_RE.fullmatch(value):
        if len(value) not in (3, 4, 6, 8):
            raise cv.Invalid("Hex color must have 3, 4, 6, or 8 hex digits")
        raise cv.Invalid("Color must be hexadecimal")
    try:
        if len(value) == 8:
            return (
                int(value[0:2], 16),
                int(value[2:4], 16),
                int(value[4:6], 16),
                int(value[6:8], 16),
            )
        elif len(value) == 6:
            return (
                int(value[0:2], 16),
                int(value[2:4], 16),
                int(value[4:6], 16),
                0,
            )
        elif len(value) == 4:
            return (
                17 * int(value[0], 16),
                17 * int(value[1], 16),
                17 * int(value[2], 16),
                17 * int(value[3], 16),
            )
        elif len(value) == 3:
            return (
                17 * int(value[0], 16),
                17 * int(value[1], 16),
                17 * int(value[2], 16),
                0,
            )
    except ValueError as exc:
        raise cv.Invalid("Color must be hexadecimal") from exc
    raise cv.Invalid("Hex color must have 3, 4, 6, or 8 hex digits")


_RGB_SCHEMA = cv.Schema(
    {
        cv.Required("r"): cv.int_range(min=0, max=255),
        cv.Required("g"): cv.int_range(min=0, max=255),
        cv.Required("b"): cv.int_range(min=0, max=255),
        cv.Optional("w", default=0): cv.int_range(min=0, max=255),
    }
)


def _rgb_validation(value):
    value = _RGB_SCHEMA(value)
    return (value["r"], value["g"], value["b"], value["w"])


_HSV_SCHEMA = cv.Schema(
    {
        cv.Required("h"): shared.finite_float_range(min=0.0, max=360.0),
        cv.Required("s"): shared.finite_float_range(min=0.0, max=1.0),
        cv.Required("v"): shared.finite_float_range(min=0.0, max=1.0),
    }
)


def _hsv_validation(value):
    value = _HSV_SCHEMA(value)
    r, g, b = colorsys.hsv_to_rgb(value["h"] / 360.0, value["s"], value["v"])
    return (round(r * 255), round(g * 255), round(b * 255), 0)


COLOR_SCHEMA = cv.Any(
    cv.use_id(color.ColorStruct),
    _color_validation,
    _rgb_validation,
    _hsv_validation,
)


async def color_to_code(config):
    if isinstance(config, core.ID):
        return await cg.get_variable(config)
    else:
        r, g, b, w = config
        return cg.ArrayInitializer(r, g, b, w)


# ---------------------------------------------------------------------------
# Internal helpers – high-precision Python colour math
# ---------------------------------------------------------------------------


def _resolve_color_id(color_id: core.ID) -> tuple[int, int, int, int] | None:
    """Resolve an ESPHome `color:` component ID from CORE.config to (r, g, b, w)."""
    root_config = core.CORE.config
    if not isinstance(root_config, dict):
        return None
    entries = root_config.get(color.DOMAIN)
    if not isinstance(entries, list):
        return None
    target = str(color_id)
    for entry in entries:
        if not isinstance(entry, dict) or CONF_ID not in entry:
            continue
        if str(entry[CONF_ID]) != target:
            continue
        if color.CONF_HEX in entry:
            hex_val = entry[color.CONF_HEX]
            if isinstance(hex_val, tuple):
                r, g, b = hex_val
            else:
                r, g, b = color.hex_color(str(hex_val).lstrip("#"))
            return (r, g, b, 0)
        return color.from_rgbw(entry)
    return None


def resolve_color_tuple(config) -> tuple[int, int, int, int]:
    """Resolve COLOR_SCHEMA output (tuple or color ID) to compile-time (r, g, b, w)."""
    if isinstance(config, tuple):
        return config
    if isinstance(config, core.ID):
        resolved = _resolve_color_id(config)
        if resolved is not None:
            return resolved
        raise cv.Invalid(
            f"Could not resolve color ID '{config}' at compile time for PROGMEM color map"
        )
    raise cv.Invalid(f"Invalid color configuration: {config}")


def _parse_color_to_rgb(config) -> tuple[float, float, float]:
    """Return (r, g, b) ∈ [0, 1] from a COLOR_SCHEMA config value."""
    if isinstance(config, tuple):
        r, g, b, _ = config
        return r / 255.0, g / 255.0, b / 255.0
    if isinstance(config, core.ID):
        resolved = _resolve_color_id(config)
        if resolved is not None:
            r, g, b, _ = resolved
            return r / 255.0, g / 255.0, b / 255.0
        _LOGGER.warning(
            "Could not resolve color ID '%s' for color_scheme; falling back to white",
            config,
        )
    return 1.0, 1.0, 1.0


def _parse_color_to_hsv(config) -> tuple[float, float, float]:
    """Return (h_deg, s, v) from a COLOR_SCHEMA config value."""
    r, g, b = _parse_color_to_rgb(config)
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    return h * 360.0, s, v


def _lerp_hue(from_h: float, to_h: float, t: float) -> float:
    """Interpolate hue along the shortest arc (degrees)."""
    dh = (to_h - from_h + 180.0) % 360.0 - 180.0
    return (from_h + dh * t) % 360.0


def _hsv_to_rgb8(h_deg: float, s: float, v: float) -> tuple[int, int, int]:
    """Convert HSV (h in degrees) to rounded 8-bit RGB."""
    r, g, b = colorsys.hsv_to_rgb(h_deg / 360.0, s, v)
    return (round(r * 255), round(g * 255), round(b * 255))


# ---------------------------------------------------------------------------
# Colour-gradient samplers
#
# Each sampler is a callable  p ∈ [0, 1] → (h_deg, s, v)
# ---------------------------------------------------------------------------


def _sampler_static(h_deg, s, v):
    return lambda p: (h_deg, s, v)


def _sampler_gradient(from_h, from_s, from_v, to_h, to_s, to_v):
    # When an endpoint is black (v == 0) or near-black achromatic, its hue and
    # saturation are undefined. To prevent desaturating into white/gray or hue
    # shifting while fading to/from near-black, adopt the hue and saturation of
    # the other endpoint.
    from_is_black = from_v <= 1e-6 or (from_s <= 1e-6 and from_v <= 0.02)
    to_is_black = to_v <= 1e-6 or (to_s <= 1e-6 and to_v <= 0.02)
    if from_is_black and not to_is_black:
        from_h = to_h
        from_s = to_s
    elif to_is_black and not from_is_black:
        to_h = from_h
        to_s = from_s
    elif from_s <= 1e-6:
        from_h = to_h
    elif to_s <= 1e-6:
        to_h = from_h

    def sample(p):
        h = _lerp_hue(from_h, to_h, p)
        s = from_s + (to_s - from_s) * p
        v = from_v + (to_v - from_v) * p
        return (h, s, v)

    return sample


def _sampler_mirror(inner):
    def sample(p):
        mirrored = 2.0 * p if p < 0.5 else 2.0 * (1.0 - p)
        return inner(mirrored)

    return sample


def _sampler_inverse(inner):
    return lambda p: inner(1.0 - p)


def _sampler_sequence(items):
    """items: list of (weight, sampler) – weights need not sum to 1."""
    total = sum(w for w, _ in items)
    cumulative = []
    acc = 0.0
    for w, s in items:
        acc += w / total
        cumulative.append((acc, s))

    def sample(p):
        p = max(0.0, min(1.0, p))
        prev = 0.0
        for cum, s in cumulative:
            if p <= cum:
                span = cum - prev
                local_p = (p - prev) / span if span > 1e-9 else 0.0
                return s(local_p)
            prev = cum
        return cumulative[-1][1](1.0)

    return sample


def _hue_segment_sampler(from_h, s, from_v, to_h, to_v):
    return _sampler_gradient(from_h, s, from_v, to_h, s, to_v)


# ---------------------------------------------------------------------------
# Build a sampler from a COLOR_SCHEME_SCHEMA config dict
# ---------------------------------------------------------------------------


_HARMONY_OFFSETS = {
    "complementary": (0.0, 180.0),
    "split_complementary": (0.0, 150.0, 210.0),
    "triadic": (0.0, 120.0, 240.0),
    "square": (0.0, 90.0, 180.0, 270.0),
}


def _scheme_config_to_sampler(config):
    scheme_type = config.get("type")

    if scheme_type == "static":
        h, s, v = _parse_color_to_hsv(config[CONF_COLOR])
        return _sampler_static(h, s, v)

    if scheme_type == "gradient":
        fh, fs, fv = _parse_color_to_hsv(config[CONF_CS_FROM])
        th, ts, tv = _parse_color_to_hsv(config[CONF_CS_TO])
        return _sampler_gradient(fh, fs, fv, th, ts, tv)

    if scheme_type == "mirror":
        return _sampler_mirror(_scheme_config_to_sampler(config[CONF_CS_SCHEME]))

    if scheme_type == "inverse":
        return _sampler_inverse(_scheme_config_to_sampler(config[CONF_CS_SCHEME]))

    if scheme_type == "sequence":
        items = [
            (child.get(CONF_CS_FRACTION, 1.0), _scheme_config_to_sampler(child))
            for child in config[CONF_CS_SCHEMES]
        ]
        return _sampler_sequence(items)

    if scheme_type in ("rainbow", "hue_gradient"):
        start_h = config.get(CONF_CS_HUE_OFFSET, 0.0)
        s = config.get(CONF_CS_SATURATION_SCALE, 1.0)
        v = config.get(CONF_CS_VALUE_SCALE, 1.0)
        return lambda p: ((start_h + p * 360.0) % 360.0, s, v)

    # Palette shorthands
    h, s, v = _parse_color_to_hsv(config[CONF_COLOR])

    if scheme_type == "monochromatic":
        min_v = min(config[CONF_CS_MIN_BRIGHTNESS], v)
        return _hue_segment_sampler(h, s, min_v, h, v)

    if scheme_type == "analogous":
        sweep = config[CONF_CS_SWEEP]
        return _hue_segment_sampler(h - sweep, s, v, h + sweep, v)

    if offsets := _HARMONY_OFFSETS.get(scheme_type):
        sweep = config[CONF_CS_SWEEP]
        return _sampler_sequence(
            [
                (
                    1.0,
                    _hue_segment_sampler(
                        h + offset - sweep, s, v, h + offset + sweep, v
                    ),
                )
                for offset in offsets
            ]
        )

    raise ValueError(f"Unknown color scheme type: {scheme_type!r}")


# ---------------------------------------------------------------------------
# Color Scheme C++ class references (for generated code only)
# ---------------------------------------------------------------------------

ColorScheme = shared.elements_ns.class_("ColorScheme")
LinearLut = shared.elements_ns.struct("LinearLut")


# ---------------------------------------------------------------------------
# Schema definitions
# ---------------------------------------------------------------------------


def color_scheme_schema(value):  # forward-declare for recursion
    return COLOR_SCHEME_SCHEMA(value)


CS_BASE_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_CS_FRACTION, default=1.0): shared.finite_float_range(
            min=0.001
        ),
        cv.Optional(CONF_CS_STEPS, default=32): cv.int_range(min=1, max=1024),
    }
)

STATIC_CS_SCHEMA = CS_BASE_SCHEMA.extend(
    {
        cv.Required(CONF_COLOR): COLOR_SCHEMA,
        cv.Optional(CONF_CS_STEPS, default=1): cv.int_range(min=1, max=1024),
    }
)

GRADIENT_CS_SCHEMA = CS_BASE_SCHEMA.extend(
    {
        cv.Required(CONF_CS_FROM): COLOR_SCHEMA,
        cv.Required(CONF_CS_TO): COLOR_SCHEMA,
    }
)

SEQUENCE_CS_SCHEMA = CS_BASE_SCHEMA.extend(
    {
        cv.Required(CONF_CS_SCHEMES): cv.All(
            cv.ensure_list(color_scheme_schema),
            cv.Length(min=1),
        ),
    }
)

MIRROR_CS_SCHEMA = CS_BASE_SCHEMA.extend(
    {
        cv.Required(CONF_CS_SCHEME): color_scheme_schema,
    }
)

INVERSE_CS_SCHEMA = CS_BASE_SCHEMA.extend(
    {
        cv.Required(CONF_CS_SCHEME): color_scheme_schema,
    }
)

MONOCHROMATIC_CS_SCHEMA = CS_BASE_SCHEMA.extend(
    {
        cv.Required(CONF_COLOR): COLOR_SCHEMA,
        cv.Optional(CONF_CS_MIN_BRIGHTNESS, default=0.2): shared.finite_float_range(
            min=0.0, max=1.0
        ),
    }
)

def _sweep_cs_schema(default_sweep: float, max_sweep: float):
    return CS_BASE_SCHEMA.extend(
        {
            cv.Required(CONF_COLOR): COLOR_SCHEMA,
            cv.Optional(CONF_CS_SWEEP, default=default_sweep): shared.finite_float_range(
                min=0.0, max=max_sweep
            ),
        }
    )


ANALOGOUS_CS_SCHEMA = _sweep_cs_schema(30.0, 180.0)
COMPLEMENTARY_CS_SCHEMA = _sweep_cs_schema(20.0, 90.0)
SPLIT_COMPLEMENTARY_CS_SCHEMA = _sweep_cs_schema(20.0, 45.0)
TRIADIC_CS_SCHEMA = _sweep_cs_schema(20.0, 45.0)
SQUARE_CS_SCHEMA = _sweep_cs_schema(15.0, 45.0)

RAINBOW_CS_SCHEMA = CS_BASE_SCHEMA.extend(
    {
        cv.Optional(CONF_CS_HUE_OFFSET, default=0.0): shared.finite_float_range(min=0.0, max=360.0),
        cv.Optional(CONF_CS_SATURATION_SCALE, default=1.0): shared.finite_float_range(min=0.0, max=1.0),
        cv.Optional(CONF_CS_VALUE_SCALE, default=1.0): shared.finite_float_range(min=0.0, max=1.0),
    }
)

_TYPED_COLOR_SCHEME_SCHEMA = cv.typed_schema(
    {
        "static": STATIC_CS_SCHEMA,
        "gradient": GRADIENT_CS_SCHEMA,
        "sequence": SEQUENCE_CS_SCHEMA,
        "mirror": MIRROR_CS_SCHEMA,
        "inverse": INVERSE_CS_SCHEMA,
        "monochromatic": MONOCHROMATIC_CS_SCHEMA,
        "analogous": ANALOGOUS_CS_SCHEMA,
        "complementary": COMPLEMENTARY_CS_SCHEMA,
        "split_complementary": SPLIT_COMPLEMENTARY_CS_SCHEMA,
        "triadic": TRIADIC_CS_SCHEMA,
        "square": SQUARE_CS_SCHEMA,
        "rainbow": RAINBOW_CS_SCHEMA,
        "hue_gradient": RAINBOW_CS_SCHEMA,
    },
    lower=True,
)


def is_solid_static_scheme(config) -> bool:
    return (
        isinstance(config, dict)
        and config.get("type") == "static"
        and config.get(CONF_CS_STEPS, 32) == 1
    )


def COLOR_SCHEME_SCHEMA(value):
    if isinstance(value, dict) and "type" in value:
        return _TYPED_COLOR_SCHEME_SCHEMA(value)
    return {
        "type": "static",
        CONF_COLOR: COLOR_SCHEMA(value),
        CONF_CS_STEPS: 1,
        CONF_CS_FRACTION: 1.0,
    }


# ---------------------------------------------------------------------------
# Code-generation
# ---------------------------------------------------------------------------

_color_scheme_counter = 0


def _compute_sampled_data(sampler, steps):
    """Compute color data for a given sampler."""
    data = []
    points = [0.0] if steps == 1 else [i / (steps - 1) for i in range(steps)]
    for p in points:
        h, s, v = sampler(p)
        r, g, b = _hsv_to_rgb8(h, s, v)
        data.append(
            [
                core.HexInt(r),
                core.HexInt(g),
                core.HexInt(b),
                core.HexInt(0),
            ]
        )
    return data


def _emit_color_scheme_from_data(scheme_data):
    """Emit or reuse a ColorScheme* backed by a PROGMEM Color array."""
    global _color_scheme_counter

    cache_key = tuple(tuple(int(c) for c in row) for row in scheme_data)
    cache = core.CORE.data.setdefault("elements_color_schemes", {})
    if cache_key in cache:
        return cache[cache_key]

    _color_scheme_counter += 1
    scheme_data_id = core.ID(
        f"color_scheme_data_{_color_scheme_counter}",
        is_declaration=True,
        type=color.ColorStruct,
    )
    scheme_array = cg.progmem_array(scheme_data_id, scheme_data)
    scheme_object_id = core.ID(
        f"color_scheme_{_color_scheme_counter}",
        is_declaration=True,
        type=ColorScheme,
    )

    scheme_var = cg.new_Pvariable(scheme_object_id, scheme_array, len(scheme_data))
    cache[cache_key] = scheme_var
    return scheme_var


async def _emit_color_id_scheme(color_id: core.ID):
    """Emit or reuse a 1-entry ColorScheme* pointing to an unresolved Color ID."""
    global _color_scheme_counter

    cache_key = ("id", str(color_id))
    cache = core.CORE.data.setdefault("elements_color_schemes", {})
    if cache_key in cache:
        return cache[cache_key]

    var = await cg.get_variable(color_id)
    _color_scheme_counter += 1
    scheme_object_id = core.ID(
        f"color_scheme_{_color_scheme_counter}",
        is_declaration=True,
        type=ColorScheme,
    )
    scheme_var = cg.new_Pvariable(scheme_object_id, cg.RawExpression(f"&{var}"), 1)
    cache[cache_key] = scheme_var
    return scheme_var


async def color_scheme_to_code(config):
    """Emit or reuse a ColorScheme* with a precomputed LUT from the Python sampler."""
    steps = config.get(CONF_CS_STEPS, 32)
    if config.get("type") == "static" and steps == 1:
        color_cfg = config[CONF_COLOR]
        if isinstance(color_cfg, core.ID):
            resolved = _resolve_color_id(color_cfg)
            if resolved is None:
                return await _emit_color_id_scheme(color_cfg)
            r, g, b, w = resolved
        else:
            r, g, b, w = color_cfg
        return _emit_color_scheme_from_data(
            [
                [
                    core.HexInt(r),
                    core.HexInt(g),
                    core.HexInt(b),
                    core.HexInt(w),
                ]
            ]
        )

    sampler = _scheme_config_to_sampler(config)
    scheme_data = _compute_sampled_data(sampler, steps)
    return _emit_color_scheme_from_data(scheme_data)


def linear_lut_to_code(gamma: float):
    """Return a pointer expression to a Flash-resident LinearLut for `gamma`.

    Reuses `LinearLut::srgb_2_2()` for the default 2.2 gamma (0 bytes extra
    Flash/RAM) and emits a deduplicated `static const LinearLut` otherwise.
    """
    safe_g = max(0.1, float(gamma))
    if abs(safe_g - 2.2) < 1e-4:
        return cg.RawExpression("&elements::LinearLut::srgb_2_2()")

    cache_key = round(safe_g, 4)
    cache = core.CORE.data.setdefault("elements_linear_luts", {})
    if cache_key in cache:
        return cache[cache_key]

    inv_g = 1.0 / safe_g
    to_linear = [int(round((i / 255.0) ** safe_g * 65535.0)) for i in range(256)]
    to_linear[0] = 0
    to_linear[255] = 65535
    to_srgb_low = [
        max(0, min(255, int(round((i / 65535.0) ** inv_g * 255.0))))
        for i in range(256)
    ]
    to_srgb_low[0] = 0
    to_srgb_high = [
        max(0, min(255, int(round(((i * 64 + 32) / 65535.0) ** inv_g * 255.0))))
        for i in range(1024)
    ]
    to_srgb_high[1023] = 255

    lut_name = f"elements_linear_lut_{len(cache) + 1}"
    cg.add_global(
        cg.RawStatement(
            f"static const elements::LinearLut {lut_name} = {{"
            f"{{{', '.join(str(v) for v in to_linear)}}}, "
            f"{{{', '.join(str(v) for v in to_srgb_low)}}}, "
            f"{{{', '.join(str(v) for v in to_srgb_high)}}}}};"
        )
    )
    expr = cg.RawExpression(f"&{lut_name}")
    cache[cache_key] = expr
    return expr
