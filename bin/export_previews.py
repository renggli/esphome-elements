#!/usr/bin/env python3
"""Render preview tiles for all ESPHome Elements using the real C++ element
implementations and export individual rounded WebP files into docs/images/.

Usage:
  ./bin/export_previews.py
"""

from __future__ import annotations

import math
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
            parts = first_line[2:].strip().split()
            if parts:
                resolved = shutil.which(parts[0]) or parts[0]
                if len(parts) > 1 and os.path.basename(resolved) == "env":
                    arg = next((p for p in parts[1:] if not p.startswith("-")), None)
                    arg_resolved = shutil.which(arg) or arg if arg else None
                    if arg_resolved and os.path.abspath(arg_resolved) != os.path.abspath(
                        sys.executable
                    ):
                        os.execvp(parts[0], [*parts, *sys.argv])
                elif os.path.abspath(resolved) != os.path.abspath(sys.executable):
                    os.execvp(resolved, [resolved, *parts[1:], *sys.argv])

    print(
        "Error: Requires Python with 'esphome', 'PyYAML', and 'Pillow' installed.",
        file=sys.stderr,
    )
    sys.exit(1)


_ensure_esphome_python()

import yaml  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402

PROJECT_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT_ROOT / "components"))

from esphome.core import CORE  # noqa: E402
from elements import animation_data  # noqa: E402
from elements import color as color_mod  # noqa: E402
from elements import font as font_mod  # noqa: E402
from elements import icon_element as icon_mod  # noqa: E402


ANIM_FRAMES = 32
ANIM_DT_MS = 65
TEXT_FRAMES = 36
TEXT_DT_MS = 65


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
    (
        "Layout & Scroll",
        [
            ("text_multiline", "multiline"),
            ("text_wrap_ellipsis", "wrap + ellipsis"),
            ("text_marquee", "marquee"),
            ("text_bounce", "bounce"),
            ("text_edge_fade", "edge fade"),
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
            ("comp_overlay_placement", "overlay placement"),
            ("anchor_align", "anchor & align"),
        ],
    ),
    (
        "Overlay Blend Modes",
        [
            ("blend_target", "target"),
            ("blend_source", "source"),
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
            ("trans_none", "none"),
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
        "Padding",
        [
            ("pad_all", "all: 4"),
            ("pad_horiz", "horizontal: 6"),
            ("pad_vert", "vertical: 6"),
            ("pad_asym", "asymmetric"),
        ],
    ),
    (
        "Effect & Transform",
        [
            ("fx_pulse", "effect: pulse"),
            ("fx_blink", "effect: blink"),
            ("fx_fade_in", "effect: fade in"),
            ("tx_rotate", "transform: rotate"),
            ("tx_scale", "transform: scale"),
            ("tx_pivot", "transform: pivot"),
        ],
    ),
]

ICON_GROUPS = [
    (
        "SDF Icons",
        [
            ("icon_home", "solid"),
            ("icon_gradient", "gradient"),
            ("icon_outline", "outline"),
            ("icon_glow", "glow"),
            ("icon_small", "size 14"),
            ("icon_star", "star vector"),
        ],
    ),
]

GAUGE_GROUPS = [
    (
        "Radial Gauges",
        [
            ("gauge_arc", "arc 270"),
            ("gauge_semi", "semi-circle"),
            ("gauge_ring", "360 ring"),
            ("gauge_gradient", "gradient"),
            ("gauge_needle", "needle + ticks"),
            ("gauge_smooth", "smoothed"),
        ],
    ),
]

GRAPH_GROUPS = [
    (
        "Sparkline Graphs",
        [
            ("graph_line", "line"),
            ("graph_area", "area"),
            ("graph_bars", "bars"),
            ("graph_gradient", "gradient area"),
            ("graph_autorange", "auto range"),
        ],
    ),
]

COLOR_SCHEME_GROUPS = [
    (
        "Color Schemes",
        [
            ("scheme_static", "static"),
            ("scheme_gradient", "gradient"),
            ("scheme_sequence", "sequence"),
            ("scheme_mirror", "mirror"),
            ("scheme_inverse", "inverse"),
            ("scheme_rainbow", "rainbow"),
            ("scheme_monochromatic", "monochromatic"),
            ("scheme_analogous", "analogous"),
            ("scheme_complementary", "complementary"),
            ("scheme_split_complementary", "split complementary"),
            ("scheme_triadic", "triadic"),
            ("scheme_square", "square"),
        ],
    ),
]

COLOR_MAP_GROUPS = [
    (
        "Color Maps",
        [
            ("cmap_stepped", "stepped"),
            ("cmap_interpolate", "interpolate"),
            ("cmap_cases", "cases"),
        ],
    ),
]

# Short name -> (C++ class, warmup_frames, rec_frames, dt_ms, speed)
ANIMATION_SPECS = {
    "caustics": ("CausticsAnimationElement", 40, 36, 75, 2.67 / 2.70),
    "clockwork": ("ClockworkAnimationElement", 60, 32, 65, 1.0),
    "interference": ("InterferenceAnimationElement", 75, 48, 85, 10.0 / 4.08),
    "julia": ("JuliaAnimationElement", 790, 32, 65, 1.0),
    "meatballs": ("MetaballsAnimationElement", 155, 40, 80, 5.0 / 3.20),
    "plasma": ("PlasmaAnimationElement", 75, 48, 85, 10.0 / 4.08),
    "ripples": ("RipplesAnimationElement", 95, 48, 85, 5.0 / 4.08),
    "spectral": ("SpectralAnimationElement", 105, 44, 85, 7.5 / 3.74),
    "spiral": ("SpiralAnimationElement", 65, 40, 80, 5.0 / 3.20),
    "tunnel": ("TunnelAnimationElement", 65, 20, 50, 1.0),
    "voronoi": ("VoronoiAnimationElement", 70, 40, 85, 5.0 / 3.40),
    "wave": ("WaveAnimationElement", 70, 48, 90, 6.0 / 4.32),
    "kaleidoscope": ("KaleidoscopeAnimationElement", 88, 32, 65, 1.0),
    "lavalamp": ("LavaLampAnimationElement", 85, 32, 65, 1.0),
    "morph": ("MorphAnimationElement", 60, 32, 65, 1.0),
    "shadows": ("ShadowsAnimationElement", 75, 32, 65, 1.0),
    "topo": ("TopoAnimationElement", 85, 32, 65, 1.0),
    "truchet": ("TruchetAnimationElement", 85, 32, 65, 1.0),
    "blackhole": ("BlackholeAnimationElement", 85, 32, 65, 1.0),
    "fire": ("FireAnimationElement", 140, 32, 65, 1.0),
    "frizzle": ("FrizzleAnimationElement", 90, 32, 65, 1.0),
    "lorenz": ("LorenzAnimationElement", 240, 32, 65, 1.0),
    "matrix": ("MatrixAnimationElement", 110, 32, 65, 1.0),
    "splatter": ("SplatterAnimationElement", 180, 32, 65, 1.0),
    "stars": ("StarsAnimationElement", 90, 32, 65, 1.0),
}

SOLID_FRAMES = 40  # ~1.3s -> time = 0.165 (clean 3/4 view: ax~24 deg, ay~60 deg)
SOLID_ANIM_REC_FRAMES = 48
SOLID_ANIM_DT_MS = 80
SOLID_ANIM_SPEED = (2.5189 * 8.0) / (SOLID_ANIM_REC_FRAMES * SOLID_ANIM_DT_MS * 0.001)

# (condition, night) -> (period_s, num_frames, dt_ms, t_start_s)
WEATHER_LOOP_SPECS: dict[tuple[str, bool], tuple[float, int, int, float]] = {
    ("sunny", False): (2.0 * math.pi / 1.4, 44, 100, 1.0),
    ("clear-night", True): (2.0 * math.pi / 1.05, 48, 100, 1.0),
    ("partlycloudy", False): (2.0 * math.pi / 0.85, 48, 110, 1.0),
    ("cloudy", False): (2.0 * math.pi / 0.85, 48, 110, 1.0),
    ("fog", False): (2.0 * math.pi / 0.9, 48, 110, 1.0),
    ("rainy", False): (6.9628, 52, 100, 1.0),
    ("pouring", False): (5.7131, 48, 100, 1.0),
    ("hail", False): (7.0 / 0.95, 52, 100, 1.0),
    ("snowy", False): (2.0 * math.pi / 0.85, 48, 100, 1.0),
    ("snowy-rainy", False): (2.0 * math.pi / 0.85, 48, 100, 1.0),
    ("lightning", False): (4.400, 44, 90, 1.6),
    ("lightning-rainy", False): (4.400, 44, 90, 1.6),
    ("windy", False): (2.0 * math.pi / 3.2, 32, 60, 1.0),
    ("windy-variant", False): (3.850, 40, 80, 1.0),
    ("exceptional", False): (2.0 * math.pi / 2.6, 32, 75, 1.0),
}


def weather_loop_spec(cond: str, night: bool) -> tuple[float, int, int, float]:
    spec = WEATHER_LOOP_SPECS.get((cond, night))
    return spec if spec is not None else WEATHER_LOOP_SPECS[(cond, False)]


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


