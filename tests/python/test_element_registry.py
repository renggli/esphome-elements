import unittest

import esphome.codegen as cg
import esphome.config_validation as cv

import test_helpers
from elements import element_registry


class ElementRegistryTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_all_expected_elements_registered(self):
        expected = {
            "bar", "blackhole_animation", "caustics_animation", "clock",
            "clockwork_animation", "custom", "custom_animation",
            "effect",
            "fire_animation", "flex", "frizzle_animation", "gauge", "graph",
            "horizontal", "icon",
            "image",
            "interference_animation", "julia_animation",
            "kaleidoscope_animation", "lavalamp_animation", "lorenz_animation",
            "matrix_animation", "meatballs_animation", "morph_animation",
            "overlay", "padding",
            "plasma_animation", "priority", "random", "rectangle", "repeat",
            "ripples_animation", "sequence", "shadows_animation",
            "solid_animation",
            "spectral_animation", "spiral_animation", "splatter_animation",
            "stars_animation", "text", "timeout", "timeout",
            "topo_animation", "transform", "truchet_animation",
            "tunnel_animation", "vertical", "voronoi_animation",
            "wave_animation", "weather",
        }
        self.assertEqual(set(element_registry._ELEMENT_REGISTRY.keys()), expected)

    def test_typed_schema_case_insensitive_and_invalid(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "TEXT", "id": "txt1", "font": test_helpers.register_var("f1", cg.void)}
        )
        self.assertEqual(cfg["type"], "text")

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA({"type": "nonexistent_element"})

    def test_typed_element_to_code_errors(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")
        with self.assertRaises(ValueError):
            test_helpers.run_to_code(element_registry.typed_element_to_code({}, comp, parent))
        with self.assertRaises(ValueError):
            test_helpers.run_to_code(
                element_registry.typed_element_to_code({"type": "missing"}, comp, parent)
            )
