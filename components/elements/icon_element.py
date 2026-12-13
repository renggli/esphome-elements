import io
import math
from pathlib import Path
import re

from freetype import FT_LOAD_DEFAULT, FT_RENDER_MODE_SDF, Face
from freetype.raw import FT_Render_Glyph
from PIL import Image
import resvg_py

from esphome import external_files
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import (
    CONF_COLOR,
    CONF_ID,
    CONF_RAW_DATA_ID,
    CONF_SIZE,
    CONF_SOURCE,
)
from esphome.core import CORE, HexInt

from . import (
    binding,
    color,
    element,
    element_registry,
    font as elements_font,
    geometry,
    rectangle_element,
    shared,
)

CONF_SDF_ICONS = "sdf_icons"
CONF_ICON = "icon"
CONF_ALIGN = "align"
CONF_ANCHOR = "anchor"
CONF_WEIGHT = "weight"
CONF_OUTLINE_COLOR = "outline_color"
CONF_OUTLINE_WIDTH = "outline_width"
CONF_GLOW_COLOR = "glow_color"
CONF_GLOW_RADIUS = "glow_radius"
CONF_GLOW_ALPHA = "glow_alpha"
CONF_DIRECTION = "direction"
CONF_ATLAS_SIZE = "atlas_size"
CONF_SPREAD = "spread"

MDI_TTF_URL = (
    "https://cdn.jsdelivr.net/npm/@mdi/font@7.4.47/fonts/"
    "materialdesignicons-webfont.ttf"
)
MDI_SCSS_URL = (
    "https://cdn.jsdelivr.net/npm/@mdi/font@7.4.47/scss/_variables.scss"
)

SdfIcon = shared.elements_ns.struct("SdfIcon")
IconElement = shared.elements_ns.class_("IconElement", element.Element)

_MDI_CACHE: dict[str, object] = {}


def _mdi_cache_paths() -> tuple[Path, Path]:
    p_ttf = external_files.compute_local_file_path("elements", MDI_TTF_URL) / "mdi.ttf"
    p_scss = (
        external_files.compute_local_file_path("elements", MDI_SCSS_URL)
        / "variables.scss"
    )
    return p_ttf, p_scss


def prefetch_sdf_icons(icon_entries: list[dict]):
    has_mdi = any(
        isinstance(e.get(CONF_SOURCE), str) and e[CONF_SOURCE].startswith("mdi:")
        for e in icon_entries
    )
    if not has_mdi:
        return
    p_ttf, p_scss = _mdi_cache_paths()
    yield [
        external_files.RemoteFile(url=MDI_SCSS_URL, path=p_scss),
        external_files.RemoteFile(url=MDI_TTF_URL, path=p_ttf),
    ]


def _load_mdi_data() -> tuple[Face, dict[str, int]]:
    p_ttf, p_scss = _mdi_cache_paths()
    cache_key = str(p_ttf)
    if cache_key in _MDI_CACHE:
        return _MDI_CACHE[cache_key]  # type: ignore[return-value]

    scss_bytes = external_files.download_content(MDI_SCSS_URL, p_scss)
    external_files.download_content(MDI_TTF_URL, p_ttf)
    scss_text = scss_bytes.decode("utf-8", errors="ignore")
    codepoints = {
        name: int(hex_cp, 16)
        for name, hex_cp in re.findall(
            r'"([a-z0-9-]+)"\s*:\s*([0-9A-Fa-f]+)', scss_text
        )
    }
    face = Face(str(p_ttf))
    _MDI_CACHE[cache_key] = (face, codepoints)
    return face, codepoints


def _edt_1d(f: list[float], n: int) -> list[float]:
    """1D squared Euclidean distance transform (Felzenszwalb & Huttenlocher)."""
    inf = 1e20
    v = [0] * n
    z = [0.0] * (n + 1)
    k = 0
    z[0] = -inf
    z[1] = inf
    for q in range(1, n):
        while True:
            r = v[k]
            s = ((f[q] + q * q) - (f[r] + r * r)) / (2.0 * (q - r))
            if s > z[k]:
                break
            k -= 1
        k += 1
        v[k] = q
        z[k] = s
        z[k + 1] = inf
    out = [0.0] * n
    k = 0
    for q in range(n):
        while z[k + 1] < q:
            k += 1
        r = v[k]
        dq = q - r
        out[q] = dq * dq + f[r]
    return out


def _edt_sq_2d(mask_flat: list[bool], w: int, h: int) -> list[float]:
    """2D exact squared Euclidean distance to the nearest True pixel."""
    inf = 1e20
    grid = [0.0 if m else inf for m in mask_flat]
    # Columns
    for x in range(w):
        col = [grid[y * w + x] for y in range(h)]
        dcol = _edt_1d(col, h)
        for y in range(h):
            grid[y * w + x] = dcol[y]
    # Rows
    for y in range(h):
        row = grid[y * w : (y + 1) * w]
        drow = _edt_1d(row, w)
        grid[y * w : (y + 1) * w] = drow
    return grid


