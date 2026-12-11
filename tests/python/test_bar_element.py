import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.core import Lambda

import test_helpers
from elements import element_registry


class BarElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_defaults_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "bar",
                "id": "bar_default",
                "value": 0.5,
            }
        )
        self.assertEqual(cfg["min"], 0.0)
        self.assertEqual(cfg["max"], 1.0)
        self.assertEqual(cfg["direction"], "HORIZONTAL")
        self.assertFalse(cfg["reverse"])
        self.assertEqual(cfg["segments"], 0)
        self.assertEqual(cfg["gap"], 1)
        self.assertEqual(cfg["border_radius"], 0)

        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("bar_default->set_value(0.5f)", cpp)
        self.assertIn("bar_default->set_fill_scheme(", cpp)
        self.assertNotIn("set_min(", cpp)
        self.assertNotIn("set_max(", cpp)
        self.assertNotIn("set_direction(", cpp)
        self.assertNotIn("set_reverse(", cpp)
        self.assertNotIn("set_segments(", cpp)
        self.assertNotIn("set_gap(", cpp)
        self.assertNotIn("set_border_radius(", cpp)

    def test_lambda_and_full_options_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "bar",
                "id": "bar_full",
                "lambda": Lambda("return 3.0f;"),
                "min": 1,
                "max": 5,
                "direction": "vertical",
                "reverse": True,
                "fill": {"type": "gradient", "from": "#001122", "to": "#00e5ff"},
                "background": "#102030",
                "segments": 5,
                "gap": 2,
                "tip_color": "#ffffff",
                "tip_width": 3.0,
                "border_radius": 2,
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("bar_full->set_lambda(", cpp)
        self.assertIn("bar_full->set_min(1.0f)", cpp)
        self.assertIn("bar_full->set_max(5.0f)", cpp)
        self.assertIn("bar_full->set_direction(elements::BarDirection::VERTICAL)", cpp)
        self.assertIn("bar_full->set_reverse(true)", cpp)
        self.assertIn("bar_full->set_fill_direction(elements::GradientDirection::VERTICAL)", cpp)
        self.assertIn("bar_full->set_background_scheme(", cpp)
        self.assertIn("bar_full->set_segments(5)", cpp)
        self.assertIn("bar_full->set_gap(2)", cpp)
        self.assertIn("bar_full->set_tip_color(", cpp)
        self.assertIn("bar_full->set_tip_width(3.0f)", cpp)
        self.assertIn("bar_full->set_border_radius(2)", cpp)

    def test_validation_errors(self):
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "bar", "id": "b1", "value": 1.0, "lambda": Lambda("return 1.0f;")}
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "bar", "id": "b2", "min": 5.0, "max": 5.0}
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "bar", "id": "b3", "value": float("nan")}
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "bar", "id": "b4", "segments": 100}
            )
