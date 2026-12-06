import unittest

import esphome.config_validation as cv
from esphome.components import color as esphome_color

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

        for bad in ("not hex", "#zzzzzz", {"r": 256, "g": 0, "b": 0}, {"h": 400, "s": 1, "v": 1}):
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

        cfg = color.COLOR_SCHEME_SCHEMA({"type": "gradient", "from": "#ff0000", "to": "#0000ff", "steps": 3})
        var, main_cpp, _ = test_helpers.run_to_code(color.color_scheme_to_code(cfg))
        self.assertIn("ColorScheme(", main_cpp)
        self.assertIn("PROGMEM", main_cpp)
        self.assertIn(", 3)", main_cpp)
        self.assertTrue(str(var).startswith("color_scheme_"))
