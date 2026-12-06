import unittest

import esphome.codegen as cg
import esphome.config_validation as cv

import test_helpers
from elements import geometry


class GeometryTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_point_schema_and_to_code(self):
        cfg = geometry.point_schema(1, 2, cv.int_)({})
        self.assertEqual(cfg, {"x": 1, "y": 2})

        expr = test_helpers.run_to_code(geometry.point_to_code(cfg, cg.int_))[0]
        rendered = str(expr)
        self.assertIn(".x = 1", rendered)
        self.assertIn(".y = 2", rendered)

    def test_anchor_schema_and_to_code(self):
        schema = geometry.anchor_schema(offset_x=1, offset_y=-2, fraction_x=0.25, fraction_y=0.75)
        cfg = schema({})
        self.assertEqual(cfg["offset"], {"x": 1, "y": -2})
        self.assertEqual(cfg["fraction"], {"x": 0.25, "y": 0.75})

        with self.assertRaises(cv.Invalid):
            schema({"fraction": {"x": 1.5}})

        expr = test_helpers.run_to_code(geometry.anchor_to_code(cfg))[0]
        rendered = str(expr)
        self.assertIn(".offset =", rendered)
        self.assertIn(".fraction =", rendered)

    def test_insets_to_code(self):
        rendered = str(geometry.insets_to_code(1, 2, 3, 4))
        self.assertIn(".top = 1", rendered)
        self.assertIn(".right = 2", rendered)
        self.assertIn(".bottom = 3", rendered)
        self.assertIn(".left = 4", rendered)
