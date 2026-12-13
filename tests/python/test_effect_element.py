import unittest

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.core import Lambda
import test_helpers

from elements import element_registry


class EffectAndTransformTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_effect_element_schema_validation_and_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "effect",
                "id": "fx_blink",
                "effect": "BLINK",
                "period": "1200ms",
                "duty_cycle": 0.3,
                "min_alpha": 0.1,
                "max_alpha": 0.9,
                "easing": "LINEAR",
                "duration": "350ms",
                "element": {"type": "rectangle", "id": "fx_child", "fill": "#ff0000"},
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("fx_blink->set_effect(elements::EffectType::BLINK)", cpp)
        self.assertIn("fx_blink->set_period(1200)", cpp)
        self.assertIn("fx_blink->set_duty_cycle(0.3f)", cpp)
        self.assertIn("fx_blink->set_min_alpha(0.1f)", cpp)
        self.assertIn("fx_blink->set_max_alpha(0.9f)", cpp)
        self.assertIn("fx_blink->set_easing(elements::TransitionEasing::LINEAR)", cpp)
        self.assertIn("fx_blink->set_duration(350)", cpp)
        self.assertIn("fx_blink->set_element(fx_child)", cpp)

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "effect",
                    "id": "bad_alpha",
                    "min_alpha": 0.8,
                    "max_alpha": 0.2,
                    "element": {"type": "rectangle", "id": "c1"},
                }
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "effect",
                    "id": "bad_duty",
                    "duty_cycle": 1.5,
                    "element": {"type": "rectangle", "id": "c2"},
                }
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "effect",
                    "id": "bad_period_0",
                    "period": "0ms",
                    "element": {"type": "rectangle", "id": "c2b"},
                }
            )
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "effect",
                    "id": "bad_dur_0",
                    "duration": "0ms",
                    "element": {"type": "rectangle", "id": "c2c"},
                }
            )

    def test_transform_element_schema_validation_and_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "transform",
                "id": "tx_rot",
                "pivot": {"fraction": {"x": 0.5, "y": 0.0}},
                "offset_x": 2.0,
                "offset_y": {"lambda": Lambda("return -1.5f;")},
                "scale": 0.75,
                "angle": {"lambda": Lambda("return 45.0f;")},
                "filter": "NEAREST",
                "element": {"type": "rectangle", "id": "tx_child", "fill": "#00ff00"},
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("tx_rot->set_pivot(", cpp)
        self.assertIn("tx_rot->offset_x()->set_static(2.0f)", cpp)
        self.assertIn("tx_rot->offset_y()->set_fn(", cpp)
        self.assertIn("tx_rot->set_scale(0.75f)", cpp)
        self.assertIn("tx_rot->angle()->set_fn(", cpp)
        self.assertIn("tx_rot->set_filter(elements::FilterMode::NEAREST)", cpp)
        self.assertIn("tx_rot->set_element(tx_child)", cpp)

        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "transform",
                    "id": "bad_scale_mix",
                    "scale": 1.0,
                    "scale_x": 0.5,
                    "element": {"type": "rectangle", "id": "c3"},
                }
            )

        # Dynamic scale: lambda must bind once via set_uniform_scale(true)
        # instead of twice on scale_x and scale_y.
        test_helpers.reset_core()
        dyn_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "transform",
                "id": "tx_dyn_scale",
                "scale": Lambda("return 1.5f;"),
                "element": {"type": "rectangle", "id": "tx_dyn_child"},
            }
        )
        _, dyn_cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(dyn_cfg, comp, parent)
        )
        self.assertIn("tx_dyn_scale->set_uniform_scale(true)", dyn_cpp)
        self.assertEqual(dyn_cpp.count("scale_x()->set_fn"), 1)
        self.assertNotIn("scale_y()->set_fn", dyn_cpp)
        self.assertNotIn("set_filter(", dyn_cpp)

        test_helpers.reset_core()
        fx_def = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "effect",
                "id": "fx_def",
                "element": {"type": "rectangle", "id": "fx_def_child"},
            }
        )
        _, fx_def_cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(fx_def, comp, parent)
        )
        self.assertNotIn("set_easing(", fx_def_cpp)


if __name__ == "__main__":
    unittest.main()
