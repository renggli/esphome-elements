import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import (
    binary_sensor,
    color as esphome_color,
    number,
    sensor,
    text,
    text_sensor,
    time,
)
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

    def test_text_binding_time_text_entity_number_and_case(self):
        clk_id = test_helpers.register_var("clk1", time.RealTimeClock)
        txt_id = test_helpers.register_var("msg_ent", text.Text)
        num_id = test_helpers.register_var("target_num", number.Number)
        mock_target = cg.MockObj("txt", "->")

        cfg_time = binding.TEXT_BINDING_SCHEMA(
            {"time": str(clk_id), "format": "%a %-d", "fallback": "CAL", "case": "upper"}
        )
        _, cpp_time, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_time, mock_target.set_text, mock_target.set_text_fn
            )
        )
        self.assertIn("format_time_value((clk1)->now()", cpp_time)
        self.assertIn("%a %-d", cpp_time)
        self.assertIn("CAL", cpp_time)
        self.assertIn("TextCase::UPPER", cpp_time)

        test_helpers.reset_core()
        clk_id = test_helpers.register_var("clk1", time.RealTimeClock)
        txt_id = test_helpers.register_var("msg_ent", text.Text)
        num_id = test_helpers.register_var("target_num", number.Number)

        cfg_te = binding.TEXT_BINDING_SCHEMA(
            {"text_entity": str(txt_id), "fallback": "empty", "case": "lower"}
        )
        _, cpp_te, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_te, mock_target.set_text, mock_target.set_text_fn
            )
        )
        self.assertIn("(msg_ent)->has_state()", cpp_te)
        self.assertIn("apply_text_case", cpp_te)
        self.assertIn("TextCase::LOWER", cpp_te)

        test_helpers.reset_core()
        num_id = test_helpers.register_var("target_num", number.Number)
        cfg_num = binding.TEXT_BINDING_SCHEMA(
            {"number": str(num_id), "format": "%.0f%%", "fallback": "--"}
        )
        _, cpp_num, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_num,
                mock_target.set_text,
                mock_target.set_text_fn,
                set_float_source_fn=mock_target.set_color_float_source,
            )
        )
        self.assertIn("format_sensor_value", cpp_num)
        self.assertIn("(target_num)->state", cpp_num)
        self.assertIn("std::isfinite(static_cast<float>((target_num)->state))", cpp_num)
        self.assertIn("set_color_float_source(", cpp_num)

        # Static value with case transform resolves at codegen time.
        cfg_val_case = binding.TEXT_BINDING_SCHEMA({"value": "Abc Äö", "case": "upper"})
        _, cpp_val, _ = test_helpers.run_to_code(
            binding.apply_text_binding(
                cfg_val_case, mock_target.set_text, mock_target.set_text_fn
            )
        )
        self.assertIn(f"txt->set_text({cg.safe_exp('ABC Äö')})", cpp_val)

        # Invalid combinations
        for bad in (
            {"text_entity": str(txt_id), "format": "%.1f"},
            {"number": str(num_id), "format": "%d"},
            {"time": str(clk_id), "sensor": str(num_id)},
            {"value": "hi", "case": "title"},
        ):
            with self.assertRaises(cv.Invalid):
                binding.TEXT_BINDING_SCHEMA(bad)

    def test_float_binding_time_number_and_wave(self):
        clk_id = test_helpers.register_var("clk1", time.RealTimeClock)
        num_id = test_helpers.register_var("num1", number.Number)

        # Time part binding (all 8 parts validate)
        for part in (
            "second",
            "minute",
            "hour",
            "hour_12",
            "day_of_month",
            "day_of_week",
            "month",
            "day_progress",
        ):
            cfg_t = binding.FLOAT_BINDING_SCHEMA(
                {"time": {"id": str(clk_id), "part": part, "smooth": True}}
            )
            _, cpp_t, _ = test_helpers.run_to_code(
                binding.apply_float_binding(cfg_t, "bar->value_binding()")
            )
            self.assertIn(f"TimePart::{part.upper()}", cpp_t)
            self.assertIn("read_time_part(clk1", cpp_t)
            self.assertIn("true", cpp_t)

        # Number binding
        test_helpers.reset_core()
        num_id = test_helpers.register_var("num1", number.Number)
        cfg_n = binding.FLOAT_BINDING_SCHEMA({"number": str(num_id)})
        _, cpp_n, _ = test_helpers.run_to_code(
            binding.apply_float_binding(cfg_n, "bar->value_binding()")
        )
        self.assertIn("(num1)->has_state()", cpp_n)

        # Wave binding (all 5 types + curve)
        for wtype in ("sine", "cosine", "triangle", "ramp", "square"):
            test_helpers.reset_core()
            cfg_w = binding.FLOAT_BINDING_SCHEMA(
                {
                    "wave": {
                        "type": wtype,
                        "min": 10,
                        "max": 90,
                        "period": "4s",
                        "phase": 0.25,
                        "duty_cycle": 0.3,
                        "reset_on_show": True,
                    },
                    "curve": [[0, 0], [100, 1]],
                }
            )
            _, cpp_w, global_w = test_helpers.run_to_code(
                binding.apply_float_binding(cfg_w, "bar->value_binding()")
            )
            self.assertIn(f"WaveType::{wtype.upper()}", cpp_w)
            self.assertIn(".period_ms = 4000", cpp_w)
            self.assertIn(".reset_on_show = true", cpp_w)
            self.assertIn("set_curve(", cpp_w)
            self.assertIn("CurvePoint", global_w)

        # Flat chart elements (bar / gauge / graph) accept wave, time, number.
        test_helpers.reset_core()
        clk_id = test_helpers.register_var("clk1", time.RealTimeClock)
        bar_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "bar",
                "id": "b_time",
                "max": 60,
                "time": {"id": str(clk_id), "part": "second", "smooth": True},
            }
        )
        comp = cg.MockObj("comp", "->")
        _, bar_cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                bar_cfg, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("read_time_part(clk1", bar_cpp)

        for bad in (
            {"time": {"id": str(clk_id), "part": "year"}},
            {"wave": {"type": "noise"}},
            {"wave": {"period": "0ms"}},
            {"wave": {"period": "60d"}},
            {"wave": {"duty_cycle": 1.5}},
            {"wave": {"min": float("nan")}},
            {"value": 1.0, "wave": {"type": "sine"}},
        ):
            with self.assertRaises(cv.Invalid):
                binding.FLOAT_BINDING_SCHEMA(bad)

    def test_condition_has_state_number_and_text_entity(self):
        bs_id = test_helpers.register_var("door_bs", binary_sensor.BinarySensor)
        s_id = test_helpers.register_var("az_s", sensor.Sensor)
        n_id = test_helpers.register_var("lvl_n", number.Number)
        ts_id = test_helpers.register_var("wx_ts", text_sensor.TextSensor)
        te_id = test_helpers.register_var("msg_te", text.Text)

        # binary_sensor with has_state: true does NOT require state == true
        c_bs = binding.CONDITION_SCHEMA({"binary_sensor": str(bs_id), "has_state": True})
        expr_bs, _, _ = test_helpers.run_to_code(binding.bool_condition_expr(c_bs))
        self.assertEqual(expr_bs, "((door_bs)->has_state())")

        c_bs_false = binding.CONDITION_SCHEMA(
            {"binary_sensor": str(bs_id), "has_state": False}
        )
        expr_bs_f, _, _ = test_helpers.run_to_code(binding.bool_condition_expr(c_bs_false))
        self.assertEqual(expr_bs_f, "(!(door_bs)->has_state())")

        # sensor has_state: true checks has_state() && isfinite()
        c_s = binding.CONDITION_SCHEMA({"sensor": str(s_id), "has_state": True})
        expr_s, _, _ = test_helpers.run_to_code(binding.bool_condition_expr(c_s))
        self.assertIn("(az_s)->has_state()", expr_s)
        self.assertIn("std::isfinite((az_s)->state)", expr_s)

        c_s_f = binding.CONDITION_SCHEMA({"sensor": str(s_id), "has_state": False})
        expr_s_f, _, _ = test_helpers.run_to_code(binding.bool_condition_expr(c_s_f))
        self.assertIn("!(", expr_s_f)
        self.assertIn("std::isfinite((az_s)->state)", expr_s_f)

        # number and text_entity conditions
        c_num = binding.CONDITION_SCHEMA({"number": str(n_id), "above": 0.5, "below": 2.0})
        expr_num, _, _ = test_helpers.run_to_code(binding.bool_condition_expr(c_num))
        self.assertIn("(lvl_n)->state > 0.5f", expr_num)
        self.assertIn("(lvl_n)->state < 2.0f", expr_num)

        c_te = binding.CONDITION_SCHEMA({"text_entity": str(te_id), "non_empty": True})
        expr_te, _, _ = test_helpers.run_to_code(binding.bool_condition_expr(c_te))
        self.assertIn("(msg_te)->has_state()", expr_te)
        self.assertIn("!(msg_te)->state.empty()", expr_te)

        c_ts_has = binding.CONDITION_SCHEMA({"text_sensor": str(ts_id), "has_state": True})
        expr_ts_has, _, _ = test_helpers.run_to_code(binding.bool_condition_expr(c_ts_has))
        self.assertEqual(expr_ts_has, "((wx_ts)->has_state())")

        # Contradictory has_state: false with value predicates rejected
        for bad in (
            {"binary_sensor": str(bs_id), "has_state": False, "state": True},
            {"sensor": str(s_id), "has_state": False, "above": 0},
            {"number": str(n_id), "has_state": False, "below": 5},
            {"text_sensor": str(ts_id), "has_state": False, "non_empty": True},
            {"text_entity": str(te_id), "has_state": False, "state": "ok"},
            {"number": str(n_id)},
            {"text_entity": str(te_id)},
        ):
            with self.assertRaises(cv.Invalid):
                binding.CONDITION_SCHEMA(bad)
