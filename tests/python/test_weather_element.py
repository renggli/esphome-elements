import unittest

import esphome.codegen as cg
import esphome.config_validation as cv

import test_helpers
from elements import element_registry


class WeatherElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_all_home_assistant_conditions_supported(self):
        conditions = [
            "clear-night",
            "cloudy",
            "exceptional",
            "fog",
            "hail",
            "lightning",
            "lightning-rainy",
            "partlycloudy",
            "pouring",
            "rainy",
            "snowy",
            "snowy-rainy",
            "sunny",
            "windy",
            "windy-variant",
        ]
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        for cond in conditions:
            for variant in (cond, cond.replace("-", "_"), cond.upper()):
                test_helpers.reset_core()
                cfg = element_registry.TYPED_ELEMENT_SCHEMA(
                    {"type": "weather", "id": "w1", "condition": variant}
                )
                _, cpp, _ = test_helpers.run_to_code(
                    element_registry.typed_element_to_code(cfg, comp, parent)
                )
                self.assertIn("w1->set_condition(elements::WeatherCondition::", cpp)

    def test_options_and_validation(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg_default = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "weather", "id": "w_def"}
        )
        self.assertFalse(cfg_default["night"])
        self.assertEqual(cfg_default["speed"], 1.0)
        _, cpp_def, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_default, comp, parent)
        )
        self.assertNotIn("set_condition", cpp_def)
        self.assertNotIn("set_night", cpp_def)
        self.assertNotIn("set_speed", cpp_def)

        test_helpers.reset_core()
        cfg_custom = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "weather",
                "id": "w_cust",
                "condition": "partly-cloudy",
                "night": True,
                "speed": 0.0,
            }
        )
        _, cpp_cust, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_custom, comp, parent)
        )
        self.assertIn(
            "w_cust->set_condition(elements::WeatherCondition::PARTLYCLOUDY)", cpp_cust
        )
        self.assertIn("w_cust->set_night(true)", cpp_cust)
        self.assertIn("w_cust->set_speed(0.0f)", cpp_cust)

        for bad in (
            {"type": "weather", "id": "w_bad1", "condition": "tornado"},
            {"type": "weather", "id": "w_bad2", "speed": -0.1},
            {"type": "weather", "id": "w_bad3", "speed": float("inf")},
            {"type": "weather", "id": "w_bad4", "speed": float("nan")},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad)
