import unittest

import esphome.automation as automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import display
from esphome.core import CORE, ID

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
        self.assertTrue(cfg["enabled"])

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
        self.assertNotIn("set_enabled(", main_cpp)

    def test_disabled_component_and_actions_to_code(self):
        disp_id = test_helpers.register_var("disp1", display.Display)
        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "enabled": False,
                "element": {"type": "custom", "id": "root_el"},
            }
        )
        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, _ = test_helpers.run_to_code(elements.to_code(cfg))
        self.assertIn("set_enabled(false)", main_cpp)

        test_helpers.reset_core()
        comp_id = test_helpers.register_var("el_comp", component.ElementComponent)

        enable_simple = component.ELEMENT_COMPONENT_ACTION_SCHEMA(str(comp_id))
        self.assertEqual(str(enable_simple["id"]), "el_comp")
        _, enable_cpp, _ = test_helpers.run_to_code(
            component.elements_enable_to_code(
                enable_simple,
                ID("act_en", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("new(act_en) Action<>(el_comp)", enable_cpp)

        disable_dict = component.ELEMENT_COMPONENT_ACTION_SCHEMA({"id": str(comp_id)})
        _, disable_cpp, _ = test_helpers.run_to_code(
            component.elements_disable_to_code(
                disable_dict,
                ID("act_dis", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("new(act_dis) Action<>(el_comp)", disable_cpp)

        with self.assertRaises(cv.Invalid):
            component.ELEMENT_COMPONENT_SCHEMA(
                {
                    "id": "bad_comp",
                    "enabled": "maybe",
                    "element": {"type": "custom", "id": "root_el"},
                }
            )
