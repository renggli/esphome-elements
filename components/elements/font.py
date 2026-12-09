import ctypes
import esphome_glyphsets as glyphsets
from freetype import (
    FT_LOAD_DEFAULT,
    FT_RENDER_MODE_SDF,
    Face,
    get_handle,
)
from freetype.raw import FT_Render_Glyph, _lib

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import font as esphome_font
from esphome.const import (
    CONF_FILE,
    CONF_GLYPHS,
    CONF_ID,
    CONF_RAW_DATA_ID,
)
from esphome.core import HexInt

from . import shared

CONF_ATLAS_SIZE = "atlas_size"
CONF_SPREAD = "spread"

DEFAULT_SDF_GLYPHS = (
    "".join(chr(c) for c in range(0x20, 0x7F)) + "\u00b0"
)

TextFont = shared.elements_ns.class_("TextFont")
SdfGlyph = shared.elements_ns.class_("SdfGlyph")
SdfFont = shared.elements_ns.class_("SdfFont", TextFont)
StrokeFont = shared.elements_ns.class_("StrokeFont", TextFont)

SDF_FONT_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.declare_id(SdfFont),
        cv.Required(CONF_FILE): esphome_font.font_file_schema,
        cv.Optional(CONF_ATLAS_SIZE, default=24): cv.int_range(min=8, max=64),
        cv.Optional(CONF_SPREAD, default=4): cv.int_range(min=2, max=16),
        cv.Optional(CONF_GLYPHS, default=[]): cv.ensure_list(cv.string_strict),
        cv.Optional(esphome_font.CONF_GLYPHSETS, default=[]): cv.ensure_list(
            cv.one_of(*glyphsets.defined_glyphsets())
        ),
        cv.GenerateID(CONF_RAW_DATA_ID): cv.declare_id(cg.uint8),
        cv.GenerateID(esphome_font.CONF_RAW_GLYPH_ID): cv.declare_id(SdfGlyph),
    }
)


def _set_freetype_sdf_spread(spread: int) -> None:
    ft_property_set = _lib.FT_Property_Set
    ft_property_set.argtypes = [
        ctypes.c_void_p,
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_void_p,
    ]
    ft_property_set.restype = ctypes.c_int
    val = ctypes.c_uint(spread)
    err = ft_property_set(get_handle(), b"sdf", b"spread", ctypes.byref(val))
    if err != 0:
        raise RuntimeError(f"FT_Property_Set('sdf', 'spread', {spread}) failed: {err}")


def _resolve_codepoints(config) -> list[int]:
    codepoints: set[int] = set()
    for glyph_str in config.get(CONF_GLYPHS, []):
        codepoints.update(ord(ch) for ch in glyph_str)
    for gs_name in config.get(esphome_font.CONF_GLYPHSETS, []):
        codepoints.update(glyphsets.unicodes_per_glyphset(gs_name))
    if not codepoints:
        codepoints.update(ord(ch) for ch in DEFAULT_SDF_GLYPHS)
    return sorted(codepoints)


def render_sdf_atlas(face: Face, codepoints: list[int], atlas_size: int, spread: int):
    """Renders FreeType BSDF bitmaps for sorted `codepoints` and returns
    `(glyph_records, flat_bytes, ascent, descent, line_height)`."""
    _set_freetype_sdf_spread(spread)
    face.set_pixel_sizes(0, atlas_size)
    ascent = face.size.ascender / 64.0
    descent = -face.size.descender / 64.0
    line_height = face.size.height / 64.0

    glyph_records = []
    data_bytes: list[int] = []
    for cp in codepoints:
        face.load_char(cp, FT_LOAD_DEFAULT)
        err = FT_Render_Glyph(face.glyph._FT_GlyphSlot, FT_RENDER_MODE_SDF)
        if err != 0:
            raise RuntimeError(
                f"FT_Render_Glyph(FT_RENDER_MODE_SDF) failed for U+{cp:04X}: {err}"
            )
        bm = face.glyph.bitmap
        width = int(bm.width)
        height = int(bm.rows)
        if width > 255 or height > 255:
            raise ValueError(
                f"SDF glyph U+{cp:04X} dimensions {width}x{height} exceed uint8_t limit (255)"
            )
        advance_q6 = int(face.glyph.advance.x)
        bearing_x = int(face.glyph.bitmap_left)
        bearing_y = int(face.glyph.bitmap_top)
        for field_name, val in (
            ("advance_q6", advance_q6),
            ("bearing_x", bearing_x),
            ("bearing_y", bearing_y),
        ):
            if val < -32768 or val > 32767:
                raise ValueError(
                    f"SDF glyph U+{cp:04X} {field_name}={val} exceeds int16_t range (-32768..32767)"
                )
        pitch = abs(int(bm.pitch))
        offset = len(data_bytes) if (width > 0 and height > 0) else 0
        if width > 0 and height > 0:
            buf = bm.buffer
            for row in range(height):
                row_start = row * pitch
                data_bytes.extend(buf[row_start : row_start + width])
        glyph_records.append(
            {
                "code_point": cp,
                "data_offset": offset,
                "advance_q6": advance_q6,
                "bearing_x": bearing_x,
                "bearing_y": bearing_y,
                "width": width,
                "height": height,
            }
        )
    return glyph_records, data_bytes, ascent, descent, line_height


async def sdf_font_to_code(config):
    face = esphome_font.FONT_CACHE[config[CONF_FILE]]
    atlas_size = int(config[CONF_ATLAS_SIZE])
    spread = int(config[CONF_SPREAD])
    codepoints = _resolve_codepoints(config)

    glyph_records, data_bytes, ascent, descent, line_height = render_sdf_atlas(
        face, codepoints, atlas_size, spread
    )
    if not data_bytes:
        data_bytes = [0]

    raw_data_var = cg.progmem_array(
        config[CONF_RAW_DATA_ID],
        [HexInt(b) for b in data_bytes],
    )

    glyph_inits = [
        cg.StructInitializer(
            SdfGlyph,
            ("code_point", rec["code_point"]),
            ("data_offset", rec["data_offset"]),
            ("advance_q6", rec["advance_q6"]),
            ("bearing_x", rec["bearing_x"]),
            ("bearing_y", rec["bearing_y"]),
            ("width", rec["width"]),
            ("height", rec["height"]),
        )
        for rec in glyph_records
    ]
    raw_glyph_var = cg.static_const_array(
        config[esphome_font.CONF_RAW_GLYPH_ID],
        glyph_inits,
    )

    var = cg.new_Pvariable(
        config[CONF_ID],
        raw_glyph_var,
        len(glyph_records),
        raw_data_var,
        float(atlas_size),
        float(spread),
        float(ascent),
        float(descent),
        float(line_height),
    )
    return var