def emit_sdf_icons_cpp() -> str:
    """Render inline vector SVG icons to SDF bitmaps for preview sheets."""
    svgs = {
        "home": (
            '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">'
            '<path fill="#ffffff" d="M10 20v-6h4v6h5v-8h3L12 3 2 12h3v8z"/></svg>'
        ),
        "star": (
            '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">'
            '<path fill="#ffffff" d="M12 17.27L18.18 21l-1.64-7.03L22 9.24l-7.19-.61'
            'L12 2 9.19 8.63 2 9.24l5.46 4.73L5.82 21z"/></svg>'
        ),
        "bolt": (
            '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">'
            '<path fill="#ffffff" d="M11 21h-1l1-7H7.5c-.58 0-.57-.32-.38-.66'
            'C8.92 10.22 10.61 7.11 13 3h1l-1 7h3.5c.49 0 .56.33.47.51l-.07.15'
            'C12.96 17.55 11 21 11 21z"/></svg>'
        ),
    }
    blocks = []
    for name, svg in svgs.items():
        w, h, content_size, sdf_bytes = icon_mod.render_svg_sdf(svg, atlas_size=24, spread=4)
        bytes_str = ", ".join(str(b) for b in sdf_bytes)
        blocks.append(
            f"const uint8_t kSdfIconData_{name}[] = {{{bytes_str}}};\n"
            f"const SdfIcon kIcon_{name}(kSdfIconData_{name}, {w}, {h}, "
            f"{content_size:.1f}f, 4.0f);"
        )
    return "\n".join(blocks)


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
        elif anim_type == "custom":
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
    for name, (cpp_class, warmup, rec_frames, anim_dt_ms, anim_speed) in ANIMATION_SPECS.items():
        add_palette_raw = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in anim_palettes[name])
        palette_defs.append(
            f"const Color kPal_{name}[256] = {{{add_palette_raw}}};\n"
            f"const ColorScheme kScheme_{name}(kPal_{name}, 256);"
        )
        out_path = reg(name)
        render_calls.append(
            f'  render_animation<{cpp_class}>("{out_path}", "{name}", kScheme_{name}, '
            f"{warmup}, {rec_frames}, {anim_dt_ms}u, {anim_speed:.6f}f);"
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
            f'  render_solid("{out_path}", "shape_{shape_name}", kShapeScheme_{shape_name}, SolidMode::{mode},\n'
            f"               kVerts_{shape_name}, {len(mesh['verts'])},\n"
            f"               kEdges_{shape_name}, {len(mesh['edges'])},\n"
            f"               kFaces_{shape_name}, kNorms_{shape_name}, kFEdges_{shape_name},\n"
            f"               {len(mesh['faces'])}, {SOLID_FRAMES}, 0, {ANIM_DT_MS}u, 1.0f);"
        )

    ico_mesh = animation_data.SHAPE_DATA["icosahedron"]
    for mode_key, cpp_mode in (("wire", "WIRE"), ("hidden", "HIDDEN"), ("solid", "SOLID")):
        out_path = reg(f"solid_{mode_key}")
        render_calls.append(
            f'  render_solid("{out_path}", "solid_{mode_key}", kShapeScheme_icosahedron, SolidMode::{cpp_mode},\n'
            f"               kVerts_icosahedron, {len(ico_mesh['verts'])},\n"
            f"               kEdges_icosahedron, {len(ico_mesh['edges'])},\n"
            f"               kFaces_icosahedron, kNorms_icosahedron, kFEdges_icosahedron,\n"
            f"               {len(ico_mesh['faces'])}, {SOLID_FRAMES}, {SOLID_ANIM_REC_FRAMES}, "
            f"{SOLID_ANIM_DT_MS}u, {SOLID_ANIM_SPEED:.6f}f);"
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
    add_palette("grad_red", {"type": "gradient", "from": "#33050a", "to": "#ff2424"})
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
    add_palette(
        "blend_dst",
        {
            "type": "sequence",
            "schemes": [
                {"type": "gradient", "from": "#140404", "to": "#ff3300"},
                {"type": "gradient", "from": "#ff3300", "to": "#ffe066"},
            ],
        },
    )
    add_palette(
        "blend_src",
        {
            "type": "sequence",
            "schemes": [
                {"type": "gradient", "from": "#081428", "to": "#00c8ff"},
                {"type": "gradient", "from": "#00c8ff", "to": "#ffffff"},
            ],
        },
    )
    add_palette("rainbow_conic", {"type": "rainbow"})

    # ColorScheme gallery swatches
    add_palette("scheme_static", "#00c8ff")
    add_palette("scheme_gradient", {"type": "gradient", "from": "#001030", "to": "#00e5ff"})
    add_palette(
        "scheme_sequence",
        {
            "type": "sequence",
            "schemes": [
                {"type": "gradient", "from": "#001030", "to": "#00e5ff"},
                {"type": "gradient", "from": "#00e5ff", "to": "#ffffff"},
            ],
        },
    )
    add_palette(
        "scheme_mirror",
        {"type": "mirror", "scheme": {"type": "gradient", "from": "#0d47a1", "to": "#ff8f00"}},
    )
    add_palette(
        "scheme_inverse",
        {"type": "inverse", "scheme": {"type": "gradient", "from": "#001030", "to": "#00e5ff"}},
    )
    add_palette("scheme_rainbow", {"type": "rainbow"})
    add_palette("scheme_monochromatic", {"type": "monochromatic", "color": "#00b0ff"})
    add_palette("scheme_analogous", {"type": "analogous", "color": "#ff6d00", "sweep": 45})
    add_palette("scheme_complementary", {"type": "complementary", "color": "#00b0ff"})
    add_palette(
        "scheme_split_complementary",
        {"type": "split_complementary", "color": "#ff3d00"},
    )
    add_palette("scheme_triadic", {"type": "triadic", "color": "#00e676"})
    add_palette("scheme_square", {"type": "square", "color": "#2979ff"})
    add_palette(
        "cmap_interp_grad",
        {
            "type": "sequence",
            "schemes": [
                {"type": "gradient", "from": "#40c4ff", "to": "#ffd54f"},
                {"type": "gradient", "from": "#ffd54f", "to": "#ff5252"},
            ],
        },
    )

    fonts_block = emit_sdf_font_cpp()
    icons_block = emit_sdf_icons_cpp()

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
    for _, items in ICON_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in GAUGE_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in GRAPH_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in COLOR_SCHEME_GROUPS:
        for key, _ in items:
            reg(key)
    for _, items in COLOR_MAP_GROUPS:
        for key, _ in items:
            reg(key)

    def _weather_call(cond: str, night: bool, prefix: str) -> str:
        period_s, num_frames, w_dt_ms, t_start_s = weather_loop_spec(cond, night)
        key = f"{prefix}_{cond}"
        path = (out_dir / f"{key}.rgb").as_posix()
        return (
            f'  render_weather("{path}", "{key}", "{cond}", {"true" if night else "false"}, '
            f"{period_s:.6f}f, {num_frames}, {w_dt_ms}u, {t_start_s:.3f}f);"
        )

    weather_day_calls = "\n".join(
        _weather_call(cond, False, "weather_day")
        for cond, _ in WEATHER_CONDITIONS_DAY
    )
    weather_night_calls = "\n".join(
        _weather_call(cond, True, "weather_night")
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
#include "effect_element.h"
#include "esphome/components/image/image.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/core/color.h"
#include "font.h"
#include "gauge_element.h"
#include "geometry.h"
#include "graph_element.h"
#include "icon_element.h"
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
int g_mock_ram_alloc_fail_after = -1;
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
using esphome::elements::ColorMap;
using esphome::elements::ColorMapCase;
using esphome::elements::ColorMapStop;
using esphome::elements::ColorScheme;
using esphome::elements::CustomAnimationElement;
using esphome::elements::TextElement;
using esphome::elements::Edge;
using esphome::elements::EffectElement;
using esphome::elements::EffectType;
using esphome::elements::Element;
using esphome::elements::Face;
using esphome::elements::FaceEdges;
using esphome::elements::FilterMode;
using esphome::elements::FireAnimationElement;
using esphome::elements::FlexDirection;
using esphome::elements::FlexElement;
using esphome::elements::FlexItem;
using esphome::elements::FrameContext;
using esphome::elements::FrizzleAnimationElement;
using esphome::elements::GaugeElement;
using esphome::elements::GradientDirection;
using esphome::elements::GraphElement;
using esphome::elements::GraphStyle;
using esphome::elements::IconElement;
using esphome::elements::ImageElement;
using esphome::elements::Insets;
using esphome::elements::InterferenceAnimationElement;
using esphome::elements::JuliaAnimationElement;
using esphome::elements::JustifyContent;
using esphome::elements::KaleidoscopeAnimationElement;
using esphome::elements::LavaLampAnimationElement;
using esphome::elements::LineCap;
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
using esphome::elements::ScrollStyle;
using esphome::elements::SdfFont;
using esphome::elements::SdfGlyph;
using esphome::elements::SdfIcon;
using esphome::elements::SequenceElement;
using esphome::elements::ShadowsAnimationElement;
using esphome::elements::SmoothingConfig;
using esphome::elements::SmoothingMode;
using esphome::elements::SolidAnimationElement;
using esphome::elements::SolidMode;
using esphome::elements::SpectralAnimationElement;
using esphome::elements::SpiralAnimationElement;
using esphome::elements::SplatterAnimationElement;
using esphome::elements::StarsAnimationElement;
using esphome::elements::StrokeFont;
using esphome::elements::Surface;
using esphome::elements::SurfacePool;
using esphome::elements::TextMetrics;
using esphome::elements::TextStyle;
using esphome::elements::TopoAnimationElement;
using esphome::elements::TransformElement;
using esphome::elements::TransitionEasing;
using esphome::elements::TransitionType;
using esphome::elements::TruchetAnimationElement;
using esphome::elements::TunnelAnimationElement;
using esphome::elements::Vec3;
using esphome::elements::VoronoiAnimationElement;
using esphome::elements::WaveAnimationElement;
using esphome::elements::WeatherElement;
using esphome::elements::WrapMode;
using esphome::image::Image;
using esphome::time::RealTimeClock;

{fonts_block}

{icons_block}

{palettes_block}

{meshes_block}

FILE* g_timings_file = nullptr;

void record_timing(const char* key, uint32_t dt_ms) {{
  if (g_timings_file != nullptr && key != nullptr) {{
    std::fprintf(g_timings_file, "%s %u\\n", key, static_cast<unsigned>(dt_ms));
  }}
}}

void append_surface_rgb(std::vector<uint8_t>& rgb, const Surface& surf, int size) {{
  const size_t base = rgb.size();
  rgb.resize(base + static_cast<size_t>(size) * static_cast<size_t>(size) * 3u);
  size_t idx = base;
  for (int y = 0; y < size; ++y) {{
    for (int x = 0; x < size; ++x) {{
      Color c = surf.get_pixel(x, y);
      rgb[idx++] = c.r;
      rgb[idx++] = c.g;
      rgb[idx++] = c.b;
    }}
  }}
}}

void write_rgb_bytes(const char* out_path, const std::vector<uint8_t>& rgb) {{
  FILE* f = std::fopen(out_path, "wb");
  std::fwrite(rgb.data(), 1, rgb.size(), f);
  std::fclose(f);
}}

void write_surface_rgb(const char* out_path, const Surface& surf, int size) {{
  std::vector<uint8_t> rgb;
  append_surface_rgb(rgb, surf, size);
  write_rgb_bytes(out_path, rgb);
}}

void render_element_frames(const char* out_path, const char* key, Element& elem,
                           int num_frames = 1, uint32_t dt_ms = {ANIM_DT_MS},
                           uint32_t start_ms = 1000, int warmup_frames = 0) {{
  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  SurfacePool pool;
  std::vector<uint8_t> rgb;
  rgb.reserve(static_cast<size_t>(num_frames) * kSize * kSize * 3u);

  esphome::test::g_mock_millis = start_ms;
  elem.update_visibility(true);
  for (int i = 0; i < warmup_frames; ++i) {{
    const uint32_t ms = start_ms + static_cast<uint32_t>(i) * dt_ms;
    esphome::test::g_mock_millis = ms;
    surf.clear({{0, 0, 0, 255}});
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = ms;
    ctx.dt = static_cast<float>(dt_ms) * 0.001f;
    elem.update_state(ctx);
    elem.draw(canvas, bounds, ctx);
  }}
  const uint32_t rec_start = start_ms + static_cast<uint32_t>(warmup_frames) * dt_ms;
  for (int f = 0; f < num_frames; ++f) {{
    const uint32_t ms = rec_start + static_cast<uint32_t>(f) * dt_ms;
    esphome::test::g_mock_millis = ms;
    surf.clear({{0, 0, 0, 255}});
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = ms;
    ctx.dt = static_cast<float>(dt_ms) * 0.001f;
    elem.update_state(ctx);
    elem.draw(canvas, bounds, ctx);
    append_surface_rgb(rgb, surf, kSize);
  }}
  write_rgb_bytes(out_path, rgb);
  if (num_frames > 1) {{
    record_timing(key, dt_ms);
  }}
}}

void render_element_once(const char* out_path, Element& elem, uint32_t ms = 1000) {{
  render_element_frames(out_path, nullptr, elem, 1, {ANIM_DT_MS}, ms);
}}

template <typename T>
void render_animation(const char* out_path, const char* key,
                      const ColorScheme& scheme, int warmup_frames,
                      int rec_frames, uint32_t dt_ms, float speed) {{
  esphome::test::g_mock_millis = 1000;
  esphome::test::g_mock_random_state = 42;

  T anim(nullptr, nullptr);
  anim.set_color_scheme(&scheme);
  anim.set_speed(speed);
  anim.update_visibility(true);

  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  surf.clear({{0, 0, 0, 255}});
  SurfacePool pool;
  Canvas canvas(surf, &pool);

  for (int i = 0; i < warmup_frames; ++i) {{
    esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 33u;
    surf.clear({{0, 0, 0, 255}});
    FrameContext ctx;
    ctx.frame_time = esphome::test::g_mock_millis;
    ctx.dt = 0.033f;
    static_cast<Element&>(anim).update_state(ctx);
    static_cast<Element&>(anim).draw(canvas, bounds, ctx);
  }}

  std::vector<uint8_t> rgb;
  rgb.reserve(static_cast<size_t>(rec_frames) * kSize * kSize * 3u);
  const uint32_t rec_start = 1000u + static_cast<uint32_t>(warmup_frames) * 33u;
  for (int f = 0; f < rec_frames; ++f) {{
    esphome::test::g_mock_millis = rec_start + static_cast<uint32_t>(f) * dt_ms;
    surf.clear({{0, 0, 0, 255}});
    FrameContext ctx;
    ctx.frame_time = esphome::test::g_mock_millis;
    ctx.dt = static_cast<float>(dt_ms) * 0.001f;
    static_cast<Element&>(anim).update_state(ctx);
    static_cast<Element&>(anim).draw(canvas, bounds, ctx);
    append_surface_rgb(rgb, surf, kSize);
  }}
  write_rgb_bytes(out_path, rgb);
  record_timing(key, dt_ms);
}}

void render_solid(const char* out_path, const char* key, const ColorScheme& scheme,
                  SolidMode mode, const Vec3* verts, size_t num_verts,
                  const Edge* edges, size_t num_edges,
                  const Face* faces, const Vec3* norms, const FaceEdges* fedges,
                  size_t num_faces, int warmup_frames,
                  int rec_frames, uint32_t dt_ms, float speed) {{
  esphome::test::g_mock_millis = 1000;
  esphome::test::g_mock_random_state = 42;

  SolidAnimationElement anim(nullptr, nullptr);
  anim.set_color_scheme(&scheme);
  anim.set_mode(mode);
  anim.set_speed(speed);
  anim.set_points(verts, num_verts);
  anim.set_edges(edges, num_edges);
  anim.set_faces(faces, norms, num_faces);
  anim.set_face_edges(fedges, num_faces);
  anim.update_visibility(true);

  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  surf.clear({{0, 0, 0, 255}});
  SurfacePool pool;
  Canvas canvas(surf, &pool);

  for (int i = 0; i < warmup_frames; ++i) {{
    esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 33u;
    surf.clear({{0, 0, 0, 255}});
    FrameContext ctx;
    ctx.frame_time = esphome::test::g_mock_millis;
    ctx.dt = 0.033f;
    static_cast<Element&>(anim).draw(canvas, bounds, ctx);
  }}
  if (rec_frames > 1) {{
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(rec_frames) * kSize * kSize * 3u);
    const uint32_t rec_start = 1000u + static_cast<uint32_t>(warmup_frames) * 33u;
    for (int f = 0; f < rec_frames; ++f) {{
      esphome::test::g_mock_millis = rec_start + static_cast<uint32_t>(f) * dt_ms;
      surf.clear({{0, 0, 0, 255}});
      FrameContext ctx;
      ctx.frame_time = esphome::test::g_mock_millis;
      ctx.dt = static_cast<float>(dt_ms) * 0.001f;
      static_cast<Element&>(anim).draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    write_rgb_bytes(out_path, rgb);
    record_timing(key, dt_ms);
    return;
  }}
  write_surface_rgb(out_path, surf, kSize);
}}

void render_weather(const char* out_path, const char* key, const char* condition,
                    bool night, float period_s, int num_frames, uint32_t dt_ms,
                    float t_start_s) {{
  const uint32_t start_ms = 1000u;
  esphome::test::g_mock_millis = start_ms;
  WeatherElement w(nullptr, nullptr);
  w.set_condition(std::string(condition));
  w.set_night(night);
  const float total_playback_s =
      static_cast<float>(num_frames) * static_cast<float>(dt_ms) * 0.001f;
  const float speed = period_s / total_playback_s;
  w.set_speed(speed);
  w.update_visibility(true);

  constexpr int kSize = {tile_px};
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  SurfacePool pool;
  std::vector<uint8_t> rgb;
  rgb.reserve(static_cast<size_t>(num_frames) * kSize * kSize * 3u);

  const uint32_t rec_start =
      start_ms + static_cast<uint32_t>(std::lround((t_start_s / speed) * 1000.0f));
  for (int f = 0; f < num_frames; ++f) {{
    const uint32_t ms = rec_start + static_cast<uint32_t>(f) * dt_ms;
    esphome::test::g_mock_millis = ms;
    surf.clear({{0, 0, 0, 255}});
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = ms;
    ctx.dt = static_cast<float>(dt_ms) * 0.001f;
    static_cast<Element&>(w).update_state(ctx);
    static_cast<Element&>(w).draw(canvas, bounds, ctx);
    append_surface_rgb(rgb, surf, kSize);
  }}
  write_rgb_bytes(out_path, rgb);
  record_timing(key, dt_ms);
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
  // 6. scrolling (animated, exact RESET cycle)
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(9.0f);
    el.set_color(Color(206, 147, 216));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    TextStyle ts;
    ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("HELLO WORLD", ts);
    const float k_reset = std::floor(32.0f + m.width) + 1.0f;
    constexpr int kScrollFrames = 44;
    el.set_scroll_speed((k_reset + 0.002f) /
                        (static_cast<float>(kScrollFrames) * 0.065f));
    el.set_text("HELLO WORLD");
    render_element_frames("{out_dir_str}/text_scroll.rgb", "text_scroll", el,
                          kScrollFrames, 65, 1000, 12);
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
    el.color_binding()->set_scheme(&kScheme_grad_sun);
    el.set_color_direction(GradientDirection::HORIZONTAL);
    el.set_text("21.4°");
    render_element_once("{out_dir_str}/text_sdf_gradient.rgb", el);
  }}
  // 10. sdf outline over card
  {{
    RectangleElement card(nullptr, nullptr);
    card.fill_binding()->set_scheme(&kScheme_grad_sky);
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
  // 12. multiline
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(8.0f);
    el.set_line_spacing(1.5f);
    el.set_color(Color(128, 216, 255));
    el.set_text("MAX\\n21.4°");
    render_element_once("{out_dir_str}/text_multiline.rgb", el);
  }}
  // 13. word wrap + ellipsis
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(7.5f);
    el.set_wrap(WrapMode::WORD);
    el.set_max_lines(2);
    el.set_ellipsis(true);
    el.set_color(Color(255, 213, 79));
    el.set_text("ZURICH MAIN STATION");
    render_element_once("{out_dir_str}/text_wrap_ellipsis.rgb", el);
  }}
  // 14. marquee (animated, exact period)
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(9.0f);
    el.set_color(Color(105, 240, 174));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::MARQUEE);
    el.set_scroll_gap(8.0f);
    TextStyle ts;
    ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("MARQUEE", ts);
    const float period = std::max(1.0f, m.width + 8.0f);
    el.set_scroll_speed(period / (static_cast<float>({TEXT_FRAMES}) * ({TEXT_DT_MS} * 0.001f)));
    el.set_text("MARQUEE");
    render_element_frames("{out_dir_str}/text_marquee.rgb", "text_marquee", el,
                          {TEXT_FRAMES}, {TEXT_DT_MS});
  }}
  // 15. bounce (animated, exact symmetric cycle)
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(9.0f);
    el.set_color(Color(255, 138, 101));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::BOUNCE);
    TextStyle ts;
    ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("BOUNCE TEXT", ts);
    const float travel = std::max(1.0f, m.width - 32.0f);
    constexpr int kBounceFrames = 40;
    constexpr uint32_t kBounceDt = 65;
    // 5 frames pause at each end (325ms), 15 frames moving each way (975ms).
    el.set_scroll_pause(325);
    el.set_scroll_speed(travel / (15.0f * (kBounceDt * 0.001f)));
    el.set_text("BOUNCE TEXT");
    render_element_frames("{out_dir_str}/text_bounce.rgb", "text_bounce", el,
                          kBounceFrames, kBounceDt);
  }}
  // 16. edge fade over card (animated, exact period)
  {{
    RectangleElement card(nullptr, nullptr);
    card.set_fill_color(Color(5, 22, 51));
    card.set_border_width(0);

    TextElement el(nullptr, nullptr);
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(9.0f);
    el.set_color(Color::WHITE);
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::MARQUEE);
    el.set_scroll_gap(8.0f);
    el.set_scroll_edge_fade(4.0f);
    TextStyle ts;
    ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("EDGE FADE", ts);
    const float period = std::max(1.0f, m.width + 8.0f);
    el.set_scroll_speed(period / (static_cast<float>({TEXT_FRAMES}) * ({TEXT_DT_MS} * 0.001f)));
    el.set_text("EDGE FADE");

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&card);
    ov.add_element(&el);
    render_element_frames("{out_dir_str}/text_edge_fade.rgb", "text_edge_fade", ov,
                          {TEXT_FRAMES}, {TEXT_DT_MS});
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

