import unittest

import esphome.config_validation as cv
from esphome.components import display
from esphome.core import CORE

import test_helpers
import elements
from elements import component


class ComponentTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_package_metadata_and_schema(self):
        self.assertEqual(elements.AUTO_LOAD, ["display", "image", "time"])
        self.assertTrue(elements.MULTI_CONF)

        disp_id = test_helpers.register_var("disp1", display.Display)
        cfg = elements.CONFIG_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "element": {"type": "custom", "id": "root_el"},
            }
        )
        self.assertIn("id", cfg)

        with self.assertRaises(cv.Invalid):
            elements.CONFIG_SCHEMA({})

    def test_element_component_to_code(self):
        disp_id = test_helpers.register_var("disp1", display.Display)
        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "element": {"type": "custom", "id": "root_el"},
            }
        )
        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, _ = test_helpers.run_to_code(elements.to_code(cfg))
        self.assertIn("set_display(disp1)", main_cpp)
        self.assertIn("set_root(root_el)", main_cpp)
