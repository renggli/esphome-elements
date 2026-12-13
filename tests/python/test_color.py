import unittest

import esphome.config_validation as cv
from esphome.components import color as esphome_color
from esphome.core import CORE

import test_helpers
from elements import color


class ColorTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_hex_rgb_hsv_validation(self):
        self.assertEqual(color.COLOR_SCHEMA("#123456"), (0x12, 0x34, 0x56, 0))
        self.assertEqual(color.COLOR_SCHEMA("#12345678"), (0x12, 0x34, 0x56, 0x78))
        self.assertEqual(color.COLOR_SCHEMA("#abc"), (0xAA, 0xBB, 0xCC, 0))
        self.assertEqual(color.COLOR_SCHEMA("#1234"), (0x11, 0x22, 0x33, 0x44))
        self.assertEqual(color.COLOR_SCHEMA({"r": 10, "g": 20, "b": 30}), (10, 20, 30, 0))
        self.assertEqual(color.COLOR_SCHEMA({"r": 1, "g": 2, "b": 3, "w": 4}), (1, 2, 3, 4))
        self.assertEqual(color.COLOR_SCHEMA({"h": 120.0, "s": 1.0, "v": 1.0}), (0, 255, 0, 0))

        for bad in (
            "",
            "#",
            "#12",
            "#12345",
            "#123456789",
            "not hex",
            "#zzzzzz",
            "#-10000",
            "#+10000",
            "# 10000",
            "#10 000",
            "#-10",
            "# -1",
            {"r": 256, "g": 0, "b": 0},
            {"r": -1, "g": 0, "b": 0},
            {"r": 0, "g": 0, "b": 0, "w": 256},
            {"h": 400, "s": 1, "v": 1},
            {"h": 0, "s": 1.5, "v": 1},
            {"h": 0, "s": 1, "v": -0.1},
        ):
            with self.subTest(bad=bad):
                with self.assertRaises(cv.Invalid):
                    color.COLOR_SCHEMA(bad)

    def test_color_to_code_literal_and_id(self):
        _, main_cpp, _ = test_helpers.run_to_code(color.color_to_code((1, 2, 3, 4)))
        self.assertEqual(main_cpp.strip(), "")
        var, _, _ = test_helpers.run_to_code(color.color_to_code((1, 2, 3, 4)))
        self.assertEqual(str(var), "{1, 2, 3, 4}")

        test_helpers.reset_core()
        cid = test_helpers.register_var("my_color", esphome_color.ColorStruct)
        var, _, _ = test_helpers.run_to_code(color.color_to_code(cid))
        self.assertEqual(str(var), "my_color")

    def test_hue_lerp_and_samplers(self):
        # Shortest arc wraps across 350 -> 10 through 0
        self.assertAlmostEqual(color._lerp_hue(350.0, 10.0, 0.5), 0.0)
        self.assertAlmostEqual(color._lerp_hue(10.0, 350.0, 0.5), 0.0)

        # Black/white endpoints preserve saturated endpoint hue/saturation
        grad = color._scheme_config_to_sampler(
            color.COLOR_SCHEME_SCHEMA({"type": "gradient", "from": "#000000", "to": "#ff0000"})
        )
        h, s, v = grad(0.5)
        self.assertAlmostEqual(h, 0.0)
        self.assertAlmostEqual(s, 1.0)
        self.assertAlmostEqual(v, 0.5)

        white_grad = color._scheme_config_to_sampler(
            color.COLOR_SCHEME_SCHEMA({"type": "gradient", "from": "#ffffff", "to": "#0000ff"})
        )
        h2, _, _ = white_grad(0.5)
        self.assertAlmostEqual(h2, 240.0)

    def test_all_color_scheme_types_and_codegen(self):
        configs = [
            {"type": "static", "color": "#ff0000"},
            {"type": "gradient", "from": "#ff0000", "to": "#00ff00"},
            {"type": "mirror", "scheme": {"type": "gradient", "from": "#000000", "to": "#ffffff"}},
            {"type": "inverse", "scheme": {"type": "gradient", "from": "#000000", "to": "#ffffff"}},
            {
                "type": "sequence",
                "schemes": [
                    {"type": "static", "color": "#ff0000", "fraction": 1.0},
                    {"type": "static", "color": "#0000ff", "fraction": 2.0},
                ],
            },
            {"type": "monochromatic", "color": "#00ff00", "min_brightness": 0.1},
            {"type": "analogous", "color": "#00ff00"},
            {"type": "complementary", "color": "#00ff00"},
            {"type": "split_complementary", "color": "#00ff00"},
            {"type": "triadic", "color": "#00ff00"},
            {"type": "square", "color": "#00ff00"},
            {"type": "rainbow", "hue_offset": 30.0},
            {"type": "hue_gradient"},
        ]
        for raw in configs:
            cfg = color.COLOR_SCHEME_SCHEMA(raw)
            sampler = color._scheme_config_to_sampler(cfg)
            data = color._compute_sampled_data(sampler, 4)
            self.assertEqual(len(data), 4)

        self.assertEqual(len(color._compute_sampled_data(lambda p: (0.0, 1.0, 1.0), 1)), 1)

        for bad_fraction in (float("inf"), float("-inf"), float("nan")):
            with self.assertRaises(cv.Invalid):
                color.COLOR_SCHEME_SCHEMA(
                    {"type": "static", "color": "#ff0000", "fraction": bad_fraction}
                )

        cfg = color.COLOR_SCHEME_SCHEMA({"type": "gradient", "from": "#ff0000", "to": "#0000ff", "steps": 3})
        var, main_cpp, _ = test_helpers.run_to_code(color.color_scheme_to_code(cfg))
        self.assertIn("ColorScheme(", main_cpp)
        self.assertIn("PROGMEM", main_cpp)
        self.assertIn(", 3)", main_cpp)
        self.assertTrue(str(var).startswith("color_scheme_"))

    def test_named_color_ids_in_color_schemes(self):
        red_id = test_helpers.register_var("theme_red", esphome_color.ColorStruct)
        blue_id = test_helpers.register_var("theme_blue", esphome_color.ColorStruct)
        mix_id = test_helpers.register_var("theme_mix", esphome_color.ColorStruct)
        missing_id = test_helpers.register_var("theme_missing", esphome_color.ColorStruct)

        red_cfg = esphome_color.CONFIG_SCHEMA({"id": "theme_red", "hex": "ff0000"})
        blue_cfg = esphome_color.CONFIG_SCHEMA({"id": "theme_blue", "hex": "0000ff"})
        mix_cfg = esphome_color.CONFIG_SCHEMA(
            {"id": "theme_mix", "red": "50%", "green_int": 128, "blue": 1.0, "white_int": 64}
        )
        CORE.config = {"color": [red_cfg, blue_cfg, mix_cfg]}

        # Unresolved ID logs a warning and falls back cleanly to white.
        with self.assertLogs(color._LOGGER, level="WARNING"):
            self.assertEqual(color._parse_color_to_rgb(missing_id), (1.0, 1.0, 1.0))

        # Static, gradient, monochromatic, and sequence schemes resolve named IDs.
        static_cfg = color.COLOR_SCHEME_SCHEMA({"type": "static", "color": str(red_id), "steps": 1})
        static_sampler = color._scheme_config_to_sampler(static_cfg)
        self.assertEqual(color._hsv_to_rgb8(*static_sampler(0.0)), (255, 0, 0))

        grad_cfg = color.COLOR_SCHEME_SCHEMA(
            {"type": "gradient", "from": str(red_id), "to": str(blue_id), "steps": 3}
        )
        grad_data = color._compute_sampled_data(color._scheme_config_to_sampler(grad_cfg), 3)
        self.assertEqual([int(c) for c in grad_data[0]], [255, 0, 0, 0])
        self.assertEqual([int(c) for c in grad_data[2]], [0, 0, 255, 0])

        mono_cfg = color.COLOR_SCHEME_SCHEMA(
            {"type": "monochromatic", "color": str(blue_id), "min_brightness": 0.2}
        )
        mono_sampler = color._scheme_config_to_sampler(mono_cfg)
        self.assertEqual(color._hsv_to_rgb8(*mono_sampler(1.0)), (0, 0, 255))

        seq_cfg = color.COLOR_SCHEME_SCHEMA(
            {
                "type": "sequence",
                "schemes": [
                    {"type": "static", "color": str(mix_id)},
                    {"type": "static", "color": str(red_id)},
                ],
                "steps": 2,
            }
        )
        seq_data = color._compute_sampled_data(color._scheme_config_to_sampler(seq_cfg), 2)
        self.assertEqual([int(c) for c in seq_data[0]], [127, 128, 255, 0])
        self.assertEqual([int(c) for c in seq_data[1]], [255, 0, 0, 0])

        # Codegen emits resolved RGB LUT entries rather than falling back to white.
        _, main_cpp, _ = test_helpers.run_to_code(color.color_scheme_to_code(grad_cfg))
        self.assertIn("0xff, 0x00, 0x00, 0x00", main_cpp.lower())
        self.assertIn("0x00, 0x00, 0xff, 0x00", main_cpp.lower())

        # CORE.config is None fallback.
        CORE.config = None
        with self.assertLogs(color._LOGGER, level="WARNING"):
            self.assertEqual(color._parse_color_to_rgb(red_id), (1.0, 1.0, 1.0))

    def test_color_scheme_deduplication(self):
        red_id = test_helpers.register_var("dup_red", esphome_color.ColorStruct)
        CORE.config = {
            "color": [esphome_color.CONFIG_SCHEMA({"id": "dup_red", "hex": "ff0000"})]
        }
        cfg_hex = color.COLOR_SCHEME_SCHEMA(
            {"type": "gradient", "from": "#ff0000", "to": "#0000ff", "steps": 4}
        )
        cfg_named = color.COLOR_SCHEME_SCHEMA(
            {"type": "gradient", "from": str(red_id), "to": "#0000ff", "steps": 4}
        )
        cfg_diff = color.COLOR_SCHEME_SCHEMA(
            {"type": "gradient", "from": "#00ff00", "to": "#0000ff", "steps": 4}
        )

        var1, cpp1, _ = test_helpers.run_to_code(color.color_scheme_to_code(cfg_hex))
        var2, cpp2, _ = test_helpers.run_to_code(color.color_scheme_to_code(cfg_named))
        var3, cpp3, _ = test_helpers.run_to_code(color.color_scheme_to_code(cfg_diff))

        self.assertEqual(str(var1), str(var2))
        self.assertNotEqual(str(var1), str(var3))
        self.assertEqual(cpp3.count("PROGMEM"), 2)
        self.assertEqual(cpp1, cpp2)

    def test_dark_monochromatic_and_near_black_gradient(self):
        # Monochromatic with a base darker than min_brightness does not invert.
        dark_mono = color.COLOR_SCHEME_SCHEMA(
            {"type": "monochromatic", "color": "#100000", "steps": 4}
        )
        mono_sampler = color._scheme_config_to_sampler(dark_mono)
        mono_r = [color._hsv_to_rgb8(*mono_sampler(p))[0] for p in (0.0, 0.5, 1.0)]
        self.assertEqual(mono_r[0], mono_r[-1])
        self.assertLessEqual(mono_r[0], mono_r[1])

        # Near-black achromatic endpoints adopt the chroma of the other endpoint
        # while true mid-grays still interpolate saturation normally.
        near_black = color._scheme_config_to_sampler(
            color.COLOR_SCHEME_SCHEMA(
                {"type": "gradient", "from": "#010101", "to": "#00ff00"}
            )
        )
        mid_near_black = color._hsv_to_rgb8(*near_black(0.25))
        self.assertEqual(mid_near_black[0], 0)
        self.assertEqual(mid_near_black[2], 0)
        self.assertGreater(mid_near_black[1], 0)

        mid_gray = color._scheme_config_to_sampler(
            color.COLOR_SCHEME_SCHEMA(
                {"type": "gradient", "from": "#808080", "to": "#00ff00"}
            )
        )
        mid_gray_rgb = color._hsv_to_rgb8(*mid_gray(0.5))
        self.assertGreater(mid_gray_rgb[0], 0)
        self.assertEqual(mid_gray_rgb[0], mid_gray_rgb[2])

    def test_color_shorthand_and_static_single_step(self):
        # Plain colors validate as 1-step static color schemes.
        hex_cfg = color.COLOR_SCHEME_SCHEMA("#112233")
        self.assertEqual(hex_cfg["type"], "static")
        self.assertEqual(hex_cfg["steps"], 1)
        self.assertEqual(hex_cfg["color"], (0x11, 0x22, 0x33, 0))

        rgbw_cfg = color.COLOR_SCHEME_SCHEMA({"r": 1, "g": 2, "b": 3, "w": 4})
        var_rgbw, cpp_rgbw, _ = test_helpers.run_to_code(
            color.color_scheme_to_code(rgbw_cfg)
        )
        self.assertIn("0x01, 0x02, 0x03, 0x04", cpp_rgbw.lower())
        self.assertIn(", 1)", cpp_rgbw)

        hsv_cfg = color.COLOR_SCHEME_SCHEMA({"h": 120.0, "s": 1.0, "v": 1.0})
        self.assertEqual(hsv_cfg["color"], (0, 255, 0, 0))

        # Explicit static scheme also defaults to 1 step.
        static_cfg = color.COLOR_SCHEME_SCHEMA({"type": "static", "color": "#ff0000"})
        self.assertEqual(static_cfg["steps"], 1)

        # Resolved named color ID deduplicates with matching hex literal.
        test_helpers.reset_core()
        red_id = test_helpers.register_var("theme_red", esphome_color.ColorStruct)
        CORE.config = {
            "color": [esphome_color.CONFIG_SCHEMA({"id": "theme_red", "hex": "ff0000"})]
        }
        v_hex, cpp_hex, _ = test_helpers.run_to_code(
            color.color_scheme_to_code(color.COLOR_SCHEME_SCHEMA("#ff0000"))
        )
        v_id, cpp_id, _ = test_helpers.run_to_code(
            color.color_scheme_to_code(color.COLOR_SCHEME_SCHEMA(red_id))
        )
        self.assertEqual(str(v_hex), str(v_id))
        self.assertEqual(cpp_hex, cpp_id)

        # Unresolved named color ID emits ColorScheme(&var, 1) and deduplicates.
        test_helpers.reset_core()
        CORE.config = None
        ext_id = test_helpers.register_var("ext_color", esphome_color.ColorStruct)
        v_ext1, cpp_ext1, _ = test_helpers.run_to_code(
            color.color_scheme_to_code(color.COLOR_SCHEME_SCHEMA(ext_id))
        )
        v_ext2, cpp_ext2, _ = test_helpers.run_to_code(
            color.color_scheme_to_code(color.COLOR_SCHEME_SCHEMA(ext_id))
        )
        self.assertEqual(str(v_ext1), str(v_ext2))
        self.assertIn("ColorScheme(&ext_color, 1)", cpp_ext1)
        self.assertEqual(cpp_ext1, cpp_ext2)

    def test_linear_lut_to_code_reuse_and_custom_gamma(self):
        test_helpers.reset_core()
        lut_default = color.linear_lut_to_code(2.2)
        self.assertEqual(str(lut_default), "&elements::LinearLut::srgb_2_2()")
        self.assertEqual(str(CORE.cpp_global_section).strip(), "")

        lut_custom_1 = color.linear_lut_to_code(2.8)
        lut_custom_2 = color.linear_lut_to_code(2.8)
        self.assertEqual(str(lut_custom_1), str(lut_custom_2))
        global_cpp = str(CORE.cpp_global_section)
        self.assertEqual(global_cpp.count("static const elements::LinearLut"), 1)
        self.assertIn("elements_linear_lut_1", global_cpp)
