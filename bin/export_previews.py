#!/usr/bin/env python3
"""Render preview overview images for all ESPHome Elements using the real C++
element implementations and export grouped transparent PNGs into assets/.

Usage:
  ./bin/export_previews.py
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def _ensure_esphome_python() -> None:
    """Re-exec under the ESPHome Python interpreter if PIL or esphome is absent."""
    try:
        import PIL  # noqa: F401
        import yaml  # noqa: F401
        import esphome  # noqa: F401
        return
    except ImportError:
        pass

    esphome_bin = shutil.which("esphome")
    if esphome_bin:
        with open(esphome_bin, encoding="utf-8") as f:
            first_line = f.readline().strip()
        if first_line.startswith("#!"):
            target_py = first_line[2:].strip().split()[0]
            if os.path.abspath(target_py) != os.path.abspath(sys.executable):
                os.execv(target_py, [target_py, *sys.argv])

    print(
        "Error: Requires Python with 'esphome', 'PyYAML', and 'Pillow' installed.",
        file=sys.stderr,
    )
    sys.exit(1)


_ensure_esphome_python()

import yaml  # noqa: E402
from PIL import Image, ImageDraw, ImageFont  # noqa: E402

PROJECT_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT_ROOT / "components"))

from esphome.core import CORE  # noqa: E402
from elements import animation_data  # noqa: E402
from elements import color as color_mod  # noqa: E402
from elements import font as font_mod  # noqa: E402


# ---------------------------------------------------------------------------
# Sheet specifications
# ---------------------------------------------------------------------------

TEXT_GROUPS = [
    (
        "Text Element",
        [
            ("text_static", "static"),
            ("text_dynamic", "lambda"),
            ("text_bg", "background"),
            ("text_align", "anchor & align"),
            ("text_scroll", "scrolling"),
        ],
    ),
    (
        "SDF & Stroke",
        [
            ("text_stroke", "stroke"),
            ("text_sdf", "sdf roboto"),
            ("text_sdf_gradient", "sdf gradient"),
            ("text_sdf_outline", "sdf outline"),
            ("text_sdf_glow", "sdf glow"),
        ],
    ),
]

IMAGE_GROUPS = [
    (
        "",
        [
            ("image_native", "native"),
            ("image_top_left", "top left"),
            ("image_bottom_right", "bottom right"),
            ("image_scale_up", "scale 1.5x"),
            ("image_scale_down", "scale 0.5x"),
        ],
    ),
]

WEATHER_CONDITIONS_DAY = [
    ("sunny", "sunny"),
    ("partlycloudy", "partlycloudy"),
    ("cloudy", "cloudy"),
    ("fog", "fog"),
    ("rainy", "rainy"),
    ("pouring", "pouring"),
    ("hail", "hail"),
    ("snowy", "snowy"),
    ("snowy-rainy", "snowy-rainy"),
    ("lightning", "lightning"),
    ("lightning-rainy", "lightning-rainy"),
    ("windy", "windy"),
    ("windy-variant", "windy-variant"),
    ("exceptional", "exceptional"),
]

WEATHER_CONDITIONS_NIGHT = [
    ("clear-night", "clear-night"),
    *WEATHER_CONDITIONS_DAY[1:],
]

WEATHER_GROUPS = [
    ("Day", [(f"weather_day_{cond}", label) for cond, label in WEATHER_CONDITIONS_DAY]),
    ("Night", [(f"weather_night_{cond}", label) for cond, label in WEATHER_CONDITIONS_NIGHT]),
]

CLOCK_GROUPS = [
    (
        "",
        [
            ("clock_default", "default"),
            ("clock_dial_border", "dial & border"),
            ("clock_minute_ticks", "minute ticks"),
            ("clock_light", "light dial"),
            ("clock_minimal", "minimal"),
        ],
    ),
]

# Overview: All animation types and solid rendering modes (28 tiles).
ANIMATION_GROUPS = [
    (
        "2D Shaders",
        [
            ("caustics", "caustics"),
            ("clockwork", "clockwork"),
            ("interference", "interference"),
            ("julia", "julia"),
            ("meatballs", "meatballs"),
            ("plasma", "plasma"),
            ("ripples", "ripples"),
            ("spectral", "spectral"),
            ("spiral", "spiral"),
            ("tunnel", "tunnel"),
            ("voronoi", "voronoi"),
            ("wave", "wave"),
        ],
    ),
    (
        "2D SDF",
        [
            ("kaleidoscope", "kaleidoscope"),
            ("lavalamp", "lavalamp"),
            ("morph", "morph"),
            ("shadows", "shadows"),
            ("topo", "topo"),
            ("truchet", "truchet"),
        ],
    ),
    (
        "Simulations",
        [
            ("fire", "fire"),
            ("frizzle", "frizzle"),
            ("lorenz", "lorenz"),
            ("matrix", "matrix"),
            ("splatter", "splatter"),
            ("stars", "stars"),
        ],
    ),
    (
        "3D",
        [
            ("blackhole", "blackhole"),
            ("solid_wire", "solid (wire)"),
            ("solid_hidden", "solid (hidden)"),
            ("solid_solid", "solid (solid)"),
        ],
    ),
]

# Overview: All 37 polyhedral shapes in solid_animation (37 tiles).
SHAPE_GROUPS = [
    (
        "Platonic Solids",
        [
            "tetrahedron",
            "cube",
            "octahedron",
            "icosahedron",
            "dodecahedron",
        ],
    ),
    (
        "Star Polyhedra",
        [
            "stella_octangula",
            "star",
            "triakis_tetrahedron",
            "small_stellated_dodecahedron",
            "great_stellated_dodecahedron",
        ],
    ),
    (
        "Archimedean Solids",
        [
            "truncated_tetrahedron",
            "cuboctahedron",
            "truncated_cube",
            "truncated_octahedron",
            "rhombicuboctahedron",
            "truncated_cuboctahedron",
            "snub_cube",
            "icosidodecahedron",
            "truncated_dodecahedron",
            "truncated_icosahedron",
            "rhombicosidodecahedron",
            "truncated_icosidodecahedron",
            "snub_dodecahedron",
        ],
    ),
    (
        "Primitives & Others",
        [
            "pyramid",
            "cylinder",
            "cone",
            "torus",
            "diamond",
            "rhombic_dodecahedron",
            "triangular_prism",
            "pentagonal_prism",
            "square_antiprism",
            "pentagonal_antiprism",
            "triangular_bipyramid",
            "square_bipyramid",
            "pentagonal_bipyramid",
            "sphere",
        ],
    ),
]

RECTANGLE_GROUPS = [
    (
        "Fills & Gradients",
        [
            ("rect_solid", "solid"),
            ("rect_horiz", "horizontal"),
            ("rect_vert", "vertical"),
            ("rect_diag", "diagonal"),
            ("rect_radial", "radial"),
            ("rect_conic", "conic"),
        ],
    ),
    (
        "Borders & Corners",
        [
            ("rect_border", "border"),
            ("rect_thick_border", "thick border"),
            ("rect_rounded", "rounded"),
            ("rect_fill_border", "fill + border"),
            ("rect_conic_border", "conic border"),
            ("rect_circle", "circle"),
        ],
    ),
]

BAR_GROUPS = [
    (
        "Continuous Bars",
        [
            ("bar_solid", "solid"),
            ("bar_gradient", "gradient"),
            ("bar_tip", "leading tip"),
            ("bar_vertical", "vertical"),
            ("bar_reversed", "reversed"),
            ("bar_rounded", "rounded pill"),
        ],
    ),
    (
        "Segmented Meters",
        [
            ("bar_seg_danger", "5-seg danger"),
            ("bar_seg_grad", "8-seg gradient"),
        ],
    ),
]

CUSTOM_GROUPS = [
    (
        "",
        [
            ("custom_default", "default (lissajous)"),
            ("custom_sunny", "sunny lambda"),
            ("custom_cloudy", "cloudy lambda"),
        ],
    ),
]

COMPOSITION_GROUPS = [
    (
        "Flex & Overlay",
        [
            ("comp_horizontal", "horizontal"),
            ("comp_vertical", "vertical"),
            ("comp_weights", "flex weights"),
            ("comp_fixed_grow", "fixed + grow"),
            ("comp_justify_center", "justify center"),
            ("comp_space_between", "space between"),
            ("comp_overlay", "overlay"),
        ],
    ),
    (
        "Overlay Blend Modes",
        [
            ("blend_normal", "normal"),
            ("blend_add", "add"),
            ("blend_screen", "screen"),
            ("blend_multiply", "multiply"),
            ("blend_lighten", "lighten"),
            ("blend_darken", "darken"),
        ],
    ),
]

TRANSITION_GROUPS = [
    (
        "Fade & Dissolve",
        [
            ("trans_fade", "fade"),
            ("trans_fade_black", "fade black"),
            ("trans_dissolve", "dissolve"),
            ("trans_checkerboard", "checkerboard"),
            ("trans_pixelate", "pixelate"),
        ],
    ),
    (
        "Slide, Cover & Reveal",
        [
            ("trans_slide_left", "slide left"),
            ("trans_slide_right", "slide right"),
            ("trans_slide_up", "slide up"),
            ("trans_slide_down", "slide down"),
            ("trans_cover_left", "cover left"),
            ("trans_cover_right", "cover right"),
            ("trans_cover_up", "cover up"),
            ("trans_cover_down", "cover down"),
            ("trans_reveal_left", "reveal left"),
            ("trans_reveal_right", "reveal right"),
            ("trans_reveal_up", "reveal up"),
            ("trans_reveal_down", "reveal down"),
        ],
    ),
    (
        "Wipes & Splits",
        [
            ("trans_wipe_left", "wipe left"),
            ("trans_wipe_right", "wipe right"),
            ("trans_wipe_up", "wipe up"),
            ("trans_wipe_down", "wipe down"),
            ("trans_wipe_up_left", "wipe up left"),
            ("trans_wipe_up_right", "wipe up right"),
            ("trans_wipe_down_left", "wipe down left"),
            ("trans_wipe_down_right", "wipe down right"),
            ("trans_split_horizontal_out", "split h out"),
            ("trans_split_horizontal_in", "split h in"),
            ("trans_split_vertical_out", "split v out"),
            ("trans_split_vertical_in", "split v in"),
            ("trans_blinds_horizontal", "blinds h"),
            ("trans_blinds_vertical", "blinds v"),
        ],
    ),
    (
        "Geometric & Depth",
        [
            ("trans_iris_out", "iris out"),
            ("trans_iris_in", "iris in"),
            ("trans_diamond_out", "diamond out"),
            ("trans_diamond_in", "diamond in"),
            ("trans_box_out", "box out"),
            ("trans_box_in", "box in"),
            ("trans_clock_cw", "clock cw"),
            ("trans_clock_ccw", "clock ccw"),
            ("trans_zoom_in", "zoom in"),
            ("trans_zoom_out", "zoom out"),
            ("trans_flip_horizontal", "flip horiz"),
            ("trans_flip_vertical", "flip vert"),
        ],
    ),
]

DELEGATE_GROUPS = [
    (
        "",
        [
            ("pad_all", "all: 4"),
            ("pad_horiz", "horizontal: 6"),
            ("pad_vert", "vertical: 6"),
            ("pad_asym", "asymmetric"),
        ],
    ),
]

# Short name -> (C++ class, warmup frame count at 30 fps)
ANIMATION_SPECS = {
    "caustics": ("CausticsAnimationElement", 40),
    "clockwork": ("ClockworkAnimationElement", 60),
    "interference": ("InterferenceAnimationElement", 75),
    "julia": ("JuliaAnimationElement", 790),
    "meatballs": ("MetaballsAnimationElement", 155),
    "plasma": ("PlasmaAnimationElement", 75),
    "ripples": ("RipplesAnimationElement", 95),
    "spectral": ("SpectralAnimationElement", 105),
    "spiral": ("SpiralAnimationElement", 65),
    "tunnel": ("TunnelAnimationElement", 65),
    "voronoi": ("VoronoiAnimationElement", 70),
    "wave": ("WaveAnimationElement", 70),
    "kaleidoscope": ("KaleidoscopeAnimationElement", 88),
    "lavalamp": ("LavaLampAnimationElement", 85),
    "morph": ("MorphAnimationElement", 60),
    "shadows": ("ShadowsAnimationElement", 75),
    "topo": ("TopoAnimationElement", 85),
    "truchet": ("TruchetAnimationElement", 85),
    "blackhole": ("BlackholeAnimationElement", 85),
    "fire": ("FireAnimationElement", 140),
    "frizzle": ("FrizzleAnimationElement", 90),
    "lorenz": ("LorenzAnimationElement", 240),
    "matrix": ("MatrixAnimationElement", 110),
    "splatter": ("SplatterAnimationElement", 180),
    "stars": ("StarsAnimationElement", 90),
}

SOLID_FRAMES = 40  # ~1.3s -> time = 0.165 (clean 3/4 view: ax~24 deg, ay~60 deg)


def find_preview_ttf() -> Path | None:
    """Locate cached Roboto Regular or a system sans TTF for SDF previews."""
    candidates = [
        PROJECT_ROOT / ".esphome" / "font" / "Roboto@400@False@v1.ttf",
        Path("/System/Library/Fonts/Supplemental/Arial.ttf"),
        Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"),
    ]
    for path in candidates:
        if path.is_file():
            return path
    return None


def emit_sdf_font_cpp() -> str:
    """Render an SDF atlas via FreeType for the preview sheet."""
    import freetype

    ttf = find_preview_ttf()
    if ttf is None:
        raise RuntimeError("No TTF font available for SDF preview generation")
    codepoints = sorted(ord(c) for c in font_mod.DEFAULT_SDF_GLYPHS)
    records, data_bytes, ascent, descent, line_height = font_mod.render_sdf_atlas(
        freetype.Face(str(ttf)), codepoints, atlas_size=24, spread=4
    )
    bytes_str = ", ".join(str(b) for b in data_bytes)
    glyphs_str = ", ".join(
        f"{{{r['code_point']}u, {r['data_offset']}u, {r['advance_q6']}, "
        f"{r['bearing_x']}, {r['bearing_y']}, {r['width']}, {r['height']}}}"
        for r in records
    )
    return (
        f"const uint8_t kSdfData_roboto[] = {{{bytes_str}}};\n"
        f"const SdfGlyph kSdfGlyphs_roboto[] = {{{glyphs_str}}};\n"
        f"const SdfFont kFont_roboto_sdf(kSdfGlyphs_roboto, {len(records)}, "
        f"kSdfData_roboto, 24.0f, 4.0f, {ascent:.6f}f, {descent:.6f}f, "
        f"{line_height:.6f}f);"
    )


# ---------------------------------------------------------------------------
# Color LUTs & config loading
# ---------------------------------------------------------------------------


def _sample_lut(color_scheme_cfg: dict | str, steps: int = 256) -> list[tuple[int, int, int]]:
    scheme_cfg = color_mod.COLOR_SCHEME_SCHEMA(color_scheme_cfg)
    sampler = color_mod._scheme_config_to_sampler(scheme_cfg)
    if steps == 1:
        return [color_mod._hsv_to_rgb8(*sampler(0.0))]
    return [color_mod._hsv_to_rgb8(*sampler(i / (steps - 1))) for i in range(steps)]


def load_configs() -> (
    tuple[dict[str, list[tuple[int, int, int]]], dict[str, tuple[str, list[tuple[int, int, int]]]]]
):
    """Load animations and solid shapes with 256-entry RGB LUTs from animations.yaml."""
    CORE.config = {}
    animations_path = PROJECT_ROOT / "common" / "animations.yaml"
    with open(animations_path, encoding="utf-8") as f:
        entries = yaml.safe_load(f)

    anim_palettes: dict[str, list[tuple[int, int, int]]] = {}
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]] = {}

    for entry in entries:
        anim_type = entry.get("type", "")
        if anim_type == "solid_animation":
            shape_name = entry.get("shape", "icosahedron")
            mode = str(entry.get("mode", "hidden")).upper()
            if shape_name not in shape_configs:
                shape_configs[shape_name] = (mode, _sample_lut(entry["color_scheme"]))
        elif anim_type == "custom_animation":
            continue
        elif anim_type.endswith("_animation"):
            short_name = anim_type.removesuffix("_animation")
            if short_name not in anim_palettes:
                anim_palettes[short_name] = _sample_lut(entry["color_scheme"])

    missing_anims = set(ANIMATION_SPECS) - set(anim_palettes)
    if missing_anims:
        raise RuntimeError(
            f"Missing animations in common/animations.yaml: {sorted(missing_anims)}"
        )

    expected_shapes = {s for _, group in SHAPE_GROUPS for s in group}
    missing_shapes = expected_shapes - set(shape_configs)
    if missing_shapes:
        raise RuntimeError(
            f"Missing solid_animation shapes in common/animations.yaml: {sorted(missing_shapes)}"
        )
    return anim_palettes, shape_configs


# ---------------------------------------------------------------------------
# C++ renderer generation & compilation
# ---------------------------------------------------------------------------


def generate_cpp_renderer(
    anim_palettes: dict[str, list[tuple[int, int, int]]],
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    out_dir: Path,
    tile_px: int = 32,
) -> tuple[str, list[str]]:
    """Build C++ source that renders all element previews to raw RGB files."""
    palette_defs = []
    mesh_defs = []
    render_calls = []
    output_keys: list[str] = []

    def add_palette(name: str, cfg: dict | str, steps: int = 256) -> None:
        lut = _sample_lut(cfg, steps=steps)
        colors = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in lut)
        palette_defs.append(
            f"const Color kPal_{name}[{len(lut)}] = {{{colors}}};\n"
            f"const ColorScheme kScheme_{name}(kPal_{name}, {len(lut)});"
        )

    def reg(key: str) -> str:
        output_keys.append(key)
        return (out_dir / f"{key}.rgb").as_posix()

    # 1. Animations & 3D shapes
    for name, (cpp_class, frames) in ANIMATION_SPECS.items():
        add_palette_raw = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in anim_palettes[name])
        palette_defs.append(
            f"const Color kPal_{name}[256] = {{{add_palette_raw}}};\n"
            f"const ColorScheme kScheme_{name}(kPal_{name}, 256);"
        )
        out_path = reg(name)
        render_calls.append(
            f'  render_animation<{cpp_class}>("{out_path}", kScheme_{name}, {frames});'
        )

    for shape_name, (mode, lut) in shape_configs.items():
        colors = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in lut)
        palette_defs.append(
            f"const Color kShapePal_{shape_name}[256] = {{{colors}}};\n"
            f"const ColorScheme kShapeScheme_{shape_name}(kShapePal_{shape_name}, 256);"
        )
        mesh = animation_data.SHAPE_DATA[shape_name]
        face_edges = animation_data.compute_face_edges(mesh)
        verts_str = ", ".join(f"{{{v[0]:.6f}f, {v[1]:.6f}f, {v[2]:.6f}f}}" for v in mesh["verts"])
        edges_str = ", ".join(f"{{{e[0]}, {e[1]}}}" for e in mesh["edges"])
        faces_str = ", ".join(f"{{{f[0]}, {f[1]}, {f[2]}}}" for f in mesh["faces"])
        norms_str = ", ".join(f"{{{n[0]:.6f}f, {n[1]:.6f}f, {n[2]:.6f}f}}" for n in mesh["normals"])
        fedges_str = ", ".join(f"{{{fe[0]}, {fe[1]}, {fe[2]}}}" for fe in face_edges)
        mesh_defs.append(
            f"const Vec3 kVerts_{shape_name}[] = {{{verts_str}}};\n"
            f"const Edge kEdges_{shape_name}[] = {{{edges_str}}};\n"
            f"const Face kFaces_{shape_name}[] = {{{faces_str}}};\n"
            f"const Vec3 kNorms_{shape_name}[] = {{{norms_str}}};\n"
            f"const FaceEdges kFEdges_{shape_name}[] = {{{fedges_str}}};"
        )
        out_path = reg(f"shape_{shape_name}")
        render_calls.append(
            f'  render_solid("{out_path}", kShapeScheme_{shape_name}, SolidMode::{mode},\n'
            f"               kVerts_{shape_name}, {len(mesh['verts'])},\n"
            f"               kEdges_{shape_name}, {len(mesh['edges'])},\n"
            f"               kFaces_{shape_name}, kNorms_{shape_name}, kFEdges_{shape_name},\n"
            f"               {len(mesh['faces'])}, {SOLID_FRAMES});"
        )

    ico_mesh = animation_data.SHAPE_DATA["icosahedron"]
    for mode_key, cpp_mode in (("wire", "WIRE"), ("hidden", "HIDDEN"), ("solid", "SOLID")):
        out_path = reg(f"solid_{mode_key}")
        render_calls.append(
            f'  render_solid("{out_path}", kShapeScheme_icosahedron, SolidMode::{cpp_mode},\n'
            f"               kVerts_icosahedron, {len(ico_mesh['verts'])},\n"
            f"               kEdges_icosahedron, {len(ico_mesh['edges'])},\n"
            f"               kFaces_icosahedron, kNorms_icosahedron, kFEdges_icosahedron,\n"
            f"               {len(ico_mesh['faces'])}, {SOLID_FRAMES});"
        )

    # Extra palettes for Rectangle, Composition, Transitions, Delegates
    add_palette("cyan_solid", "#00a8e8", steps=1)
    add_palette("cyan_border", "#00e5ff", steps=1)
    add_palette("amber_border", "#ff8f00", steps=1)
    add_palette("navy_fill", "#0d1b2a", steps=1)
    add_palette("bar_track", "#142638", steps=1)
    add_palette("bar_seg_bg", "#202026", steps=1)
    add_palette("bar_danger_orange", "#ff9800", steps=1)
    add_palette("white_solid", "#ffffff", steps=1)
    add_palette("slate_border", "#455a64", steps=1)
    add_palette("flex_red", "#ef5350", steps=1)
    add_palette("flex_green", "#66bb6a", steps=1)
    add_palette("flex_blue", "#42a5f5", steps=1)
    add_palette("flex_purple", "#ab47bc", steps=1)
    add_palette("flex_teal", "#26c6da", steps=1)
    add_palette("flex_orange", "#ffa726", steps=1)
    add_palette("flex_coral", "#ff7043", steps=1)
    add_palette("flex_yellow", "#ffca28", steps=1)
    add_palette("header_blue", "#1565c0", steps=1)

    add_palette("grad_cyan", {"type": "gradient", "from": "#001030", "to": "#00e5ff"})
    add_palette("grad_amber", {"type": "gradient", "from": "#3e1000", "to": "#ff8f00"})
    add_palette("grad_magenta", {"type": "gradient", "from": "#1a0033", "to": "#ff00aa"})
    add_palette("grad_sun", {"type": "gradient", "from": "#ffe066", "to": "#c92a2a"})
    add_palette("grad_sky", {"type": "gradient", "from": "#4fc3f7", "to": "#0d47a1"})
    add_palette("grad_plasma", {"type": "gradient", "from": "#001b3a", "to": "#00e5ff"})
    add_palette(
        "grad_cyan_white",
        {
            "type": "sequence",
            "schemes": [
                {"type": "gradient", "from": "#001030", "to": "#00e5ff"},
                {"type": "gradient", "from": "#00e5ff", "to": "#ffffff"},
            ],
        },
    )
    add_palette("rainbow_conic", {"type": "rainbow"})

    fonts_block = emit_sdf_font_cpp()

    # Register output keys for non-animation sheets
    for _, items in TEXT_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in IMAGE_GROUPS:
        for key, _ in items:
            reg(key)
    for cond, _ in WEATHER_CONDITIONS_DAY:
        reg(f"weather_day_{cond}")
    for cond, _ in WEATHER_CONDITIONS_NIGHT:
        reg(f"weather_night_{cond}")
    for _, items in CLOCK_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in RECTANGLE_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in BAR_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in CUSTOM_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in COMPOSITION_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in TRANSITION_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in DELEGATE_GROUPS:
        for key, _ in items:
            reg(key)

    weather_day_calls = "\n".join(
        f'  render_weather("{ (out_dir / f"weather_day_{cond}.rgb").as_posix() }", '
        f'"{cond}", false);'
        for cond, _ in WEATHER_CONDITIONS_DAY
    )
    weather_night_calls = "\n".join(
        f'  render_weather("{ (out_dir / f"weather_night_{cond}.rgb").as_posix() }", '
        f'"{cond}", true);'
        for cond, _ in WEATHER_CONDITIONS_NIGHT
    )

    out_dir_str = out_dir.as_posix()
    palettes_block = "\n".join(palette_defs)
    meshes_block = "\n".join(mesh_defs)
    calls_block = "\n".join(render_calls)

    cpp = f"""#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>

