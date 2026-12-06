import math
import unittest
from collections import defaultdict

import test_helpers  # noqa: F401
from elements import animation_data


def vec_len(v):
    return math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])


def vec_sub(a, b):
    return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]


def vec_add(a, b):
    return [a[0] + b[0], a[1] + b[1], a[2] + b[2]]


def vec_scale(a, s):
    return [a[0] * s, a[1] * s, a[2] * s]


def vec_dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def vec_cross(a, b):
    return [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]


def vec_norm(v):
    length = vec_len(v)
    return [v[0] / length, v[1] / length, v[2] / length] if length > 1e-12 else [0.0, 0.0, 0.0]


class MeshDataTests(unittest.TestCase):
    shape_data = animation_data.SHAPE_DATA

    def test_shape_registry(self):
        expected = {
            "tetrahedron", "cube", "octahedron", "icosahedron", "dodecahedron",
            "small_stellated_dodecahedron", "great_stellated_dodecahedron",
            "truncated_tetrahedron", "cuboctahedron", "truncated_cube",
            "truncated_octahedron", "rhombicuboctahedron", "truncated_cuboctahedron",
            "snub_cube", "icosidodecahedron", "truncated_dodecahedron",
            "truncated_icosahedron", "rhombicosidodecahedron",
            "truncated_icosidodecahedron", "snub_dodecahedron", "triangular_prism",
            "pentagonal_prism", "square_antiprism", "pentagonal_antiprism",
            "triangular_bipyramid", "square_bipyramid", "pentagonal_bipyramid",
            "sphere", "stella_octangula", "star", "triakis_tetrahedron", "pyramid",
            "cylinder", "cone", "torus", "diamond", "rhombic_dodecahedron",
        }
        self.assertEqual(set(self.shape_data.keys()), expected)
        for name, data in self.shape_data.items():
            for key in ("verts", "edges", "faces", "normals"):
                self.assertIn(key, data, f"{name} missing {key}")
                self.assertGreater(len(data[key]), 0, f"{name} has empty {key}")
            self.assertEqual(len(data["faces"]), len(data["normals"]))

    def test_circumradius_bound(self):
        for name, data in self.shape_data.items():
            for i, v in enumerate(data["verts"]):
                self.assertLessEqual(vec_len(v), 1.0001, f"{name} vertex {i}")

    def test_face_indices_and_degeneracy(self):
        for name, data in self.shape_data.items():
            verts = data["verts"]
            num_verts = len(verts)
            for fi, f in enumerate(data["faces"]):
                self.assertEqual(len(f), 3, f"{name} face {fi}")
                for vi in f:
                    self.assertTrue(0 <= vi < num_verts)
                    self.assertLess(vi, 256)
                self.assertEqual(len(set(f)), 3)
                p0, p1, p2 = verts[f[0]], verts[f[1]], verts[f[2]]
                area = 0.5 * vec_len(vec_cross(vec_sub(p1, p0), vec_sub(p2, p0)))
                self.assertGreater(area, 1e-7, f"{name} face {fi}")

    def test_manifold_topology_and_euler(self):
        for name, data in self.shape_data.items():
            half_edges = defaultdict(int)
            undirected_edges = defaultdict(int)
            for f in data["faces"]:
                for a, b in [(f[0], f[1]), (f[1], f[2]), (f[2], f[0])]:
                    half_edges[(a, b)] += 1
                    undirected_edges[(min(a, b), max(a, b))] += 1
            for edge, count in half_edges.items():
                self.assertEqual(count, 1, f"{name} half-edge {edge}")
                self.assertEqual(half_edges[(edge[1], edge[0])], 1)
            for edge, count in undirected_edges.items():
                self.assertEqual(count, 2, f"{name} edge {edge}")
            chi = len(data["verts"]) - len(undirected_edges) + len(data["faces"])
            self.assertEqual(chi, 0 if name == "torus" else 2, f"{name} chi={chi}")

    def test_normals_unit_length_and_alignment(self):
        for name, data in self.shape_data.items():
            verts = data["verts"]
            for f, n in zip(data["faces"], data["normals"]):
                self.assertAlmostEqual(vec_len(n), 1.0, places=4)
                p0, p1, p2 = verts[f[0]], verts[f[1]], verts[f[2]]
                geom_n = vec_norm(vec_cross(vec_sub(p1, p0), vec_sub(p2, p0)))
                self.assertGreaterEqual(vec_dot(n, geom_n), 0.99)

    def test_star_polyhedra_analytical_accuracy(self):
        phi = (1.0 + math.sqrt(5.0)) / 2.0
        norm_ico = math.sqrt(1.0 + phi * phi)

        ssd = self.shape_data["small_stellated_dodecahedron"]
        for r in [vec_len(v) for v in ssd["verts"][:12]]:
            self.assertAlmostEqual(r, 1.0, places=5)
        expected_base_r = math.sqrt(3.0) / (phi * norm_ico)
        for r in [vec_len(v) for v in ssd["verts"][12:32]]:
            self.assertAlmostEqual(r, expected_base_r, places=5)

        gsd = self.shape_data["great_stellated_dodecahedron"]
        for r in [vec_len(v) for v in gsd["verts"][:20]]:
            self.assertAlmostEqual(r, 1.0, places=5)
        gsd_base_r = [vec_len(v) for v in gsd["verts"][20:32]]
        self.assertLess(max(gsd_base_r) - min(gsd_base_r), 1e-5)

    def test_sphere_globe_radial_alignment(self):
        sphere = self.shape_data["sphere"]
        verts = sphere["verts"]
        for f, n in zip(sphere["faces"], sphere["normals"]):
            centroid = vec_scale(vec_add(vec_add(verts[f[0]], verts[f[1]]), verts[f[2]]), 1.0 / 3.0)
            self.assertGreater(vec_dot(n, vec_norm(centroid)), 0.95)

    def test_new_shapes_counts(self):
        expected_counts = {
            "stella_octangula": (14, 36, 24),
            "star": (12, 30, 20),
            "triakis_tetrahedron": (8, 18, 12),
            "pyramid": (5, 8, 6),
            "cylinder": (18, 24, 32),
            "cone": (10, 16, 16),
            "torus": (32, 64, 64),
            "diamond": (18, 32, 32),
            "rhombic_dodecahedron": (14, 24, 24),
        }
        for name, (nv, ne, nf) in expected_counts.items():
            shape = self.shape_data[name]
            self.assertEqual(len(shape["verts"]), nv)
            self.assertEqual(len(shape["edges"]), ne)
            self.assertEqual(len(shape["faces"]), nf)

    def test_compute_face_edges(self):
        for name, shape in self.shape_data.items():
            edges = shape["edges"]
            faces = shape["faces"]
            edge_map = {(min(ea, eb), max(ea, eb)): i for i, (ea, eb) in enumerate(edges)}
            face_edges = animation_data.compute_face_edges(shape)
            self.assertEqual(len(face_edges), len(faces), name)
            for face_idx, (tri, edge_tri) in enumerate(zip(faces, face_edges)):
                self.assertEqual(len(edge_tri), 3, f"{name} face {face_idx}")
                expected_pairs = [
                    (min(tri[0], tri[1]), max(tri[0], tri[1])),
                    (min(tri[1], tri[2]), max(tri[1], tri[2])),
                    (min(tri[2], tri[0]), max(tri[2], tri[0])),
                ]
                for edge_idx, pair in zip(edge_tri, expected_pairs):
                    expected = edge_map.get(pair, animation_data.NO_EDGE)
                    self.assertEqual(edge_idx, expected, f"{name} face {face_idx}")
