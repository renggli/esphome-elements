import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import image

import test_helpers
from elements import element_registry


class ImageElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_image_schema_and_to_code(self):
        img_id = test_helpers.register_var("icon1", image.Image_)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg_default = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "image", "id": "im1", "image": str(img_id)}
        )
        self.assertEqual(cfg_default["scale"], 1.0)
        _, cpp_default, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_default, comp, parent)
        )
        self.assertIn("im1->set_image(icon1)", cpp_default)
        self.assertIn("Align::CENTER", cpp_default)
        self.assertNotIn("set_scale", cpp_default)

        test_helpers.reset_core()
        img_id = test_helpers.register_var("icon1", image.Image_)
        cfg_scaled = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "image",
                "id": "im2",
                "image": str(img_id),
                "scale": 0.5,
                "align": "bottom_right",
            }
        )
        _, cpp_scaled, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_scaled, comp, parent)
        )
        self.assertIn("im2->set_scale(0.5f)", cpp_scaled)
        self.assertIn("Align::BOTTOM_RIGHT", cpp_scaled)

        for bad_scale in (-0.5, 0.0, float("inf"), float("-inf"), float("nan")):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {"type": "image", "id": "im_bad", "scale": bad_scale}
                )
