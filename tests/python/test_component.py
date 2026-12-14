import unittest

import esphome.automation as automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import (
    display,
    font as esphome_font,
    light,
    number,
    sensor,
    text,
    text_sensor,
)
from esphome.core import CORE, ID, Lambda
import esphome.final_validate as fv

import test_helpers
import elements
from elements import component, font as elements_font


class ComponentTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_package_metadata_and_schema(self):
        self.assertEqual(elements.AUTO_LOAD, ["display", "image", "time"])
        self.assertTrue(elements.MULTI_CONF)

        disp_id = test_helpers.register_var("disp1", display.Display)
        cfg = elements.CONFIG_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "element": {"type": "custom", "id": "root_el"},
            }
        )
        self.assertIn("id", cfg)
        self.assertTrue(cfg["enabled"])

        with self.assertRaises(cv.Invalid):
            elements.CONFIG_SCHEMA({})

    def test_element_component_to_code(self):
        disp_id = test_helpers.register_var("disp1", display.Display)
        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "element": {"type": "custom", "id": "root_el"},
            }
        )
        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, _ = test_helpers.run_to_code(elements.to_code(cfg))
        self.assertIn("set_display(disp1)", main_cpp)
        self.assertIn("set_root(root_el)", main_cpp)
        self.assertNotIn("set_enabled(", main_cpp)

    def test_disabled_component_and_actions_to_code(self):
        disp_id = test_helpers.register_var("disp1", display.Display)
        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "el_comp",
                "display": str(disp_id),
                "enabled": False,
                "element": {"type": "custom", "id": "root_el"},
            }
        )
        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, _ = test_helpers.run_to_code(elements.to_code(cfg))
        self.assertIn("set_enabled(false)", main_cpp)

        test_helpers.reset_core()
        comp_id = test_helpers.register_var("el_comp", component.ElementComponent)

        enable_simple = component.ELEMENT_COMPONENT_ACTION_SCHEMA(str(comp_id))
        self.assertEqual(str(enable_simple["id"]), "el_comp")
        _, enable_cpp, _ = test_helpers.run_to_code(
            component.elements_enable_to_code(
                enable_simple,
                ID("act_en", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("new(act_en) Action<>(el_comp)", enable_cpp)

        disable_dict = component.ELEMENT_COMPONENT_ACTION_SCHEMA({"id": str(comp_id)})
        _, disable_cpp, _ = test_helpers.run_to_code(
            component.elements_disable_to_code(
                disable_dict,
                ID("act_dis", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("new(act_dis) Action<>(el_comp)", disable_cpp)

        enable_override = component.ELEMENT_COMPONENT_ACTION_SCHEMA(
            {"id": str(comp_id), "transition": "iris_out"}
        )
        _, enable_ov_cpp, _ = test_helpers.run_to_code(
            component.elements_enable_to_code(
                enable_override,
                ID("act_en_ov", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("act_en_ov->set_transition(", enable_ov_cpp)
        self.assertIn("TransitionType::IRIS_OUT", enable_ov_cpp)

        test_helpers.reset_core()
        trans_cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "trans_comp",
                "enable_transition": "iris_out",
                "transition_duration": "400ms",
                "transition_easing": "ease_in_out",
                "element": {"type": "custom", "id": "trans_root"},
            }
        )
        CORE.component_ids.add(str(trans_cfg["id"]))
        _, trans_cpp, _ = test_helpers.run_to_code(
            component.element_component_to_code(trans_cfg)
        )
        self.assertIn(
            "trans_comp->set_enable_transition(elements::TransitionType::IRIS_OUT)",
            trans_cpp,
        )
        self.assertIn("trans_comp->set_transition_duration(400)", trans_cpp)
        self.assertIn(
            "trans_comp->set_transition_easing(elements::TransitionEasing::EASE_IN_OUT)",
            trans_cpp,
        )
        self.assertNotIn("set_disable_transition", trans_cpp)

        test_helpers.reset_core()
        explicit_disable_cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "trans_comp2",
                "enable_transition": "slide_left",
                "disable_transition": "fade",
                "element": {"type": "custom", "id": "trans_root2"},
            }
        )
        CORE.component_ids.add(str(explicit_disable_cfg["id"]))
        _, explicit_cpp, _ = test_helpers.run_to_code(
            component.element_component_to_code(explicit_disable_cfg)
        )
        self.assertIn(
            "trans_comp2->set_disable_transition(elements::TransitionType::FADE)",
            explicit_cpp,
        )

        with self.assertRaises(cv.Invalid):
            component.ELEMENT_COMPONENT_SCHEMA(
                {
                    "id": "bad_comp",
                    "enabled": "maybe",
                    "element": {"type": "custom", "id": "root_el"},
                }
            )

    def test_direct_light_output_and_final_validate(self):
        test_helpers.reset_core()
        light_id = test_helpers.register_var("led_grid", light.AddressableLightState)
        disp_id = test_helpers.register_var("led_display", display.Display)
        sens_id = test_helpers.register_var("illuminance", sensor.Sensor)

        # Mutually exclusive display: and light:
        with self.assertRaises(cv.Invalid):
            component.ELEMENT_COMPONENT_SCHEMA(
                {
                    "id": "both_comp",
                    "display": str(disp_id),
                    "light": {
                        "id": str(light_id),
                        "width": 32,
                        "height": 32,
                    },
                    "element": {"type": "custom", "id": "root_el"},
                }
            )

        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "light_comp",
                "light": {
                    "id": str(light_id),
                    "width": 32,
                    "height": 16,
                    "update_interval": "25ms",
                    "pixel_mapper": Lambda("return y * 32 + x;"),
                    "dither": "temporal",
                    "color_balance": ["100%", "90%", "80%"],
                    "gamma": 2.4,
                    "brightness": {
                        "sensor": str(sens_id),
                        "curve": [[0, 0.08], [600, 0.65]],
                        "smoothing": {"mode": "exponential", "duration": "1500ms"},
                    },
                },
                "element": {"type": "custom", "id": "light_root"},
            }
        )
        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, global_cpp = test_helpers.run_to_code(
            component.element_component_to_code(cfg)
        )
        self.assertIn("light_comp->set_light(led_grid)", main_cpp)
        self.assertIn("light_comp->set_light_dimensions(32, 16)", main_cpp)
        self.assertIn("light_comp->set_update_interval(25)", main_cpp)
        self.assertIn("light_comp->set_pixel_mapper(", main_cpp)
        self.assertIn("light_comp->set_dither_mode(elements::DitherMode::TEMPORAL)", main_cpp)
        self.assertIn("light_comp->set_color_balance(1.0f, 0.9f, 0.8f)", main_cpp)

        spatial_cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "spatial_comp",
                "light": {
                    "id": str(light_id),
                    "width": 32,
                    "height": 32,
                    "dither": "spatial",
                },
                "element": {"type": "custom", "id": "spatial_root"},
            }
        )
        CORE.component_ids.add(str(spatial_cfg["id"]))
        _, spatial_cpp, _ = test_helpers.run_to_code(
            component.element_component_to_code(spatial_cfg)
        )
        self.assertIn("spatial_comp->set_dither_mode(elements::DitherMode::SPATIAL)", spatial_cpp)

        default_cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "default_comp",
                "light": {
                    "id": str(light_id),
                    "width": 32,
                    "height": 32,
                },
                "element": {"type": "custom", "id": "default_root"},
            }
        )
        self.assertEqual(default_cfg["light"]["dither"], "NONE")
        self.assertAlmostEqual(default_cfg["light"]["gamma"], 2.8)
        CORE.component_ids.add(str(default_cfg["id"]))
        _, default_cpp, default_global = test_helpers.run_to_code(
            component.element_component_to_code(default_cfg)
        )
        self.assertIn(
            "default_comp->set_dither_mode(elements::DitherMode::NONE)",
            default_cpp,
        )
        self.assertNotIn("srgb_2_2", default_cpp)
        self.assertIn("default_comp->set_linear_lut(&elements_linear_lut_", default_cpp)
        self.assertIn("static const elements::LinearLut elements_linear_lut_", default_global)

        self.assertIn("light_comp->set_linear_lut(&elements_linear_lut_1)", main_cpp)
        self.assertIn("light_comp->brightness_binding()->set_fn(", main_cpp)
        self.assertIn("light_comp->brightness_binding()->set_curve(", main_cpp)
        self.assertIn("light_comp->brightness_binding()->set_smoothing(", main_cpp)
        self.assertIn("static const elements::LinearLut elements_linear_lut_1", global_cpp)

        # FINAL_VALIDATE_SCHEMA rejects forbidden light settings.
        good_light = {
            "id": light_id,
            "gamma_correct": 1.0,
            "default_transition_length": cv.positive_time_period_milliseconds("0s"),
        }
        good_fconf = {"light": [good_light]}
        token = fv.full_config.set(good_fconf)
        try:
            elements.FINAL_VALIDATE_SCHEMA([cfg])
        finally:
            fv.full_config.reset(token)

        for bad_override, msg_fragment in [
            ({"power_estimation": {"max_current_ma": 1000}}, "power_estimation"),
            ({"color_correct": [0.5, 0.5, 0.5]}, "color_correct"),
            ({"gamma_correct": 2.8}, "gamma_correct: 1.0"),
            (
                {"default_transition_length": cv.positive_time_period_milliseconds("1s")},
                "default_transition_length: 0s",
            ),
        ]:
            bad_fconf = {"light": [{**good_light, **bad_override}]}
            tok = fv.full_config.set(bad_fconf)
            try:
                with self.assertRaises(cv.FinalExternalInvalid) as ctx:
                    elements.FINAL_VALIDATE_SCHEMA([cfg])
                self.assertIn(msg_fragment, str(ctx.exception))
            finally:
                fv.full_config.reset(tok)

        # Display mode warns/rejects gamma_correct != 2.2 on backing addressable_light.
        disp_entry = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "disp_comp",
                "display": str(disp_id),
                "element": {"type": "custom", "id": "disp_root"},
            }
        )
        disp_fconf = {
            "display": [
                {
                    "id": disp_id,
                    "platform": "addressable_light",
                    "addressable_light_id": light_id,
                }
            ],
            "light": [{"id": light_id, "gamma_correct": 2.8}],
        }
        tok = fv.full_config.set(disp_fconf)
        try:
            with self.assertRaises(cv.FinalExternalInvalid):
                elements.FINAL_VALIDATE_SCHEMA([disp_entry])
        finally:
            fv.full_config.reset(tok)

    def test_final_validate_rejects_wrong_id_types_for_font_and_color_map_source(self):
        font_id = test_helpers.register_var("ui_font", esphome_font.Font)
        sdf_id = test_helpers.register_var("sdf1", elements_font.SdfFont)
        sens_id = test_helpers.register_var("temp_sens", sensor.Sensor)
        ts_id = test_helpers.register_var("mode_ts", text_sensor.TextSensor)
        disp_id = test_helpers.register_var("main_disp", display.Display)

        base_fconf = {
            "display": [{"id": disp_id}],
            "font": [{"id": font_id}],
            "sensor": [{"id": sens_id}],
            "text_sensor": [{"id": ts_id}],
            "elements": [{"id": "other_comp", "sdf_fonts": [{"id": sdf_id}]}],
        }

        def _make_cfg(font_ref="stroke", source_ref=None):
            bar_fill = {"color_map": "cm1"}
            if source_ref is not None:
                bar_fill["source"] = str(source_ref)
            return component.ELEMENT_COMPONENT_SCHEMA(
                {
                    "id": "el_comp",
                    "display": str(disp_id),
                    "color_maps": [
                        {
                            "id": "cm1",
                            "stops": [{"value": 0, "color": "#0000ff"}],
                        }
                    ],
                    "element": {
                        "type": "overlay",
                        "elements": [
                            {
                                "type": "text",
                                "id": "txt1",
                                "font": font_ref,
                                "text": "Hi",
                            },
                            {
                                "type": "bar",
                                "id": "bar1",
                                "value": 0.5,
                                "fill": bar_fill,
                            },
                        ],
                    },
                }
            )

        # Valid combinations: font::Font, elements::SdfFont, "stroke"; sensor::Sensor, text_sensor::TextSensor
        for valid_font, valid_src in (
            (str(font_id), str(sens_id)),
            (str(sdf_id), str(ts_id)),
            ("stroke", str(sens_id)),
        ):
            cfg_ok = _make_cfg(font_ref=valid_font, source_ref=valid_src)
            tok = fv.full_config.set(base_fconf)
            try:
                elements.FINAL_VALIDATE_SCHEMA([cfg_ok])
            finally:
                fv.full_config.reset(tok)

        # Sensor ID passed to text.font must be rejected.
        cfg_bad_font = _make_cfg(font_ref=str(sens_id), source_ref=str(sens_id))
        tok = fv.full_config.set(base_fconf)
        try:
            with self.assertRaises(cv.Invalid):
                elements.FINAL_VALIDATE_SCHEMA([cfg_bad_font])
        finally:
            fv.full_config.reset(tok)

        # Display ID passed to color_map.source must be rejected.
        cfg_bad_source = _make_cfg(font_ref=str(font_id), source_ref=str(disp_id))
        tok = fv.full_config.set(base_fconf)
        try:
            with self.assertRaises(cv.Invalid):
                elements.FINAL_VALIDATE_SCHEMA([cfg_bad_source])
        finally:
            fv.full_config.reset(tok)

        # MULTI_CONF single-dict dispatch must preserve the true element index
        # and resolve cross-instance resources declared in earlier instances.
        cfg_second_ok = _make_cfg(font_ref=str(sdf_id), source_ref=str(ts_id))
        fconf_multi = {
            **base_fconf,
            "elements": [*base_fconf["elements"], cfg_second_ok],
        }
        tok = fv.full_config.set(fconf_multi)
        try:
            elements.FINAL_VALIDATE_SCHEMA(cfg_second_ok)
        finally:
            fv.full_config.reset(tok)

        cfg_second_bad = _make_cfg(font_ref=str(sens_id), source_ref=str(sens_id))
        fconf_multi_bad = {
            **base_fconf,
            "elements": [*base_fconf["elements"], cfg_second_bad],
        }
        tok = fv.full_config.set(fconf_multi_bad)
        try:
            with self.assertRaises(cv.FinalExternalInvalid) as ctx_err:
                elements.FINAL_VALIDATE_SCHEMA(cfg_second_bad)
            self.assertEqual(ctx_err.exception.path[2], 1)
        finally:
            fv.full_config.reset(tok)

        # number::Number and text::Text are accepted for color_map.source.
        num_id = test_helpers.register_var("n_src", number.Number)
        txt_id = test_helpers.register_var("t_src", text.Text)
        fconf_nt = {
            **base_fconf,
            "number": [{"id": num_id}],
            "text": [{"id": txt_id}],
        }
        for valid_src in (str(num_id), str(txt_id)):
            cfg_nt = _make_cfg(font_ref=str(font_id), source_ref=valid_src)
            tok = fv.full_config.set(fconf_nt)
            try:
                elements.FINAL_VALIDATE_SCHEMA([cfg_nt])
            finally:
                fv.full_config.reset(tok)

    def test_brightness_scale_pixel_map_and_conditions(self):
        light_id = test_helpers.register_var("led_grid", light.AddressableLightState)
        num_id = test_helpers.register_var("bright_num", number.Number)

        # Multi-panel tiled 32x32 pixel_map + brightness_scale bound to number
        cfg = component.ELEMENT_COMPONENT_SCHEMA(
            {
                "id": "pm_comp",
                "light": {
                    "id": str(light_id),
                    "width": 32,
                    "height": 32,
                    "brightness": 1.0,
                    "brightness_scale": {"number": str(num_id)},
                    "pixel_map": {
                        "order": "column_serpentine",
                        "panels": [
                            {"x": 0, "y": 16, "width": 16, "height": 16, "origin": "top_left"},
                            {"x": 0, "y": 0, "width": 16, "height": 16, "origin": "bottom_right"},
                            {"x": 16, "y": 16, "width": 16, "height": 16, "origin": "top_left"},
                            {"x": 16, "y": 0, "width": 16, "height": 16, "origin": "bottom_right"},
                        ],
                    },
                },
                "element": {"type": "custom", "id": "pm_root"},
            }
        )
        lut = component.build_pixel_map_lut(32, 32, cfg["light"]["pixel_map"])
        self.assertEqual(len(lut), 1024)
        self.assertEqual(lut[0 * 32 + 0], 496)
        self.assertEqual(lut[0 * 32 + 31], 783)
        self.assertEqual(lut[16 * 32 + 0], 0)
        self.assertEqual(lut[31 * 32 + 0], 15)
        self.assertEqual(lut[31 * 32 + 31], 752)

        CORE.component_ids.add(str(cfg["id"]))
        _, main_cpp, global_cpp = test_helpers.run_to_code(
            component.element_component_to_code(cfg)
        )
        self.assertIn("set_pixel_map_lut(", main_cpp)
        self.assertIn("brightness_scale_binding()", main_cpp)
        self.assertIn("(bright_num)->has_state()", main_cpp)
        self.assertIn("static const uint16_t __elements_pixel_map_", global_cpp)

        # Single-panel shorthand orders & origins
        lut_rs = component.build_pixel_map_lut(
            3, 2, component.PIXEL_MAP_SCHEMA({"order": "row_serpentine", "origin": "top_left"})
        )
        self.assertEqual(lut_rs, [0, 1, 2, 5, 4, 3])
        lut_rp_br = component.build_pixel_map_lut(
            2, 2, component.PIXEL_MAP_SCHEMA({"order": "row_progressive", "origin": "bottom_right"})
        )
        self.assertEqual(lut_rp_br, [3, 2, 1, 0])
        lut_cp_tr = component.build_pixel_map_lut(
            2, 2, component.PIXEL_MAP_SCHEMA({"order": "column_progressive", "origin": "top_right"})
        )
        self.assertEqual(lut_cp_tr, [2, 0, 3, 1])

        # Unmapped pixels get 0xFFFF sentinel and explicit offset works
        lut_partial = component.build_pixel_map_lut(
            4,
            2,
            component.PIXEL_MAP_SCHEMA(
                {"panels": [{"x": 0, "y": 0, "width": 2, "height": 2, "offset": 10}]}
            ),
        )
        self.assertEqual(lut_partial, [10, 11, 0xFFFF, 0xFFFF, 12, 13, 0xFFFF, 0xFFFF])

        # Invalid pixel_map configs rejected
        for bad_light in (
            {
                "id": str(light_id),
                "width": 4,
                "height": 4,
                "pixel_mapper": Lambda("return 0;"),
                "pixel_map": {"order": "row_serpentine"},
            },
            {
                "id": str(light_id),
                "width": 4,
                "height": 4,
                "pixel_map": {"panels": [{"x": 3, "y": 0, "width": 2, "height": 2}]},
            },
            {
                "id": str(light_id),
                "width": 4,
                "height": 4,
                "pixel_map": {
                    "panels": [
                        {"x": 0, "y": 0, "width": 2, "height": 2},
                        {"x": 1, "y": 1, "width": 2, "height": 2},
                    ]
                },
            },
            {
                "id": str(light_id),
                "width": 2,
                "height": 2,
                "pixel_map": {"panels": [{"x": 0, "y": 0, "width": 2, "height": 2, "offset": 65532}]},
            },
        ):
            with self.assertRaises(cv.Invalid):
                component.LIGHT_OUTPUT_SCHEMA(bad_light)

        # Action elements.set_brightness_scale & conditions elements.is_enabled / elements.power_state
        test_helpers.reset_core()
        comp_id = test_helpers.register_var("el_comp", component.ElementComponent)

        scale_cfg = component.ELEMENT_SET_BRIGHTNESS_SCALE_ACTION_SCHEMA(
            {"id": str(comp_id), "scale": "75%"}
        )
        _, scale_cpp, _ = test_helpers.run_to_code(
            component.elements_set_brightness_scale_to_code(
                scale_cfg,
                ID("act_bs", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("act_bs->set_scale(", scale_cpp)
        self.assertIn("return 0.75f;", scale_cpp)

        en_cond_cfg = component.ELEMENT_IS_ENABLED_CONDITION_SCHEMA(str(comp_id))
        _, en_cond_cpp, _ = test_helpers.run_to_code(
            component.elements_is_enabled_to_code(
                en_cond_cfg,
                ID("cond_en", is_declaration=True, type=automation.Condition),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("new(cond_en) Condition<>(el_comp)", en_cond_cpp)

        ps_cond_cfg = component.ELEMENT_POWER_STATE_CONDITION_SCHEMA(
            {"id": str(comp_id), "state": "disabled"}
        )
        _, ps_cond_cpp, _ = test_helpers.run_to_code(
            component.elements_power_state_to_code(
                ps_cond_cfg,
                ID("cond_ps", is_declaration=True, type=automation.Condition),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("cond_ps->set_state(elements::PowerState::DISABLED)", ps_cond_cpp)

        with self.assertRaises(cv.Invalid):
            component.ELEMENT_POWER_STATE_CONDITION_SCHEMA(
                {"id": str(comp_id), "state": "sleeping"}
            )
