import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import color as esphome_color

import test_helpers
from elements import element_registry


class RectangleElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_default_white_rectangle_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_default",
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertNotIn("set_color(", cpp)
        self.assertNotIn("set_color_scheme(", cpp)
        self.assertNotIn("set_direction(", cpp)

    def test_solid_color_schema_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_solid",
                "color": "#ff0080",
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("rect_solid->set_color(", cpp)
        self.assertNotIn("set_color_scheme", cpp)
        self.assertNotIn("set_direction", cpp)

        test_helpers.reset_core()
        cid = test_helpers.register_var("brand_blue", esphome_color.ColorStruct)
        cfg_id = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_id_color",
                "color": cid,
            }
        )
        _, cpp_id, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                cfg_id, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("rect_id_color->set_color(brand_blue)", cpp_id)

    def test_gradient_scheme_and_default_direction_omitted(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_grad",
                "color_scheme": {
                    "type": "gradient",
                    "from": "#000000",
                    "to": "#ffffff",
                },
            }
        )
        self.assertEqual(cfg["direction"], "HORIZONTAL")
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("rect_grad->set_color_scheme(", cpp)
        self.assertNotIn("set_color(", cpp)
        self.assertNotIn("set_direction", cpp)

    def test_explicit_gradient_directions(self):
        comp = cg.MockObj("comp", "->")
        for direction in ("VERTICAL", "diagonal", "radial"):
            test_helpers.reset_core()
            cfg = element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "rectangle",
                    "id": "rect_dir",
                    "direction": direction,
                    "color_scheme": {
                        "type": "gradient",
                        "from": "#001122",
                        "to": "#334455",
                    },
                }
            )
            _, cpp, _ = test_helpers.run_to_code(
                element_registry.typed_element_to_code(
                    cfg, comp, cg.RawExpression("nullptr")
                )
            )
            self.assertIn(f"GradientDirection::{direction.upper()}", cpp)

    def test_color_and_color_scheme_mutually_exclusive(self):
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "rectangle",
                    "id": "rect_both",
                    "color": "#ffffff",
                    "color_scheme": {
                        "type": "gradient",
                        "from": "#000000",
                        "to": "#ffffff",
                    },
                }
            )

    def test_invalid_direction_rejected(self):
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "rectangle",
                    "id": "rect_bad_dir",
                    "direction": "conic",
                }
            )
