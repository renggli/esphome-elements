import unittest

import esphome.codegen as cg
import esphome.config_validation as cv

import test_helpers
from elements import element_registry


def _custom_child(cid="child"):
    return {"type": "custom", "id": cid}


class DelegateElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_timeout_validation_and_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "timeout", "id": "to1", "duration": "2s", "element": _custom_child("c1")}
        )
        _, cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(cfg, comp, parent))
        self.assertIn("to1->set_duration(2000)", cpp)
        self.assertIn("to1->set_element(c1)", cpp)

        test_helpers.reset_core()
        cfg2 = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "timeout",
                "id": "to2",
                "min_duration": "1s",
                "max_duration": "5s",
                "element": _custom_child("c2"),
            }
        )
        _, cpp2, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(cfg2, comp, parent))
        self.assertIn("to2->set_min_duration(1000)", cpp2)
        self.assertIn("to2->set_max_duration(5000)", cpp2)

        for bad in (
            {"type": "timeout", "id": "b1", "element": _custom_child()},
            {"type": "timeout", "id": "b2", "duration": "1s", "min_duration": "1s", "element": _custom_child()},
            {"type": "timeout", "id": "b3", "min_duration": "5s", "max_duration": "2s", "element": _custom_child()},
            {"type": "timeout", "id": "b4", "duration": "0ms", "element": _custom_child()},
            {"type": "timeout", "id": "b5", "min_duration": "0ms", "element": _custom_child()},
            {"type": "timeout", "id": "b6", "max_duration": "0ms", "element": _custom_child()},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad)

    def test_repeat_validation_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "repeat", "id": "rep1", "count": 4, "element": _custom_child("c1")}
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("rep1->set_count(4)", cpp)

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "repeat", "id": "rep2", "count": 0, "element": _custom_child()}
            )

    def test_padding_precedence_and_to_code(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "padding",
                "id": "pad1",
                "all": 1,
                "horizontal": 4,
                "top": 6,
                "element": _custom_child("c1"),
            }
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn(".top = 6", cpp)
        self.assertIn(".right = 4", cpp)
        self.assertIn(".bottom = 1", cpp)
        self.assertIn(".left = 4", cpp)

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "padding", "id": "pad_empty", "element": _custom_child()}
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "padding", "id": "pad_neg", "all": -1, "element": _custom_child()}
            )