#include "animation_3d.h"
#include "animation_element.h"
#include "animation_sdf.h"
#include "animation_shader.h"
#include "animation_simulation.h"
#include "bar_element.h"
#include "canvas.h"
#include "clock_element.h"
#include "color.h"
#include "container_element.h"
#include "delegate_element.h"
#include "esphome/components/image/image.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/core/color.h"
#include "font.h"
#include "geometry.h"
#include "image_element.h"
#include "mocks/test_helpers.h"
#include "rectangle_element.h"
#include "select_element.h"
#include "text_element.h"
#include "weather_element.h"

namespace esphome::test {{
uint32_t g_mock_millis = 1000;
std::deque<uint32_t> g_mock_random_queue;
uint32_t g_mock_random_state = 42;
}}  // namespace esphome::test

namespace {{

using esphome::Color;
using esphome::ESPTime;
using esphome::elements::Align;
using esphome::elements::Anchor;
using esphome::elements::BarDirection;
using esphome::elements::BarElement;
using esphome::elements::BlackholeAnimationElement;
using esphome::elements::BlendMode;
using esphome::elements::Canvas;
using esphome::elements::CausticsAnimationElement;
using esphome::elements::ClockElement;
using esphome::elements::ClockOptions;
using esphome::elements::ClockworkAnimationElement;
using esphome::elements::ColorScheme;
using esphome::elements::CustomAnimationElement;
using esphome::elements::TextElement;
using esphome::elements::Edge;
using esphome::elements::Element;
using esphome::elements::Face;
using esphome::elements::FaceEdges;
using esphome::elements::FireAnimationElement;
using esphome::elements::FlexDirection;
using esphome::elements::FlexElement;
using esphome::elements::FlexItem;
using esphome::elements::FrameContext;
using esphome::elements::FrizzleAnimationElement;
using esphome::elements::GradientDirection;
using esphome::elements::ImageElement;
using esphome::elements::Insets;
using esphome::elements::InterferenceAnimationElement;
using esphome::elements::JuliaAnimationElement;
using esphome::elements::JustifyContent;
using esphome::elements::KaleidoscopeAnimationElement;
using esphome::elements::LavaLampAnimationElement;
using esphome::elements::LorenzAnimationElement;
using esphome::elements::MatrixAnimationElement;
using esphome::elements::MetaballsAnimationElement;
using esphome::elements::MorphAnimationElement;
using esphome::elements::OverlayElement;
using esphome::elements::OverlayItem;
using esphome::elements::PaddingElement;
using esphome::elements::PlasmaAnimationElement;
using esphome::elements::Rect;
using esphome::elements::RectangleElement;
using esphome::elements::RipplesAnimationElement;
using esphome::elements::ScrollMode;
using esphome::elements::SdfFont;
using esphome::elements::SdfGlyph;
using esphome::elements::SequenceElement;
using esphome::elements::ShadowsAnimationElement;
using esphome::elements::SolidAnimationElement;
using esphome::elements::SolidMode;
using esphome::elements::SpectralAnimationElement;
using esphome::elements::SpiralAnimationElement;
using esphome::elements::SplatterAnimationElement;
using esphome::elements::StarsAnimationElement;
using esphome::elements::StrokeFont;
using esphome::elements::Surface;
using esphome::elements::SurfacePool;
using esphome::elements::TopoAnimationElement;
using esphome::elements::TransitionEasing;
using esphome::elements::TransitionType;
using esphome::elements::TruchetAnimationElement;
using esphome::elements::TunnelAnimationElement;
using esphome::elements::Vec3;
using esphome::elements::VoronoiAnimationElement;
using esphome::elements::WaveAnimationElement;
using esphome::elements::WeatherElement;
using esphome::image::Image;
using esphome::time::RealTimeClock;

{fonts_block}

{palettes_block}

{meshes_block}

void write_surface_rgb(const char* out_path, const Surface& surf, int size) {{
  std::vector<uint8_t> rgb(size * size * 3);
  size_t idx = 0;
  for (int y = 0; y < size; ++y) {{
    for (int x = 0; x < size; ++x) {{
      Color c = surf.get_pixel(x, y);
      rgb[idx++] = c.r;
      rgb[idx++] = c.g;
      rgb[idx++] = c.b;
    }}
  }}
  FILE* f = std::fopen(out_path, "wb");
  std::fwrite(rgb.data(), 1, rgb.size(), f);
  std::fclose(f);
}}

void render_element_once(const char* out_path, Element& elem, uint32_t ms = 1000) {{
  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  surf.clear({{0, 0, 0, 255}});
  SurfacePool pool;
  Canvas canvas(surf, &pool);
  esphome::test::g_mock_millis = ms;
  elem.update_visibility(true);
  FrameContext ctx;
  ctx.frame_time = ms;
  ctx.dt = 0.033f;
  elem.update_state(ctx);
  elem.draw(canvas, bounds, ctx);
  write_surface_rgb(out_path, surf, kSize);
}}

template <typename T>
void render_animation(const char* out_path, const ColorScheme& scheme, int frames) {{
  esphome::test::g_mock_millis = 1000;
  esphome::test::g_mock_random_state = 42;

  T anim(nullptr, nullptr);
  anim.set_color_scheme(&scheme);
  anim.update_visibility(true);

  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  surf.clear({{0, 0, 0, 255}});
  SurfacePool pool;
  Canvas canvas(surf, &pool);

  for (int i = 0; i < frames; ++i) {{
    esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 33u;
    surf.clear({{0, 0, 0, 255}});
    FrameContext ctx;
    ctx.frame_time = esphome::test::g_mock_millis;
    ctx.dt = 0.033f;
    static_cast<Element&>(anim).draw(canvas, bounds, ctx);
  }}
  write_surface_rgb(out_path, surf, kSize);
}}

void render_solid(const char* out_path, const ColorScheme& scheme, SolidMode mode,
                  const Vec3* verts, size_t num_verts,
                  const Edge* edges, size_t num_edges,
                  const Face* faces, const Vec3* norms, const FaceEdges* fedges,
                  size_t num_faces, int frames) {{
  esphome::test::g_mock_millis = 1000;
  esphome::test::g_mock_random_state = 42;

  SolidAnimationElement anim(nullptr, nullptr);
  anim.set_color_scheme(&scheme);
  anim.set_mode(mode);
  anim.set_points(verts, num_verts);
  anim.set_edges(edges, num_edges);
  anim.set_faces(faces, norms, num_faces);
  anim.set_face_edges(fedges);
  anim.update_visibility(true);

  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  surf.clear({{0, 0, 0, 255}});
  SurfacePool pool;
  Canvas canvas(surf, &pool);

  for (int i = 0; i < frames; ++i) {{
    esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 33u;
    surf.clear({{0, 0, 0, 255}});
    FrameContext ctx;
    ctx.frame_time = esphome::test::g_mock_millis;
    ctx.dt = 0.033f;
    static_cast<Element&>(anim).draw(canvas, bounds, ctx);
  }}
  write_surface_rgb(out_path, surf, kSize);
}}

void render_weather(const char* out_path, const char* condition, bool night) {{
  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  surf.clear({{0, 0, 0, 255}});
  SurfacePool pool;
  Canvas canvas(surf, &pool);

  WeatherElement w(nullptr, nullptr);
  w.set_condition(std::string(condition));
  w.set_night(night);
  w.set_speed(1.0f);

  esphome::test::g_mock_millis = 1000;
  w.update_visibility(true);
  // Advance to t = 0.70s where lightning flash peaks and rain/snow are mid-motion.
  esphome::test::g_mock_millis = 1700;
  FrameContext ctx;
  ctx.frame_time = 1700;
  ctx.dt = 0.70f;
  w.draw(canvas, bounds, ctx);
  write_surface_rgb(out_path, surf, kSize);
}}

// ---------------------------------------------------------------------------
// Pixel-art cat sprite for ImageElement previews
// ---------------------------------------------------------------------------

Color cat_palette(char c) {{
  switch (c) {{
    case 'K': return Color(28, 22, 20, 255);     // dark outline
    case 'O': return Color(245, 146, 48, 255);   // orange fur
    case 'D': return Color(196, 98, 24, 255);    // tabby stripe
    case 'P': return Color(255, 158, 176, 255);  // pink ear/nose
    case 'W': return Color(252, 248, 240, 255);  // cream muzzle/chest
    case 'G': return Color(102, 224, 96, 255);   // bright green eye
    default:  return Color(0, 0, 0, 0);          // transparent
  }}
}}

Image make_cat_image_16() {{
  static const char* kCat16[16] = {{
      "................",
      "..KK........KK..",
      ".KPKK......KKPK.",
      ".KOPKKKKKKKKPOK.",
      ".KOOOOODDOOOOOK.",
      "KOOOKOOOKOOOKOO.",
      "KOOGKOOOKOOOGKO.",
      "KOOOOOOPPOOOOOK.",
      ".KOOOWWWWWWOOK..",
      "..KKKWWWWWWKKK..",
      "...KOOWWWWOOKK..",
      "..KOOOWWWWOOKOK.",
      "..KOODWWWWDOOKK.",
      "..KOOOWWWWOOK...",
      "...KKK.KK.KKK...",
      "................",
  }};
  Image img(16, 16);
  img.set_has_transparency(true);
  for (int y = 0; y < 16; ++y) {{
    for (int x = 0; x < 16; ++x) {{
      img.set_pixel_raw(x, y, cat_palette(kCat16[y][x]));
    }}
  }}
  return img;
}}

Image make_cat_image_32() {{
  Image small = make_cat_image_16();
  Image big(32, 32);
  big.set_has_transparency(true);
  for (int y = 0; y < 32; ++y) {{
    for (int x = 0; x < 32; ++x) {{
      big.set_pixel_raw(x, y, small.get_pixel(x / 2, y / 2));
    }}
  }}
  return big;
}}

// ---------------------------------------------------------------------------
// Text, Image, Clock, Rectangle, Custom, Composition, Transitions, Delegates
// ---------------------------------------------------------------------------

void render_text_previews() {{
  // 1. static
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(8.5f);
    el.set_color(Color(0, 229, 255));
    el.set_text("HELLO");
    render_element_once("{out_dir_str}/text_static.rgb", el);
  }}
  // 2. lambda
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(8.5f);
    el.set_color(Color(255, 152, 0));
    el.set_lambda([](TextElement&) -> std::string {{ return "21.5°C"; }});
    render_element_once("{out_dir_str}/text_dynamic.rgb", el);
  }}
  // 4. background_color
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(9.0f);
    el.set_color(Color::WHITE);
    el.set_background_color(Color(21, 101, 192));
    el.set_text("LIVE");
    render_element_once("{out_dir_str}/text_bg.rgb", el);
  }}
  // 5. anchor & align
  {{
    TextElement top(nullptr, nullptr);
    top.set_font(&kFont_roboto_sdf);
    top.set_font_size(8.5f);
    top.set_color(Color(128, 203, 196));
    top.set_anchor(Anchor{{.offset = {{2, 3}}, .fraction = {{0.0f, 0.0f}}}});
    top.set_align(Align::TOP_LEFT);
    top.set_text("TOP");

    TextElement btm(nullptr, nullptr);
    btm.set_font(&kFont_roboto_sdf);
    btm.set_font_size(8.5f);
    btm.set_color(Color(255, 204, 128));
    btm.set_anchor(Anchor{{.offset = {{-2, -3}}, .fraction = {{1.0f, 1.0f}}}});
    btm.set_align(Align::BOTTOM_RIGHT);
    btm.set_text("BTM");

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&top);
    ov.add_element(&btm);
    render_element_once("{out_dir_str}/text_align.rgb", ov);
  }}
  // 6. scrolling
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(9.0f);
    el.set_color(Color(206, 147, 216));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_speed(14.0f);
    el.set_text("HELLO WORLD");

    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    esphome::test::g_mock_millis = 1000;
    el.update_visibility(true);
    for (int step = 0; step <= 26; ++step) {{
      esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(step) * 100u;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx;
      ctx.frame_time = esphome::test::g_mock_millis;
      ctx.dt = 0.1f;
      el.draw(canvas, bounds, ctx);
    }}
    write_surface_rgb("{out_dir_str}/text_scroll.rgb", surf, kSize);
  }}
  // 7. stroke font
  {{
    TextElement top(nullptr, nullptr);
    top.set_font(&StrokeFont::instance());
    top.set_font_size(11.0f);
    top.set_color(Color(0, 229, 255));
    top.set_anchor(Anchor{{.offset = {{0, 4}}, .fraction = {{0.5f, 0.0f}}}});
    top.set_align(Align::TOP_CENTER);
    top.set_text("ABC");

    TextElement btm(nullptr, nullptr);
    btm.set_font(&StrokeFont::instance());
    btm.set_font_size(9.0f);
    btm.set_color(Color(255, 213, 79));
    btm.set_anchor(Anchor{{.offset = {{0, -4}}, .fraction = {{0.5f, 1.0f}}}});
    btm.set_align(Align::BOTTOM_CENTER);
    btm.set_text("21.4°");

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&top);
    ov.add_element(&btm);
    render_element_once("{out_dir_str}/text_stroke.rgb", ov);
  }}
  // 8. sdf roboto
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(10.0f);
    el.set_color(Color(230, 244, 255));
    el.set_text("21.4°");
    render_element_once("{out_dir_str}/text_sdf.rgb", el);
  }}
  // 9. sdf gradient
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(10.5f);
    el.set_color_scheme(&kScheme_grad_sun);
    el.set_color_direction(GradientDirection::HORIZONTAL);
    el.set_text("21.4°");
    render_element_once("{out_dir_str}/text_sdf_gradient.rgb", el);
  }}
  // 10. sdf outline over card
  {{
    RectangleElement card(nullptr, nullptr);
    card.set_fill_scheme(&kScheme_grad_sky);
    card.set_fill_direction(GradientDirection::VERTICAL);

    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(10.0f);
    el.set_color(Color(255, 255, 255));
    el.set_outline_color(Color(5, 10, 25));
    el.set_outline_width(0.6f);
    el.set_text("21.4°");

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&card);
    ov.add_element(&el);
    render_element_once("{out_dir_str}/text_sdf_outline.rgb", ov);
  }}
  // 11. sdf glow
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&StrokeFont::instance());
    el.set_font_size(13.0f);
    el.set_color(Color(180, 245, 255));
    el.set_glow_color(Color(0, 140, 255));
    el.set_glow_radius(3.0f);
    el.set_glow_alpha(0.85f);
    el.set_text("HI!");
    render_element_once("{out_dir_str}/text_sdf_glow.rgb", el);
  }}
}}