void render_clock_seconds(const char* out_path, const char* key,
                          ClockElement& c, RealTimeClock& rtc,
                          bool top_pause) {{
  constexpr int kSize = {tile_px};
  constexpr uint32_t kClockDt = 70;
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  SurfacePool pool;

  std::vector<uint8_t> secs;
  secs.reserve(64);
  if (top_pause) {{
    for (int s = 35; s <= 58; ++s) secs.push_back(static_cast<uint8_t>(s));
    for (int p = 0; p < 5; ++p) secs.push_back(59);
    for (int s = 0; s <= 34; ++s) secs.push_back(static_cast<uint8_t>(s));
  }} else {{
    for (int f = 0; f < 60; ++f) secs.push_back(static_cast<uint8_t>((35 + f) % 60));
  }}

  std::vector<uint8_t> rgb;
  rgb.reserve(secs.size() * kSize * kSize * 3u);
  esphome::test::g_mock_millis = 1000;
  c.update_visibility(true);
  for (size_t f = 0; f < secs.size(); ++f) {{
    rtc.set_time(ESPTime{{.second = secs[f], .minute = 9, .hour = 10, .valid = true}});
    const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kClockDt;
    esphome::test::g_mock_millis = ms;
    surf.clear({{0, 0, 0, 255}});
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = ms;
    ctx.dt = static_cast<float>(kClockDt) * 0.001f;
    static_cast<Element&>(c).update_state(ctx);
    static_cast<Element&>(c).draw(canvas, bounds, ctx);
    append_surface_rgb(rgb, surf, kSize);
  }}
  write_rgb_bytes(out_path, rgb);
  record_timing(key, kClockDt);
}}

