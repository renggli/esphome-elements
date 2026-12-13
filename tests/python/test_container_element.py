import unittest

import esphome.codegen as cg
import esphome.config_validation as cv

import test_helpers
from elements import container_element, element_registry


def _custom_child(cid):
    return {"type": "custom", "id": cid}


class ContainerElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_overlay_schema_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "overlay",
                "id": "ov1",
                "active_mode": "any",
                "complete_mode": "never",
                "elements": [_custom_child("c1"), _custom_child("c2")],
            }
        )
        comp = cg.MockObj("comp", "->")
        _, main_cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("ov1->add_element(c1)", main_cpp)
        self.assertIn("ov1->add_element(c2)", main_cpp)
        self.assertNotIn("OverlayItem", main_cpp)
        self.assertIn("ActiveMode::ANY", main_cpp)
        self.assertIn("CompleteMode::NEVER", main_cpp)

    def test_overlay_blending_validation_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "overlay",
                "id": "ov_blend",
                "elements": [
                    _custom_child("bg"),
                    {
                        "type": "custom",
                        "id": "fg",
                        "blend_mode": "add",
                        "alpha": 0.5,
                    },
                ],
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("ov_blend->add_element(bg);", cpp)
        self.assertIn("OverlayItem{", cpp)
        self.assertIn("BlendMode::ADD", cpp)
        self.assertIn(".alpha = 0.5f", cpp)

        for bad in (
            {"type": "overlay", "id": "b1", "elements": [{"type": "custom", "id": "x", "blend_mode": "xor"}]},
            {"type": "overlay", "id": "b2", "elements": [{"type": "custom", "id": "x", "alpha": 1.5}]},
            {"type": "overlay", "id": "b3", "elements": [{"type": "custom", "id": "x", "alpha": -0.1}]},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad)

    def test_flex_child_validation_and_defaults(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "flex",
                "id": "fl1",
                "direction": "column",
                "gap": 2,
                "justify_content": "space_between",
                "collapse_inactive": False,
                "elements": [
                    {"type": "custom", "id": "a"},
                    {"type": "custom", "id": "b", "flex": 2.5},
                    {"type": "custom", "id": "c", "flex_basis": 10, "flex_shrink": 0.0},
                    {"type": "custom", "id": "d", "flex_basis": 8, "flex_grow": 1.5},
                ],
            }
        )
        children = cfg["elements"]
        self.assertEqual((children[0]["flex_grow"], children[0]["flex_shrink"], children[0]["flex_basis"]), (1.0, 1.0, 0))
        self.assertEqual(children[1]["flex_grow"], 2.5)
        self.assertEqual((children[2]["flex_grow"], children[2]["flex_shrink"], children[2]["flex_basis"]), (0.0, 0.0, 10))
        self.assertEqual((children[3]["flex_grow"], children[3]["flex_basis"]), (1.5, 8))

        for bad_flex_grow in (
            {"flex": 1, "flex_grow": 2},
            {"flex_grow": float("inf")},
            {"flex_grow": float("nan")},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {
                        "type": "flex",
                        "id": "bad",
                        "elements": [{"type": "custom", "id": "x", **bad_flex_grow}],
                    }
                )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "flex", "id": "bad2", "gap": -1, "elements": [_custom_child("x")]}
            )

    def test_horizontal_and_vertical_shorthands_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        h_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "horizontal", "id": "h1", "elements": [_custom_child("hc1")]}
        )
        _, h_cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(h_cfg, comp, parent))
        self.assertIn("FlexDirection::ROW", h_cpp)
        self.assertIn("FlexItem{", h_cpp)

        test_helpers.reset_core()
        v_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "vertical", "id": "v1", "collapse_inactive": False, "elements": [_custom_child("vc1")]}
        )
        _, v_cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(v_cfg, comp, parent))
        self.assertIn("FlexDirection::COLUMN", v_cpp)
        self.assertIn("set_collapse_inactive(false)", v_cpp)

    def test_overlay_placement_schema_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "overlay",
                "id": "ov_place",
                "elements": [
                    _custom_child("base"),
                    {
                        "type": "rectangle",
                        "id": "pip",
                        "width": 3,
                        "height": 3,
                        "anchor": "TOP_RIGHT",
                        "offset": {"x": -1, "y": 1},
                    },
                    {
                        "type": "rectangle",
                        "id": "strip",
                        "height": 2,
                        "anchor": "BOTTOM_CENTER",
                    },
                ],
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn(".width = 3", cpp)
        self.assertIn(".height = 3", cpp)
        self.assertIn("Align::TOP_RIGHT", cpp)
        self.assertIn(".has_placement = true", cpp)
        self.assertIn("Align::BOTTOM_CENTER", cpp)

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "overlay",
                    "id": "ov_bad",
                    "elements": [{"type": "custom", "id": "x", "width": 0}],
                }
            )

    def test_overlay_preserves_anchor_and_align_for_self_anchored_children(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "overlay",
                "id": "ov_text",
                "elements": [
                    {
                        "type": "text",
                        "id": "t_top",
                        "font": "stroke",
                        "text": "TOP",
                        "anchor": {"fraction": {"x": 0.5, "y": 0.0}},
                        "align": "BASELINE_CENTER",
                    },
                    {
                        "type": "text",
                        "id": "t_boxed",
                        "font": "stroke",
                        "text": "BOX",
                        "width": 12,
                        "height": 8,
                        "anchor": "TOP_RIGHT",
                    },
                    {
                        "type": "rectangle",
                        "id": "r_placed",
                        "anchor": "CENTER",
                    },
                ],
            }
        )
        items = cfg["elements"]
        self.assertFalse(items[0]["has_placement"])
        self.assertEqual(items[0]["element"]["anchor"]["fraction"]["y"], 0.0)
        self.assertEqual(str(items[0]["element"]["align"]), "BASELINE_CENTER")
        self.assertTrue(items[1]["has_placement"])
        self.assertEqual(items[1]["width"], 12)
        self.assertTrue(items[2]["has_placement"])

        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("t_top->set_align(elements::Align::BASELINE_CENTER)", cpp)
        self.assertIn("ov_text->add_element(t_top)", cpp)
        self.assertNotIn("OverlayItem{t_top", cpp)

    def test_overlay_cardinal_anchor_presets_default_to_centered_align(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "overlay",
                "id": "ov_cardinal",
                "elements": [
                    {"type": "rectangle", "id": "c_top", "width": 4, "height": 2, "anchor": "TOP"},
                    {"type": "rectangle", "id": "c_bot", "width": 4, "height": 2, "anchor": "BOTTOM"},
                    {"type": "rectangle", "id": "c_left", "width": 2, "height": 4, "anchor": "LEFT"},
                    {"type": "rectangle", "id": "c_right", "width": 2, "height": 4, "anchor": "RIGHT"},
                ],
            }
        )
        items = cfg["elements"]
        self.assertEqual(str(items[0]["align"]), "TOP_CENTER")
        self.assertEqual(str(items[1]["align"]), "BOTTOM_CENTER")
        self.assertEqual(str(items[2]["align"]), "CENTER_LEFT")
        self.assertEqual(str(items[3]["align"]), "CENTER_RIGHT")

        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("Align::TOP_CENTER", cpp)
        self.assertIn("Align::BOTTOM_CENTER", cpp)
        self.assertIn("Align::CENTER_LEFT", cpp)
        self.assertIn("Align::CENTER_RIGHT", cpp)

    def test_overlay_dynamic_alpha_binding_schema_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "overlay",
                "id": "ov_dyn",
                "elements": [
                    _custom_child("bg"),
                    {
                        "type": "custom",
                        "id": "fg",
                        "blend_mode": "screen",
                        "alpha": {
                            "wave": {
                                "type": "ramp",
                                "min": 0.0,
                                "max": 1.0,
                                "period": "10s",
                                "reset_on_show": True,
                            },
                            "curve": [[0.0, 0.0], [0.5, 1.0], [1.0, 0.0]],
                        },
                    },
                ],
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, global_cpp = test_helpers.run_to_code(
            element_registry.typed_element_to_code(
                cfg, comp, cg.RawExpression("nullptr")
            )
        )
        self.assertIn("BlendMode::SCREEN", cpp)
        self.assertIn("ov_dyn->alpha_binding(1)->set_wave(", cpp)
        self.assertIn("WaveType::RAMP", cpp)
        self.assertIn("ov_dyn->alpha_binding(1)->set_curve(", cpp)
        self.assertIn("CurvePoint", global_cpp)