void render_image_previews() {{
  Image cat16 = make_cat_image_16();
  Image cat32 = make_cat_image_32();

  // 1. native 16x16 centered
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat16);
    render_element_once("{out_dir_str}/image_native.rgb", el);
  }}
  // 2. top left
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat16);
    el.set_anchor(Anchor{{.offset = {{1, 1}}, .fraction = {{0.0f, 0.0f}}}});
    el.set_align(Align::TOP_LEFT);
    render_element_once("{out_dir_str}/image_top_left.rgb", el);
  }}
  // 3. bottom right
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat16);
    el.set_anchor(Anchor{{.offset = {{-1, -1}}, .fraction = {{1.0f, 1.0f}}}});
    el.set_align(Align::BOTTOM_RIGHT);
    render_element_once("{out_dir_str}/image_bottom_right.rgb", el);
  }}
  // 4. scale 1.5x
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat16);
    el.set_scale(1.5f);
    render_element_once("{out_dir_str}/image_scale_up.rgb", el);
  }}
  // 5. scale 0.5x (32x32 downscaled to 16x16)
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat32);
    el.set_scale(0.5f);
    render_element_once("{out_dir_str}/image_scale_down.rgb", el);
  }}
}}

ClockOptions make_clock_opt(float start, float end, float width, float tip_width,
                            float tip_radius, Color col, bool visible) {{
  ClockOptions opt;
  opt.start = start;
  opt.end = end;
  opt.width = width;
  opt.tip_width = tip_width;
  opt.tip_radius = tip_radius;
  opt.color = col;
  opt.visible = visible;
  opt.smooth = false;
  opt.pause_ms = 0;
  return opt;
}}