void render_clock_minutes(const char* out_path, const char* key,
                          ClockElement& c, RealTimeClock& rtc) {{
  constexpr int kSize = {tile_px};
  constexpr uint32_t kClockDt = 70;
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  SurfacePool pool;

  std::vector<uint8_t> rgb;
  rgb.reserve(60u * kSize * kSize * 3u);
  esphome::test::g_mock_millis = 1000;
  c.update_visibility(true);
  for (int f = 0; f < 60; ++f) {{
    const uint8_t m = static_cast<uint8_t>((9 + f) % 60);
    rtc.set_time(ESPTime{{.second = 0, .minute = m, .hour = 10, .valid = true}});
    const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kClockDt;
    esphome::test::g_mock_millis = ms;
    surf.clear({{0, 0, 0, 255}});
    Canvas canvas(surf, &pool);
    FrameContext ctx;
    ctx.frame_time = ms;
    ctx.dt = static_cast<float>(kClockDt) * 0.001f;
    static_cast<Element&>(c).update_state(ctx);
    static_cast<Element&>(c).draw(canvas, bounds, ctx);
    append_surface_rgb(rgb, surf, kSize);
  }}
  write_rgb_bytes(out_path, rgb);
  record_timing(key, kClockDt);
}}

void render_clock_previews() {{
  RealTimeClock rtc;
  rtc.set_time(ESPTime{{.second = 35, .minute = 9, .hour = 10, .valid = true}});

  // 1. default
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    render_clock_seconds("{out_dir_str}/clock_default.rgb", "clock_default", c, rtc, false);
  }}
  // 2. dial & border
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    c.set_background_color(Color(13, 27, 42));
    c.set_border_color(Color(79, 195, 247));
    c.set_border_width(0.06f);
    render_clock_seconds("{out_dir_str}/clock_dial_border.rgb", "clock_dial_border", c, rtc, false);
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
    render_clock_seconds("{out_dir_str}/clock_minute_ticks.rgb", "clock_minute_ticks", c, rtc, false);
  }}
  // 4. light dial with top-of-minute pause
  {{
    ClockElement c(nullptr, nullptr);
    apply_default_clock(c, rtc);
    Color dark(20, 28, 38);
    c.set_background_color(Color(236, 239, 241));
    c.set_border_color(Color(55, 71, 79));
    c.set_border_width(0.06f);
    c.set_hour_markers(make_clock_opt(0.72f, 0.94f, 0.070f, 0.070f, 0.0f, dark, true));
    c.set_quarter_markers(make_clock_opt(0.70f, 0.94f, 0.080f, 0.080f, 0.0f, dark, true));
    auto pause_sec = make_clock_opt(-0.30f, 0.65f, 0.032f, 0.028f, 0.105f, Color(229, 25, 25), true);
    pause_sec.pause_ms = 1500;
    c.set_second_hand(pause_sec);
    c.set_minute_hand(make_clock_opt(-0.24f, 0.88f, 0.095f, 0.062f, 0.0f, dark, true));
    c.set_hour_hand(make_clock_opt(-0.22f, 0.60f, 0.115f, 0.085f, 0.0f, dark, true));
    render_clock_seconds("{out_dir_str}/clock_light.rgb", "clock_light", c, rtc, true);
  }}
  // 5. minimal amber/gold (smooth minute sweep)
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
    render_clock_minutes("{out_dir_str}/clock_minimal.rgb", "clock_minimal", c, rtc);
  }}
}}

