import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.core import CORE, Lambda

import test_helpers
import elements
from elements import gauge_element


class GaugeElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_defaults_validation_and_to_code(self):
        sens_id = test_helpers.register_var("wind", sensor.Sensor)
        cmap_id = test_helpers.register_var("wind_map", elements.binding.ColorMap)

        cfg = gauge_element.GAUGE_ELEMENT_SCHEMA(
            {
                "id": "wind_gauge",
                "sensor": str(sens_id),
                "min": 0,
                "max": 60,
                "start_angle": 120,
                "sweep_angle": 300,
                "thickness": 4,
                "cap": "butt",
                "needle": True,
                "ticks": 6,
                "color": {"color_map": str(cmap_id)},
                "track_color": "#112233",
                "smoothing": {"mode": "spring", "duration": "400ms"},
            }
        )
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")
        _, main_cpp, _ = test_helpers.run_to_code(
            gauge_element.gauge_element_to_code(cfg, comp, parent)
        )
        self.assertIn("new(wind_gauge) elements::GaugeElement(comp, nullptr)", main_cpp)
        self.assertIn("wind_gauge->set_max(60.0f)", main_cpp)
        self.assertIn("wind_gauge->set_start_angle(120.0f)", main_cpp)
        self.assertIn("wind_gauge->set_sweep_angle(300.0f)", main_cpp)
        self.assertIn("wind_gauge->set_thickness(4.0f)", main_cpp)
        self.assertIn("wind_gauge->set_cap(elements::LineCap::BUTT)", main_cpp)
        self.assertIn("wind_gauge->set_needle(true)", main_cpp)
        self.assertIn("wind_gauge->set_ticks(6)", main_cpp)
        self.assertIn("wind_gauge->color_binding()->set_map(wind_map)", main_cpp)
        self.assertIn("wind_gauge->set_track_color({17, 34, 51, 0})", main_cpp)

        with self.assertRaises(cv.Invalid):
            gauge_element.GAUGE_ELEMENT_SCHEMA(
                {"id": "bad_g1", "min": 50, "max": 50}
            )
        with self.assertRaises(cv.Invalid):
            gauge_element.GAUGE_ELEMENT_SCHEMA(
                {"id": "bad_g2", "value": 10, "lambda": Lambda("return 1.0f;")}
            )

        # Custom needle_color / tick_color must still be emitted even when
        # needle / ticks start disabled so dynamic toggling works.
        test_helpers.reset_core()
        cfg_colors = gauge_element.GAUGE_ELEMENT_SCHEMA(
            {
                "id": "dyn_gauge",
                "needle": False,
                "needle_color": "#ff0000",
                "ticks": 0,
                "tick_color": "#00ff00",
            }
        )
        _, col_cpp, _ = test_helpers.run_to_code(
            gauge_element.gauge_element_to_code(cfg_colors, comp, parent)
        )
        self.assertIn("dyn_gauge->set_needle_color(", col_cpp)
        self.assertIn("dyn_gauge->set_tick_color(", col_cpp)
        self.assertNotIn("dyn_gauge->set_track_color(", col_cpp)