def render_svg_sdf(svg_text: str, atlas_size: int, spread: int):
    """Render SVG content to an 8-bit SDF bitmap (`width, height, content_size, bytes`)."""
    oversample = 4
    inner_px = atlas_size * oversample
    pad_px = spread * oversample
    full_w = inner_px + 2 * pad_px
    full_h = inner_px + 2 * pad_px

    png_bytes = resvg_py.svg_to_bytes(
        svg_string=svg_text, width=inner_px, height=inner_px
    )
    img = Image.open(io.BytesIO(png_bytes)).convert("RGBA")
    img_w, img_h = img.size
    if img_w > inner_px or img_h > inner_px:
        resampling = getattr(Image, "Resampling", Image)
        scale = min(inner_px / max(1, img_w), inner_px / max(1, img_h))
        new_w = max(1, min(inner_px, int(round(img_w * scale))))
        new_h = max(1, min(inner_px, int(round(img_h * scale))))
        img = img.resize((new_w, new_h), resampling.LANCZOS)
        img_w, img_h = img.size

    alphas = img.getchannel("A").tobytes()
    off_x = pad_px + (inner_px - img_w) // 2
    off_y = pad_px + (inner_px - img_h) // 2

    inside_mask = [False] * (full_w * full_h)
    outside_mask = [True] * (full_w * full_h)
    for sy in range(img_h):
        src_off = sy * img_w
        dst_off = (sy + off_y) * full_w + off_x
        for sx in range(img_w):
            is_in = alphas[src_off + sx] >= 128
            inside_mask[dst_off + sx] = is_in
            outside_mask[dst_off + sx] = not is_in

    # Distance from each outside pixel to nearest inside pixel, and vice versa.
    dist_outside_sq = _edt_sq_2d(inside_mask, full_w, full_h)
    dist_inside_sq = _edt_sq_2d(outside_mask, full_w, full_h)

    out_w = atlas_size + 2 * spread
    out_h = atlas_size + 2 * spread
    if out_w > 255 or out_h > 255:
        raise ValueError(
            f"SDF icon dimensions {out_w}x{out_h} exceed uint8_t limit (255)"
        )

    half_os = oversample // 2
    scale_to_byte = 128.0 / float(spread)
    sdf_bytes: list[int] = []
    for y in range(out_h):
        sy = y * oversample + half_os
        row_off = sy * full_w
        for x in range(out_w):
            sx = x * oversample + half_os
            idx = row_off + sx
            d_out = math.sqrt(dist_outside_sq[idx]) / oversample
            d_in = math.sqrt(dist_inside_sq[idx]) / oversample
            signed_dist = d_in - d_out
            val = int(round(128.0 + signed_dist * scale_to_byte))
            sdf_bytes.append(max(0, min(255, val)))

    return out_w, out_h, float(atlas_size), sdf_bytes


def render_mdi_sdf(name: str, atlas_size: int, spread: int):
    """Render an `mdi:<name>` glyph via FreeType SDF into `(w, h, content_size, bytes)`."""
    face, codepoints = _load_mdi_data()
    if name not in codepoints:
        raise cv.Invalid(
            f"Unknown MDI icon 'mdi:{name}'. Check Material Design Icons name."
        )
    cp = codepoints[name]
    elements_font._set_freetype_sdf_spread(spread)
    face.set_pixel_sizes(0, atlas_size)
    face.load_char(cp, FT_LOAD_DEFAULT)
    err = FT_Render_Glyph(face.glyph._FT_GlyphSlot, FT_RENDER_MODE_SDF)
    if err != 0:
        raise RuntimeError(
            f"FT_Render_Glyph(FT_RENDER_MODE_SDF) failed for 'mdi:{name}': {err}"
        )
    bm = face.glyph.bitmap
    w = int(bm.width)
    h = int(bm.rows)
    if w == 0 or h == 0:
        raise cv.Invalid(f"MDI icon 'mdi:{name}' rendered an empty bitmap")
    if w > 255 or h > 255:
        raise ValueError(
            f"MDI icon 'mdi:{name}' dimensions {w}x{h} exceed uint8_t limit (255)"
        )
    pitch = abs(int(bm.pitch))
    buf = bytes(bm.buffer)
    data_bytes: list[int] = []
    for row in range(h):
        row_start = row * pitch
        data_bytes.extend(buf[row_start : row_start + w])
    content_size = float(max(atlas_size, w - 2 * spread, h - 2 * spread))
    return w, h, content_size, data_bytes


def _validate_icon_source(value):
    s = cv.string_strict(value).strip()
    if s.startswith("mdi:"):
        name = s[4:].strip()
        if not name or not re.fullmatch(r"[a-z0-9-]+", name):
            raise cv.Invalid(
                f"Invalid MDI icon name '{s}'; expected 'mdi:<kebab-case-name>'."
            )
        return f"mdi:{name}"
    if s.lower().endswith(".svg"):
        return s
    raise cv.Invalid(
        f"Unsupported sdf_icons source '{s}'; expected 'mdi:<name>' or local '.svg' path."
    )