void render_rectangle_previews() {{
  // Fills & Gradients
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_cyan_solid);
    render_element_once("{out_dir_str}/rect_solid.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_grad_cyan);
    r.set_fill_direction(GradientDirection::HORIZONTAL);
    render_element_once("{out_dir_str}/rect_horiz.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_grad_amber);
    r.set_fill_direction(GradientDirection::VERTICAL);
    render_element_once("{out_dir_str}/rect_vert.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_grad_magenta);
    r.set_fill_direction(GradientDirection::DIAGONAL);
    render_element_once("{out_dir_str}/rect_diag.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_grad_sun);
    r.set_fill_direction(GradientDirection::RADIAL);
    render_element_once("{out_dir_str}/rect_radial.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_rainbow_conic);
    r.set_fill_direction(GradientDirection::CONIC);
    render_element_once("{out_dir_str}/rect_conic.rgb", r);
  }}

  // Borders & Corners
  {{
    RectangleElement r(nullptr, nullptr);
    r.border_binding()->set_scheme(&kScheme_cyan_border);
    r.set_border_width(1);
    render_element_once("{out_dir_str}/rect_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.border_binding()->set_scheme(&kScheme_amber_border);
    r.set_border_width(3);
    render_element_once("{out_dir_str}/rect_thick_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_grad_cyan);
    r.set_fill_direction(GradientDirection::DIAGONAL);
    r.set_border_radius(8);
    render_element_once("{out_dir_str}/rect_rounded.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_navy_fill);
    r.border_binding()->set_scheme(&kScheme_cyan_border);
    r.set_border_width(2);
    r.set_border_radius(6);
    render_element_once("{out_dir_str}/rect_fill_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_grad_cyan);
    r.set_fill_direction(GradientDirection::DIAGONAL);
    r.border_binding()->set_scheme(&kScheme_rainbow_conic);
    r.set_border_direction(GradientDirection::CONIC);
    r.set_border_width(2);
    r.set_border_radius(6);
    render_element_once("{out_dir_str}/rect_conic_border.rgb", r);
  }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_grad_sky);
    r.set_fill_direction(GradientDirection::RADIAL);
    r.border_binding()->set_scheme(&kScheme_white_solid);
    r.set_border_width(2);
    r.set_border_radius(16);
    render_element_once("{out_dir_str}/rect_circle.rgb", r);
  }}
}}

void render_bar_previews() {{
  auto sweep_unit = []() -> float {{
    const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                     (esphome::elements::TWO_PI_F / 1560.0f);
    return 0.50f + 0.45f * std::sin(ph);
  }};
  auto sweep_seg5 = []() -> float {{
    const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                     (esphome::elements::TWO_PI_F / 1560.0f);
    return 2.5f + 2.5f * std::sin(ph);
  }};
  auto sweep_seg8 = []() -> float {{
    const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                     (esphome::elements::TWO_PI_F / 1560.0f);
    return 4.0f + 4.0f * std::sin(ph);
  }};
  auto render_h = [](const char* out_path, const char* key, BarElement& b) {{
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{12, 2, 12, 2}});
    pad.set_element(&b);
    render_element_frames(out_path, key, pad, 24, 65);
  }};
  // 1. solid
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.value_binding()->set_fn(sweep_unit);
    render_h("{out_dir_str}/bar_solid.rgb", "bar_solid", b);
  }}
  // 2. gradient
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_grad_cyan_white);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.value_binding()->set_fn(sweep_unit);
    render_h("{out_dir_str}/bar_gradient.rgb", "bar_gradient", b);
  }}
  // 3. leading tip
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(2.0f);
    b.value_binding()->set_fn(sweep_unit);
    render_h("{out_dir_str}/bar_tip.rgb", "bar_tip", b);
  }}
  // 4. vertical
  {{
    BarElement b(nullptr, nullptr);
    b.set_direction(BarDirection::VERTICAL);
    b.set_fill_direction(GradientDirection::VERTICAL);
    b.fill_binding()->set_scheme(&kScheme_grad_amber);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(2.0f);
    b.value_binding()->set_fn(sweep_unit);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{2, 12, 2, 12}});
    pad.set_element(&b);
    render_element_frames("{out_dir_str}/bar_vertical.rgb", "bar_vertical", pad, 24, 65);
  }}
  // 5. reversed
  {{
    BarElement b(nullptr, nullptr);
    b.set_reverse(true);
    b.fill_binding()->set_scheme(&kScheme_grad_magenta);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(2.0f);
    b.value_binding()->set_fn(sweep_unit);
    render_h("{out_dir_str}/bar_reversed.rgb", "bar_reversed", b);
  }}
  // 6. rounded pill
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_grad_cyan);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.set_border_radius(4);
    b.value_binding()->set_fn(sweep_unit);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_element_frames("{out_dir_str}/bar_rounded.rgb", "bar_rounded", pad, 24, 65);
  }}
  // 7. 5-seg danger meter
  {{
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(5.0f);
    b.set_segments(5);
    b.set_gap(1);
    b.fill_binding()->set_scheme(&kScheme_bar_danger_orange);
    b.background_binding()->set_scheme(&kScheme_bar_seg_bg);
    b.value_binding()->set_fn(sweep_seg5);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_element_frames("{out_dir_str}/bar_seg_danger.rgb", "bar_seg_danger", pad, 24, 65);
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
    b.fill_binding()->set_scheme(&kScheme_rainbow_conic);
    b.background_binding()->set_scheme(&kScheme_bar_seg_bg);
    b.value_binding()->set_fn(sweep_seg8);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{2, 10, 2, 10}});
    pad.set_element(&b);
    render_element_frames("{out_dir_str}/bar_seg_grad.rgb", "bar_seg_grad", pad, 24, 65);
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
    a.fill_binding()->set_scheme(&kScheme_flex_red);
    b.fill_binding()->set_scheme(&kScheme_flex_green);
    c.fill_binding()->set_scheme(&kScheme_flex_blue);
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
    a.fill_binding()->set_scheme(&kScheme_flex_red);
    b.fill_binding()->set_scheme(&kScheme_flex_green);
    c.fill_binding()->set_scheme(&kScheme_flex_blue);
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
    a.fill_binding()->set_scheme(&kScheme_flex_purple);
    b.fill_binding()->set_scheme(&kScheme_flex_teal);
    c.fill_binding()->set_scheme(&kScheme_flex_orange);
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
    hdr_bg.fill_binding()->set_scheme(&kScheme_header_blue);
    TextElement hdr_txt(nullptr, nullptr);
    hdr_txt.set_font(&kFont_roboto_sdf);
    hdr_txt.set_font_size(9.0f);
    hdr_txt.set_color(Color::WHITE);
    hdr_txt.set_text("TIME");
    OverlayElement hdr(nullptr, nullptr);
    hdr.add_element(&hdr_bg);
    hdr.add_element(&hdr_txt);

    RectangleElement body_bg(nullptr, nullptr);
    body_bg.fill_binding()->set_scheme(&kScheme_navy_fill);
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
    a.fill_binding()->set_scheme(&kScheme_flex_coral);
    b.fill_binding()->set_scheme(&kScheme_flex_yellow);
    c.fill_binding()->set_scheme(&kScheme_flex_green);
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
    a.fill_binding()->set_scheme(&kScheme_flex_coral);
    b.fill_binding()->set_scheme(&kScheme_flex_yellow);
    c.fill_binding()->set_scheme(&kScheme_flex_green);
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
    card.fill_binding()->set_scheme(&kScheme_navy_fill);
    card.border_binding()->set_scheme(&kScheme_cyan_border);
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
  // 8. overlay child placement (corner pip & bottom status strip)
  {{
    RectangleElement bg(nullptr, nullptr);
    bg.set_fill_color(Color(5, 22, 51));
    bg.set_border_width(0);

    TextElement lbl(nullptr, nullptr);
    lbl.set_font(&StrokeFont::instance());
    lbl.set_font_size(9.0f);
    lbl.set_color(Color::WHITE);
    lbl.set_text("PIP");

    RectangleElement pip(nullptr, nullptr);
    pip.set_fill_color(Color(255, 82, 82));
    pip.set_border_width(0);
    pip.set_border_radius(1);

    RectangleElement strip(nullptr, nullptr);
    strip.set_fill_color(Color(0, 229, 255));
    strip.set_border_width(0);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    ov.add_element(&lbl);
    OverlayItem pip_item;
    pip_item.width = 4;
    pip_item.height = 4;
    pip_item.anchor = Anchor{{.offset = {{-2, 2}}, .fraction = {{1.0f, 0.0f}}}};
    pip_item.align = Align::TOP_RIGHT;
    pip_item.has_placement = true;
    ov.add_element(&pip, pip_item);

    OverlayItem strip_item;
    strip_item.height = 2;
    strip_item.anchor = Anchor{{.offset = {{0, 0}}, .fraction = {{0.5f, 1.0f}}}};
    strip_item.align = Align::BOTTOM_CENTER;
    strip_item.has_placement = true;
    ov.add_element(&strip, strip_item);

    render_element_once("{out_dir_str}/comp_overlay_placement.rgb", ov);
  }}
  // 9. anchor & align reference pips (corners + center)
  {{
    RectangleElement bg(nullptr, nullptr);
    bg.set_fill_color(Color(5, 22, 51));
    bg.set_border_color(Color(69, 90, 100));
    bg.set_border_width(1);

    RectangleElement tl(nullptr, nullptr), tr(nullptr, nullptr),
        c(nullptr, nullptr), bl(nullptr, nullptr), br(nullptr, nullptr);
    tl.set_fill_color(Color(0, 229, 255));
    tr.set_fill_color(Color(105, 240, 174));
    c.set_fill_color(Color::WHITE);
    bl.set_fill_color(Color(255, 213, 79));
    br.set_fill_color(Color(255, 112, 67));
    for (RectangleElement* pip : {{&tl, &tr, &c, &bl, &br}}) {{
      pip->set_border_width(0);
      pip->set_border_radius(1);
    }}

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    auto place_pip = [&](RectangleElement* pip, float fx, float fy, int ox, int oy,
                         Align align) {{
      OverlayItem item;
      item.width = 5;
      item.height = 5;
      item.anchor = Anchor{{.offset = {{ox, oy}}, .fraction = {{fx, fy}}}};
      item.align = align;
      item.has_placement = true;
      ov.add_element(pip, item);
    }};
    place_pip(&tl, 0.0f, 0.0f, 2, 2, Align::TOP_LEFT);
    place_pip(&tr, 1.0f, 0.0f, -2, 2, Align::TOP_RIGHT);
    place_pip(&c, 0.5f, 0.5f, 0, 0, Align::CENTER);
    place_pip(&bl, 0.0f, 1.0f, 2, -2, Align::BOTTOM_LEFT);
    place_pip(&br, 1.0f, 1.0f, -2, -2, Align::BOTTOM_RIGHT);
    render_element_once("{out_dir_str}/anchor_align.rgb", ov);
  }}

  // Target & Source base tiles + Blend modes sweeping alpha 0 -> 1 in 2.0s then holding 1.0s.
  RectangleElement dst(nullptr, nullptr);
  dst.fill_binding()->set_scheme(&kScheme_blend_dst);
  dst.set_fill_direction(GradientDirection::HORIZONTAL);
  dst.set_border_width(0);
  render_element_once("{out_dir_str}/blend_target.rgb", dst);

  RectangleElement src_rect(nullptr, nullptr);
  src_rect.fill_binding()->set_scheme(&kScheme_blend_src);
  src_rect.set_fill_direction(GradientDirection::VERTICAL);
  src_rect.set_border_radius(5);
  src_rect.set_border_width(0);
  PaddingElement src(nullptr, nullptr);
  src.set_insets(Insets{{3, 3, 3, 3}});
  src.set_element(&src_rect);
  render_element_once("{out_dir_str}/blend_source.rgb", src);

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
  constexpr uint32_t kBlendDt = 100;
  constexpr int kFadeSteps = 20;
  constexpr int kBlendFrames = 30;
  for (const auto& spec : kBlends) {{
    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(kBlendFrames) * kSize * kSize * 3u);

    for (int f = 0; f < kBlendFrames; ++f) {{
      const float alpha = f < kFadeSteps
                              ? static_cast<float>(f) / static_cast<float>(kFadeSteps)
                              : 1.0f;
      OverlayElement ov(nullptr, nullptr);
      ov.add_element(&dst, OverlayItem{{BlendMode::NORMAL, 1.0f}});
      ov.add_element(&src, OverlayItem{{spec.mode, alpha}});

      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kBlendDt;
      esphome::test::g_mock_millis = ms;
      ov.update_visibility(true);
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx;
      ctx.frame_time = ms;
      ctx.dt = static_cast<float>(kBlendDt) * 0.001f;
      ov.update_state(ctx);
      ov.draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}

    std::string blend_key = std::string("blend_") + spec.name;
    std::string out = std::string("{out_dir_str}/") + blend_key + ".rgb";
    write_rgb_bytes(out.c_str(), rgb);
    record_timing(blend_key.c_str(), kBlendDt);
  }}
}}

