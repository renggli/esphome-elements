import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import color as esphome_color

import test_helpers
from elements import element_registry


class RectangleElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_empty_rectangle_defaults_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_default",
            }
        )
        self.assertEqual(cfg["fill_direction"], "HORIZONTAL")
        self.assertEqual(cfg["border_direction"], "HORIZONTAL")
        self.assertEqual(cfg["border_width"], 1)
        self.assertEqual(cfg["border_radius"], 0)
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertNotIn("fill_binding()->set_scheme(", cpp)
        self.assertNotIn("border_binding()->set_scheme(", cpp)
        self.assertNotIn("set_fill_direction(", cpp)
        self.assertNotIn("set_border_direction(", cpp)
        self.assertNotIn("set_border_width(", cpp)
        self.assertNotIn("set_border_radius(", cpp)

    def test_solid_fill_schema_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_solid",
                "fill": "#ff0080",
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("rect_solid->fill_binding()->set_color(", cpp)
        self.assertNotIn("border_binding()->set_", cpp)
        self.assertNotIn("set_fill_direction(", cpp)
        self.assertNotIn("set_border_direction(", cpp)

        test_helpers.reset_core()
        cid = test_helpers.register_var("brand_blue", esphome_color.ColorStruct)
        cfg_id = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_id_color",
                "fill": cid,
            }
        )
        _, cpp_id, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                cfg_id, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("rect_id_color->fill_binding()->set_color(brand_blue)", cpp_id)

    def test_gradient_scheme_and_default_direction_omitted(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_grad",
                "fill": {
                    "type": "gradient",
                    "from": "#000000",
                    "to": "#ffffff",
                },
            }
        )
        self.assertEqual(cfg["fill_direction"], "HORIZONTAL")
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("rect_grad->fill_binding()->set_scheme(", cpp)
        self.assertNotIn("border_binding()->set_scheme(", cpp)
        self.assertNotIn("set_fill_direction", cpp)
        self.assertNotIn("set_border_direction", cpp)

    def test_explicit_gradient_directions(self):
        comp = cg.MockObj("comp", "->")
        for direction in ("VERTICAL", "diagonal", "radial", "conic"):
            test_helpers.reset_core()
            cfg = element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "rectangle",
                    "id": "rect_dir",
                    "fill_direction": direction,
                    "border_direction": direction,
                    "fill": {
                        "type": "gradient",
                        "from": "#001122",
                        "to": "#334455",
                    },
                    "border": {
                        "type": "gradient",
                        "from": "#445566",
                        "to": "#778899",
                    },
                }
            )
            _, cpp, _ = test_helpers.run_to_code(
                element_registry.typed_element_to_code(
                    cfg, comp, cg.RawExpression("nullptr")
                )
            )
            self.assertIn(
                f"set_fill_direction(elements::GradientDirection::{direction.upper()})",
                cpp,
            )
            self.assertIn(
                f"set_border_direction(elements::GradientDirection::{direction.upper()})",
                cpp,
            )

    def test_invalid_direction_rejected(self):
        for key in ("fill_direction", "border_direction"):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {
                        "type": "rectangle",
                        "id": "rect_bad_dir",
                        key: "spiral",
                    }
                )

    def test_border_only_and_fill_with_border_to_code(self):
        comp = cg.MockObj("comp", "->")
        cfg_border_only = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_border",
                "border": "#ff0000",
            }
        )
        _, cpp_border, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                cfg_border_only, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("rect_border->border_binding()->set_color(", cpp_border)
        self.assertNotIn("fill_binding()->set_", cpp_border)
        self.assertNotIn("set_border_width(", cpp_border)
        self.assertNotIn("set_border_radius(", cpp_border)

        test_helpers.reset_core()
        cid = test_helpers.register_var("brand_blue", esphome_color.ColorStruct)
        cfg_styled = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_styled",
                "fill": "#112233",
                "border": cid,
                "border_width": 2,
                "border_radius": 4,
            }
        )
        _, cpp_styled, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                cfg_styled, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("rect_styled->fill_binding()->set_color(", cpp_styled)
        self.assertIn("rect_styled->border_binding()->set_color(brand_blue)", cpp_styled)
        self.assertIn("rect_styled->set_border_width(2)", cpp_styled)
        self.assertIn("rect_styled->set_border_radius(4)", cpp_styled)

        test_helpers.reset_core()
        cfg_zero_width = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_zero_bw",
                "border": "#ffffff",
                "border_width": 0,
            }
        )
        _, cpp_zero, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                cfg_zero_width, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("rect_zero_bw->set_border_width(0)", cpp_zero)

        test_helpers.reset_core()
        cfg_grad_border = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "rect_grad_border",
                "fill": {
                    "type": "gradient",
                    "from": "#000000",
                    "to": "#ffffff",
                },
                "border": {
                    "type": "gradient",
                    "from": "#ff0000",
                    "to": "#00ff00",
                },
                "border_radius": 3,
            }
        )
        _, cpp_grad, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                cfg_grad_border, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("rect_grad_border->fill_binding()->set_scheme(", cpp_grad)
        self.assertIn("rect_grad_border->border_binding()->set_scheme(", cpp_grad)
        self.assertIn("rect_grad_border->set_border_radius(3)", cpp_grad)

    def test_negative_border_width_or_radius_rejected(self):
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "rectangle",
                    "id": "rect_neg_bw",
                    "border_width": -1,
                }
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "rectangle",
                    "id": "rect_neg_br",
                    "border_radius": -1,
                }
            )
