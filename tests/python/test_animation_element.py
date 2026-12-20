import unittest
from unittest import mock

import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.core as core
from esphome.core import Lambda

import test_helpers
from elements import animation_3d, element_registry


class AnimationElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_all_simple_animations_schema_and_to_code(self):
        simple_configs = [
            {"type": "meatballs_animation", "id": "a1", "count": 4},
            {"type": "plasma_animation", "id": "a2"},
            {"type": "ripples_animation", "id": "a3", "count": 5},
            {"type": "spiral_animation", "id": "a4"},
            {"type": "voronoi_animation", "id": "a5", "count": 6},
            {"type": "interference_animation", "id": "a6", "count": 3},
            {"type": "fractal_animation", "id": "a7", "formula": "julia", "coloring": "smooth"},
            {"type": "matrix_animation", "id": "a8", "length": 8.0, "density": 0.4},
            {"type": "fire_animation", "id": "a9", "strength": 1.2, "cooling": 0.05},
            {"type": "tunnel_animation", "id": "a10"},
            {"type": "wave_animation", "id": "a11"},
            {"type": "stars_animation", "id": "a12", "density": 0.1},
            {"type": "lorenz_animation", "id": "a13", "length": 100, "sigma": 10.0, "rho": 28.0, "beta": 2.6},
            {"type": "caustics_animation", "id": "a14"},
            {"type": "clockwork_animation", "id": "a15", "count": 3},
            {"type": "frizzle_animation", "id": "a16", "count": 4},
            {"type": "spectral_animation", "id": "a17", "length": 10.0},
            {"type": "splatter_animation", "id": "a18", "count": 5},
            {"type": "blackhole_animation", "id": "a19", "speed": 2.0, "color_scheme": {"type": "rainbow"}},
            {"type": "shadows_animation", "id": "a20", "count": 4},
            {"type": "lavalamp_animation", "id": "a21", "count": 5},
            {"type": "kaleidoscope_animation", "id": "a22", "count": 6},
            {"type": "morph_animation", "id": "a23", "speed": 1.2},
            {"type": "truchet_animation", "id": "a24", "count": 4},
            {"type": "topo_animation", "id": "a25", "count": 5},
        ]
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        for raw in simple_configs:
            test_helpers.reset_core()
            cfg = element_registry.TYPED_ELEMENT_SCHEMA(raw)
            var, cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(cfg, comp, parent))
            self.assertEqual(str(var), raw["id"])
            self.assertIn("set_speed(", cpp)

    def test_animation_validation_bounds(self):
        for bad in (
            {"type": "stars_animation", "id": "b1", "density": 1.5},
            {"type": "meatballs_animation", "id": "b2", "count": 0},
            {"type": "solid_animation", "id": "b3", "shape": "not_a_shape"},
            {"type": "solid_animation", "id": "b4", "mode": "xray"},
            {"type": "plasma_animation", "id": "b5", "speed": -0.5},
            {"type": "plasma_animation", "id": "b5_inf", "speed": float("inf")},
            {"type": "plasma_animation", "id": "b5_nan", "speed": float("nan")},
            {"type": "matrix_animation", "id": "b_mat_inf", "length": float("inf")},
            {"type": "lorenz_animation", "id": "b_lor_inf", "sigma": float("inf")},
            {"type": "lorenz_animation", "id": "b_lor_sig", "sigma": 100.0},
            {"type": "lorenz_animation", "id": "b_lor_rho", "rho": 200.0},
            {"type": "lorenz_animation", "id": "b_lor_beta", "beta": 50.0},
            {"type": "shadows_animation", "id": "b6", "count": 9},
            {"type": "lavalamp_animation", "id": "b7", "count": 0},
            {"type": "kaleidoscope_animation", "id": "b8", "count": 2},
            {"type": "truchet_animation", "id": "b9", "count": 13},
            {"type": "topo_animation", "id": "b10", "count": 1},
            {"type": "clockwork_animation", "id": "b11", "count": 4},
            {"type": "interference_animation", "id": "b12", "count": 13},
            {"type": "frizzle_animation", "id": "b13", "count": 13},
            {"type": "splatter_animation", "id": "b14", "count": 9},
            {"type": "meatballs_animation", "id": "b15", "count": 33},
            {"type": "ripples_animation", "id": "b16", "count": 33},
            {"type": "voronoi_animation", "id": "b17", "count": 33},
            {"type": "fractal_animation", "id": "b18", "formula": "not_a_fractal"},
            {"type": "fractal_animation", "id": "b19", "coloring": "neon"},
            {"type": "julia_animation", "id": "b20"},
        ):
            with self.assertRaises(cv.Invalid):
                element_registry.TYPED_ELEMENT_SCHEMA(bad)

    def test_zero_speed_codegen(self):
        cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "plasma_animation", "id": "p0", "speed": 0.0}
        )
        comp = cg.MockObj("comp", "->")
        _, cpp, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(cfg, comp, cg.RawExpression("nullptr"))
        )
        self.assertIn("set_speed(0.0f)", cpp)

    def test_solid_and_custom_animation_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")

        solid_cfg1 = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "solid_animation", "id": "sol1", "shape": "cube", "mode": "solid"}
        )
        solid_cfg2 = element_registry.TYPED_ELEMENT_SCHEMA(
            {"type": "solid_animation", "id": "sol2", "shape": "cube", "mode": "wire"}
        )
        _, solid_cpp1, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(solid_cfg1, comp, parent)
        )
        _, solid_cpp2, _ = test_helpers.run_to_code(
            element_registry.typed_element_to_code(solid_cfg2, comp, parent)
        )
        self.assertIn("solid_shape_cube_verts", solid_cpp1)
        self.assertIn("solid_shape_cube_edges", solid_cpp1)
        self.assertIn("solid_shape_cube_faces", solid_cpp1)
        self.assertIn("solid_shape_cube_normals", solid_cpp1)
        self.assertIn("solid_shape_cube_face_edges", solid_cpp1)
        self.assertIn("SolidMode::SOLID", solid_cpp1)
        self.assertIn("sol2->set_points(solid_shape_cube_verts", solid_cpp2)
        self.assertIn("sol2->set_face_edges(solid_shape_cube_face_edges, 12)", solid_cpp2)
        self.assertEqual(solid_cpp2.count("solid_shape_cube_verts"), 3)  # 1 decl + 2 calls
        self.assertEqual(solid_cpp2.count("solid_shape_cube_face_edges"), 3)  # 1 decl + 2 calls

        test_helpers.reset_core()
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA({"type": "custom_animation", "id": "cust_old"})
        with self.assertRaises(cv.Invalid):
            element_registry.TYPED_ELEMENT_SCHEMA(
                {"type": "custom", "id": "cust_cs", "color_scheme": "#ffffff"}
            )
        custom_cfg = element_registry.TYPED_ELEMENT_SCHEMA(
            {
                "type": "custom",
                "id": "cust1",
                "draw": Lambda("canvas.clear();"),
                "when": Lambda("return false;"),
            }
        )
        _, custom_cpp, _ = test_helpers.run_to_code(element_registry.typed_element_to_code(custom_cfg, comp, parent))
        self.assertIn("cust1->set_draw(", custom_cpp)
        self.assertIn("CustomAnimationElement & element", custom_cpp)
        self.assertIn("cust1->set_condition(", custom_cpp)

    def test_fractal_animation_formulas_and_colorings_to_code(self):
        comp = cg.MockObj("comp", "->")
        parent = cg.RawExpression("nullptr")
        formulas = (
            ("julia", "FractalFormula::JULIA"),
            ("mandelbrot", "FractalFormula::MANDELBROT"),
            ("sierpinski", "FractalFormula::SIERPINSKI"),
            ("tree", "FractalFormula::TREE"),
            ("newton", "FractalFormula::NEWTON"),
            ("koch", "FractalFormula::KOCH"),
        )
        colorings = (
            ("smooth", "FractalColoring::SMOOTH"),
            ("orbit_trap", "FractalColoring::ORBIT_TRAP"),
        )
        for idx, (formula_key, cpp_formula) in enumerate(formulas):
            coloring_key, cpp_coloring = colorings[idx % len(colorings)]
            test_helpers.reset_core()
            cfg = element_registry.TYPED_ELEMENT_SCHEMA(
                {
                    "type": "fractal_animation",
                    "id": f"frac_{formula_key}",
                    "formula": formula_key,
                    "coloring": coloring_key,
                }
            )
            _, cpp, _ = test_helpers.run_to_code(
                element_registry.typed_element_to_code(cfg, comp, parent)
            )
            self.assertIn(f"set_formula(elements::{cpp_formula})", cpp)
            self.assertIn(f"set_coloring(elements::{cpp_coloring})", cpp)

    def test_solid_animation_rejects_excessive_vertex_count(self):
        fake_shape = {
            "verts": [(0.0, 0.0, 1.0)] * 257,
            "edges": [(0, 1)],
            "faces": [(0, 1, 2)],
            "normals": [(0.0, 0.0, 1.0)],
        }
        with mock.patch.dict(animation_3d.SHAPE_DATA, {"huge_mesh": fake_shape}):
            cfg = {
                "id": core.ID(
                    "huge",
                    is_declaration=True,
                    type=animation_3d.SolidAnimationElement,
                ),
                "shape": "huge_mesh",
                "mode": animation_3d.SOLID_MODE["WIRE"],
            }
            with self.assertRaises(cv.Invalid):
                test_helpers.run_to_code(
                    animation_3d.solid_animation_to_code(
                        cfg, cg.MockObj("comp", "->"), cg.RawExpression("nullptr")
                    )
                )
