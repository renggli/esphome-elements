import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.core import Lambda

import test_helpers
import elements
from elements import graph_element


class GraphElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_duration_styles_validation_and_to_code(self):
        sens_id = test_helpers.register_var("temp", sensor.Sensor)
        cfg = graph_element.GRAPH_ELEMENT_SCHEMA(
            {
                "id": "temp_graph",
                "sensor": str(sens_id),
                "sample_interval": "5min",
                "duration": "1h",
                "style": "area",
                "line_width": 1.5,
                "fill_alpha": 0.4,
                "min_span": 2.0,
                "background": "#050a14",
                "grid_color": "#20242c",
                "show_current_dot": False,
                "color": {"type": "gradient", "from": "#00e5ff", "to": "#ff5252"},
            }
        )
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")
        _, main_cpp, _ = test_helpers.run_to_code(
            graph_element.graph_element_to_code(cfg, comp, parent)
        )
        self.assertIn("new(temp_graph) elements::GraphElement(comp, nullptr)", main_cpp)
        self.assertIn("temp_graph->set_sample_interval(300000)", main_cpp)
        # 1h / 5min = 12 samples
        self.assertIn("temp_graph->set_max_samples(12)", main_cpp)
        self.assertIn("temp_graph->set_style(elements::GraphStyle::AREA)", main_cpp)
        self.assertIn("temp_graph->set_fill_alpha(0.4f)", main_cpp)
        self.assertIn("temp_graph->set_min_span(2.0f)", main_cpp)
        self.assertIn("temp_graph->set_show_current_dot(false)", main_cpp)

        # Reject mismatched min/max, inverted min/max, or both duration+max_samples.
        with self.assertRaises(cv.Invalid):
            graph_element.GRAPH_ELEMENT_SCHEMA({"id": "g1", "min": 0})
        with self.assertRaises(cv.Invalid):
            graph_element.GRAPH_ELEMENT_SCHEMA({"id": "g2", "min": 10, "max": 5})
        with self.assertRaises(cv.Invalid):
            graph_element.GRAPH_ELEMENT_SCHEMA(
                {"id": "g3", "duration": "10min", "max_samples": 16}
            )
        with self.assertRaises(cv.Invalid):
            graph_element.GRAPH_ELEMENT_SCHEMA(
                {"id": "g4", "value": 1, "lambda": Lambda("return 1.0f;")}
            )
        with self.assertRaises(cv.Invalid):
            graph_element.GRAPH_ELEMENT_SCHEMA(
                {"id": "g5", "sample_interval": "5ms"}
            )
        with self.assertRaises(cv.Invalid):
            graph_element.GRAPH_ELEMENT_SCHEMA(
                {"id": "g6", "duration": "0ms"}
            )

        test_helpers.reset_core()
        g_val = graph_element.GRAPH_ELEMENT_SCHEMA({"id": "g_val", "value": 12.5})
        _, g_val_cpp, _ = test_helpers.run_to_code(
            graph_element.graph_element_to_code(g_val, comp, parent)
        )
        self.assertEqual(g_val_cpp.count("g_val->set_value("), 1)