void apply_default_clock(ClockElement& c, RealTimeClock& rtc) {{
  c.set_time(&rtc);
  c.set_minute_markers(make_clock_opt(0.88f, 0.96f, 0.025f, 0.025f, 0.0f, Color(204, 204, 204), false));
  c.set_hour_markers(make_clock_opt(0.72f, 0.96f, 0.070f, 0.070f, 0.0f, Color::WHITE, true));
  c.set_quarter_markers(make_clock_opt(0.72f, 0.96f, 0.070f, 0.070f, 0.0f, Color::WHITE, true));
  c.set_second_hand(make_clock_opt(-0.30f, 0.65f, 0.032f, 0.028f, 0.105f, Color(229, 25, 25), true));
  c.set_minute_hand(make_clock_opt(-0.24f, 0.90f, 0.095f, 0.062f, 0.0f, Color::WHITE, true));
  c.set_hour_hand(make_clock_opt(-0.22f, 0.62f, 0.115f, 0.085f, 0.0f, Color::WHITE, true));
}}

void render_clock_previews() {{
  RealTimeClock rtc;
  rtc.set_time(ESPTime{{.second = 35, .minute = 9, .hour = 10, .valid = true}});

  // 1. default
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    render_element_once("{out_dir_str}/clock_default.rgb", c);
  }}
  // 2. dial & border
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    c.set_background_color(Color(13, 27, 42));
    c.set_border_color(Color(79, 195, 247));
    c.set_border_width(0.06f);
    render_element_once("{out_dir_str}/clock_dial_border.rgb", c);
  }}
  // 3. minute ticks (elements.yaml theme)
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    Color blue800(21, 101, 192);
    Color gray300(224, 224, 224);
    c.set_minute_markers(make_clock_opt(0.88f, 0.96f, 0.025f, 0.025f, 0.0f, blue800, true));
    c.set_hour_markers(make_clock_opt(0.72f, 0.96f, 0.070f, 0.070f, 0.0f, blue800, true));
    c.set_quarter_markers(make_clock_opt(0.72f, 0.96f, 0.070f, 0.070f, 0.0f, blue800, true));
    c.set_second_hand(make_clock_opt(-0.30f, 0.65f, 0.032f, 0.028f, 0.105f, Color(198, 40, 40), true));
    c.set_minute_hand(make_clock_opt(-0.24f, 0.90f, 0.095f, 0.062f, 0.0f, gray300, true));
    c.set_hour_hand(make_clock_opt(-0.22f, 0.62f, 0.115f, 0.085f, 0.0f, gray300, true));
    render_element_once("{out_dir_str}/clock_minute_ticks.rgb", c);
  }}
  // 4. light dial (railway style)
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    Color dark(20, 28, 38);
    c.set_background_color(Color(236, 239, 241));
    c.set_border_color(Color(55, 71, 79));
    c.set_border_width(0.06f);
    c.set_hour_markers(make_clock_opt(0.72f, 0.94f, 0.070f, 0.070f, 0.0f, dark, true));
    c.set_quarter_markers(make_clock_opt(0.70f, 0.94f, 0.080f, 0.080f, 0.0f, dark, true));
    c.set_minute_hand(make_clock_opt(-0.24f, 0.88f, 0.095f, 0.062f, 0.0f, dark, true));
    c.set_hour_hand(make_clock_opt(-0.22f, 0.60f, 0.115f, 0.085f, 0.0f, dark, true));
    render_element_once("{out_dir_str}/clock_light.rgb", c);
  }}
  // 5. minimal amber/gold
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    Color gold(255, 179, 0);
    Color warm(255, 243, 224);
    c.set_background_color(Color(26, 20, 8));
    c.set_border_color(gold);
    c.set_border_width(0.05f);
    c.set_hour_markers(make_clock_opt(0.80f, 0.94f, 0.045f, 0.045f, 0.0f, Color(140, 100, 20), true));
    c.set_quarter_markers(make_clock_opt(0.72f, 0.94f, 0.075f, 0.075f, 0.0f, gold, true));
    c.set_second_hand(make_clock_opt(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, gold, false));
    c.set_minute_hand(make_clock_opt(-0.20f, 0.86f, 0.090f, 0.055f, 0.0f, warm, true));
    c.set_hour_hand(make_clock_opt(-0.18f, 0.58f, 0.110f, 0.080f, 0.0f, warm, true));
    c.set_center_color(gold);
    render_element_once("{out_dir_str}/clock_minimal.rgb", c);
  }}
}}

