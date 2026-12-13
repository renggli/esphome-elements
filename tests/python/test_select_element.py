import unittest

import esphome.automation as automation
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.core import CORE, ID

import test_helpers
from elements import element, element_registry, select_element, transition


def _custom_child(cid):
    return {"type": "custom", "id": cid}


class SelectElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_priority_sequence_random_schemas_and_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        for sel_type in ("priority", "sequence", "random"):
            test_helpers.reset_core()
            trig_id = ID(f"{sel_type}_chg", is_declaration=True, type=select_element.SelectElementChangeTrigger)
            raw = {
                "type": sel_type,
                "id": f"{sel_type}_el",
                "elements": [_custom_child("c1"), _custom_child("c2")],
                "on_change": [{"trigger_id": trig_id, "then": []}],
            }
            if sel_type in ("sequence", "random"):
                raw["auto_advance"] = False
                raw["reset_on_hide"] = True
            cfg = element_registry.TYPED_ELEMENT_SCHEMA(raw)
            _, cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(cfg, comp, parent))
            self.assertIn("add_element(c1)", cpp)
            self.assertIn("add_element(c2)", cpp)
            self.assertNotIn("set_transition(", cpp)
            if sel_type in ("sequence", "random"):
                self.assertIn("set_auto_advance(false)", cpp)
                self.assertIn("set_reset_on_hide(true)", cpp)
            self.assertIn("SelectElementChangeTrigger(", cpp)

        # reset_on_hide, reverse_on_prev, and auto_advance are not accepted on priority
        for bad_key in ("reset_on_hide", "reverse_on_prev", "auto_advance"):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(
                    {
                        "type": "priority",
                        "id": f"prio_bad_{bad_key}",
                        bad_key: True,
                        "elements": [_custom_child("c1")],
                    }
                )

    def test_transitions_schema_and_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "sequence",
                "id": "seq_tr",
                "transition": "dissolve",
                "transition_duration": "450ms",
                "transition_easing": "linear",
                "reverse_on_prev": False,
                "elements": [_custom_child("c1"), _custom_child("c2")],
            }
        )
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, parent)
        )
        self.assertIn("set_transition(", cpp)
        self.assertIn("TransitionType::DISSOLVE", cpp)
        self.assertIn("450", cpp)
        self.assertIn("TransitionEasing::LINEAR", cpp)
        self.assertIn("false", cpp)

        for bad in (
            {"type": "sequence", "id": "b1", "transition": "star_wipe", "elements": [_custom_child("c1")]},
            {"type": "sequence", "id": "b2", "transition_easing": "bounce", "elements": [_custom_child("c1")]},
            {"type": "sequence", "id": "b3", "transition_duration": "-10ms", "elements": [_custom_child("c1")]},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad)

        # Every registered TransitionType validates cleanly in sequence and step actions.
        seq_id = test_helpers.register_var("seq_all", select_element.SequenceElement)
        self.assertEqual(len(transition.TRANSITION_TYPE), 44)
        for idx, key in enumerate(transition.TRANSITION_TYPE):
            seq_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "sequence",
                    "id": f"seq_mode_{idx}",
                    "transition": key.lower(),
                    "elements": [_custom_child(f"ma_{idx}"), _custom_child(f"mb_{idx}")],
                }
            )
            self.assertEqual(seq_cfg["transition"], key)
            step_cfg = select_element.SELECT_STEP_ACTION_SCHEMA(
                {"id": str(seq_id), "transition": key.lower()}
            )
            self.assertEqual(step_cfg["transition"], key)
            step_var_id = ID(f"act_mode_{idx}", is_declaration=True, type=automation.Action)
            _, step_cpp, _ = test_helpers.run_to_code(
                select_element.elements_next_to_code(step_cfg, step_var_id, cg.TemplateArguments(), [])
            )
            self.assertIn(f"TransitionType::{key}", step_cpp)

        # Every registered TransitionEasing validates and emits the C++ enum.
        self.assertEqual(len(transition.TRANSITION_EASING), 6)
        for idx, key in enumerate(transition.TRANSITION_EASING):
            ease_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "sequence",
                    "id": f"seq_ease_{idx}",
                    "transition": "slide_left",
                    "transition_easing": key.lower(),
                    "elements": [_custom_child(f"ea_{idx}"), _custom_child(f"eb_{idx}")],
                }
            )
            _, ease_cpp, _ = test_helpers.run_to_code(
                element_registry.typed_element_to_code(ease_cfg, comp, parent)
            )
            self.assertIn(f"TransitionEasing::{key}", ease_cpp)

        # Even with transition: none, non-default duration/easing/reverse must be
        # emitted so action overrides inherit configured timing/easing.
        test_helpers.reset_core()
        cfg_none_custom = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "sequence",
                "id": "seq_none_custom",
                "transition": "none",
                "transition_duration": "600ms",
                "transition_easing": "linear",
                "reverse_on_prev": False,
                "elements": [_custom_child("nc_a"), _custom_child("nc_b")],
            }
        )
        _, none_cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg_none_custom, comp, parent)
        )
        self.assertIn(
            "seq_none_custom->set_transition(elements::TransitionType::NONE, 600, "
            "elements::TransitionEasing::LINEAR, false)",
            none_cpp,
        )

    def test_actions_validation_and_to_code(self):
        seq_id = test_helpers.register_var("seq1", select_element.SequenceElement)
        rnd_id = test_helpers.register_var("rnd1", select_element.RandomElement)
        el_id = test_helpers.register_var("child1", element.Element)

        # go_to requires exactly one of index or element
        with self.assertRaises(cv.Invalid):
            select_element.SELECT_GO_TO_ACTION_SCHEMA({"id": str(seq_id)})
        with self.assertRaises(cv.Invalid):
            select_element.SELECT_GO_TO_ACTION_SCHEMA({"id": str(seq_id), "index": 0, "element": str(el_id)})

        goto_cfg = select_element.SELECT_GO_TO_ACTION_SCHEMA({"id": str(seq_id), "index": 1})
        action_id = ID("act_goto", is_declaration=True, type=automation.Action)
        var, cpp, _ = test_helpers.run_to_code(
            select_element.elements_go_to_to_code(goto_cfg, action_id, cg.TemplateArguments(), [])
        )
        self.assertEqual(str(var), "act_goto")
        self.assertIn("set_index(", cpp)
        self.assertIn("return 1;", cpp)

        test_helpers.reset_core()
        rnd_id = test_helpers.register_var("rnd1", select_element.RandomElement)
        el_id = test_helpers.register_var("child1", element.Element)
        push_cfg = select_element.RANDOM_PUSH_ACTION_SCHEMA(
            {"id": str(rnd_id), "clear": True, "advance": True, "elements": [str(el_id)]}
        )
        push_id = ID("act_push", is_declaration=True, type=automation.Action)
        _, push_cpp, _ = test_helpers.run_to_code(
            select_element.elements_push_to_code(push_cfg, push_id, cg.TemplateArguments(), [])
        )
        self.assertIn("set_clear(true)", push_cpp)
        self.assertIn("set_advance(true)", push_cpp)
        self.assertIn("add_element(child1)", push_cpp)

        next_id = ID("act_next", is_declaration=True, type=automation.Action)
        prev_id = ID("act_prev", is_declaration=True, type=automation.Action)
        clr_id = ID("act_clr", is_declaration=True, type=automation.Action)
        test_helpers.run_to_code(select_element.elements_next_to_code({"id": rnd_id}, next_id, cg.TemplateArguments(), []))
        test_helpers.run_to_code(select_element.elements_prev_to_code({"id": rnd_id}, prev_id, cg.TemplateArguments(), []))
        test_helpers.run_to_code(select_element.elements_clear_queue_to_code({"id": rnd_id}, clr_id, cg.TemplateArguments(), []))

    def test_action_transition_override_schema_and_to_code(self):
        seq_id = test_helpers.register_var("seq1", select_element.SequenceElement)
        rnd_id = test_helpers.register_var("rnd1", select_element.RandomElement)
        el_id = test_helpers.register_var("child1", element.Element)

        # Simple ID shorthand still validates for next/prev and emits no set_transition
        next_simple = select_element.SELECT_STEP_ACTION_SCHEMA(str(seq_id))
        self.assertEqual(str(next_simple["id"]), "seq1")
        self.assertNotIn("transition", next_simple)
        _, next_simple_cpp, _ = test_helpers.run_to_code(
            select_element.elements_next_to_code(
                next_simple,
                ID("act_next_simple", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertNotIn("set_transition(", next_simple_cpp)

        # next/prev accept transition overrides
        next_cfg = select_element.SELECT_STEP_ACTION_SCHEMA(
            {"id": str(seq_id), "transition": "none"}
        )
        _, next_cpp, _ = test_helpers.run_to_code(
            select_element.elements_next_to_code(
                next_cfg,
                ID("act_next_none", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("set_transition(elements::TransitionType::NONE)", next_cpp)

        prev_cfg = select_element.SELECT_STEP_ACTION_SCHEMA(
            {"id": str(seq_id), "transition": "fade"}
        )
        _, prev_cpp, _ = test_helpers.run_to_code(
            select_element.elements_prev_to_code(
                prev_cfg,
                ID("act_prev_fade", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("set_transition(elements::TransitionType::FADE)", prev_cpp)

        # go_to accepts transition override
        goto_cfg = select_element.SELECT_GO_TO_ACTION_SCHEMA(
            {"id": str(seq_id), "index": 1, "transition": "none"}
        )
        _, goto_cpp, _ = test_helpers.run_to_code(
            select_element.elements_go_to_to_code(
                goto_cfg,
                ID("act_goto_none", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("set_transition(elements::TransitionType::NONE)", goto_cpp)

        # push accepts transition override
        push_cfg = select_element.RANDOM_PUSH_ACTION_SCHEMA(
            {
                "id": str(rnd_id),
                "clear": True,
                "advance": True,
                "transition": "none",
                "elements": [str(el_id)],
            }
        )
        _, push_cpp, _ = test_helpers.run_to_code(
            select_element.elements_push_to_code(
                push_cfg,
                ID("act_push_none", is_declaration=True, type=automation.Action),
                cg.TemplateArguments(),
                [],
            )
        )
        self.assertIn("set_transition(elements::TransitionType::NONE)", push_cpp)

        # Invalid transition value raises cv.Invalid
        for schema, bad in (
            (select_element.SELECT_STEP_ACTION_SCHEMA, {"id": str(seq_id), "transition": "star_wipe"}),
            (select_element.SELECT_GO_TO_ACTION_SCHEMA, {"id": str(seq_id), "index": 0, "transition": "star_wipe"}),
            (select_element.RANDOM_PUSH_ACTION_SCHEMA, {"id": str(rnd_id), "transition": "star_wipe"}),
        ):
            with self.assertRaises(cv.Invalid):
                schema(bad)