void render_transition_previews() {{
  struct TransSpec {{
    const char* name;
    TransitionType type;
    float progress;
  }};
  constexpr TransSpec kTransitions[] = {{
      {{"none", TransitionType::NONE, 0.5f}},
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
    constexpr uint32_t kTransDt = 100;
    constexpr uint32_t kTransDur = 20u * kTransDt;
    constexpr int kTransFrames = 60;

    MetaballsAnimationElement from_bg(nullptr, nullptr);
    from_bg.set_color_scheme(&kScheme_grad_plasma);
    from_bg.set_speed(5.0f / (static_cast<float>(kTransFrames) *
                              (static_cast<float>(kTransDt) * 0.001f)));
    TextElement from_lbl(nullptr, nullptr);
    from_lbl.set_font(&kFont_roboto_sdf);
    from_lbl.set_font_size(22.0f);
    from_lbl.set_weight(0.35f);
    from_lbl.set_color(Color::WHITE);
    from_lbl.set_outline_color(Color(4, 10, 24));
    from_lbl.set_outline_width(1.2f);
    from_lbl.set_text("A");
    OverlayElement from_el(nullptr, nullptr);
    from_el.add_element(&from_bg);
    from_el.add_element(&from_lbl);

    WaveAnimationElement to_bg(nullptr, nullptr);
    to_bg.set_color_scheme(&kScheme_grad_red);
    TextElement to_lbl(nullptr, nullptr);
    to_lbl.set_font(&kFont_roboto_sdf);
    to_lbl.set_font_size(22.0f);
    to_lbl.set_weight(0.35f);
    to_lbl.set_color(Color::WHITE);
    to_lbl.set_outline_color(Color(28, 4, 8));
    to_lbl.set_outline_width(1.2f);
    to_lbl.set_text("B");
    OverlayElement to_el(nullptr, nullptr);
    to_el.add_element(&to_bg);
    to_el.add_element(&to_lbl);

    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(false);
    seq.set_transition(spec.type, kTransDur, TransitionEasing::LINEAR, true);
    seq.add_element(&from_el);
    seq.add_element(&to_el);

    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;

    esphome::test::g_mock_millis = 1000;
    seq.update_visibility(true);
    {{
      FrameContext init_ctx;
      init_ctx.frame_time = 1000;
      init_ctx.dt = 0.0f;
      seq.update_state(init_ctx);
    }}

    // Seamless 6.0s loop: 1.0s hold A -> 2.0s A->B -> 1.0s hold B -> 2.0s B->A.
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(kTransFrames) * kSize * kSize * 3u);
    const uint32_t t0 = 1000u + 10u * kTransDt;
    for (int f = 0; f < kTransFrames; ++f) {{
      const uint32_t ms = t0 + static_cast<uint32_t>(f) * kTransDt;
      if (f == 10 || f == 40) {{
        esphome::test::g_mock_millis = ms;
        seq.next();
      }}
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx;
      ctx.frame_time = ms;
      ctx.dt = static_cast<float>(kTransDt) * 0.001f;
      seq.update_state(ctx);
      seq.draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}

    std::string trans_key = std::string("trans_") + spec.name;
    std::string out = std::string("{out_dir_str}/") + trans_key + ".rgb";
    write_rgb_bytes(out.c_str(), rgb);
    record_timing(trans_key.c_str(), kTransDt);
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
    frame.border_binding()->set_scheme(&kScheme_slate_border);
    frame.set_border_width(1);

    RectangleElement inner(nullptr, nullptr);
    inner.fill_binding()->set_scheme(&kScheme_grad_cyan);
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

  // Effect: pulse
  {{
    RectangleElement bg(nullptr, nullptr);
    bg.set_fill_color(Color(5, 22, 51));
    bg.set_border_width(0);

    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_home);
    ic.set_size(20.0f);
    ic.set_color(Color(0, 229, 255));

    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::PULSE);
    fx.set_period(1560);
    fx.set_min_alpha(0.15f);
    fx.set_max_alpha(1.0f);
    fx.set_element(&ic);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    ov.add_element(&fx);
    render_element_frames("{out_dir_str}/fx_pulse.rgb", "fx_pulse", ov, 24, 65);
  }}
  // Effect: blink
  {{
    RectangleElement bg(nullptr, nullptr);
    bg.set_fill_color(Color(48, 10, 15));
    bg.set_border_width(0);

    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_bolt);
    ic.set_size(20.0f);
    ic.set_color(Color(255, 213, 79));

    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::BLINK);
    fx.set_period(780);
    fx.set_duty_cycle(0.5f);
    fx.set_min_alpha(0.1f);
    fx.set_max_alpha(1.0f);
    fx.set_element(&ic);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    ov.add_element(&fx);
    render_element_frames("{out_dir_str}/fx_blink.rgb", "fx_blink", ov, 24, 65);
  }}
  // Effect: fade_in
  {{
    RectangleElement card(nullptr, nullptr);
    card.fill_binding()->set_scheme(&kScheme_grad_cyan);
    card.set_fill_direction(GradientDirection::DIAGONAL);
    card.set_border_radius(5);
    card.set_border_width(0);

    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{4, 4, 4, 4}});
    pad.set_element(&card);

    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::FADE_IN);
    fx.set_duration(975);
    fx.set_easing(TransitionEasing::EASE_IN_OUT);
    fx.set_element(&pad);
    render_element_frames("{out_dir_str}/fx_fade_in.rgb", "fx_fade_in", fx, 28, 65);
  }}
  // Transform: rotate
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_star);
    ic.set_size(20.0f);
    ic.color_binding()->set_scheme(&kScheme_grad_sun);
    ic.set_gradient_direction(GradientDirection::VERTICAL);

    TransformElement tx(nullptr, nullptr);
    tx.angle()->set_fn([]() -> float {{
      return static_cast<float>(esphome::test::g_mock_millis - 1000u) * (360.0f / 1560.0f);
    }});
    tx.set_element(&ic);
    render_element_frames("{out_dir_str}/tx_rotate.rgb", "tx_rotate", tx, 24, 65);
  }}
  // Transform: scale
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_bolt);
    ic.set_size(22.0f);
    ic.set_color(Color(105, 240, 174));

    TransformElement tx(nullptr, nullptr);
    auto scale_fn = []() -> float {{
      const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                       (esphome::elements::TWO_PI_F / 1560.0f);
      return 0.55f + 0.40f * std::sin(ph);
    }};
    tx.scale_x()->set_fn(scale_fn);
    tx.scale_y()->set_fn(scale_fn);
    tx.set_element(&ic);
    render_element_frames("{out_dir_str}/tx_scale.rgb", "tx_scale", tx, 24, 65);
  }}
  // Transform: pivot swing
  {{
    RectangleElement pendulum(nullptr, nullptr);
    pendulum.fill_binding()->set_scheme(&kScheme_grad_sky);
    pendulum.set_fill_direction(GradientDirection::VERTICAL);
    pendulum.set_border_radius(2);
    pendulum.set_border_width(0);

    PaddingElement bar(nullptr, nullptr);
    bar.set_insets(Insets{{4, 14, 6, 14}});
    bar.set_element(&pendulum);

    TransformElement tx(nullptr, nullptr);
    tx.set_pivot(Anchor{{.offset = {{0, 6}}, .fraction = {{0.5f, 0.0f}}}});
    tx.angle()->set_fn([]() -> float {{
      const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                       (esphome::elements::TWO_PI_F / 1560.0f);
      return 42.0f * std::sin(ph);
    }});
    tx.set_element(&bar);

    RectangleElement pin(nullptr, nullptr);
    pin.set_fill_color(Color::WHITE);
    pin.set_border_width(0);
    pin.set_border_radius(1);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&tx);
    OverlayItem pin_item;
    pin_item.width = 2;
    pin_item.height = 2;
    pin_item.anchor = Anchor{{.offset = {{0, 6}}, .fraction = {{0.5f, 0.0f}}}};
    pin_item.align = Align::CENTER;
    pin_item.has_placement = true;
    ov.add_element(&pin, pin_item);

    render_element_frames("{out_dir_str}/tx_pivot.rgb", "tx_pivot", ov, 24, 65);
  }}
}}