void render_rectangle_previews() {{
  // Fills & Gradients
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_cyan_solid);
    render_element_once("{out_dir_str}/rect_solid.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_grad_cyan);
    r.set_fill_direction(GradientDirection::HORIZONTAL);
    render_element_once("{out_dir_str}/rect_horiz.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_grad_amber);
    r.set_fill_direction(GradientDirection::VERTICAL);
    render_element_once("{out_dir_str}/rect_vert.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_grad_magenta);
    r.set_fill_direction(GradientDirection::DIAGONAL);
    render_element_once("{out_dir_str}/rect_diag.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_grad_sun);
    r.set_fill_direction(GradientDirection::RADIAL);
    render_element_once("{out_dir_str}/rect_radial.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_rainbow_conic);
    r.set_fill_direction(GradientDirection::CONIC);
    render_element_once("{out_dir_str}/rect_conic.rgb", r);
  }}

  // Borders & Corners
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_border_scheme(&kScheme_cyan_border);
    r.set_border_width(1);
    render_element_once("{out_dir_str}/rect_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_border_scheme(&kScheme_amber_border);
    r.set_border_width(3);
    render_element_once("{out_dir_str}/rect_thick_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_grad_cyan);
    r.set_fill_direction(GradientDirection::DIAGONAL);
    r.set_border_radius(8);
    render_element_once("{out_dir_str}/rect_rounded.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_navy_fill);
    r.set_border_scheme(&kScheme_cyan_border);
    r.set_border_width(2);
    r.set_border_radius(6);
    render_element_once("{out_dir_str}/rect_fill_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_grad_cyan);
    r.set_fill_direction(GradientDirection::DIAGONAL);
    r.set_border_scheme(&kScheme_rainbow_conic);
    r.set_border_direction(GradientDirection::CONIC);
    r.set_border_width(2);
    r.set_border_radius(6);
    render_element_once("{out_dir_str}/rect_conic_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.set_fill_scheme(&kScheme_grad_sky);
    r.set_fill_direction(GradientDirection::RADIAL);
    r.set_border_scheme(&kScheme_white_solid);
    r.set_border_width(2);
    r.set_border_radius(16);
    render_element_once("{out_dir_str}/rect_circle.rgb", r);
  }}
}}

void render_bar_previews() {{
  auto wrap_h = [](BarElement& b) -> PaddingElement {{
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{12, 2, 12, 2}});
    pad.set_element(&b);
    return pad;
  }};
  // 1. solid
  {{
    BarElement b(nullptr, nullptr);
    b.set_fill_scheme(&kScheme_cyan_solid);
    b.set_background_scheme(&kScheme_bar_track);
    b.set_value(0.65f);
    auto p = wrap_h(b);
    render_element_once("{out_dir_str}/bar_solid.rgb", p);
  }}
  // 2. gradient
  {{
    BarElement b(nullptr, nullptr);
    b.set_fill_scheme(&kScheme_grad_cyan_white);
    b.set_background_scheme(&kScheme_bar_track);
    b.set_value(0.75f);
    auto p = wrap_h(b);
    render_element_once("{out_dir_str}/bar_gradient.rgb", p);
  }}
  // 3. leading tip
  {{
    BarElement b(nullptr, nullptr);
    b.set_fill_scheme(&kScheme_cyan_solid);
    b.set_background_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(2.0f);
    b.set_value(0.68f);
    auto p = wrap_h(b);
    render_element_once("{out_dir_str}/bar_tip.rgb", p);
  }}
  // 4. vertical
  {{
    BarElement b(nullptr, nullptr);
    b.set_direction(BarDirection::VERTICAL);
    b.set_fill_direction(GradientDirection::VERTICAL);
    b.set_fill_scheme(&kScheme_grad_amber);
    b.set_background_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(2.0f);
    b.set_value(0.70f);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{2, 12, 2, 12}});
    pad.set_element(&b);
    render_element_once("{out_dir_str}/bar_vertical.rgb", pad);
  }}
  // 5. reversed
  {{
    BarElement b(nullptr, nullptr);
    b.set_reverse(true);
    b.set_fill_scheme(&kScheme_grad_magenta);
    b.set_background_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(2.0f);
    b.set_value(0.60f);
    auto p = wrap_h(b);
    render_element_once("{out_dir_str}/bar_reversed.rgb", p);
  }}
  // 6. rounded pill
  {{
    BarElement b(nullptr, nullptr);
    b.set_fill_scheme(&kScheme_grad_cyan);
    b.set_background_scheme(&kScheme_bar_track);
    b.set_border_radius(4);
    b.set_value(0.72f);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_element_once("{out_dir_str}/bar_rounded.rgb", pad);
  }}
  // 7. 5-seg danger meter
  {{
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(5.0f);
    b.set_segments(5);
    b.set_gap(1);
    b.set_fill_scheme(&kScheme_bar_danger_orange);
    b.set_background_scheme(&kScheme_bar_seg_bg);
    b.set_value(3.0f);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_element_once("{out_dir_str}/bar_seg_danger.rgb", pad);
  }}
  // 8. 8-seg vertical gradient meter
  {{
    BarElement b(nullptr, nullptr);
    b.set_direction(BarDirection::VERTICAL);
    b.set_fill_direction(GradientDirection::VERTICAL);
    b.set_min(0.0f);
    b.set_max(8.0f);
    b.set_segments(8);
    b.set_gap(1);
    b.set_fill_scheme(&kScheme_rainbow_conic);
    b.set_background_scheme(&kScheme_bar_seg_bg);
    b.set_value(6.0f);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{2, 10, 2, 10}});
    pad.set_element(&b);
    render_element_once("{out_dir_str}/bar_seg_grad.rgb", pad);
  }}
}}

