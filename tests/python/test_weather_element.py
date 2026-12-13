import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, number, sensor, text, text_sensor, time
from esphome.core import Lambda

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
            {"type": "weather", "id": "w_bad5", "condition": {"value": "tornado"}},
            {"type": "weather", "id": "w_bad6", "condition": {"format": "%.0f"}},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad)

        bad_sens = test_helpers.register_var("num_s", sensor.Sensor)
        bad_num = test_helpers.register_var("num_n", number.Number)
        bad_clk = test_helpers.register_var("clk_w", time.RealTimeClock)
        for bad_cond in (
            {"sensor": str(bad_sens)},
            {"number": str(bad_num)},
            {"time": str(bad_clk)},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {"type": "weather", "id": "w_bad7", "condition": bad_cond}
                )

        te_id = test_helpers.register_var("wx_te", text.Text)
        cfg_te = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "weather", "id": "w_te", "condition": {"text_entity": str(te_id)}}
        )
        _, cpp_te, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_te, comp, parent)
        )
        self.assertIn("w_te->set_condition_fn(", cpp_te)
        self.assertIn("(wx_te)->state", cpp_te)

    def test_dynamic_condition_and_night_bindings(self):
        ts_id = test_helpers.register_var("ha_weather", text_sensor.TextSensor)
        bs_id = test_helpers.register_var("night_bs", binary_sensor.BinarySensor)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "weather",
                "id": "w_dyn",
                "condition": {"text_sensor": str(ts_id), "fallback": "cloudy"},
                "night": str(bs_id),
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("w_dyn->set_condition_fn(", cpp)
        self.assertIn("(ha_weather)->state", cpp)
        self.assertIn("cloudy", cpp)
        self.assertIn("w_dyn->set_night_fn(", cpp)
        self.assertIn("(night_bs)->has_state()", cpp)

        test_helpers.reset_core()
        bs_id = test_helpers.register_var("night_bs", binary_sensor.BinarySensor)
        cfg_lam = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "weather",
                "id": "w_lam",
                "condition": Lambda('return "rainy";'),
                "night": {"binary_sensor": str(bs_id), "state": False},
            }
        )
        _, cpp_lam, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_lam, comp, parent)
        )
        self.assertIn("w_lam->set_condition_fn(", cpp_lam)
        self.assertIn("w_lam->set_night_fn(", cpp_lam)
        self.assertIn("== false", cpp_lam)

    def test_sun_schedule_night_schema_and_to_code(self):
        ts_cond = test_helpers.register_var("cond_ts", text_sensor.TextSensor)
        rtc_id = test_helpers.register_var("rtc", time.RealTimeClock)
        rising_id = test_helpers.register_var("rising_ts", text_sensor.TextSensor)
        setting_id = test_helpers.register_var("setting_ts", text_sensor.TextSensor)
        elev_id = test_helpers.register_var("elev_s", sensor.Sensor)

        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "weather",
                "id": "w_sun",
                "condition": {"text_sensor": str(ts_cond)},
                "night": {
                    "time": str(rtc_id),
                    "next_rising": str(rising_id),
                    "next_setting": str(setting_id),
                    "offset": "3h",
                    "fallback": {"sensor": str(elev_id), "below": 0.0},
                },
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("w_sun->set_night_fn(", cpp)
        self.assertIn("parse_iso8601_utc", cpp)
        self.assertIn("is_weather_night_at", cpp)
        self.assertIn("10800", cpp)
        self.assertIn("elev_s", cpp)

        for bad in (
            {
                "type": "weather",
                "id": "w_sun_missing",
                "night": {"time": str(rtc_id), "offset": "1h"},
            },
            {
                "type": "weather",
                "id": "w_sun_too_far",
                "night": {
                    "time": str(rtc_id),
                    "next_rising": str(rising_id),
                    "next_setting": str(setting_id),
                    "offset": "25h",
                },
            },
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad)