void render_icon_previews() {{
  // 1. solid
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_home);
    ic.set_color(Color(79, 195, 247));
    ic.set_size(22.0f);
    render_element_once("{out_dir_str}/icon_home.rgb", ic);
  }}
  // 2. gradient
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_bolt);
    ic.color_binding()->set_scheme(&kScheme_grad_sun);
    ic.set_gradient_direction(GradientDirection::VERTICAL);
    ic.set_size(24.0f);
    render_element_once("{out_dir_str}/icon_gradient.rgb", ic);
  }}
  // 3. outline
  {{
    RectangleElement card(nullptr, nullptr);
    card.set_fill_color(Color(5, 22, 51));
    card.set_border_width(0);

    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_star);
    ic.set_color(Color::WHITE);
    ic.set_outline_color(Color(255, 111, 0));
    ic.set_outline_width(1.25f);
    ic.set_size(22.0f);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&card);
    ov.add_element(&ic);
    render_element_once("{out_dir_str}/icon_outline.rgb", ov);
  }}
  // 4. glow
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_bolt);
    ic.set_color(Color(200, 248, 255));
    ic.set_glow_color(Color(0, 176, 255));
    ic.set_glow_radius(3.5f);
    ic.set_glow_alpha(0.85f);
    ic.set_size(20.0f);
    render_element_once("{out_dir_str}/icon_glow.rgb", ic);
  }}
  // 5. size 14 corner aligned
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_home);
    ic.set_color(Color(105, 240, 174));
    ic.set_size(14.0f);
    render_element_once("{out_dir_str}/icon_small.rgb", ic);
  }}
  // 6. star vector
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_star);
    ic.set_color(Color(255, 213, 79));
    ic.set_size(24.0f);
    render_element_once("{out_dir_str}/icon_star.rgb", ic);
  }}
}}

void render_gauge_previews() {{
  auto sweep_fn = []() -> float {{
    const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                     (esphome::elements::TWO_PI_F / 1560.0f);
    return 50.0f + 45.0f * std::sin(ph);
  }};

  // 1. arc 270
  {{
    GaugeElement g(nullptr, nullptr);
    g.value_binding()->set_fn(sweep_fn);
    g.set_color(Color(0, 229, 255));
    render_element_frames("{out_dir_str}/gauge_arc.rgb", "gauge_arc", g, 24, 65);
  }}
  // 2. semi-circle
  {{
    GaugeElement g(nullptr, nullptr);
    g.value_binding()->set_fn(sweep_fn);
    g.set_start_angle(180.0f);
    g.set_sweep_angle(180.0f);
    g.set_color(Color(105, 240, 174));
    render_element_frames("{out_dir_str}/gauge_semi.rgb", "gauge_semi", g, 24, 65);
  }}
  // 3. 360 ring
  {{
    GaugeElement g(nullptr, nullptr);
    g.value_binding()->set_fn(sweep_fn);
    g.set_start_angle(-90.0f);
    g.set_sweep_angle(360.0f);
    g.set_thickness(4.0f);
    g.set_color(Color(255, 167, 38));
    render_element_frames("{out_dir_str}/gauge_ring.rgb", "gauge_ring", g, 24, 65);
  }}
  // 4. gradient
  {{
    GaugeElement g(nullptr, nullptr);
    g.value_binding()->set_fn(sweep_fn);
    g.color_binding()->set_scheme(&kScheme_rainbow_conic);
    g.set_color_direction(GradientDirection::CONIC);
    g.set_thickness(4.0f);
    render_element_frames("{out_dir_str}/gauge_gradient.rgb", "gauge_gradient", g, 24, 65);
  }}
  // 5. needle + ticks
  {{
    GaugeElement g(nullptr, nullptr);
    g.value_binding()->set_fn(sweep_fn);
    g.color_binding()->set_scheme(&kScheme_grad_sun);
    g.set_ticks(7);
    g.set_needle(true);
    g.set_needle_color(Color::WHITE);
    g.set_thickness(3.0f);
    render_element_frames("{out_dir_str}/gauge_needle.rgb", "gauge_needle", g, 24, 65);
  }}
  // 6. smoothed step jump (32-frame warmup so SPRING state wraps seamlessly)
  {{
    GaugeElement g(nullptr, nullptr);
    g.value_binding()->set_fn([]() -> float {{
      return ((esphome::test::g_mock_millis - 1000u) % 2080u) < 1040u ? 15.0f : 92.0f;
    }});
    g.value_binding()->set_smoothing(SmoothingConfig{{.mode = SmoothingMode::SPRING, .duration_s = 0.45f}});
    g.set_color(Color(206, 147, 216));
    g.set_thickness(3.5f);
    render_element_frames("{out_dir_str}/gauge_smooth.rgb", "gauge_smooth", g, 32, 65, 1000, 32);
  }}
}}