void render_custom_previews() {{
  // 1. Default Lissajous curve (warmed up over 1.2s)
  {{
    CustomAnimationElement el(nullptr, nullptr);
    esphome::test::g_mock_millis = 1000;
    el.update_visibility(true);
    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    for (int i = 0; i <= 40; ++i) {{
      esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 30u;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx;
      ctx.frame_time = esphome::test::g_mock_millis;
      ctx.dt = 0.03f;
      static_cast<Element&>(el).draw(canvas, bounds, ctx);
    }}
    write_surface_rgb("{out_dir_str}/custom_default.rgb", surf, kSize);
  }}
  // 2. Sunny branch from README example (yellow filled circle)
  {{
    CustomAnimationElement el(nullptr, nullptr);
    el.set_draw([](CustomAnimationElement&, Canvas& canvas,
                   const Rect<float>& bounds, float) {{
      canvas.fill_circle(bounds.center(), 8.0f, Color(255, 255, 0));
    }});
    render_element_once("{out_dir_str}/custom_sunny.rgb", el);
  }}
  // 3. Cloudy/else branch from README example (blue filled rectangle)
  {{
    CustomAnimationElement el(nullptr, nullptr);
    el.set_draw([](CustomAnimationElement&, Canvas& canvas,
                   const Rect<float>& bounds, float) {{
      const float cx = bounds.x + bounds.w * 0.5f;
      const float cy = bounds.y + bounds.h * 0.5f;
      canvas.fill_rect({{cx - 8.0f, cy - 8.0f, 16.0f, 16.0f}}, Color(0, 0, 255));
    }});
    render_element_once("{out_dir_str}/custom_cloudy.rgb", el);
  }}
}}

void render_composition_previews() {{
  // 1. horizontal
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    a.set_fill_scheme(&kScheme_flex_red);
    b.set_fill_scheme(&kScheme_flex_green);
    c.set_fill_scheme(&kScheme_flex_blue);
    FlexElement flex(nullptr, nullptr);
    flex.set_direction(FlexDirection::ROW);
    flex.set_gap(1);
    flex.add_element(&a, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    flex.add_element(&b, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    flex.add_element(&c, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    render_element_once("{out_dir_str}/comp_horizontal.rgb", flex);
  }}
  // 2. vertical
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    a.set_fill_scheme(&kScheme_flex_red);
    b.set_fill_scheme(&kScheme_flex_green);
    c.set_fill_scheme(&kScheme_flex_blue);
    FlexElement flex(nullptr, nullptr);
    flex.set_direction(FlexDirection::COLUMN);
    flex.set_gap(1);
    flex.add_element(&a, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    flex.add_element(&b, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    flex.add_element(&c, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    render_element_once("{out_dir_str}/comp_vertical.rgb", flex);
  }}
  // 3. flex weights (1 : 2 : 1)
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    a.set_fill_scheme(&kScheme_flex_purple);
    b.set_fill_scheme(&kScheme_flex_teal);
    c.set_fill_scheme(&kScheme_flex_orange);
    FlexElement flex(nullptr, nullptr);
    flex.set_direction(FlexDirection::ROW);
    flex.set_gap(1);
    flex.add_element(&a, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    flex.add_element(&b, FlexItem{{.grow = 2.0f, .shrink = 1.0f, .basis = 0}});
    flex.add_element(&c, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    render_element_once("{out_dir_str}/comp_weights.rgb", flex);
  }}
  // 4. fixed + grow (header + body matching README example)
  {{
    RealTimeClock rtc;
    rtc.set_time(ESPTime{{.second = 35, .minute = 9, .hour = 10, .valid = true}});

    RectangleElement hdr_bg(nullptr, nullptr);
    hdr_bg.set_fill_scheme(&kScheme_header_blue);
    TextElement hdr_txt(nullptr, nullptr);
    hdr_txt.set_font(&kFont_roboto_sdf);
    hdr_txt.set_font_size(9.0f);
    hdr_txt.set_color(Color::WHITE);
    hdr_txt.set_text("TIME");
    OverlayElement hdr(nullptr, nullptr);
    hdr.add_element(&hdr_bg);
    hdr.add_element(&hdr_txt);

    RectangleElement body_bg(nullptr, nullptr);
    body_bg.set_fill_scheme(&kScheme_navy_fill);
    TextElement body_txt(nullptr, nullptr);
    body_txt.set_font(&kFont_roboto_sdf);
    body_txt.set_font_size(12.0f);
    body_txt.set_color(Color(0, 229, 255));
    body_txt.set_lambda([&](TextElement&) -> std::string {{
      auto t = rtc.now();
      return t.is_valid() ? t.strftime("%H:%M") : "";
    }});
    OverlayElement body(nullptr, nullptr);
    body.add_element(&body_bg);
    body.add_element(&body_txt);

    FlexElement flex(nullptr, nullptr);
    flex.set_direction(FlexDirection::COLUMN);
    flex.set_gap(1);
    flex.add_element(&hdr, FlexItem{{.grow = 0.0f, .shrink = 1.0f, .basis = 10}});
    flex.add_element(&body, FlexItem{{.grow = 1.0f, .shrink = 1.0f, .basis = 0}});
    render_element_once("{out_dir_str}/comp_fixed_grow.rgb", flex);
  }}
  // 5. justify center
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    a.set_fill_scheme(&kScheme_flex_coral);
    b.set_fill_scheme(&kScheme_flex_yellow);
    c.set_fill_scheme(&kScheme_flex_green);
    FlexElement flex(nullptr, nullptr);
    flex.set_direction(FlexDirection::ROW);
    flex.set_gap(2);
    flex.set_justify_content(JustifyContent::CENTER);
    flex.add_element(&a, FlexItem{{.grow = 0.0f, .shrink = 1.0f, .basis = 6}});
    flex.add_element(&b, FlexItem{{.grow = 0.0f, .shrink = 1.0f, .basis = 6}});
    flex.add_element(&c, FlexItem{{.grow = 0.0f, .shrink = 1.0f, .basis = 6}});
    render_element_once("{out_dir_str}/comp_justify_center.rgb", flex);
  }}
  // 6. space between
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    a.set_fill_scheme(&kScheme_flex_coral);
    b.set_fill_scheme(&kScheme_flex_yellow);
    c.set_fill_scheme(&kScheme_flex_green);
    FlexElement flex(nullptr, nullptr);
    flex.set_direction(FlexDirection::ROW);
    flex.set_justify_content(JustifyContent::SPACE_BETWEEN);
    flex.add_element(&a, FlexItem{{.grow = 0.0f, .shrink = 1.0f, .basis = 6}});
    flex.add_element(&b, FlexItem{{.grow = 0.0f, .shrink = 1.0f, .basis = 6}});
    flex.add_element(&c, FlexItem{{.grow = 0.0f, .shrink = 1.0f, .basis = 6}});
    render_element_once("{out_dir_str}/comp_space_between.rgb", flex);
  }}
  // 7. overlay stack (wave + padded bordered card + text)
  {{
    WaveAnimationElement wave(nullptr, nullptr);
    wave.set_color_scheme(&kScheme_grad_amber);

    RectangleElement card(nullptr, nullptr);
    card.set_fill_scheme(&kScheme_navy_fill);
    card.set_border_scheme(&kScheme_cyan_border);
    card.set_border_width(1);
    card.set_border_radius(5);
    PaddingElement padded_card(nullptr, nullptr);
    padded_card.set_insets(Insets{{6, 4, 6, 4}});
    padded_card.set_element(&card);

    TextElement label(nullptr, nullptr);
    label.set_font(&kFont_roboto_sdf);
    label.set_font_size(7.0f);
    label.set_color(Color::WHITE);
    label.set_text("OVRL");

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&wave);
    ov.add_element(&padded_card);
    ov.add_element(&label);

    esphome::test::g_mock_millis = 1000;
    ov.update_visibility(true);
    esphome::test::g_mock_millis = 2500;
    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    surf.clear({{0, 0, 0, 255}});
    SurfacePool pool;
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = 2500;
    ctx.dt = 0.033f;
    ov.draw(canvas, bounds, ctx);
    write_surface_rgb("{out_dir_str}/comp_overlay.rgb", surf, kSize);
  }}

  // Blend modes matching example_blends.yaml (wave + padded diagonal rect at 75% alpha)
  struct BlendSpec {{
    const char* name;
    BlendMode mode;
  }};
  constexpr BlendSpec kBlends[] = {{
      {{"normal", BlendMode::NORMAL}},
      {{"add", BlendMode::ADD}},
      {{"screen", BlendMode::SCREEN}},
      {{"multiply", BlendMode::MULTIPLY}},
      {{"lighten", BlendMode::LIGHTEN}},
      {{"darken", BlendMode::DARKEN}},
  }};
  for (const auto& spec : kBlends) {{
    WaveAnimationElement wave(nullptr, nullptr);
    wave.set_color_scheme(&kScheme_grad_amber);

    RectangleElement rect(nullptr, nullptr);
    rect.set_fill_scheme(&kScheme_grad_cyan_white);
    rect.set_fill_direction(GradientDirection::DIAGONAL);
    rect.set_border_radius(4);
    PaddingElement padded(nullptr, nullptr);
    padded.set_insets(Insets{{4, 4, 4, 4}});
    padded.set_element(&rect);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&wave, OverlayItem{{BlendMode::NORMAL, 1.0f}});
    ov.add_element(&padded, OverlayItem{{spec.mode, 192.0f / 255.0f}});

    esphome::test::g_mock_millis = 1000;
    ov.update_visibility(true);
    esphome::test::g_mock_millis = 2500;
    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    surf.clear({{0, 0, 0, 255}});
    SurfacePool pool;
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = 2500;
    ctx.dt = 0.033f;
    ov.draw(canvas, bounds, ctx);
    std::string out = std::string("{out_dir_str}/blend_") + spec.name + ".rgb";
    write_surface_rgb(out.c_str(), surf, kSize);
  }}
}}

