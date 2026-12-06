import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

import test_helpers
from elements import element


class ElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_element_schema_and_to_code_with_triggers(self):
        self.assertIn(element.CONF_ON_SHOW, element.ELEMENT_SCHEMA.schema)
        self.assertIn(element.CONF_ON_HIDE, element.ELEMENT_SCHEMA.schema)
        self.assertIn(element.CONF_ON_COMPLETE, element.ELEMENT_SCHEMA.schema)

        schema = element.ELEMENT_SCHEMA.extend(
            {cv.GenerateID(CONF_ID): cv.declare_id(element.Element)}
        )
        cfg = schema(
            {
                "id": "el_1",
                "on_show": [{"trigger_id": "t_show", "automation_id": "a_show", "then": []}],
                "on_hide": [{"trigger_id": "t_hide", "automation_id": "a_hide", "then": []}],
                "on_complete": [{"trigger_id": "t_done", "automation_id": "a_done", "then": []}],
            }
        )
        comp = cg.MockObj("comp", "->")
        var, main_cpp, _ = test_helpers.run_to_code(
            element.element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertEqual(str(var), "el_1")
        self.assertIn("new(el_1)", main_cpp)
        self.assertIn("ElementShowTrigger(el_1)", main_cpp)
        self.assertIn("ElementHideTrigger(el_1)", main_cpp)
        self.assertIn("ElementCompleteTrigger(el_1)", main_cpp)