void render_graph_previews() {{
  auto sample_wave = [](uint32_t step) -> float {{
    const float t = esphome::elements::TWO_PI_F * static_cast<float>(step % 24u) / 24.0f;
    return 18.0f + 5.0f * std::sin(t) + 2.0f * std::cos(t * 2.0f);
  }};

  auto seed_and_capture = [&](const char* path, const char* key, GraphElement& g,
                              float base_min, bool fixed_range) {{
    g.set_sample_interval(65);
    g.set_max_samples(24);
    if (fixed_range) {{
      g.set_min(base_min);
      g.set_max(base_min + 16.0f);
    }}
    g.set_background_color(Color(6, 14, 24));
    g.set_grid_color(Color(30, 44, 64));
    for (uint32_t i = 0; i < 24; ++i) {{
      g.push_sample(sample_wave(i));
    }}
    constexpr int kSize = {tile_px};
    constexpr int kGraphFrames = 24;
    constexpr uint32_t kGraphDt = 65;
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(kGraphFrames) * kSize * kSize * 3u);

    esphome::test::g_mock_millis = 1000;
    g.update_visibility(true);
    for (int f = 0; f < kGraphFrames; ++f) {{
      g.push_sample(sample_wave(24u + static_cast<uint32_t>(f)));
      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kGraphDt;
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx;
      ctx.frame_time = ms;
      ctx.dt = static_cast<float>(kGraphDt) * 0.001f;
      static_cast<Element&>(g).update_state(ctx);
      static_cast<Element&>(g).draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    write_rgb_bytes(path, rgb);
    record_timing(key, kGraphDt);
  }};

  // 1. line
  {{
    GraphElement g(nullptr, nullptr);
    g.set_style(GraphStyle::LINE);
    g.set_line_width(1.5f);
    g.set_color(Color(0, 229, 255));
    seed_and_capture("{out_dir_str}/graph_line.rgb", "graph_line", g, 10.0f, true);
  }}
  // 2. area
  {{
    GraphElement g(nullptr, nullptr);
    g.set_style(GraphStyle::AREA);
    g.set_line_width(1.25f);
    g.set_fill_alpha(0.40f);
    g.set_color(Color(105, 240, 174));
    seed_and_capture("{out_dir_str}/graph_area.rgb", "graph_area", g, 10.0f, true);
  }}
  // 3. bars
  {{
    GraphElement g(nullptr, nullptr);
    g.set_style(GraphStyle::BARS);
    g.set_color(Color(255, 167, 38));
    seed_and_capture("{out_dir_str}/graph_bars.rgb", "graph_bars", g, 10.0f, true);
  }}
  // 4. gradient area
  {{
    GraphElement g(nullptr, nullptr);
    g.set_style(GraphStyle::AREA);
    g.set_fill_alpha(0.45f);
    g.color_binding()->set_scheme(&kScheme_grad_sun);
    g.set_color_direction(GradientDirection::VERTICAL);
    seed_and_capture("{out_dir_str}/graph_gradient.rgb", "graph_gradient", g, 10.0f, true);
  }}
  // 5. auto range (tight spread)
  {{
    GraphElement g(nullptr, nullptr);
    g.set_style(GraphStyle::LINE);
    g.set_line_width(1.5f);
    g.set_color(Color(206, 147, 216));
    seed_and_capture("{out_dir_str}/graph_autorange.rgb", "graph_autorange", g, 0.0f, false);
  }}
}}

void render_color_previews() {{
  struct SchemeSpec {{
    const char* key;
    const ColorScheme* scheme;
  }};
  const SchemeSpec kSchemes[] = {{
      {{"scheme_static", &kScheme_scheme_static}},
      {{"scheme_gradient", &kScheme_scheme_gradient}},
      {{"scheme_sequence", &kScheme_scheme_sequence}},
      {{"scheme_mirror", &kScheme_scheme_mirror}},
      {{"scheme_inverse", &kScheme_scheme_inverse}},
      {{"scheme_rainbow", &kScheme_scheme_rainbow}},
      {{"scheme_monochromatic", &kScheme_scheme_monochromatic}},
      {{"scheme_analogous", &kScheme_scheme_analogous}},
      {{"scheme_complementary", &kScheme_scheme_complementary}},
      {{"scheme_split_complementary", &kScheme_scheme_split_complementary}},
      {{"scheme_triadic", &kScheme_scheme_triadic}},
      {{"scheme_square", &kScheme_scheme_square}},
  }};
  for (const auto& s : kSchemes) {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(s.scheme);
    r.set_fill_direction(GradientDirection::HORIZONTAL);
    r.set_border_width(0);
    std::string out = std::string("{out_dir_str}/") + s.key + ".rgb";
    render_element_once(out.c_str(), r);
  }}

  auto sweep_100 = []() -> float {{
    const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                     (esphome::elements::TWO_PI_F / (32.0f * 80.0f));
    return 50.0f + 48.0f * std::sin(ph);
  }};

  // ColorMap: stepped thresholds
  {{
    static const ColorMapStop kStops[] = {{
        {{25.0f, Color(0, 229, 255)}},
        {{55.0f, Color(105, 240, 174)}},
        {{80.0f, Color(255, 213, 79)}},
        {{100.0f, Color(255, 82, 82)}},
    }};
    static const ColorMap kSteppedMap(kStops, 4);
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(100.0f);
    b.value_binding()->set_fn(sweep_100);
    b.fill_binding()->set_map(&kSteppedMap);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{10, 2, 10, 2}});
    pad.set_element(&b);
    render_element_frames("{out_dir_str}/cmap_stepped.rgb", "cmap_stepped", pad, 32, 80);
  }}

  // ColorMap: continuous gradient interpolation
  {{
    static const ColorMap kInterpMap(&kScheme_cmap_interp_grad, 0.0f, 100.0f);
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(100.0f);
    b.value_binding()->set_fn(sweep_100);
    b.fill_binding()->set_map(&kInterpMap);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{10, 2, 10, 2}});
    pad.set_element(&b);
    render_element_frames("{out_dir_str}/cmap_interpolate.rgb", "cmap_interpolate", pad, 32, 80);
  }}

  // ColorMap: exact string cases
  {{
    static const ColorMapCase kCases[] = {{
        {{"GOOD", Color(105, 240, 174)}},
        {{"MOD", Color(255, 213, 79)}},
        {{"POOR", Color(255, 82, 82)}},
    }};
    static const ColorMap kCasesMap(kCases, 3, Color::WHITE);

    RectangleElement bg(nullptr, nullptr);
    bg.set_fill_color(Color(5, 22, 51));
    bg.set_border_width(0);

    TextElement txt(nullptr, nullptr);
    txt.set_font(&kFont_roboto_sdf);
    txt.set_font_size(8.5f);
    txt.color_binding()->set_map(&kCasesMap);
    txt.set_text_fn([]() -> std::string {{
      const uint32_t step = ((esphome::test::g_mock_millis - 1000u) / 100u) % 36u;
      if (step < 12u) return "GOOD";
      if (step < 24u) return "MOD";
      return "POOR";
    }});

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    ov.add_element(&txt);
    render_element_frames("{out_dir_str}/cmap_cases.rgb", "cmap_cases", ov, 36, 100);
  }}
}}

}}  // namespace

int main() {{
  g_timings_file = std::fopen("{out_dir_str}/timings.txt", "w");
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
  render_icon_previews();
  render_gauge_previews();
  render_graph_previews();
  render_color_previews();
  if (g_timings_file != nullptr) {{
    std::fclose(g_timings_file);
    g_timings_file = nullptr;
  }}
  return 0;
}}
"""
    return cpp, output_keys


def render_all_via_cpp(
    anim_palettes: dict[str, list[tuple[int, int, int]]],
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    out_dir: Path,
    tile_px: int = 32,
) -> tuple[dict[str, list[Image.Image]], dict[str, int]]:
    """Compile and execute the C++ renderer, returning frames and per-tile dt_ms."""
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
        "components/elements/transition.cpp",
        "components/elements/text_element.cpp",
        "components/elements/image_element.cpp",
        "components/elements/icon_element.cpp",
        "components/elements/weather_element.cpp",
        "components/elements/clock_element.cpp",
        "components/elements/rectangle_element.cpp",
        "components/elements/bar_element.cpp",
        "components/elements/gauge_element.cpp",
        "components/elements/graph_element.cpp",
        "components/elements/container_element.cpp",
        "components/elements/select_element.cpp",
        "components/elements/delegate_element.cpp",
        "components/elements/effect_element.cpp",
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

    timings: dict[str, int] = {}
    timings_path = out_dir / "timings.txt"
    if timings_path.is_file():
        for line in timings_path.read_text(encoding="utf-8").splitlines():
            parts = line.split()
            if len(parts) == 2:
                timings[parts[0]] = int(parts[1])

    frame_bytes = tile_px * tile_px * 3
    result: dict[str, list[Image.Image]] = {}
    for key in output_keys:
        raw = (out_dir / f"{key}.rgb").read_bytes()
        n = max(1, len(raw) // frame_bytes)
        result[key] = [
            Image.frombytes(
                "RGB", (tile_px, tile_px), raw[i * frame_bytes : (i + 1) * frame_bytes]
            )
            for i in range(n)
        ]
    return result, timings


# ---------------------------------------------------------------------------
# Sheet composition
# ---------------------------------------------------------------------------


def build_tile_chrome(
    display_size: int, corner_radius: int
) -> tuple[Image.Image, Image.Image]:
    mask = Image.new("L", (display_size, display_size), 0)
    mask_draw = ImageDraw.Draw(mask)
    mask_draw.rounded_rectangle(
        (0, 0, display_size - 1, display_size - 1), radius=corner_radius, fill=255
    )
    border = Image.new("RGBA", (display_size, display_size), (0, 0, 0, 0))
    border_draw = ImageDraw.Draw(border)
    border_draw.rounded_rectangle(
        (0, 0, display_size - 1, display_size - 1),
        radius=corner_radius,
        outline=(17, 24, 39, 64),
        width=1,
    )
    return mask, border


def make_rounded_tile(
    frame: Image.Image, display_size: int, mask: Image.Image, border: Image.Image
) -> Image.Image:
    """Upscale a 32x32 frame nearest-neighbor and apply rounded mask + border."""
    upscaled = frame.resize((display_size, display_size), Image.Resampling.NEAREST).convert(
        "RGBA"
    )
    tile = Image.new("RGBA", (display_size, display_size), (0, 0, 0, 0))
    tile.paste(upscaled, (0, 0), mask)
    return Image.alpha_composite(tile, border)


def export_tile(
    seq: list[Image.Image],
    out_dir: Path,
    key: str,
    tile_size: int,
    tile_mask: Image.Image,
    tile_border: Image.Image,
    dt_ms: int = ANIM_DT_MS,
) -> Path:
    """Export one individual static or animated lossless WebP tile."""
    out_path = out_dir / f"{key}.webp"
    if len(seq) > 1:
        rendered = [
            make_rounded_tile(frame, tile_size, tile_mask, tile_border)
            for frame in seq
        ]
        rendered[0].save(
            out_path,
            format="WEBP",
            save_all=True,
            append_images=rendered[1:],
            duration=dt_ms,
            loop=0,
            lossless=True,
            method=4,
        )
        if out_path.stat().st_size > 75_000:
            rendered[0].save(
                out_path,
                format="WEBP",
                save_all=True,
                append_images=rendered[1:],
                duration=dt_ms,
                loop=0,
                lossless=False,
                quality=82,
                method=4,
            )
        return out_path

    tile_img = make_rounded_tile(seq[0], tile_size, tile_mask, tile_border)
    tile_img.save(out_path, format="WEBP", lossless=True, method=4)
    return out_path


def main() -> None:
    anim_palettes, shape_configs = load_configs()
    with tempfile.TemporaryDirectory() as tmp_dir:
        frames, timings = render_all_via_cpp(
            anim_palettes, shape_configs, Path(tmp_dir), tile_px=32
        )

    out_dir = PROJECT_ROOT / "docs" / "images"
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    tile_size = 96  # Crisp 3x pixel-art scale of 32x32
    tile_mask, tile_border = build_tile_chrome(tile_size, corner_radius=8)

    total_bytes = 0
    for key in sorted(frames.keys()):
        dt_ms = timings.get(key, ANIM_DT_MS)
        out_path = export_tile(
            frames[key], out_dir, key, tile_size, tile_mask, tile_border, dt_ms=dt_ms
        )
        total_bytes += out_path.stat().st_size

    print(
        f"Exported {len(frames)} preview tiles to {out_dir.relative_to(PROJECT_ROOT)}/ "
        f"({total_bytes / 1024:.1f} KB total)"
    )


if __name__ == "__main__":
    main()
