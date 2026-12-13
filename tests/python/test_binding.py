import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, color as esphome_color, sensor, text_sensor
from esphome.core import CORE, Lambda

import test_helpers
import elements
from elements import binding, color, component, element_registry, smoothing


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
        with self.assertRaises(cv.Invalid):
            binding.COLOR_MAP_SCHEMA(
                {
                    "id": "bad_stops_default",
                    "stops": [{"value": 0, "color": "#ff0000"}],
                    "default": "#000000",
                }
            )
        with self.assertRaises(cv.Invalid):
            binding.COLOR_MAP_SCHEMA(
                {
                    "id": "bad_scheme_default",
                    "mode": "interpolate",
                    "min": 0,
                    "max": 100,
                    "color_scheme": "#ffffff",
                    "default": "#000000",
                }
            )

        test_helpers.reset_core()
        red_id = test_helpers.register_var("theme_red", esphome_color.ColorStruct)
        blue_id = test_helpers.register_var("theme_blue", esphome_color.ColorStruct)
        missing_id = test_helpers.register_var("theme_missing", esphome_color.ColorStruct)
        red_cfg = esphome_color.CONFIG_SCHEMA({"id": "theme_red", "hex": "ff0000"})
        blue_cfg = esphome_color.CONFIG_SCHEMA({"id": "theme_blue", "hex": "0000ff"})
        CORE.config = {"color": [red_cfg, blue_cfg]}

        stops_cfg = binding.COLOR_MAP_SCHEMA(
            {
                "id": "id_stops",
                "stops": [{"value": 10, "color": str(red_id)}],
            }
        )
        _, _, stops_global = test_helpers.run_to_code(
            binding.color_map_to_code(stops_cfg)
        )
        self.assertIn("{255, 0, 0, 0}", stops_global)
        self.assertNotIn("theme_red", stops_global)

        cases_cfg = binding.COLOR_MAP_SCHEMA(
            {
                "id": "id_cases",
                "cases": {"OK": str(blue_id)},
            }
        )
        _, _, cases_global = test_helpers.run_to_code(
            binding.color_map_to_code(cases_cfg)
        )
        self.assertIn("{0, 0, 255, 0}", cases_global)
        self.assertNotIn("theme_blue", cases_global)

        bad_id_cfg = binding.COLOR_MAP_SCHEMA(
            {
                "id": "bad_id_stops",
                "stops": [{"value": 0, "color": str(missing_id)}],
            }
        )
        with self.assertRaises(cv.Invalid):
            test_helpers.run_to_code(binding.color_map_to_code(bad_id_cfg))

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

        # Element-less compound boolean conditions must invoke nested lambdas
        # with () rather than referencing undeclared `element`.
        for cond_input in (
            {"not": Lambda("return true;")},
            {"all": [Lambda("return true;")]},
            {"any": [Lambda("return false;")]},
        ):
            test_helpers.reset_core()
            parsed = binding.CONDITION_SCHEMA(cond_input)
            expr_res, expr_cpp, _ = test_helpers.run_to_code(
                binding.bool_condition_expr(parsed)
            )
            full_res, full_cpp, _ = test_helpers.run_to_code(
                binding.bool_condition_to_code(parsed)
            )
            combined = f"{expr_res}\n{expr_cpp}\n{full_res}\n{full_cpp}"
            self.assertNotIn("(element)", combined)
            self.assertNotIn("Element& element", combined)
            self.assertIn("())", combined)
        self.assertIn("return true;", cpp_lam)
        lam = Lambda("return 0.5f;")
        self.assertEqual(
            str(binding.FLOAT_BINDING_SCHEMA(lam)["lambda"]),
            "return 0.5f;",
        )
        with self.assertRaises(cv.Invalid):
            binding.CONDITION_SCHEMA({"sensor": str(s_id), "above": 10, "below": 10})

    def test_text_binding_schema_and_codegen(self):
        s_id = test_helpers.register_var("temp_s", sensor.Sensor)
        ts_id = test_helpers.register_var("msg_ts", text_sensor.TextSensor)

        cfg_str = binding.TEXT_BINDING_SCHEMA("HELLO")
        self.assertEqual(cfg_str, {"value": "HELLO"})

        cfg_ts = binding.TEXT_BINDING_SCHEMA(
            {"text_sensor": str(ts_id), "fallback": "N/A"}
        )
        cfg_s = binding.TEXT_BINDING_SCHEMA(
            {"sensor": str(s_id), "format": "%.0f%%", "fallback": "--"}
        )
        cfg_lam = binding.TEXT_BINDING_SCHEMA(Lambda('return "dyn";'))

        mock_target = cg.MockObj("txt", "->")
        _, cpp_str, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_str, mock_target.set_text, mock_target.set_text_fn
            )
        )
        self.assertIn('txt->set_text("HELLO")', cpp_str)

        _, cpp_ts, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_ts, mock_target.set_text, mock_target.set_text_fn
            )
        )
        self.assertIn("txt->set_text_fn(", cpp_ts)
        self.assertIn("(msg_ts)->state.empty()", cpp_ts)
        self.assertIn("N/A", cpp_ts)

        _, cpp_s, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_s,
                mock_target.set_text,
                mock_target.set_text_fn,
                set_float_source_fn=mock_target.set_color_float_source,
            )
        )
        self.assertIn("txt->set_text_fn(", cpp_s)
        self.assertIn("format_sensor_value", cpp_s)
        self.assertIn("--", cpp_s)
        self.assertIn("txt->set_color_float_source(", cpp_s)

        _, cpp_lam, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_lam,
                mock_target.set_text,
                mock_target.set_text_fn,
                set_lambda_fn=mock_target.set_lambda,
            )
        )
        self.assertIn("txt->set_lambda(", cpp_lam)

        for bad in (
            {},
            {"value": "A", "text_sensor": str(ts_id)},
            {"value": "A", "format": "%.1f"},
            {"value": "A", "fallback": "--"},
            {"sensor": str(s_id), "format": "%d°C"},
            {"sensor": str(s_id), "format": "%s"},
            {"sensor": str(s_id), "format": "%n"},
            {"sensor": str(s_id), "format": "%.1f %.1f"},
            {"sensor": str(s_id), "format": "%*f"},
            {"sensor": str(s_id), "format": "%"},
            {"sensor": str(s_id), "format": "%1$f"},
        ):
            with self.assertRaises(cv.Invalid):
                binding.TEXT_BINDING_SCHEMA(bad)

        for good_fmt in ("%.1f°C", "%+06.2f", "100%%", "static"):
            cfg_good = binding.TEXT_BINDING_SCHEMA(
                {"sensor": str(s_id), "format": good_fmt}
            )
            self.assertEqual(cfg_good["format"], good_fmt)

    def test_forward_element_id_in_lambdas_does_not_deadlock(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "overlay",
                "id": "ov_fwd",
                "elements": [
                    {
                        "type": "bar",
                        "id": "bar_0",
                        "when": Lambda("return id(rect_1).is_visible();"),
                        "lambda": Lambda(
                            "return id(rect_1).is_visible() ? 1.0f : 0.0f;"
                        ),
                    },
                    {
                        "type": "text",
                        "id": "txt_1",
                        "font": "stroke",
                        "text": Lambda(
                            'return id(custom_2).is_visible() ? "ON" : "OFF";'
                        ),
                    },
                    {
                        "type": "weather",
                        "id": "wx_2",
                        "night": Lambda("return id(rect_1).is_visible();"),
                    },
                    {
                        "type": "custom",
                        "id": "custom_2",
                        "draw": Lambda("(void) id(rect_1).is_visible();"),
                    },
                    {
                        "type": "rectangle",
                        "id": "rect_1",
                        "fill": "#ffffff",
                    },
                ],
            }
        )
        CORE.add_job(element_registry.typed_element_to_code, cfg, comp, parent)
        CORE.flush_tasks()
        main_cpp = str(CORE.cpp_main_section)
        self.assertIn("bar_0->set_condition(", main_cpp)
        self.assertIn("bar_0->set_lambda(", main_cpp)
        self.assertIn("txt_1->set_lambda(", main_cpp)
        self.assertIn("wx_2->set_night_fn(", main_cpp)
        self.assertIn("custom_2->set_draw(", main_cpp)
        self.assertIn("rect_1->fill_binding()->set_color(", main_cpp)

    def test_non_finite_float_ranges_rejected(self):
        for bad_element in (
            {
                "type": "overlay",
                "id": "ov_nan",
                "alpha": float("nan"),
                "elements": [],
            },
            {
                "type": "clock",
                "id": "clk_inf",
                "border_width": float("inf"),
            },
            {
                "type": "text",
                "id": "txt_nan",
                "font": "stroke",
                "text": "A",
                "weight": float("nan"),
            },
            {
                "type": "bar",
                "id": "bar_bad_range",
                "min": 10.0,
                "max": 10.0,
            },
            {
                "type": "gauge",
                "id": "gauge_bad_range",
                "min": 20.0,
                "max": 10.0,
            },
            {
                "type": "graph",
                "id": "graph_partial_range",
                "min": 0.0,
            },
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad_element)

        with self.assertRaises(cv.Invalid):
            color.COLOR_SCHEMA({"h": float("inf"), "s": 1.0, "v": 1.0})

        with self.assertRaises(cv.Invalid):
            color.RAINBOW_CS_SCHEMA({"saturation_scale": float("nan")})
