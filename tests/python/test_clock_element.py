import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import time

import test_helpers
from elements import clock_element, element_registry


class ClockElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_clock_options_schema_and_to_code(self):
        opt = clock_element.clock_options_schema(0.1, 0.9, "#112233", smooth=False)({})
        self.assertEqual(opt["start"], 0.1)
        self.assertEqual(opt["end"], 0.9)
        self.assertFalse(opt["smooth"])

        with self.assertRaises(cv.Invalid):
            clock_element.clock_options_schema(0.0, 1.0, "#ffffff")({"start": 1.5})

        t_id = test_helpers.register_var("rtc", time.RealTimeClock)
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "clock",
                "id": "clk1",
                "time": str(t_id),
                "hour_hand": {"end": 0.5, "smooth": False},
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("clk1->set_time(rtc)", cpp)
        self.assertIn("clk1->set_minute_markers(", cpp)
        self.assertIn("clk1->set_hour_hand(", cpp)
        self.assertIn("clk1->set_second_hand(", cpp)