void render_transition_previews() {{
  struct TransSpec {{
    const char* name;
    TransitionType type;
    float progress;
  }};
  constexpr TransSpec kTransitions[] = {{
      {{"fade", TransitionType::FADE, 0.5f}},
      {{"fade_black", TransitionType::FADE_BLACK, 0.72f}},
      {{"dissolve", TransitionType::DISSOLVE, 0.5f}},
      {{"checkerboard", TransitionType::CHECKERBOARD, 0.5f}},
      {{"pixelate", TransitionType::PIXELATE, 0.5f}},
      {{"slide_left", TransitionType::SLIDE_LEFT, 0.5f}},
      {{"slide_right", TransitionType::SLIDE_RIGHT, 0.5f}},
      {{"slide_up", TransitionType::SLIDE_UP, 0.5f}},
      {{"slide_down", TransitionType::SLIDE_DOWN, 0.5f}},
      {{"cover_left", TransitionType::COVER_LEFT, 0.5f}},
      {{"cover_right", TransitionType::COVER_RIGHT, 0.5f}},
      {{"cover_up", TransitionType::COVER_UP, 0.5f}},
      {{"cover_down", TransitionType::COVER_DOWN, 0.5f}},
      {{"reveal_left", TransitionType::REVEAL_LEFT, 0.5f}},
      {{"reveal_right", TransitionType::REVEAL_RIGHT, 0.5f}},
      {{"reveal_up", TransitionType::REVEAL_UP, 0.5f}},
      {{"reveal_down", TransitionType::REVEAL_DOWN, 0.5f}},
      {{"wipe_left", TransitionType::WIPE_LEFT, 0.5f}},
      {{"wipe_right", TransitionType::WIPE_RIGHT, 0.5f}},
      {{"wipe_up", TransitionType::WIPE_UP, 0.5f}},
      {{"wipe_down", TransitionType::WIPE_DOWN, 0.5f}},
      {{"wipe_up_left", TransitionType::WIPE_UP_LEFT, 0.5f}},
      {{"wipe_up_right", TransitionType::WIPE_UP_RIGHT, 0.5f}},
      {{"wipe_down_left", TransitionType::WIPE_DOWN_LEFT, 0.5f}},
      {{"wipe_down_right", TransitionType::WIPE_DOWN_RIGHT, 0.5f}},
      {{"split_horizontal_out", TransitionType::SPLIT_HORIZONTAL_OUT, 0.5f}},
      {{"split_horizontal_in", TransitionType::SPLIT_HORIZONTAL_IN, 0.5f}},
      {{"split_vertical_out", TransitionType::SPLIT_VERTICAL_OUT, 0.5f}},
      {{"split_vertical_in", TransitionType::SPLIT_VERTICAL_IN, 0.5f}},
      {{"blinds_horizontal", TransitionType::BLINDS_HORIZONTAL, 0.5f}},
      {{"blinds_vertical", TransitionType::BLINDS_VERTICAL, 0.5f}},
      {{"iris_out", TransitionType::IRIS_OUT, 0.5f}},
      {{"iris_in", TransitionType::IRIS_IN, 0.5f}},
      {{"diamond_out", TransitionType::DIAMOND_OUT, 0.5f}},
      {{"diamond_in", TransitionType::DIAMOND_IN, 0.5f}},
      {{"box_out", TransitionType::BOX_OUT, 0.5f}},
      {{"box_in", TransitionType::BOX_IN, 0.5f}},
      {{"clock_cw", TransitionType::CLOCK_CW, 0.5f}},
      {{"clock_ccw", TransitionType::CLOCK_CCW, 0.5f}},
      {{"zoom_in", TransitionType::ZOOM_IN, 0.5f}},
      {{"zoom_out", TransitionType::ZOOM_OUT, 0.5f}},
      {{"flip_horizontal", TransitionType::FLIP_HORIZONTAL, 0.68f}},
      {{"flip_vertical", TransitionType::FLIP_VERTICAL, 0.68f}},
  }};

  for (const auto& spec : kTransitions) {{
    PlasmaAnimationElement from_el(nullptr, nullptr);
    from_el.set_color_scheme(&kScheme_grad_plasma);

    WaveAnimationElement to_el(nullptr, nullptr);
    to_el.set_color_scheme(&kScheme_grad_amber);

    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(false);
    seq.set_transition(spec.type, 1000, TransitionEasing::LINEAR, true);
    seq.add_element(&from_el);
    seq.add_element(&to_el);

    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;

    esphome::test::g_mock_millis = 1000;
    seq.update_visibility(true);
    // Warm up from_el
    for (int i = 0; i < 40; ++i) {{
      esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 33u;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx;
      ctx.frame_time = esphome::test::g_mock_millis;
      ctx.dt = 0.033f;
      seq.update_state(ctx);
      seq.draw(canvas, bounds, ctx);
    }}

    // Start transition at t = 2500 and capture at configured progress
    esphome::test::g_mock_millis = 2500;
    seq.next();
    const uint32_t capture_ms =
        2500u + static_cast<uint32_t>(std::lround(spec.progress * 1000.0f));
    esphome::test::g_mock_millis = capture_ms;
    surf.clear({{0, 0, 0, 255}});
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = capture_ms;
    ctx.dt = 0.033f;
    seq.update_state(ctx);
    seq.draw(canvas, bounds, ctx);

    std::string out = std::string("{out_dir_str}/trans_") + spec.name + ".rgb";
    write_surface_rgb(out.c_str(), surf, kSize);
  }}
}}

void render_delegate_previews() {{
  struct PadSpec {{
    const char* name;
    Insets insets;
  }};
  constexpr PadSpec kPads[] = {{
      {{"pad_all", Insets{{4, 4, 4, 4}}}},
      {{"pad_horiz", Insets{{0, 6, 0, 6}}}},
      {{"pad_vert", Insets{{6, 0, 6, 0}}}},
      {{"pad_asym", Insets{{2, 6, 8, 4}}}},
  }};

  for (const auto& spec : kPads) {{
    RectangleElement frame(nullptr, nullptr);
    frame.set_border_scheme(&kScheme_slate_border);
    frame.set_border_width(1);

    RectangleElement inner(nullptr, nullptr);
    inner.set_fill_scheme(&kScheme_grad_cyan);
    inner.set_fill_direction(GradientDirection::DIAGONAL);
    inner.set_border_radius(3);

    PaddingElement padded(nullptr, nullptr);
    padded.set_insets(spec.insets);
    padded.set_element(&inner);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&padded);
    ov.add_element(&frame);

    std::string out = std::string("{out_dir_str}/") + spec.name + ".rgb";
    render_element_once(out.c_str(), ov);
  }}
}}

}}  // namespace

