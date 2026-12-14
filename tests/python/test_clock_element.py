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
        self.assertEqual(opt["width"], 0.05)
        self.assertEqual(opt["tip_width"], 0.05)
        self.assertFalse(opt["smooth"])

        # Setting width without tip_width makes a uniform bar.
        opt_uniform = clock_element.clock_options_schema(
            -0.2, 0.6, "#ffffff", width=0.12, tip_width=0.08
        )({"width": 0.09})
        self.assertEqual(opt_uniform["width"], 0.09)
        self.assertEqual(opt_uniform["tip_width"], 0.09)

        with self.assertRaises(cv.Invalid):
            clock_element.clock_options_schema(0.0, 1.0, "#ffffff")({"start": 1.5})
        with self.assertRaises(cv.Invalid):
            clock_element.clock_options_schema(0.0, 1.0, "#ffffff")({"width": 1.2})
        with self.assertRaises(cv.Invalid):
            clock_element.clock_options_schema(
                0.0, 1.0, "#ffffff", pause="1500ms"
            )({"pause": "35000ms"})

        t_id = test_helpers.register_var("rtc", time.RealTimeClock)
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "clock",
                "id": "clk1",
                "time": str(t_id),
                "background_color": "#f5f5f5",
                "border_color": "#222222",
                "border_width": 0.06,
                "center_color": "#cc0000",
                "center_radius": 0.07,
                "hour_hand": {"end": 0.5, "smooth": False},
                "second_hand": {"pause": "1500ms", "tip_radius": 0.1},
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("clk1->set_time(rtc)", cpp)
        self.assertIn("clk1->set_background_color(", cpp)
        self.assertIn("clk1->set_border_color(", cpp)
        self.assertIn("clk1->set_border_width(0.06f)", cpp)
        self.assertIn("clk1->set_center_color(", cpp)
        self.assertIn("clk1->set_center_radius(0.07f)", cpp)
        self.assertIn("clk1->set_minute_markers(", cpp)
        self.assertIn("clk1->set_hour_hand(", cpp)
        self.assertIn("clk1->set_second_hand(", cpp)
        self.assertIn(".pause_ms = 1500", cpp)
