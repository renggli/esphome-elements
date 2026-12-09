import pathlib
import struct
import tempfile
import unittest
from unittest import mock

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import display, font as esphome_font
from esphome.core import CORE

import test_helpers
import elements
from elements import component
from elements import font as elements_font
from elements import text_element


def _sfnt_checksum(data: bytes) -> int:
    padded = data + b"\x00" * ((4 - (len(data) % 4)) % 4)
    total = 0
    for i in range(0, len(padded), 4):
        total = (total + struct.unpack(">I", padded[i : i + 4])[0]) & 0xFFFFFFFF
    return total


def _build_minimal_ttf_bytes() -> bytes:
    """Build a minimal 2-glyph ('.notdef', 'A') TrueType font in memory."""
    # Simple closed square contour for glyph 'A' (65) in 64 UPEM space.
    # flags: bit0=on-curve(1), bit1=x-short(2), bit4=x-positive(16) -> 0x13 or explicit int16 (0x01)
    glyf_a = bytearray()
    glyf_a += struct.pack(">hhhhh", 1, 8, 8, 56, 56)  # numberOfContours=1, bbox
    glyf_a += struct.pack(">H", 3)  # endPtsOfContours[0] = 3 (4 points)
    glyf_a += struct.pack(">H", 0)  # instructionLength = 0
    glyf_a += bytes([0x01, 0x01, 0x01, 0x01])  # 4 on-curve points, 16-bit deltas
    # x deltas: 8, 48, 0, -48 -> corners (8,8), (56,8), (56,56), (8,56)
    glyf_a += struct.pack(">hhhh", 8, 48, 0, -48)
    # y deltas: 8, 0, 48, 0
    glyf_a += struct.pack(">hhhh", 8, 0, 48, 0)
    if len(glyf_a) % 2:
        glyf_a += b"\x00"
    glyf = bytes(glyf_a)

    # loca (short format: offsets divided by 2) for 2 glyphs -> 3 uint16 entries.
    # glyph 0 (.notdef) is empty [0..0], glyph 1 ('A') is [0..len(glyf)].
    loca = struct.pack(">HHH", 0, 0, len(glyf) // 2)

    # head (54 bytes), indexToLocFormat=0
    head = bytearray(54)
    struct.pack_into(">IIHH", head, 0, 0x00010000, 0x00010000, 0, 0)
    struct.pack_into(">IHH", head, 12, 0x5F0F3CF5, 0x000B, 64)  # magic, flags, upem=64
    struct.pack_into(">hhhh", head, 36, 0, 0, 64, 64)  # xMin..yMax
    struct.pack_into(">Hhh", head, 44, 0, 8, 0)  # macStyle, lowestRecPPEM, fontDirHint
    struct.pack_into(">hh", head, 50, 0, 0)  # indexToLocFormat=0, glyphDataFormat=0

    # hhea (36 bytes): ascender=48, descender=-16, numberOfHMetrics=2
    hhea = struct.pack(
        ">IhhhHhhhhhhhhhhhhH",
        0x00010000,
        48,
        -16,
        0,
        64,
        0,
        0,
        0,
        1,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        2,
    )

    # hmtx: glyph 0 (adv=40, lsb=0), glyph 1 (adv=52, lsb=8)
    hmtx = struct.pack(">HhHh", 40, 0, 52, 8)

    # maxp (32 bytes): version 1.0, numGlyphs=2, maxPoints=4, maxContours=1
    maxp = struct.pack(
        ">IH",
        0x00010000,
        2,
    ) + struct.pack(">13H", 4, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)

    # cmap format 4 mapping single range [65..65] -> glyph 1, plus sentinel 0xFFFF.
    seg_count_x2 = 4
    subtable = (
        struct.pack(">HHHHHHH", 4, 32, 0, seg_count_x2, 4, 1, 0)
        + struct.pack(">HH", 65, 0xFFFF)  # endCode
        + struct.pack(">H", 0)  # reservedPad
        + struct.pack(">HH", 65, 0xFFFF)  # startCode
        + struct.pack(">hh", -64, 1)  # idDelta: 65 + (-64) = 1
        + struct.pack(">HH", 0, 0)  # idRangeOffset
    )
    cmap = struct.pack(">HH", 0, 1) + struct.pack(">HHI", 3, 1, 12) + subtable

    tables = {
        b"cmap": cmap,
        b"glyf": glyf,
        b"head": bytes(head),
        b"hhea": hhea,
        b"hmtx": hmtx,
        b"loca": loca,
        b"maxp": maxp,
    }
    num_tables = len(tables)
    offset = 12 + num_tables * 16
    records = []
    body = bytearray()
    for tag in sorted(tables):
        t = tables[tag]
        records.append((tag, _sfnt_checksum(t), offset, len(t)))
        pad = (4 - (len(t) % 4)) % 4
        body += t + (b"\x00" * pad)
        offset += len(t) + pad

    header = struct.pack(">IHHHH", 0x00010000, num_tables, 64, 2, 48)
    dir_bytes = b"".join(struct.pack(">4sIII", tag, cs, off, ln) for tag, cs, off, ln in records)
    return header + dir_bytes + bytes(body)


class SdfFontTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()
        self._tmpdir = tempfile.TemporaryDirectory()
        self._ttf_path = pathlib.Path(self._tmpdir.name) / "test.ttf"
        self._ttf_path.write_bytes(_build_minimal_ttf_bytes())
        CORE.config_path = pathlib.Path(self._tmpdir.name) / "dummy.yaml"

    def tearDown(self):
        esphome_font.FONT_CACHE.store.clear()
        self._tmpdir.cleanup()

    def test_sdf_font_schema_defaults_and_validation(self):
        cfg = elements_font.SDF_FONT_SCHEMA(
            {
                "id": "sdf_main",
                "file": "test.ttf",
            }
        )
        self.assertEqual(cfg["atlas_size"], 24)
        self.assertEqual(cfg["spread"], 4)
        self.assertEqual(cfg["glyphs"], [])

        with self.assertRaises(cv.Invalid):
            elements_font.SDF_FONT_SCHEMA(
                {"id": "bad1", "file": "test.ttf", "atlas_size": 7}
            )
        with self.assertRaises(cv.Invalid):
            elements_font.SDF_FONT_SCHEMA(
                {"id": "bad2", "file": "test.ttf", "atlas_size": 65}
            )
        with self.assertRaises(cv.Invalid):
            elements_font.SDF_FONT_SCHEMA({"id": "bad3", "file": "test.ttf", "spread": 1})
        with self.assertRaises(cv.Invalid):
            elements_font.SDF_FONT_SCHEMA(
                {"id": "bad4", "file": "test.ttf", "spread": 17}
            )

    def test_sdf_font_codegen_renders_atlas_from_freetype(self):
        cfg = elements_font.SDF_FONT_SCHEMA(
            {
                "id": "sdf_test",
                "file": "test.ttf",
                "atlas_size": 16,
                "spread": 3,
                "glyphs": ["A"],
                "raw_data_id": "sdf_test_data",
                "raw_glyph_id": "sdf_test_glyphs",
            }
        )
        list(esphome_font.PREFETCH_FILES([cfg]))
        _, main_cpp, _ = test_helpers.run_to_code(elements_font.sdf_font_to_code(cfg))

        self.assertIn("SdfGlyph", main_cpp)
        self.assertIn("new(sdf_test) elements::SdfFont(", main_cpp)
        self.assertIn("65", main_cpp)  # code_point for 'A'
        self.assertIn("16.0f", main_cpp)  # atlas_size
        self.assertIn("3.0f", main_cpp)  # spread

    def test_component_sdf_fonts_and_prefetch(self):
        disp_id = test_helpers.register_var("disp1", display.Display)
        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "sdf_fonts": [
                    {
                        "id": "sdf_comp",
                        "file": "test.ttf",
                        "atlas_size": 20,
                        "spread": 4,
                        "glyphs": ["A"],
                        "raw_data_id": "sdf_comp_data",
                        "raw_glyph_id": "sdf_comp_glyphs",
                    }
                ],
                "element": {
                    "type": "static_text",
                    "id": "txt_el",
                    "font": "sdf_comp",
                    "text": "A",
                },
            }
        )
        list(elements.PREFETCH_FILES([cfg]))
        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, _ = test_helpers.run_to_code(elements.to_code(cfg))

        self.assertIn("new(sdf_comp) elements::SdfFont(", main_cpp)
        self.assertIn("txt_el->set_font(sdf_comp)", main_cpp)
        self.assertEqual(list(elements.PREFETCH_FILES([{"id": "x"}])), [])

    def test_validate_font_ref_accepts_stroke_and_ids(self):
        self.assertEqual(text_element.validate_font_ref("stroke"), "stroke")
        self.assertEqual(text_element.validate_font_ref(" STROKE "), "stroke")
        sdf_id = test_helpers.register_var("sdf_a", elements_font.SdfFont)
        bm_id = test_helpers.register_var("bm_a", esphome_font.Font)
        self.assertEqual(str(text_element.validate_font_ref(str(sdf_id))), "sdf_a")
        self.assertEqual(str(text_element.validate_font_ref(str(bm_id))), "bm_a")

    def test_render_sdf_atlas_rejects_oversized_glyph(self):
        fake_face = mock.MagicMock()
        fake_face.size.ascender = 256 * 64
        fake_face.size.descender = -64 * 64
        fake_face.size.height = 320 * 64
        fake_face.glyph.bitmap.width = 256
        fake_face.glyph.bitmap.rows = 10
        fake_face.glyph.bitmap.pitch = 256
        fake_face.glyph.advance.x = 640
        fake_face.glyph.bitmap_left = 0
        fake_face.glyph.bitmap_top = 10

        with (
            mock.patch.object(elements_font, "_set_freetype_sdf_spread"),
            mock.patch.object(elements_font, "FT_Render_Glyph", return_value=0),
            self.assertRaises(ValueError),
        ):
            elements_font.render_sdf_atlas(fake_face, [65], atlas_size=24, spread=4)

    def test_render_sdf_atlas_rejects_int16_metric_overflow(self):
        for field_name, bad_val in (
            ("advance_x", 32768),
            ("bitmap_left", -32769),
            ("bitmap_top", 32768),
        ):
            fake_face = mock.MagicMock()
            fake_face.size.ascender = 24 * 64
            fake_face.size.descender = -6 * 64
            fake_face.size.height = 30 * 64
            fake_face.glyph.bitmap.width = 4
            fake_face.glyph.bitmap.rows = 4
            fake_face.glyph.bitmap.pitch = 4
            fake_face.glyph.bitmap.buffer = bytes(16)
            fake_face.glyph.advance.x = bad_val if field_name == "advance_x" else 640
            fake_face.glyph.bitmap_left = (
                bad_val if field_name == "bitmap_left" else 0
            )
            fake_face.glyph.bitmap_top = (
                bad_val if field_name == "bitmap_top" else 10
            )

            with (
                mock.patch.object(elements_font, "_set_freetype_sdf_spread"),
                mock.patch.object(elements_font, "FT_Render_Glyph", return_value=0),
                self.assertRaises(ValueError),
            ):
                elements_font.render_sdf_atlas(fake_face, [65], atlas_size=24, spread=4)

    def test_resolve_codepoints_handles_glyphsets_glyphs_and_default(self):
        default_cfg = elements_font.SDF_FONT_SCHEMA(
            {"id": "sdf_default", "file": "test.ttf"}
        )
        default_cps = elements_font._resolve_codepoints(default_cfg)
        self.assertEqual(
            default_cps,
            sorted({ord(ch) for ch in elements_font.DEFAULT_SDF_GLYPHS}),
        )
        self.assertIn(ord(" "), default_cps)
        self.assertIn(ord("~"), default_cps)
        self.assertIn(ord("°"), default_cps)

        gs_cfg = elements_font.SDF_FONT_SCHEMA(
            {
                "id": "sdf_gs",
                "file": "test.ttf",
                "glyphsets": ["GF_Latin_Core"],
            }
        )
        gs_cps = elements_font._resolve_codepoints(gs_cfg)
        self.assertTrue(all(isinstance(cp, int) for cp in gs_cps))
        self.assertEqual(gs_cps, sorted(set(gs_cps)))
        for ch in ("A", "°", "ä", "é"):
            self.assertIn(ord(ch), gs_cps)

        combined_cfg = elements_font.SDF_FONT_SCHEMA(
            {
                "id": "sdf_combined",
                "file": "test.ttf",
                "glyphsets": ["GF_Latin_Core"],
                "glyphs": ["€Ω"],
            }
        )
        combined_cps = elements_font._resolve_codepoints(combined_cfg)
        self.assertEqual(combined_cps, sorted(set(combined_cps)))
        self.assertIn(ord("€"), combined_cps)
        self.assertIn(ord("Ω"), combined_cps)
        self.assertTrue(set(gs_cps).issubset(combined_cps))
