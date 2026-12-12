import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, sensor, text_sensor
from esphome.core import CORE, Lambda

import test_helpers
import elements
from elements import binding, component, element_registry, smoothing


class BindingTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_smoothing_schema_and_to_code(self):
        cfg = smoothing.SMOOTHING_SCHEMA(
            {"mode": "spring", "duration": "400ms", "snap_on_show": False}
        )
        cpp = str(smoothing.smoothing_to_code(cfg))
        self.assertIn("SmoothingMode::SPRING", cpp)
        self.assertIn("0.4f", cpp)
        self.assertIn("false", cpp)

    def test_color_maps_schema_and_codegen(self):
        disp_id = test_helpers.register_var("disp1", cg.void)
        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "color_maps": [
                    {
                        "id": "temp_map",
                        "stops": [
                            {"value": 20, "color": "#00ff00"},
                            {"value": 5, "color": "#0000ff"},
                        ],
                    },
                    {
                        "id": "co2_map",
                        "mode": "interpolate",
                        "min": 400,
                        "max": 1600,
                        "color_scheme": {
                            "type": "gradient",
                            "from": "#00ff00",
                            "to": "#ff0000",
                        },
                    },
                    {
                        "id": "aq_map",
                        "cases": {"AIR": "#00ffff", "CO2": "#ff8800"},
                        "default": "#ff0000",
                    },
                ],
                "element": {"type": "custom", "id": "root_el"},
            }
        )
        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, global_cpp = test_helpers.run_to_code(elements.to_code(cfg))
        self.assertIn("ColorMapStop", global_cpp)
        self.assertIn("ColorMapCase", global_cpp)
        self.assertIn("new(temp_map)", main_cpp)
        self.assertIn("new(co2_map)", main_cpp)
        self.assertIn("new(aq_map)", main_cpp)

        with self.assertRaises(cv.Invalid):
            binding.COLOR_MAP_SCHEMA({"id": "bad_cm"})
        with self.assertRaises(cv.Invalid):
            binding.COLOR_MAP_SCHEMA(
                {
                    "id": "bad_range",
                    "mode": "interpolate",
                    "min": 100,
                    "max": 50,
                    "color_scheme": "#ffffff",
                }
            )

    def test_when_condition_variants(self):
        bs_id = test_helpers.register_var("door_bs", binary_sensor.BinarySensor)
        s_id = test_helpers.register_var("co2_s", sensor.Sensor)
        ts_id = test_helpers.register_var("mode_ts", text_sensor.TextSensor)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "r_when",
                "when": {
                    "all": [
                        str(bs_id),
                        {"not": {"sensor": str(s_id), "above": 1000}},
                        {"text_sensor": str(ts_id), "non_empty": True},
                    ]
                },
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("r_when->set_condition(", cpp)
        self.assertIn("(door_bs)->has_state()", cpp)
        self.assertIn("(co2_s)->state > 1000.0f", cpp)
        self.assertIn("!(mode_ts)->state.empty()", cpp)

        test_helpers.reset_core()
        cfg_lam = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "rectangle",
                "id": "r_lam",
                "when": Lambda("return true;"),
            }
        )
        _, cpp_lam, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_lam, comp, parent)
        )
        self.assertIn("r_lam->set_condition(", cpp_lam)
        self.assertIn("return true;", cpp_lam)