SDF_ICON_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.declare_id(SdfIcon),
        cv.Required(CONF_SOURCE): _validate_icon_source,
        cv.Optional(CONF_ATLAS_SIZE, default=32): cv.int_range(min=16, max=64),
        cv.Optional(CONF_SPREAD, default=4): cv.int_range(min=1, max=16),
        cv.GenerateID(CONF_RAW_DATA_ID): cv.declare_id(cg.uint8),
    }
)


async def sdf_icon_to_code(config):
    source = config[CONF_SOURCE]
    atlas_size = int(config[CONF_ATLAS_SIZE])
    spread = int(config[CONF_SPREAD])
    if source.startswith("mdi:"):
        w, h, content_size, data_bytes = render_mdi_sdf(
            source[4:], atlas_size, spread
        )
    else:
        svg_path = (
            Path(source)
            if Path(source).is_absolute()
            else Path(CORE.relative_config_path(source))
        )
        if not svg_path.is_file():
            raise cv.Invalid(f"SVG icon file not found: {svg_path}")
        w, h, content_size, data_bytes = render_svg_sdf(
            svg_path.read_text(encoding="utf-8"), atlas_size, spread
        )

    raw_data_var = cg.progmem_array(
        config[CONF_RAW_DATA_ID], [HexInt(b) for b in data_bytes]
    )
    return cg.new_Pvariable(
        config[CONF_ID], raw_data_var, w, h, float(content_size), float(spread)
    )


ICON_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(IconElement),
        cv.Required(CONF_ICON): cv.use_id(SdfIcon),
        cv.Optional(CONF_COLOR, default="#ffffff"): binding.color_binding_schema(
            allow_scheme=True
        ),
        cv.Optional(CONF_DIRECTION, default="VERTICAL"): cv.enum(
            rectangle_element.GRADIENT_DIRECTION, upper=True, space="_"
        ),
        cv.Optional(CONF_ANCHOR, default={}): geometry.anchor_schema(),
        cv.Optional(CONF_ALIGN, default="CENTER"): cv.enum(
            geometry.IMAGE_ALIGN, upper=True, space="_"
        ),
        cv.Optional(CONF_SIZE, default=0.0): shared.finite_float_range(min=0.0),
        cv.Optional(CONF_WEIGHT, default=0.0): shared.finite_float_range(
            min=-4.0, max=4.0
        ),
        cv.Optional(CONF_OUTLINE_COLOR): color.COLOR_SCHEMA,
        cv.Optional(CONF_OUTLINE_WIDTH, default=0.0): shared.finite_float_range(
            min=0.0, max=8.0
        ),
        cv.Optional(CONF_GLOW_COLOR): color.COLOR_SCHEMA,
        cv.Optional(CONF_GLOW_RADIUS, default=0.0): shared.finite_float_range(
            min=0.0, max=16.0
        ),
        cv.Optional(CONF_GLOW_ALPHA, default=0.0): shared.finite_float_range(
            min=0.0, max=1.0
        ),
    }
)


async def icon_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    icon_var = await cg.get_variable(config[CONF_ICON])
    cg.add(var.set_icon(icon_var))
    await binding.apply_color_binding(config[CONF_COLOR], f"{var}->color_binding()")
    if (d := config.get(CONF_DIRECTION)) is not None:
        cg.add(var.set_gradient_direction(rectangle_element.GRADIENT_DIRECTION[d]))
    if anchor_cfg := config.get(CONF_ANCHOR):
        cg.add(var.set_anchor(await geometry.anchor_to_code(anchor_cfg)))
    if (align := config.get(CONF_ALIGN)) is not None:
        cg.add(var.set_align(align))
    if (size := config.get(CONF_SIZE, 0.0)) > 0.0:
        cg.add(var.set_size(float(size)))
    if (weight := config.get(CONF_WEIGHT, 0.0)) != 0.0:
        cg.add(var.set_weight(float(weight)))
    if outline_col := config.get(CONF_OUTLINE_COLOR):
        cg.add(var.set_outline_color(await color.color_to_code(outline_col)))
    if (outline_w := config.get(CONF_OUTLINE_WIDTH, 0.0)) > 0.0:
        cg.add(var.set_outline_width(float(outline_w)))
    if glow_col := config.get(CONF_GLOW_COLOR):
        cg.add(var.set_glow_color(await color.color_to_code(glow_col)))
    if (glow_r := config.get(CONF_GLOW_RADIUS, 0.0)) > 0.0:
        cg.add(var.set_glow_radius(float(glow_r)))
    if (glow_a := config.get(CONF_GLOW_ALPHA, 0.0)) > 0.0:
        cg.add(var.set_glow_alpha(float(glow_a)))
    return var


element_registry.register_element("icon", ICON_ELEMENT_SCHEMA, icon_element_to_code)
