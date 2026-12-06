import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import font, time
from esphome.core import Lambda

import test_helpers
from elements import element_registry


class TextElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_static_text_schema_defaults_and_to_code(self):
        f_id = test_helpers.register_var("f_small", font.Font)
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "static_text",
                "id": "st1",
                "font": str(f_id),
                "text": "Hello",
                "scroll_mode": "left_to_right",
                "scroll_speed": 15.0,
                "align": "top_left",
            }
        )
        self.assertEqual(cfg["color"], (255, 255, 255, 0))
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn('st1->set_text("Hello")', cpp)
        self.assertIn("ScrollMode::LEFT_TO_RIGHT", cpp)
        self.assertIn("set_scroll_speed(15.0f)", cpp)
        self.assertIn("TextAlign::TOP_LEFT", cpp)

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "static_text", "id": "bad", "font": str(f_id), "scroll_speed": -1}
            )

    def test_dynamic_and_time_text_to_code(self):
        f_id = test_helpers.register_var("f_small", font.Font)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        dyn_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "dynamic_text",
                "id": "dt1",
                "font": str(f_id),
                "lambda": Lambda('return "42";'),
            }
        )
        _, dyn_cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(dyn_cfg, comp, parent))
        self.assertIn("dt1->set_lambda(", dyn_cpp)
        self.assertIn('return "42";', dyn_cpp)

        test_helpers.reset_core()
        f_id = test_helpers.register_var("f_small", font.Font)
        t_id = test_helpers.register_var("rtc", time.RealTimeClock)
        time_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "time_text", "id": "tt1", "font": str(f_id), "time": str(t_id), "format": "%H:%M"}
        )
        _, time_cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(time_cfg, comp, parent))
        self.assertIn("tt1->set_time(rtc)", time_cpp)
        self.assertIn('tt1->set_format("%H:%M")', time_cpp)
