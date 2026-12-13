import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import font, sensor, text_sensor
from esphome.core import Lambda

import test_helpers
from elements import element_registry
from elements import font as elements_font


class TextElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_text_schema_defaults_and_to_code(self):
        f_id = test_helpers.register_var("f_small", font.Font)
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "st1",
                "font": str(f_id),
                "text": "Hello",
                "scroll_mode": "left_to_right",
                "scroll_speed": 15.0,
                "align": "top_left",
            }
        )
        self.assertEqual(cfg["color"]["type"], "static")
        self.assertEqual(cfg["color"]["color"], (255, 255, 255, 0))
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn('st1->set_text("Hello")', cpp)
        self.assertIn("ScrollMode::LEFT_TO_RIGHT", cpp)
        self.assertIn("set_scroll_speed(15.0f)", cpp)
        self.assertIn("Align::TOP_LEFT", cpp)
        self.assertNotIn("set_wrap(", cpp)
        self.assertNotIn("set_scroll_style(", cpp)
        self.assertNotIn("set_scroll_overflow_only", cpp)
        self.assertNotIn("set_scroll_overflow_pause", cpp)

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "text", "id": "bad", "font": str(f_id), "scroll_speed": -1}
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "text",
                    "id": "bad_pause",
                    "font": str(f_id),
                    "scroll_overflow_pause": "-1s",
                }
            )

        cfg0 = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "st0",
                "font": str(f_id),
                "text": "Still",
                "scroll_mode": "left_to_right",
                "scroll_speed": 0.0,
            }
        )
        test_helpers.reset_core()
        test_helpers.register_var("f_small", font.Font)
        _, cpp0, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg0, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("set_scroll_speed(0.0f)", cpp0)

    def test_scroll_overflow_options_to_code(self):
        f_id = test_helpers.register_var("f_small", font.Font)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "st_ovf",
                "font": str(f_id),
                "text": "OK",
                "scroll_mode": "left_to_right",
                "scroll_overflow_only": True,
                "scroll_overflow_pause": "3s",
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("st_ovf->set_scroll_overflow_only(true)", cpp)
        self.assertIn("st_ovf->set_scroll_overflow_pause(3000)", cpp)

        test_helpers.reset_core()
        f_id = test_helpers.register_var("f_small", font.Font)
        cfg_zero = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "st_ovf0",
                "font": str(f_id),
                "text": "OK",
                "scroll_overflow_only": True,
                "scroll_overflow_pause": "0s",
            }
        )
        _, cpp_zero, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_zero, comp, parent)
        )
        self.assertIn("st_ovf0->set_scroll_overflow_only(true)", cpp_zero)
        self.assertNotIn("set_scroll_overflow_pause", cpp_zero)

    def test_dynamic_and_validation_to_code(self):
        f_id = test_helpers.register_var("f_small", font.Font)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        dyn_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "dt1",
                "font": str(f_id),
                "text": Lambda('return "42";'),
            }
        )
        _, dyn_cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(dyn_cfg, comp, parent)
        )
        self.assertIn("dt1->set_lambda(", dyn_cpp)
        self.assertIn("elements::TextElement & element", dyn_cpp)
        self.assertIn('return "42";', dyn_cpp)

        # Text without 'text' is valid for runtime set_text(...) calls.
        test_helpers.reset_core()
        f_id = test_helpers.register_var("f_small", font.Font)
        empty_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "text", "id": "t_empty", "font": str(f_id)}
        )
        _, empty_cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(empty_cfg, comp, parent)
        )
        self.assertNotIn("set_text", empty_cpp)
        self.assertNotIn("set_lambda", empty_cpp)

        # Removed flat source keys and removed legacy element types are rejected.
        for bad_flat in (
            {"type": "text", "id": "old_lam", "font": str(f_id), "lambda": Lambda('return "42";')},
            {"type": "text", "id": "old_s", "font": str(f_id), "sensor": "temp_s"},
            {"type": "text", "id": "old_ts", "font": str(f_id), "text_sensor": "msg_ts"},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad_flat)

        # Legacy removed element types are rejected.
        for legacy_type in ("static_text", "dynamic_text", "time_text"):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {"type": legacy_type, "id": "old", "font": str(f_id)}
                )

    def test_stroke_font_and_sdf_styling_options_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "st_styled",
                "font": "stroke",
                "text": "21.5°C",
                "font_size": 10.5,
                "weight": -0.25,
                "letter_spacing": 1.25,
                "color": {"type": "gradient", "from": "#ff0000", "to": "#00ff00"},
                "color_direction": "vertical",
                "outline_color": "#000000",
                "outline_width": 1.5,
                "glow_color": "#0088ff",
                "glow_radius": 2.5,
                "glow_alpha": 0.6,
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("&esphome::elements::StrokeFont::instance()", cpp)
        self.assertIn("st_styled->set_font_size(10.5f)", cpp)
        self.assertIn("st_styled->set_weight(-0.25f)", cpp)
        self.assertIn("st_styled->set_letter_spacing(1.25f)", cpp)
        self.assertIn("st_styled->color_binding()->set_scheme(", cpp)
        self.assertIn("GradientDirection::VERTICAL", cpp)
        self.assertIn("st_styled->set_outline_color({0, 0, 0, 0})", cpp)
        self.assertIn("st_styled->set_outline_width(1.5f)", cpp)
        self.assertIn("st_styled->set_glow_color({0, 136, 255, 0})", cpp)
        self.assertIn("st_styled->set_glow_radius(2.5f)", cpp)
        self.assertIn("st_styled->set_glow_alpha(0.6f)", cpp)

        test_helpers.reset_core()
        sdf_id = test_helpers.register_var("roboto_sdf", elements_font.SdfFont)
        cfg_sdf = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "st_sdf",
                "font": str(sdf_id),
                "text": "Hi",
            }
        )
        _, cpp_sdf, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_sdf, comp, parent)
        )
        self.assertIn("st_sdf->set_font(roboto_sdf)", cpp_sdf)

        for bad_kwargs in (
            {"font_size": 0.5},
            {"font_size": float("inf")},
            {"font_size": float("nan")},
            {"scroll_speed": float("inf")},
            {"scroll_speed": float("nan")},
            {"weight": 5.0},
            {"weight": -5.0},
            {"letter_spacing": -9.0},
            {"outline_width": -0.5},
            {"outline_width": 9.0},
            {"glow_radius": -1.0},
            {"glow_alpha": 1.5},
            {"color_scheme": {"type": "rainbow"}},
            {"format": "%d"},
            {"fallback": "--"},
            {"text": {"sensor": "temp_s", "format": "%d"}},
            {"text": {"sensor": "temp_s", "format": "%s"}},
            {"text": {"sensor": "temp_s", "format": "%.1f %.2f"}},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {
                        "type": "text",
                        "id": "bad_style",
                        "font": "stroke",
                        **bad_kwargs,
                    }
                )

    def test_sensor_text_sensor_and_color_map_bindings(self):
        s_id = test_helpers.register_var("temp_s", sensor.Sensor)
        ts_id = test_helpers.register_var("msg_ts", text_sensor.TextSensor)
        from elements import binding

        cmap_id = test_helpers.register_var("temp_map", binding.ColorMap)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg_s = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "t_sens",
                "font": "stroke",
                "text": {"sensor": str(s_id), "format": "%.1f°"},
                "color": {"color_map": str(cmap_id)},
            }
        )
        _, cpp_s, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_s, comp, parent)
        )
        self.assertIn("t_sens->set_text_fn(", cpp_s)
        self.assertIn("format_sensor_value", cpp_s)
        self.assertIn("t_sens->color_binding()->set_map(temp_map)", cpp_s)
        self.assertIn("t_sens->set_color_float_source(", cpp_s)

        test_helpers.reset_core()
        ts_id = test_helpers.register_var("msg_ts", text_sensor.TextSensor)
        cmap_id = test_helpers.register_var("msg_map", binding.ColorMap)
        cfg_ts = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "t_ts",
                "font": "stroke",
                "text": {"text_sensor": str(ts_id)},
                "color": {"color_map": str(cmap_id)},
            }
        )
        _, cpp_ts, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_ts, comp, parent)
        )
        self.assertIn("t_ts->set_text_fn(", cpp_ts)
        self.assertIn("t_ts->color_binding()->set_map(msg_map)", cpp_ts)

        for bad_text in (
            {"format": "%.0f"},
            {"sensor": str(s_id), "text_sensor": str(ts_id)},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {"type": "text", "id": "bad_tb", "font": "stroke", "text": bad_text}
                )

    def test_multiline_and_scroll_style_options_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "t_ml",
                "font": "stroke",
                "text": "Long wrapping message",
                "wrap": "WORD",
                "line_spacing": 2.0,
                "max_lines": 2,
                "ellipsis": True,
                "scroll_mode": "LEFT_TO_RIGHT",
                "scroll_style": "MARQUEE",
                "scroll_gap": 6.0,
                "scroll_pause": "1500ms",
                "scroll_edge_fade": 2.5,
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("t_ml->set_wrap(elements::WrapMode::WORD)", cpp)
        self.assertIn("t_ml->set_line_spacing(2.0f)", cpp)
        self.assertIn("t_ml->set_max_lines(2)", cpp)
        self.assertIn("t_ml->set_ellipsis(true)", cpp)
        self.assertIn(
            "t_ml->set_scroll_style(elements::ScrollStyle::MARQUEE)", cpp
        )
        self.assertIn("t_ml->set_scroll_gap(6.0f)", cpp)
        self.assertIn("t_ml->set_scroll_pause(1500)", cpp)
        self.assertIn("t_ml->set_scroll_edge_fade(2.5f)", cpp)

        for bad_kwargs in (
            {"max_lines": 0},
            {"line_spacing": float("nan")},
            {"scroll_gap": -1.0},
            {"scroll_edge_fade": -0.5},
            {"scroll_style": "INVALID"},
            {"wrap": "UNKNOWN"},
            {"fallback": "--"},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {
                        "type": "text",
                        "id": "bad_ml",
                        "font": "stroke",
                        **bad_kwargs,
                    }
                )

    def test_structured_text_binding_and_fallback(self):
        s_id = test_helpers.register_var("hum_s", sensor.Sensor)
        ts_id = test_helpers.register_var("status_ts", text_sensor.TextSensor)
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg_struct = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "t_struct",
                "font": "stroke",
                "text": {"sensor": str(s_id), "format": "%.0f%%", "fallback": "--"},
            }
        )
        _, cpp_struct, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_struct, comp, parent)
        )
        self.assertIn("t_struct->set_text_fn(", cpp_struct)
        self.assertIn("format_sensor_value", cpp_struct)
        self.assertIn("--", cpp_struct)
        self.assertIn("t_struct->set_color_float_source(", cpp_struct)

        test_helpers.reset_core()
        ts_id = test_helpers.register_var("status_ts", text_sensor.TextSensor)
        cfg_top_fb = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "text",
                "id": "t_ts_fb",
                "font": "stroke",
                "text": {"text_sensor": str(ts_id), "fallback": "WAIT"},
            }
        )
        _, cpp_top_fb, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_top_fb, comp, parent)
        )
        self.assertIn("t_ts_fb->set_text_fn(", cpp_top_fb)
        self.assertIn("WAIT", cpp_top_fb)