int main() {{
{calls_block}
{weather_day_calls}
{weather_night_calls}
  render_text_previews();
  render_image_previews();
  render_clock_previews();
  render_rectangle_previews();
  render_bar_previews();
  render_custom_previews();
  render_composition_previews();
  render_transition_previews();
  render_delegate_previews();
  return 0;
}}
"""
    return cpp, output_keys


def render_all_via_cpp(
    anim_palettes: dict[str, list[tuple[int, int, int]]],
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    out_dir: Path,
    tile_px: int = 32,
) -> dict[str, Image.Image]:
    """Compile and execute the C++ renderer, returning all rendered 32x32 frames."""
    cpp_path = out_dir / "render_previews.cpp"
    bin_path = out_dir / "render_previews"
    cpp_src, output_keys = generate_cpp_renderer(
        anim_palettes, shape_configs, out_dir, tile_px
    )
    cpp_path.write_text(cpp_src, encoding="utf-8")

    cxx = os.environ.get("CXX", "c++")
    sources = [
        "components/elements/element.cpp",
        "components/elements/component.cpp",
        "components/elements/canvas.cpp",
        "components/elements/color.cpp",
        "components/elements/font.cpp",
        "components/elements/text_element.cpp",
        "components/elements/image_element.cpp",
        "components/elements/weather_element.cpp",
        "components/elements/clock_element.cpp",
        "components/elements/rectangle_element.cpp",
        "components/elements/bar_element.cpp",
        "components/elements/container_element.cpp",
        "components/elements/select_element.cpp",
        "components/elements/delegate_element.cpp",
        "components/elements/animation_element.cpp",
        "components/elements/animation_shader.cpp",
        "components/elements/animation_simulation.cpp",
        "components/elements/animation_sdf.cpp",
        "components/elements/animation_3d.cpp",
    ]
    cmd = [
        cxx,
        "-std=c++20",
        "-O2",
        f"-I{PROJECT_ROOT / 'tests' / 'cpp'}",
        f"-I{PROJECT_ROOT / 'tests' / 'cpp' / 'mocks'}",
        f"-I{PROJECT_ROOT / 'components' / 'elements'}",
        *(str(PROJECT_ROOT / s) for s in sources),
        str(cpp_path),
        "-o",
        str(bin_path),
    ]
    subprocess.run(cmd, check=True)
    subprocess.run([str(bin_path)], check=True)

    return {
        key: Image.frombytes("RGB", (tile_px, tile_px), (out_dir / f"{key}.rgb").read_bytes())
        for key in output_keys
    }


# ---------------------------------------------------------------------------
# Sheet composition
# ---------------------------------------------------------------------------


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    """Load Gill Sans (or crisp sans fallback) at the requested point size."""
    candidates = [
        ("/System/Library/Fonts/Supplemental/GillSans.ttc", 1 if bold else 0),
        ("/System/Library/Fonts/HelveticaNeue.ttc", 1 if bold else 0),
        ("/System/Library/Fonts/Helvetica.ttc", 1 if bold else 0),
    ]
    for path, index in candidates:
        if Path(path).exists():
            try:
                return ImageFont.truetype(path, size=size, index=index)
            except OSError:
                return ImageFont.truetype(path, size=size)
    return ImageFont.load_default()


def make_rounded_tile(
    frame: Image.Image, display_size: int, corner_radius: int
) -> Image.Image:
    """Upscale a 32x32 frame nearest-neighbor and apply rounded corners + border."""
    upscaled = frame.resize((display_size, display_size), Image.Resampling.NEAREST).convert(
        "RGBA"
    )
    mask = Image.new("L", (display_size, display_size), 0)
    mask_draw = ImageDraw.Draw(mask)
    mask_draw.rounded_rectangle(
        (0, 0, display_size - 1, display_size - 1), radius=corner_radius, fill=255
    )

    tile = Image.new("RGBA", (display_size, display_size), (0, 0, 0, 0))
    tile.paste(upscaled, (0, 0), mask)

    border_overlay = Image.new("RGBA", (display_size, display_size), (0, 0, 0, 0))
    border_draw = ImageDraw.Draw(border_overlay)
    border_draw.rounded_rectangle(
        (0, 0, display_size - 1, display_size - 1),
        radius=corner_radius,
        outline=(17, 24, 39, 48),
        width=2,
    )
    return Image.alpha_composite(tile, border_overlay)


def wrap_label_lines(
    label: str, font: ImageFont.FreeTypeFont, max_width: int, draw: ImageDraw.ImageDraw
) -> list[str]:
    """Wrap multi-word labels onto at most 2 centered lines if wider than max_width."""
    bbox = draw.textbbox((0, 0), label, font=font)
    if bbox[2] - bbox[0] <= max_width or " " not in label:
        return [label]

    words = label.split(" ")
    best_split = None
    best_max_w = 10**9
    for i in range(1, len(words)):
        line1 = " ".join(words[:i])
        line2 = " ".join(words[i:])
        w1 = draw.textbbox((0, 0), line1, font=font)[2]
        w2 = draw.textbbox((0, 0), line2, font=font)[2]
        max_w = max(w1, w2)
        if max_w < best_max_w:
            best_max_w = max_w
            best_split = [line1, line2]
    return best_split or [label]


def compose_sheet(
    groups: list[tuple[str, list[tuple[str, str]]]],
    frames: dict[str, Image.Image],
    output_path: Path,
    max_cols: int = 7,
) -> None:
    """Arrange grouped rounded 32x32 LED tiles onto a transparent overview PNG."""
    canvas_cols = 7  # Constant canvas width so every sheet renders at identical scale
    tile_size = 224  # 7x crisp pixel-art scale of 32x32
    col_gap = 64
    col_pitch = tile_size + col_gap
    row_gap = 58
    label_gap = 18
    line_height = 26
    title_gap = 46
    group_gap = 78

    pad_x = 104
    pad_top = 48
    pad_bottom = 44

    canvas_w = pad_x * 2 + (canvas_cols - 1) * col_pitch + tile_size

    title_font = load_font(38, bold=True)
    label_font = load_font(22, bold=False)
    scratch_draw = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    max_label_w = col_pitch - 16

    wrapped_labels: dict[str, list[str]] = {}
    y = pad_top
    for group_idx, (group_title, items) in enumerate(groups):
        if group_idx > 0:
            y += group_gap
        if group_title:
            y += 42 + title_gap
        chunks = [items[i : i + max_cols] for i in range(0, len(items), max_cols)]
        for row_idx, chunk in enumerate(chunks):
            if row_idx > 0:
                y += row_gap
            max_lines = 1
            for key, label in chunk:
                lines = wrap_label_lines(label, label_font, max_label_w, scratch_draw)
                wrapped_labels[f"{key}:{label}"] = lines
                max_lines = max(max_lines, len(lines))
            y += tile_size + label_gap + max_lines * line_height
    canvas_h = y + pad_bottom

    canvas = Image.new("RGBA", (canvas_w, canvas_h), (0, 0, 0, 0))
    draw = ImageDraw.Draw(canvas)
    text_color = (17, 24, 39, 255)

    y = pad_top
    for group_idx, (group_title, items) in enumerate(groups):
        if group_idx > 0:
            y += group_gap

        if group_title:
            draw.text(
                (canvas_w / 2.0, y),
                group_title.upper(),
                fill=text_color,
                font=title_font,
                anchor="ma",
            )
            y += 42 + title_gap

        chunks = [items[i : i + max_cols] for i in range(0, len(items), max_cols)]
        for row_idx, chunk in enumerate(chunks):
            if row_idx > 0:
                y += row_gap
            row_w = (len(chunk) - 1) * col_pitch + tile_size
            start_x = (canvas_w - row_w) // 2

            max_lines = 1
            for col_idx, (key, label) in enumerate(chunk):
                tile_x = start_x + col_idx * col_pitch
                tile_img = make_rounded_tile(frames[key], tile_size, corner_radius=14)
                canvas.alpha_composite(tile_img, (tile_x, y))

                lines = wrapped_labels[f"{key}:{label}"]
                max_lines = max(max_lines, len(lines))
                for line_idx, line in enumerate(lines):
                    draw.text(
                        (
                            tile_x + tile_size / 2.0,
                            y + tile_size + label_gap + line_idx * line_height,
                        ),
                        line,
                        fill=text_color,
                        font=label_font,
                        anchor="ma",
                    )
            y += tile_size + label_gap + max_lines * line_height

    output_path.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(output_path, format="PNG", optimize=True)


def main() -> None:
    anim_palettes, shape_configs = load_configs()
    with tempfile.TemporaryDirectory() as tmp_dir:
        frames = render_all_via_cpp(
            anim_palettes, shape_configs, Path(tmp_dir), tile_px=32
        )

    shape_groups = [
        (title, [(f"shape_{name}", name.replace("_", " ")) for name in names])
        for title, names in SHAPE_GROUPS
    ]

    sheets: list[tuple[str, list[tuple[str, list[tuple[str, str]]]], int]] = [
        ("text.png", TEXT_GROUPS, 7),
        ("image.png", IMAGE_GROUPS, 7),
        ("weather.png", WEATHER_GROUPS, 7),
        ("clock.png", CLOCK_GROUPS, 7),
        ("animations.png", ANIMATION_GROUPS, 7),
        ("shapes.png", shape_groups, 7),
        ("rectangles.png", RECTANGLE_GROUPS, 7),
        ("bars.png", BAR_GROUPS, 7),
        ("custom.png", CUSTOM_GROUPS, 7),
        ("composition.png", COMPOSITION_GROUPS, 7),
        ("transitions.png", TRANSITION_GROUPS, 5),
        ("delegates.png", DELEGATE_GROUPS, 7),
    ]

    for filename, groups, max_cols in sheets:
        out_path = PROJECT_ROOT / "assets" / filename
        compose_sheet(groups, frames, out_path, max_cols=max_cols)
        print(f"Rendered preview sheet to {out_path.relative_to(PROJECT_ROOT)}")


if __name__ == "__main__":
    main()
