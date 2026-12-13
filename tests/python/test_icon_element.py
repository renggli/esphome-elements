import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import esphome.config_validation as cv
from esphome.components import sensor
from esphome.core import CORE

import test_helpers
import elements
from elements import component, element_registry, icon_element


class IconElementTests(unittest.TestCase):
    def setUp(self):
        test_helpers.reset_core()

    def test_render_svg_sdf_circle_polarity_and_symmetry(self):
        svg = (
            '<svg viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg">'
            '<circle cx="12" cy="12" r="8" fill="#ffffff"/>'
            "</svg>"
        )
        w, h, content_size, data = icon_element.render_svg_sdf(
            svg, atlas_size=24, spread=4
        )
        self.assertEqual(w, 32)
        self.assertEqual(h, 32)
        self.assertEqual(content_size, 24.0)
        self.assertEqual(len(data), 32 * 32)
        # Center of circle is strictly inside (> 128); outer corners are outside (< 128).
        self.assertGreater(data[16 * 32 + 16], 200)
        self.assertEqual(data[0], 0)
        self.assertEqual(data[32 * 32 - 1], 0)

    def test_render_svg_sdf_non_square_viewbox_centered(self):
        wide_svg = (
            '<svg viewBox="0 0 48 24" xmlns="http://www.w3.org/2000/svg">'
            '<rect x="4" y="4" width="40" height="16" fill="#ffffff"/>'
            "</svg>"
        )
        tall_svg = (
            '<svg viewBox="0 0 24 48" xmlns="http://www.w3.org/2000/svg">'
            '<rect x="4" y="4" width="16" height="40" fill="#ffffff"/>'
            "</svg>"
        )
        for svg in (wide_svg, tall_svg):
            w, h, content_size, data = icon_element.render_svg_sdf(
                svg, atlas_size=24, spread=4
            )
            self.assertEqual(w, 32)
            self.assertEqual(h, 32)
            self.assertEqual(content_size, 24.0)
            self.assertEqual(len(data), 32 * 32)
            self.assertGreater(data[16 * 32 + 16], 180)
            self.assertEqual(data[0], 0)

    def test_icon_source_validation_and_prefetch(self):
        cfg_mdi = icon_element.SDF_ICON_SCHEMA(
            {"id": "ic_home", "source": "mdi:home", "atlas_size": 32, "spread": 4}
        )
        self.assertEqual(cfg_mdi["source"], "mdi:home")

        cfg_svg = icon_element.SDF_ICON_SCHEMA(
            {"id": "ic_svg", "source": "assets/badge.svg"}
        )
        self.assertEqual(cfg_svg["source"], "assets/badge.svg")

        with self.assertRaises(cv.Invalid):
            icon_element.SDF_ICON_SCHEMA({"id": "bad1", "source": "mdi:Bad_Name"})
        with self.assertRaises(cv.Invalid):
            icon_element.SDF_ICON_SCHEMA({"id": "bad2", "source": "assets/icon.png"})

        # PREFETCH_FILES yields RemoteFiles only when mdi: icons exist.
        CORE.config_path = Path("elements.yaml")
        files = list(elements.PREFETCH_FILES([{"sdf_icons": [cfg_mdi]}]))
        self.assertEqual(len(files), 1)
        self.assertEqual(len(files[0]), 2)

        files_svg = list(elements.PREFETCH_FILES([{"sdf_icons": [cfg_svg]}]))
        self.assertEqual(files_svg, [])

    def test_sdf_icon_and_icon_element_codegen_offline(self):
        test_helpers.reset_core()
        svg = (
            '<svg viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg">'
            '<rect x="6" y="6" width="12" height="12" fill="#ffffff"/>'
            "</svg>"
        )
        with tempfile.TemporaryDirectory() as tmp:
            svg_path = Path(tmp) / "box.svg"
            svg_path.write_text(svg, encoding="utf-8")
            CORE.config_path = Path(tmp) / "test.yaml"

            svg_raw = {
                "id": "svg_box",
                "source": str(svg_path),
                "atlas_size": 24,
                "spread": 4,
                "raw_data_id": "svg_box_data",
            }
            mdi_raw = {
                "id": "mdi_tree",
                "source": "mdi:tree",
                "atlas_size": 32,
                "spread": 4,
                "raw_data_id": "mdi_tree_data",
            }
            sens_id = test_helpers.register_var("temp_s", sensor.Sensor)
            cmap_id = test_helpers.register_var("temp_cmap", elements.binding.ColorMap)

            fake_mdi_bytes = [0] * (20 * 20)
            with mock.patch.object(
                icon_element,
                "render_mdi_sdf",
                return_value=(20, 20, 32.0, fake_mdi_bytes),
            ):
                comp_cfg = component.ELEMENT_COMPONENT_SCHEMA(
                    {
                        "id": "comp1",
                        "sdf_icons": [svg_raw, mdi_raw],
                        "element": {
                            "type": "icon",
                            "id": "my_icon",
                            "icon": "svg_box",
                            "size": 16,
                            "weight": 0.4,
                            "color": {"color_map": str(cmap_id), "source": str(sens_id)},
                            "outline_color": "#000000",
                            "outline_width": 1.0,
                            "glow_color": "#00ff88",
                            "glow_radius": 2.5,
                            "glow_alpha": 0.7,
                        },
                    }
                )
                CORE.component_ids.add(str(comp_cfg["id"]))
                _, main_cpp, _ = test_helpers.run_to_code(elements.to_code(comp_cfg))

            self.assertIn("new(svg_box) elements::SdfIcon(", main_cpp)
            self.assertIn("new(mdi_tree) elements::SdfIcon(", main_cpp)
            self.assertIn("new(my_icon) elements::IconElement(comp1, nullptr)", main_cpp)
            self.assertIn("my_icon->set_icon(svg_box)", main_cpp)
            self.assertIn("my_icon->set_size(16.0f)", main_cpp)
            self.assertIn("my_icon->set_weight(0.4f)", main_cpp)
            self.assertIn("my_icon->set_outline_width(1.0f)", main_cpp)
            self.assertIn("my_icon->set_glow_radius(2.5f)", main_cpp)
            self.assertIn("my_icon->set_glow_alpha(0.7f)", main_cpp)
            self.assertIn("my_icon->color_binding()->set_map(temp_cmap)", main_cpp)
            self.assertIn(
                "esphome::elements::bind_color_source(my_icon->color_binding(), temp_s)",
                main_cpp,
            )
