#!/usr/bin/env python3
"""Render preview tiles for all ESPHome Elements using the real C++ element
implementations and export individual rounded WebP files into docs/images/.

Usage:
  ./bin/export_previews.py                 # Rebuild all docs/images/*.webp tiles
  ./bin/export_previews.py --list          # List all registered preview tile keys
  ./bin/export_previews.py --filter clock* # Re-render matching tiles only
"""

from __future__ import annotations

import argparse
import fnmatch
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
from elements import animation_element  # noqa: E402
from elements import color as color_mod  # noqa: E402
from elements import font as font_mod  # noqa: E402
from elements import icon_element as icon_mod  # noqa: E402


ANIM_DT_MS = 65
TEXT_FRAMES = 36
TEXT_DT_MS = 65


# ---------------------------------------------------------------------------
# Preview tile keys
# ---------------------------------------------------------------------------

WEATHER_CONDITIONS_DAY = (
    "sunny",
    "partlycloudy",
    "cloudy",
    "fog",
    "rainy",
    "pouring",
    "hail",
    "snowy",
    "snowy-rainy",
    "lightning",
    "lightning-rainy",
    "windy",
    "windy-variant",
    "exceptional",
)

WEATHER_CONDITIONS_NIGHT = (
    "clear-night",
    *WEATHER_CONDITIONS_DAY[1:],
)

# All 37 polyhedral shapes in solid_animation.
EXPECTED_SHAPES = tuple(sorted(animation_data.SHAPE_DATA.keys()))

# All 6 formulas in fractal_animation.
EXPECTED_FRACTALS = tuple(k.lower() for k in animation_element.FRACTAL_FORMULA)

PREVIEW_KEYS = (
    # Concept: Anchor & Align
    "concept_anchor_align",
    # Concept: ColorSchemes (12)
    "concept_scheme_static",
    "concept_scheme_gradient",
    "concept_scheme_sequence",
    "concept_scheme_mirror",
    "concept_scheme_inverse",
    "concept_scheme_rainbow",
    "concept_scheme_monochromatic",
    "concept_scheme_analogous",
    "concept_scheme_complementary",
    "concept_scheme_split_complementary",
    "concept_scheme_triadic",
    "concept_scheme_square",
    # Concept: GradientDirections (5)
    "concept_dir_horiz",
    "concept_dir_vert",
    "concept_dir_diag",
    "concept_dir_radial",
    "concept_dir_conic",
    # Concept: ColorMaps (3)
    "concept_cmap_stepped",
    "concept_cmap_interpolate",
    "concept_cmap_cases",
    # Concept: BlendModes (8)
    "concept_blend_target",
    "concept_blend_source",
    "concept_blend_normal",
    "concept_blend_add",
    "concept_blend_screen",
    "concept_blend_multiply",
    "concept_blend_lighten",
    "concept_blend_darken",
    # Concept: Transitions (44)
    "concept_trans_none",
    "concept_trans_fade",
    "concept_trans_fade_black",
    "concept_trans_dissolve",
    "concept_trans_checkerboard",
    "concept_trans_pixelate",
    "concept_trans_slide_left",
    "concept_trans_slide_right",
    "concept_trans_slide_up",
    "concept_trans_slide_down",
    "concept_trans_cover_left",
    "concept_trans_cover_right",
    "concept_trans_cover_up",
    "concept_trans_cover_down",
    "concept_trans_reveal_left",
    "concept_trans_reveal_right",
    "concept_trans_reveal_up",
    "concept_trans_reveal_down",
    "concept_trans_wipe_left",
    "concept_trans_wipe_right",
    "concept_trans_wipe_up",
    "concept_trans_wipe_down",
    "concept_trans_wipe_up_left",
    "concept_trans_wipe_up_right",
    "concept_trans_wipe_down_left",
    "concept_trans_wipe_down_right",
    "concept_trans_split_horizontal_out",
    "concept_trans_split_horizontal_in",
    "concept_trans_split_vertical_out",
    "concept_trans_split_vertical_in",
    "concept_trans_blinds_horizontal",
    "concept_trans_blinds_vertical",
    "concept_trans_iris_out",
    "concept_trans_iris_in",
    "concept_trans_diamond_out",
    "concept_trans_diamond_in",
    "concept_trans_box_out",
    "concept_trans_box_in",
    "concept_trans_clock_cw",
    "concept_trans_clock_ccw",
    "concept_trans_zoom_in",
    "concept_trans_zoom_out",
    "concept_trans_flip_horizontal",
    "concept_trans_flip_vertical",
    # Concept: TransitionEasing (6)
    "concept_easing_linear",
    "concept_easing_ease_in",
    "concept_easing_ease_out",
    "concept_easing_ease_in_out",
    "concept_easing_ease_in_out_cubic",
    "concept_easing_ease_out_back",
    # Concept: Smoothing (4)
    "concept_smooth_none",
    "concept_smooth_exponential",
    "concept_smooth_linear",
    "concept_smooth_spring",
    # Concept: Waveforms (5)
    "concept_wave_sine",
    "concept_wave_cosine",
    "concept_wave_triangle",
    "concept_wave_ramp",
    "concept_wave_square",
    # Clock: Isolated Property Visuals + Recipes
    "clock_prop_baseline",
    "clock_prop_bg",
    "clock_prop_border_thin",
    "clock_prop_border_thick",
    "clock_prop_center_small",
    "clock_prop_center_large",
    "clock_prop_minute_markers",
    "clock_prop_quarter_markers",
    "clock_prop_start_zero",
    "clock_prop_start_tail",
    "clock_prop_end_short",
    "clock_prop_end_long",
    "clock_prop_taper_flat",
    "clock_prop_taper_pointed",
    "clock_prop_tip_radius_off",
    "clock_prop_tip_radius_on",
    "clock_prop_smooth_off",
    "clock_prop_smooth_on",
    "clock_prop_pause_off",
    "clock_prop_pause_on",
    "clock_ex_railway",
    "clock_ex_neon",
    "clock_ex_minimal",
    # Flex: Pure Conceptual Property Visuals + Recipes
    "flex_prop_dir_row",
    "flex_prop_dir_col",
    "flex_prop_gap_0",
    "flex_prop_gap_2",
    "flex_prop_gap_5",
    "flex_prop_justify_start",
    "flex_prop_justify_center",
    "flex_prop_justify_end",
    "flex_prop_justify_between",
    "flex_prop_justify_around",
    "flex_prop_justify_evenly",
    "flex_prop_collapse_true",
    "flex_prop_collapse_false",
    "flex_prop_grow_equal",
    "flex_prop_grow_weighted",
    "flex_prop_basis_fixed",
    "flex_prop_shrink_equal",
    "flex_prop_shrink_zero",
    "flex_ex_header_clock",
    "flex_ex_sensor_row",
    # Overlay: Isolated Property Visuals + Recipes
    "overlay_prop_stack",
    "overlay_prop_placement",
    "overlay_prop_alpha_full",
    "overlay_prop_alpha_half",
    "overlay_prop_alpha_wave",
    "overlay_ex_card",
    "overlay_ex_badge",
    # Select: Behavioral demos
    "select_prop_sequence",
    "select_prop_priority",
    # Text: Isolated Property Visuals + Recipes
    "text_prop_font_stroke",
    "text_prop_font_sdf",
    "text_prop_size_sm",
    "text_prop_size_md",
    "text_prop_size_lg",
    "text_prop_weight_thin",
    "text_prop_weight_normal",
    "text_prop_weight_bold",
    "text_prop_spacing_tight",
    "text_prop_spacing_normal",
    "text_prop_spacing_wide",
    "text_prop_color_solid",
    "text_prop_color_gradient",
    "text_prop_bg",
    "text_prop_outline",
    "text_prop_glow",
    "text_prop_align",
    "text_prop_wrap_none",
    "text_prop_wrap_word",
    "text_prop_wrap_char",
    "text_prop_line_spacing",
    "text_prop_ellipsis",
    "text_prop_scroll_ltr",
    "text_prop_scroll_rtl",
    "text_prop_scroll_btt",
    "text_prop_scroll_ttb",
    "text_prop_style_reset",
    "text_prop_style_marquee",
    "text_prop_style_bounce",
    "text_prop_edge_fade",
    "text_ex_temp",
    "text_ex_ticker",
    # Icon: Isolated Property Visuals + Recipe
    "icon_prop_size_sm",
    "icon_prop_size_md",
    "icon_prop_size_lg",
    "icon_prop_weight_thin",
    "icon_prop_weight_bold",
    "icon_prop_gradient",
    "icon_prop_outline",
    "icon_prop_glow",
    "icon_prop_align",
    "icon_ex_svg_star",
    # Image: Isolated Property Visuals
    "image_prop_scale_down",
    "image_prop_scale_native",
    "image_prop_scale_up",
    "image_prop_align_tl",
    "image_prop_align_br",
    # Weather: Speed + Recipe (plus 28 day/night condition tiles)
    "weather_prop_speed_slow",
    "weather_prop_speed_fast",
    "weather_ex_card",
    # Rectangle: Isolated Property Visuals + Recipe
    "rect_prop_fill_solid",
    "rect_prop_fill_grad",
    "rect_prop_border_thin",
    "rect_prop_border_thick",
    "rect_prop_border_conic",
    "rect_prop_radius_0",
    "rect_prop_radius_6",
    "rect_prop_radius_16",
    "rect_ex_neon_card",
    # Bar: Isolated Property Visuals + Recipes
    "bar_prop_dir_horiz",
    "bar_prop_dir_vert",
    "bar_prop_reverse",
    "bar_prop_fill_grad",
    "bar_prop_background",
    "bar_prop_radius",
    "bar_prop_tip",
    "bar_prop_segments_5",
    "bar_prop_gap_0",
    "bar_prop_gap_3",
    "bar_ex_battery",
    "bar_ex_vu_vertical",
    # Gauge: Isolated Property Visuals + Recipes
    "gauge_prop_arc_270",
    "gauge_prop_arc_180",
    "gauge_prop_arc_360",
    "gauge_prop_thick_thin",
    "gauge_prop_thick_wide",
    "gauge_prop_cap_round",
    "gauge_prop_cap_butt",
    "gauge_prop_track_on",
    "gauge_prop_track_off",
    "gauge_prop_color_conic",
    "gauge_prop_needle",
    "gauge_prop_ticks",
    "gauge_ex_solar",
    "gauge_ex_ring_value",
    # Graph: Isolated Property Visuals + Recipe
    "graph_prop_style_line",
    "graph_prop_style_area",
    "graph_prop_style_bars",
    "graph_prop_line_width_thin",
    "graph_prop_line_width_thick",
    "graph_prop_fill_alpha_low",
    "graph_prop_fill_alpha_high",
    "graph_prop_dot_on",
    "graph_prop_dot_off",
    "graph_prop_bg_grid",
    "graph_prop_range_fixed",
    "graph_prop_range_auto",
    "graph_ex_temp_area",
    # Padding
    "pad_prop_all",
    "pad_prop_horiz",
    "pad_prop_vert",
    "pad_prop_asym",
    # Effect
    "effect_prop_pulse",
    "effect_prop_blink",
    "effect_prop_fade_in",
    "effect_prop_fade_out",
    "effect_prop_alpha_range",
    "effect_prop_duty_low",
    "effect_prop_duty_high",
    "effect_ex_alert",
    # Transform
    "tx_prop_offset",
    "tx_prop_scale_uniform",
    "tx_prop_scale_nonuniform",
    "tx_prop_angle",
    "tx_prop_pivot_corner",
    "tx_prop_filter_nearest",
    "tx_prop_filter_bilinear",
    "tx_ex_spin_icon",
    # Custom
    "custom_prop_default",
    "custom_prop_speed_fast",
    "custom_ex_sunny",
    "custom_ex_cloudy",
    # Animation base & parameter deltas & recipe
    "anim_prop_scheme_default",
    "anim_prop_scheme_custom",
    "anim_prop_speed_slow",
    "anim_prop_speed_fast",
    "anim_meatballs_count_2",
    "anim_meatballs_count_8",
    "anim_fire_cool_low",
    "anim_fire_cool_high",
    "anim_matrix_density_low",
    "anim_matrix_density_high",
    "anim_kaleidoscope_count_4",
    "anim_kaleidoscope_count_12",
    "anim_ex_backdrop",
    "anim_ex_solid_3d",
    # Remaining element examples
    "element_ex_when",
    "container_ex_scroll_lines",
    "delegate_ex_composed",
    "image_ex_centered_badge",
    "pad_ex_cpu_bar",
    "priority_ex_smoke_preempt",
    "select_ex_carousel",
    "sequence_ex_weather_carousel",
    "random_ex_ambient",
    "timeout_ex_clock",
    "timeout_ex_bounded_ticker",
    "repeat_ex_double_scroll",
    "weather_ex_forecast_night",
)

# Short name -> (C++ class, warmup_frames, rec_frames, dt_ms, speed)
ANIMATION_SPECS = {
    "caustics": ("CausticsAnimationElement", 40, 36, 75, 2.67 / 2.70),
    "clockwork": ("ClockworkAnimationElement", 60, 32, 65, 1.0),
    "interference": ("InterferenceAnimationElement", 75, 48, 85, 10.0 / 4.08),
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

# Formula -> (warmup_frames, rec_frames, dt_ms, speed)
FRACTAL_PREVIEW_SPECS: dict[str, tuple[int, int, int, float]] = {
    "sierpinski": (10, 36, ANIM_DT_MS, 2.4 / (36 * ANIM_DT_MS * 0.001)),
    "koch": (10, 48, 80, 6.0 / (48 * 0.080)),
}

SOLID_FRAMES = 40
SOLID_ANIM_REC_FRAMES = 48
SOLID_ANIM_DT_MS = 80
SOLID_ANIM_SPEED = (2.5189 * 8.0) / (SOLID_ANIM_REC_FRAMES * SOLID_ANIM_DT_MS * 0.001)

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


def all_preview_keys() -> list[str]:
    """Return all registered preview tile keys (sorted)."""
    keys = set(PREVIEW_KEYS)
    for name in ANIMATION_SPECS:
        keys.add(f"anim_{name}")
    for formula in EXPECTED_FRACTALS:
        keys.add(f"fractal_{formula}")
    for coloring in ("smooth", "orbit_trap"):
        keys.add(f"fractal_prop_{coloring}")
    for mode in ("wire", "hidden", "solid"):
        keys.add(f"solid_prop_{mode}")
    for shape in EXPECTED_SHAPES:
        keys.add(f"shape_{shape}")
    for cond in WEATHER_CONDITIONS_DAY:
        keys.add(f"weather_day_{cond}")
    for cond in WEATHER_CONDITIONS_NIGHT:
        keys.add(f"weather_night_{cond}")
    return sorted(keys)


def weather_loop_spec(cond: str, night: bool) -> tuple[float, int, int, float]:
    spec = WEATHER_LOOP_SPECS.get((cond, night))
    return spec if spec is not None else WEATHER_LOOP_SPECS[(cond, False)]


def find_preview_ttf() -> Path | None:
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


def _sample_lut(color_scheme_cfg: dict | str, steps: int = 256) -> list[tuple[int, int, int]]:
    scheme_cfg = color_mod.COLOR_SCHEME_SCHEMA(color_scheme_cfg)
    sampler = color_mod._scheme_config_to_sampler(scheme_cfg)
    if steps == 1:
        return [color_mod._hsv_to_rgb8(*sampler(0.0))]
    return [color_mod._hsv_to_rgb8(*sampler(i / (steps - 1))) for i in range(steps)]


def load_configs() -> tuple[
    dict[str, list[tuple[int, int, int]]],
    dict[str, tuple[str, list[tuple[int, int, int]]]],
    dict[str, tuple[str, list[tuple[int, int, int]]]],
]:
    CORE.config = {}
    animations_path = PROJECT_ROOT / "common" / "animations.yaml"
    with open(animations_path, encoding="utf-8") as f:
        entries = yaml.safe_load(f)

    anim_palettes: dict[str, list[tuple[int, int, int]]] = {}
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]] = {}
    fractal_configs: dict[str, tuple[str, list[tuple[int, int, int]]]] = {}

    for entry in entries:
        anim_type = entry.get("type", "")
        if anim_type == "solid_animation":
            shape_name = entry.get("shape", "icosahedron")
            mode = str(entry.get("mode", "hidden")).upper()
            if shape_name not in shape_configs:
                shape_configs[shape_name] = (mode, _sample_lut(entry["color_scheme"]))
        elif anim_type == "fractal_animation":
            formula_name = entry.get("formula", "julia")
            coloring = str(entry.get("coloring", "smooth")).upper()
            if formula_name not in fractal_configs:
                fractal_configs[formula_name] = (coloring, _sample_lut(entry["color_scheme"]))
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

    missing_fractals = set(EXPECTED_FRACTALS) - set(fractal_configs)
    if missing_fractals:
        raise RuntimeError(
            f"Missing fractal_animation formulas in common/animations.yaml: {sorted(missing_fractals)}"
        )

    missing_shapes = set(EXPECTED_SHAPES) - set(shape_configs)
    if missing_shapes:
        raise RuntimeError(
            f"Missing solid_animation shapes in common/animations.yaml: {sorted(missing_shapes)}"
        )
    return anim_palettes, shape_configs, fractal_configs


def generate_cpp_renderer(
    anim_palettes: dict[str, list[tuple[int, int, int]]],
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    fractal_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    out_dir: Path,
    selected_keys: set[str] | None = None,
    tile_px: int = 32,
) -> tuple[str, list[str]]:
    palette_defs = []
    mesh_defs = []
    render_calls = []
    output_keys: list[str] = []

    def is_selected(key: str) -> bool:
        return selected_keys is None or key in selected_keys

    def reg(key: str) -> str | None:
        if not is_selected(key):
            return None
        output_keys.append(key)
        return (out_dir / f"{key}.rgb").as_posix()

    def add_palette(name: str, cfg: dict | str, steps: int = 256) -> None:
        lut = _sample_lut(cfg, steps=steps)
        colors = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in lut)
        palette_defs.append(
            f"const Color kPal_{name}[{len(lut)}] = {{{colors}}};\n"
            f"const ColorScheme kScheme_{name}(kPal_{name}, {len(lut)});"
        )

    # Animations (24 non-solid, non-fractal)
    for name, (cpp_class, warmup, rec_frames, anim_dt_ms, anim_speed) in ANIMATION_SPECS.items():
        add_palette_raw = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in anim_palettes[name])
        palette_defs.append(
            f"const Color kPal_{name}[256] = {{{add_palette_raw}}};\n"
            f"const ColorScheme kScheme_{name}(kPal_{name}, 256);"
        )
        key = f"anim_{name}"
        if out_path := reg(key):
            render_calls.append(
                f'  render_animation<{cpp_class}>("{out_path}", "{key}", kScheme_{name}, '
                f"{warmup}, {rec_frames}, {anim_dt_ms}u, {anim_speed:.6f}f);"
            )

    # 6 fractal formulas + 2 coloring mode comparisons
    for formula_name, (coloring, lut) in fractal_configs.items():
        colors = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in lut)
        palette_defs.append(
            f"const Color kFractalPal_{formula_name}[256] = {{{colors}}};\n"
            f"const ColorScheme kFractalScheme_{formula_name}(kFractalPal_{formula_name}, 256);"
        )
        warmup, rec_frames, dt_ms, speed = FRACTAL_PREVIEW_SPECS.get(
            formula_name, (10, 36, ANIM_DT_MS, 1.0)
        )
        key = f"fractal_{formula_name}"
        if out_path := reg(key):
            render_calls.append(
                f'  render_fractal("{out_path}", "{key}", kFractalScheme_{formula_name}, '
                f"FractalFormula::{formula_name.upper()}, FractalColoring::{coloring}, "
                f"{warmup}, {rec_frames}, {dt_ms}u, {speed:.6f}f);"
            )

    for coloring_key, cpp_coloring in (("smooth", "SMOOTH"), ("orbit_trap", "ORBIT_TRAP")):
        key = f"fractal_prop_{coloring_key}"
        if out_path := reg(key):
            render_calls.append(
                f'  render_fractal("{out_path}", "{key}", kFractalScheme_julia, '
                f"FractalFormula::JULIA, FractalColoring::{cpp_coloring}, "
                f"10, 36, {ANIM_DT_MS}u, 1.0f);"
            )

    # 37 solid shapes + 3 modes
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
        key = f"shape_{shape_name}"
        if out_path := reg(key):
            render_calls.append(
                f'  render_solid("{out_path}", "{key}", kShapeScheme_{shape_name}, SolidMode::{mode},\n'
                f"               kVerts_{shape_name}, {len(mesh['verts'])},\n"
                f"               kEdges_{shape_name}, {len(mesh['edges'])},\n"
                f"               kFaces_{shape_name}, kNorms_{shape_name}, kFEdges_{shape_name},\n"
                f"               {len(mesh['faces'])}, {SOLID_FRAMES}, 0, {ANIM_DT_MS}u, 1.0f);"
            )

    ico_mesh = animation_data.SHAPE_DATA["icosahedron"]
    for mode_key, cpp_mode in (("wire", "WIRE"), ("hidden", "HIDDEN"), ("solid", "SOLID")):
        key = f"solid_prop_{mode_key}"
        if out_path := reg(key):
            render_calls.append(
                f'  render_solid("{out_path}", "{key}", kShapeScheme_icosahedron, SolidMode::{cpp_mode},\n'
                f"               kVerts_icosahedron, {len(ico_mesh['verts'])},\n"
                f"               kEdges_icosahedron, {len(ico_mesh['edges'])},\n"
                f"               kFaces_icosahedron, kNorms_icosahedron, kFEdges_icosahedron,\n"
                f"               {len(ico_mesh['faces'])}, {SOLID_FRAMES}, {SOLID_ANIM_REC_FRAMES}, "
                f"{SOLID_ANIM_DT_MS}u, {SOLID_ANIM_SPEED:.6f}f);"
            )

    # Palettes for elements and concept previews
    add_palette("cyan_solid", "#00a8e8", steps=1)
    add_palette("cyan_border", "#00e5ff", steps=1)
    add_palette("amber_border", "#ff8f00", steps=1)
    add_palette("navy_fill", "#0d1b2a", steps=1)
    add_palette("dark_card", "#051633", steps=1)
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
    if is_selected("anim_ex_solid_3d"):
        ssd_mesh = animation_data.SHAPE_DATA["small_stellated_dodecahedron"]
        ssd_out = (out_dir / "anim_ex_solid_3d.rgb").as_posix()
        render_calls.append(
            f'  render_solid("{ssd_out}", "anim_ex_solid_3d", kScheme_grad_cyan, SolidMode::SOLID,\n'
            f"               kVerts_small_stellated_dodecahedron, {len(ssd_mesh['verts'])},\n"
            f"               kEdges_small_stellated_dodecahedron, {len(ssd_mesh['edges'])},\n"
            f"               kFaces_small_stellated_dodecahedron, kNorms_small_stellated_dodecahedron,\n"
            f"               kFEdges_small_stellated_dodecahedron, {len(ssd_mesh['faces'])},\n"
            f"               {SOLID_FRAMES}, {SOLID_ANIM_REC_FRAMES}, {SOLID_ANIM_DT_MS}u, "
            f"{SOLID_ANIM_SPEED:.6f}f);"
        )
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

    # ColorScheme swatches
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

    for key in PREVIEW_KEYS:
        reg(key)

    weather_day_calls = []
    for cond in WEATHER_CONDITIONS_DAY:
        key = f"weather_day_{cond}"
        if path := reg(key):
            period_s, num_frames, w_dt_ms, t_start_s = weather_loop_spec(cond, False)
            weather_day_calls.append(
                f'  render_weather("{path}", "{key}", "{cond}", false, '
                f"{period_s:.6f}f, {num_frames}, {w_dt_ms}u, {t_start_s:.3f}f);"
            )

    weather_night_calls = []
    for cond in WEATHER_CONDITIONS_NIGHT:
        key = f"weather_night_{cond}"
        if path := reg(key):
            period_s, num_frames, w_dt_ms, t_start_s = weather_loop_spec(cond, True)
            weather_night_calls.append(
                f'  render_weather("{path}", "{key}", "{cond}", true, '
                f"{period_s:.6f}f, {num_frames}, {w_dt_ms}u, {t_start_s:.3f}f);"
            )

    selected_cpp = ", ".join(f'"{k}"' for k in sorted(output_keys))

    out_dir_str = out_dir.as_posix()
    palettes_block = "\n".join(palette_defs)
    meshes_block = "\n".join(mesh_defs)
    calls_block = "\n".join(render_calls)
    weather_day_str = "\n".join(weather_day_calls)
    weather_night_str = "\n".join(weather_night_calls)

    cpp = f"""#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <string>
#include <unordered_set>
#include <vector>

#include "animation_3d.h"
#include "animation_element.h"
#include "animation_fractal.h"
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
using esphome::elements::ActiveMode;
using esphome::elements::Align;
using esphome::elements::Anchor;
using esphome::elements::AnimationElement;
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
using esphome::elements::CompleteMode;
using esphome::elements::CustomAnimationElement;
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
using esphome::elements::FractalAnimationElement;
using esphome::elements::FractalColoring;
using esphome::elements::FractalFormula;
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
using esphome::elements::PriorityElement;
using esphome::elements::RandomElement;
using esphome::elements::Rect;
using esphome::elements::RectangleElement;
using esphome::elements::RepeatElement;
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
using esphome::elements::TextElement;
using esphome::elements::TextMetrics;
using esphome::elements::TextStyle;
using esphome::elements::TimeoutElement;
using esphome::elements::TopoAnimationElement;
using esphome::elements::TransformElement;
using esphome::elements::TransitionEasing;
using esphome::elements::TransitionType;
using esphome::elements::TruchetAnimationElement;
using esphome::elements::TunnelAnimationElement;
using esphome::elements::Vec3;
using esphome::elements::VoronoiAnimationElement;
using esphome::elements::WaveAnimationElement;
using esphome::elements::WaveConfig;
using esphome::elements::WaveType;
using esphome::elements::WeatherElement;
using esphome::elements::WrapMode;
using esphome::image::Image;
using esphome::time::RealTimeClock;

{fonts_block}

{icons_block}

{palettes_block}

{meshes_block}

bool should_render(const char* key) {{
  static const std::unordered_set<std::string> kSelected = {{{selected_cpp}}};
  return kSelected.count(key) > 0;
}}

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

void render_key_frames(const char* key, Element& elem,
                       int num_frames = 1, uint32_t dt_ms = {ANIM_DT_MS},
                       uint32_t start_ms = 1000, int warmup_frames = 0) {{
  if (!should_render(key)) return;
  std::string out_path = std::string("{out_dir_str}/") + key + ".rgb";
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
  write_rgb_bytes(out_path.c_str(), rgb);
  if (num_frames > 1) {{
    record_timing(key, dt_ms);
  }}
}}

void render_key_once(const char* key, Element& elem, uint32_t ms = 1000) {{
  render_key_frames(key, elem, 1, {ANIM_DT_MS}, ms);
}}

void render_anim_element(const char* out_path, const char* key,
                         AnimationElement& anim, const ColorScheme& scheme,
                         int warmup_frames, int rec_frames, uint32_t dt_ms,
                         float speed) {{
  esphome::test::g_mock_millis = 1000;
  esphome::test::g_mock_random_state = 42;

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

template <typename T>
void render_animation(const char* out_path, const char* key,
                      const ColorScheme& scheme, int warmup_frames,
                      int rec_frames, uint32_t dt_ms, float speed) {{
  T anim(nullptr, nullptr);
  render_anim_element(out_path, key, anim, scheme, warmup_frames, rec_frames,
                      dt_ms, speed);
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

void render_fractal(const char* out_path, const char* key,
                    const ColorScheme& scheme, FractalFormula formula,
                    FractalColoring coloring, int warmup_frames, int rec_frames,
                    uint32_t dt_ms, float speed) {{
  FractalAnimationElement anim(nullptr, nullptr);
  anim.set_formula(formula);
  anim.set_coloring(coloring);
  render_anim_element(out_path, key, anim, scheme, warmup_frames, rec_frames,
                      dt_ms, speed);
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

Color cat_palette(char c) {{
  switch (c) {{
    case 'K': return Color(28, 22, 20, 255);
    case 'O': return Color(245, 146, 48, 255);
    case 'D': return Color(196, 98, 24, 255);
    case 'P': return Color(255, 158, 176, 255);
    case 'W': return Color(252, 248, 240, 255);
    case 'G': return Color(102, 224, 96, 255);
    default:  return Color(0, 0, 0, 0);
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
// Concept Previews (Colors, Blend Modes, Bindings, Transitions, Layout)
// ---------------------------------------------------------------------------

void render_concept_previews() {{
  // Anchor & Align reference pips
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
    auto place_pip = [&](RectangleElement* pip, float fx, float fy, int ox, int oy, Align align) {{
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
    render_key_once("concept_anchor_align", ov);
  }}

  // 12 ColorScheme swatches
  struct SchemeSpec {{ const char* key; const ColorScheme* scheme; }};
  const SchemeSpec kSchemes[] = {{
      {{"concept_scheme_static", &kScheme_scheme_static}},
      {{"concept_scheme_gradient", &kScheme_scheme_gradient}},
      {{"concept_scheme_sequence", &kScheme_scheme_sequence}},
      {{"concept_scheme_mirror", &kScheme_scheme_mirror}},
      {{"concept_scheme_inverse", &kScheme_scheme_inverse}},
      {{"concept_scheme_rainbow", &kScheme_scheme_rainbow}},
      {{"concept_scheme_monochromatic", &kScheme_scheme_monochromatic}},
      {{"concept_scheme_analogous", &kScheme_scheme_analogous}},
      {{"concept_scheme_complementary", &kScheme_scheme_complementary}},
      {{"concept_scheme_split_complementary", &kScheme_scheme_split_complementary}},
      {{"concept_scheme_triadic", &kScheme_scheme_triadic}},
      {{"concept_scheme_square", &kScheme_scheme_square}},
  }};
  for (const auto& s : kSchemes) {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(s.scheme);
    r.set_fill_direction(GradientDirection::HORIZONTAL);
    r.set_border_width(0);
    render_key_once(s.key, r);
  }}

  // 5 GradientDirections (using same gradient scheme where possible)
  struct DirSpec {{ const char* key; const ColorScheme* scheme; GradientDirection dir; }};
  const DirSpec kDirs[] = {{
      {{"concept_dir_horiz", &kScheme_grad_cyan, GradientDirection::HORIZONTAL}},
      {{"concept_dir_vert", &kScheme_grad_cyan, GradientDirection::VERTICAL}},
      {{"concept_dir_diag", &kScheme_grad_cyan, GradientDirection::DIAGONAL}},
      {{"concept_dir_radial", &kScheme_grad_cyan, GradientDirection::RADIAL}},
      {{"concept_dir_conic", &kScheme_rainbow_conic, GradientDirection::CONIC}},
  }};
  for (const auto& d : kDirs) {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(d.scheme);
    r.set_fill_direction(d.dir);
    r.set_border_width(0);
    render_key_once(d.key, r);
  }}

  // 3 ColorMaps
  auto sweep_100 = []() -> float {{
    const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                     (esphome::elements::TWO_PI_F / (32.0f * 80.0f));
    return 50.0f + 48.0f * std::sin(ph);
  }};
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
    render_key_frames("concept_cmap_stepped", pad, 32, 80);
  }}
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
    render_key_frames("concept_cmap_interpolate", pad, 32, 80);
  }}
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
    render_key_frames("concept_cmap_cases", ov, 36, 100);
  }}

  // BlendModes
  {{
    RectangleElement dst(nullptr, nullptr);
    dst.fill_binding()->set_scheme(&kScheme_blend_dst);
    dst.set_fill_direction(GradientDirection::HORIZONTAL);
    dst.set_border_width(0);
    render_key_once("concept_blend_target", dst);

    RectangleElement src_rect(nullptr, nullptr);
    src_rect.fill_binding()->set_scheme(&kScheme_blend_src);
    src_rect.set_fill_direction(GradientDirection::VERTICAL);
    src_rect.set_border_radius(5);
    src_rect.set_border_width(0);
    PaddingElement src(nullptr, nullptr);
    src.set_insets(Insets{{3, 3, 3, 3}});
    src.set_element(&src_rect);
    render_key_once("concept_blend_source", src);

    struct BlendSpec {{ const char* key; BlendMode mode; }};
    constexpr BlendSpec kBlends[] = {{
        {{"concept_blend_normal", BlendMode::NORMAL}},
        {{"concept_blend_add", BlendMode::ADD}},
        {{"concept_blend_screen", BlendMode::SCREEN}},
        {{"concept_blend_multiply", BlendMode::MULTIPLY}},
        {{"concept_blend_lighten", BlendMode::LIGHTEN}},
        {{"concept_blend_darken", BlendMode::DARKEN}},
    }};
    constexpr uint32_t kBlendDt = 100;
    constexpr int kFadeSteps = 20;
    constexpr int kBlendFrames = 30;
    for (const auto& spec : kBlends) {{
      if (!should_render(spec.key)) continue;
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
        FrameContext ctx{{ms, static_cast<float>(kBlendDt) * 0.001f, false}};
        ov.update_state(ctx);
        ov.draw(canvas, bounds, ctx);
        append_surface_rgb(rgb, surf, kSize);
      }}
      std::string out = std::string("{out_dir_str}/") + spec.key + ".rgb";
      write_rgb_bytes(out.c_str(), rgb);
      record_timing(spec.key, kBlendDt);
    }}
  }}

  // Smoothing modes (step jump 15% -> 90% -> 15%)
  struct SmoothSpec {{ const char* key; SmoothingMode mode; Color color; }};
  const SmoothSpec kSmooths[] = {{
      {{"concept_smooth_none", SmoothingMode::NONE, Color(144, 164, 174)}},
      {{"concept_smooth_exponential", SmoothingMode::EXPONENTIAL, Color(0, 229, 255)}},
      {{"concept_smooth_linear", SmoothingMode::LINEAR, Color(255, 213, 79)}},
      {{"concept_smooth_spring", SmoothingMode::SPRING, Color(105, 240, 174)}},
  }};
  for (const auto& sp : kSmooths) {{
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(100.0f);
    b.set_border_radius(3);
    b.fill_binding()->set_color(sp.color);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.value_binding()->set_fn([]() -> float {{
      return ((esphome::test::g_mock_millis - 1000u) % 2400u) < 1200u ? 15.0f : 90.0f;
    }});
    b.value_binding()->set_smoothing(SmoothingConfig{{.mode = sp.mode, .duration_s = 0.45f}});
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_key_frames(sp.key, pad, 40, 60, 1000, 40);
  }}

  // Waveforms (animated bar driven by WaveConfig)
  struct WaveSpec {{ const char* key; WaveType type; Color color; }};
  const WaveSpec kWaves[] = {{
      {{"concept_wave_sine", WaveType::SINE, Color(0, 229, 255)}},
      {{"concept_wave_cosine", WaveType::COSINE, Color(79, 195, 247)}},
      {{"concept_wave_triangle", WaveType::TRIANGLE, Color(105, 240, 174)}},
      {{"concept_wave_ramp", WaveType::RAMP, Color(255, 213, 79)}},
      {{"concept_wave_square", WaveType::SQUARE, Color(255, 112, 67)}},
  }};
  for (const auto& ws : kWaves) {{
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(1.0f);
    b.set_border_radius(3);
    b.fill_binding()->set_color(ws.color);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    WaveConfig wc;
    wc.type = ws.type;
    wc.min = 0.1f;
    wc.max = 0.95f;
    wc.period_ms = 1920;
    b.value_binding()->set_wave(wc);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_key_frames(ws.key, pad, 32, 60);
  }}

  // Easing curves (animated FADE_IN / slide motion dot across bar)
  struct EaseSpec {{ const char* key; TransitionEasing easing; Color color; }};
  const EaseSpec kEasings[] = {{
      {{"concept_easing_linear", TransitionEasing::LINEAR, Color(144, 164, 174)}},
      {{"concept_easing_ease_in", TransitionEasing::EASE_IN, Color(79, 195, 247)}},
      {{"concept_easing_ease_out", TransitionEasing::EASE_OUT, Color(105, 240, 174)}},
      {{"concept_easing_ease_in_out", TransitionEasing::EASE_IN_OUT, Color(0, 229, 255)}},
      {{"concept_easing_ease_in_out_cubic", TransitionEasing::EASE_IN_OUT_CUBIC, Color(206, 147, 216)}},
      {{"concept_easing_ease_out_back", TransitionEasing::EASE_OUT_BACK, Color(255, 213, 79)}},
  }};
  for (const auto& es : kEasings) {{
    if (!should_render(es.key)) continue;
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr);
    a.set_fill_color(Color(5, 22, 51));
    b.set_fill_color(es.color);
    PaddingElement pb(nullptr, nullptr);
    pb.set_insets(Insets{{4, 4, 4, 4}});
    pb.set_element(&b);

    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(false);
    seq.set_transition(TransitionType::SLIDE_LEFT, 1400, es.easing, true);
    seq.add_element(&a);
    seq.add_element(&pb);

    constexpr int kSize = {tile_px};
    constexpr uint32_t kDt = 70;
    constexpr int kFrames = 52;
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(kFrames) * kSize * kSize * 3u);
    esphome::test::g_mock_millis = 1000;
    seq.update_visibility(true);
    seq.update_state(FrameContext{{1000, 0.0f, false}});
    const uint32_t t0 = 1000u + 4u * kDt;
    for (int f = 0; f < kFrames; ++f) {{
      const uint32_t ms = t0 + static_cast<uint32_t>(f) * kDt;
      if (f == 4 || f == 30) {{
        esphome::test::g_mock_millis = ms;
        seq.next();
      }}
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx{{ms, static_cast<float>(kDt) * 0.001f, false}};
      seq.update_state(ctx);
      seq.draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    std::string out = std::string("{out_dir_str}/") + es.key + ".rgb";
    write_rgb_bytes(out.c_str(), rgb);
    record_timing(es.key, kDt);
  }}
}}

void render_transition_previews() {{
  struct TransSpec {{ const char* name; TransitionType type; }};
  constexpr TransSpec kTransitions[] = {{
      {{"none", TransitionType::NONE}},
      {{"fade", TransitionType::FADE}},
      {{"fade_black", TransitionType::FADE_BLACK}},
      {{"dissolve", TransitionType::DISSOLVE}},
      {{"checkerboard", TransitionType::CHECKERBOARD}},
      {{"pixelate", TransitionType::PIXELATE}},
      {{"slide_left", TransitionType::SLIDE_LEFT}},
      {{"slide_right", TransitionType::SLIDE_RIGHT}},
      {{"slide_up", TransitionType::SLIDE_UP}},
      {{"slide_down", TransitionType::SLIDE_DOWN}},
      {{"cover_left", TransitionType::COVER_LEFT}},
      {{"cover_right", TransitionType::COVER_RIGHT}},
      {{"cover_up", TransitionType::COVER_UP}},
      {{"cover_down", TransitionType::COVER_DOWN}},
      {{"reveal_left", TransitionType::REVEAL_LEFT}},
      {{"reveal_right", TransitionType::REVEAL_RIGHT}},
      {{"reveal_up", TransitionType::REVEAL_UP}},
      {{"reveal_down", TransitionType::REVEAL_DOWN}},
      {{"wipe_left", TransitionType::WIPE_LEFT}},
      {{"wipe_right", TransitionType::WIPE_RIGHT}},
      {{"wipe_up", TransitionType::WIPE_UP}},
      {{"wipe_down", TransitionType::WIPE_DOWN}},
      {{"wipe_up_left", TransitionType::WIPE_UP_LEFT}},
      {{"wipe_up_right", TransitionType::WIPE_UP_RIGHT}},
      {{"wipe_down_left", TransitionType::WIPE_DOWN_LEFT}},
      {{"wipe_down_right", TransitionType::WIPE_DOWN_RIGHT}},
      {{"split_horizontal_out", TransitionType::SPLIT_HORIZONTAL_OUT}},
      {{"split_horizontal_in", TransitionType::SPLIT_HORIZONTAL_IN}},
      {{"split_vertical_out", TransitionType::SPLIT_VERTICAL_OUT}},
      {{"split_vertical_in", TransitionType::SPLIT_VERTICAL_IN}},
      {{"blinds_horizontal", TransitionType::BLINDS_HORIZONTAL}},
      {{"blinds_vertical", TransitionType::BLINDS_VERTICAL}},
      {{"iris_out", TransitionType::IRIS_OUT}},
      {{"iris_in", TransitionType::IRIS_IN}},
      {{"diamond_out", TransitionType::DIAMOND_OUT}},
      {{"diamond_in", TransitionType::DIAMOND_IN}},
      {{"box_out", TransitionType::BOX_OUT}},
      {{"box_in", TransitionType::BOX_IN}},
      {{"clock_cw", TransitionType::CLOCK_CW}},
      {{"clock_ccw", TransitionType::CLOCK_CCW}},
      {{"zoom_in", TransitionType::ZOOM_IN}},
      {{"zoom_out", TransitionType::ZOOM_OUT}},
      {{"flip_horizontal", TransitionType::FLIP_HORIZONTAL}},
      {{"flip_vertical", TransitionType::FLIP_VERTICAL}},
  }};

  for (const auto& spec : kTransitions) {{
    std::string trans_key = std::string("concept_trans_") + spec.name;
    if (!should_render(trans_key.c_str())) continue;

    constexpr uint32_t kTransDt = 100;
    constexpr uint32_t kTransDur = 20u * kTransDt;
    constexpr int kTransFrames = 60;

    MetaballsAnimationElement from_bg(nullptr, nullptr);
    from_bg.set_color_scheme(&kScheme_grad_plasma);
    from_bg.set_speed(5.0f / (static_cast<float>(kTransFrames) * (static_cast<float>(kTransDt) * 0.001f)));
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
    seq.update_state(FrameContext{{1000, 0.0f, false}});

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
      FrameContext ctx{{ms, static_cast<float>(kTransDt) * 0.001f, false}};
      seq.update_state(ctx);
      seq.draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    std::string out = std::string("{out_dir_str}/") + trans_key + ".rgb";
    write_rgb_bytes(out.c_str(), rgb);
    record_timing(trans_key.c_str(), kTransDt);
  }}
}}

// ---------------------------------------------------------------------------
// Clock: Isolated Property Visuals + End-of-Page Recipes
// ---------------------------------------------------------------------------

ClockOptions make_clock_opt(float start, float end, float width, float tip_width,
                            float tip_radius, Color col, bool visible,
                            bool smooth = false, uint32_t pause_ms = 0) {{
  ClockOptions opt;
  opt.start = start;
  opt.end = end;
  opt.width = width;
  opt.tip_width = tip_width;
  opt.tip_radius = tip_radius;
  opt.color = col;
  opt.visible = visible;
  opt.smooth = smooth;
  opt.pause_ms = pause_ms;
  return opt;
}}

void apply_baseline_clock(ClockElement& c, RealTimeClock& rtc) {{
  c.set_time(&rtc);
  c.set_center_radius(0.055f);
  c.set_minute_markers(make_clock_opt(0.88f, 0.96f, 0.025f, 0.025f, 0.0f, Color(204, 204, 204), false));
  c.set_hour_markers(make_clock_opt(0.72f, 0.96f, 0.070f, 0.070f, 0.0f, Color::WHITE, true));
  c.set_quarter_markers(make_clock_opt(0.72f, 0.96f, 0.070f, 0.070f, 0.0f, Color::WHITE, true));
  c.set_second_hand(make_clock_opt(-0.24f, 0.80f, 0.032f, 0.032f, 0.0f, Color(229, 25, 25), true));
  c.set_minute_hand(make_clock_opt(-0.24f, 0.90f, 0.095f, 0.062f, 0.0f, Color::WHITE, true));
  c.set_hour_hand(make_clock_opt(-0.22f, 0.62f, 0.115f, 0.085f, 0.0f, Color::WHITE, true));
}}

void render_clock_seconds_anim(const char* key, ClockElement& c, RealTimeClock& rtc,
                               bool smooth_substeps, bool top_window,
                               int top_dwell_frames = 0) {{
  if (!should_render(key)) return;
  constexpr int kSize = {tile_px};
  constexpr uint32_t kClockDt = 70;
  const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
  Surface surf;
  surf.resize(kSize, kSize, Surface::Format::RGB888);
  SurfacePool pool;

  std::vector<uint8_t> rgb;
  esphome::test::g_mock_millis = 1000;
  c.update_visibility(true);

  if (top_window) {{
    // Sweep across 48s..12s, optionally dwelling at 12 o'clock when top_dwell_frames > 0
    std::vector<uint8_t> secs;
    for (int s = 48; s <= 58; ++s) secs.push_back(static_cast<uint8_t>(s));
    if (top_dwell_frames > 0) {{
      for (int p = 0; p < top_dwell_frames; ++p) secs.push_back(59);
    }} else {{
      secs.push_back(59);
    }}
    for (int s = 0; s <= 12; ++s) secs.push_back(static_cast<uint8_t>(s));
    rgb.reserve(secs.size() * kSize * kSize * 3u);
    for (size_t f = 0; f < secs.size(); ++f) {{
      rtc.set_time(ESPTime{{.second = secs[f], .minute = 9, .hour = 10, .valid = true}});
      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kClockDt;
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx{{ms, static_cast<float>(kClockDt) * 0.001f, false}};
      static_cast<Element&>(c).update_state(ctx);
      static_cast<Element&>(c).draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
  }} else if (!smooth_substeps) {{
    // Discrete 1-second jumps held for 4 frames each (70ms * 4 = 280ms per step across 10s)
    rgb.reserve(40u * kSize * kSize * 3u);
    for (int f = 0; f < 40; ++f) {{
      const uint8_t s = static_cast<uint8_t>(50 + (f / 4)) % 60;
      rtc.set_time(ESPTime{{.second = s, .minute = 9, .hour = 10, .valid = true}});
      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kClockDt;
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx{{ms, static_cast<float>(kClockDt) * 0.001f, false}};
      static_cast<Element&>(c).update_state(ctx);
      static_cast<Element&>(c).draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
  }} else {{
    rgb.reserve(60u * kSize * kSize * 3u);
    for (int f = 0; f < 60; ++f) {{
      const uint8_t s = static_cast<uint8_t>((35 + f) % 60);
      rtc.set_time(ESPTime{{.second = s, .minute = 9, .hour = 10, .valid = true}});
      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kClockDt;
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx{{ms, static_cast<float>(kClockDt) * 0.001f, false}};
      static_cast<Element&>(c).update_state(ctx);
      static_cast<Element&>(c).draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
  }}
  std::string out_path = std::string("{out_dir_str}/") + key + ".rgb";
  write_rgb_bytes(out_path.c_str(), rgb);
  record_timing(key, kClockDt);
}}

void render_clock_minutes_anim(const char* key, ClockElement& c, RealTimeClock& rtc) {{
  if (!should_render(key)) return;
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
    FrameContext ctx{{ms, static_cast<float>(kClockDt) * 0.001f, false}};
    static_cast<Element&>(c).update_state(ctx);
    static_cast<Element&>(c).draw(canvas, bounds, ctx);
    append_surface_rgb(rgb, surf, kSize);
  }}
  std::string out_path = std::string("{out_dir_str}/") + key + ".rgb";
  write_rgb_bytes(out_path.c_str(), rgb);
  record_timing(key, kClockDt);
}}

void render_clock_previews() {{
  RealTimeClock rtc;
  rtc.set_time(ESPTime{{.second = 35, .minute = 9, .hour = 10, .valid = true}});

  // Baseline
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); render_key_once("clock_prop_baseline", c); }}
  // background_color
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_background_color(Color(13, 27, 42)); render_key_once("clock_prop_bg", c); }}
  // border_color + border_width
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_border_color(Color(79, 195, 247)); c.set_border_width(0.04f); render_key_once("clock_prop_border_thin", c); }}
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_border_color(Color(79, 195, 247)); c.set_border_width(0.12f); render_key_once("clock_prop_border_thick", c); }}
  // center_color + center_radius
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_center_color(Color(255, 179, 0)); c.set_center_radius(0.055f); render_key_once("clock_prop_center_small", c); }}
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_center_color(Color(255, 179, 0)); c.set_center_radius(0.16f); render_key_once("clock_prop_center_large", c); }}
  // minute_markers
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_minute_markers(make_clock_opt(0.88f, 0.96f, 0.025f, 0.025f, 0.0f, Color(79, 195, 247), true)); render_key_once("clock_prop_minute_markers", c); }}
  // quarter_markers
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_quarter_markers(make_clock_opt(0.62f, 0.96f, 0.100f, 0.100f, 0.0f, Color(255, 179, 0), true)); render_key_once("clock_prop_quarter_markers", c); }}
  // ClockOptions.start (0.0 vs counterweight tail)
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_second_hand(make_clock_opt(0.0f, 0.80f, 0.032f, 0.032f, 0.0f, Color(229, 25, 25), true));
    c.set_minute_hand(make_clock_opt(0.0f, 0.90f, 0.095f, 0.062f, 0.0f, Color::WHITE, true));
    c.set_hour_hand(make_clock_opt(0.0f, 0.62f, 0.115f, 0.085f, 0.0f, Color::WHITE, true));
    render_key_once("clock_prop_start_zero", c);
  }}
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_second_hand(make_clock_opt(-0.35f, 0.80f, 0.032f, 0.032f, 0.0f, Color(229, 25, 25), true));
    c.set_minute_hand(make_clock_opt(-0.35f, 0.90f, 0.095f, 0.062f, 0.0f, Color::WHITE, true));
    c.set_hour_hand(make_clock_opt(-0.35f, 0.62f, 0.115f, 0.085f, 0.0f, Color::WHITE, true));
    render_key_once("clock_prop_start_tail", c);
  }}
  // ClockOptions.end (short vs long)
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_minute_hand(make_clock_opt(-0.20f, 0.55f, 0.095f, 0.062f, 0.0f, Color::WHITE, true));
    c.set_hour_hand(make_clock_opt(-0.18f, 0.42f, 0.115f, 0.085f, 0.0f, Color::WHITE, true));
    render_key_once("clock_prop_end_short", c);
  }}
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_minute_hand(make_clock_opt(-0.24f, 0.94f, 0.095f, 0.062f, 0.0f, Color::WHITE, true));
    c.set_hour_hand(make_clock_opt(-0.22f, 0.72f, 0.115f, 0.085f, 0.0f, Color::WHITE, true));
    render_key_once("clock_prop_end_long", c);
  }}
  // width vs tip_width (flat vs pointed)
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_minute_hand(make_clock_opt(-0.24f, 0.90f, 0.110f, 0.110f, 0.0f, Color::WHITE, true));
    c.set_hour_hand(make_clock_opt(-0.22f, 0.62f, 0.130f, 0.130f, 0.0f, Color::WHITE, true));
    render_key_once("clock_prop_taper_flat", c);
  }}
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_minute_hand(make_clock_opt(-0.24f, 0.90f, 0.130f, 0.025f, 0.0f, Color::WHITE, true));
    c.set_hour_hand(make_clock_opt(-0.22f, 0.62f, 0.150f, 0.030f, 0.0f, Color::WHITE, true));
    render_key_once("clock_prop_taper_pointed", c);
  }}
  // tip_radius (0 vs 0.13)
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); render_key_once("clock_prop_tip_radius_off", c); }}
  {{ ClockElement c(nullptr, nullptr); apply_baseline_clock(c, rtc); c.set_second_hand(make_clock_opt(-0.30f, 0.65f, 0.032f, 0.028f, 0.13f, Color(229, 25, 25), true)); render_key_once("clock_prop_tip_radius_on", c); }}

  // Animated smooth: false vs true (on second_hand)
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_second_hand(make_clock_opt(-0.24f, 0.80f, 0.032f, 0.032f, 0.0f, Color(229, 25, 25), true, false, 0));
    render_clock_seconds_anim("clock_prop_smooth_off", c, rtc, false, false);
  }}
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_second_hand(make_clock_opt(-0.24f, 0.80f, 0.032f, 0.032f, 0.0f, Color(229, 25, 25), true, true, 0));
    render_clock_seconds_anim("clock_prop_smooth_on", c, rtc, true, false);
  }}
  // Animated pause: 0ms vs 1500ms
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_second_hand(make_clock_opt(-0.24f, 0.80f, 0.032f, 0.032f, 0.0f, Color(229, 25, 25), true, true, 0));
    render_clock_seconds_anim("clock_prop_pause_off", c, rtc, true, true, 0);
  }}
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_second_hand(make_clock_opt(-0.24f, 0.80f, 0.032f, 0.032f, 0.0f, Color(229, 25, 25), true, true, 1500));
    render_clock_seconds_anim("clock_prop_pause_on", c, rtc, true, true, 10);
  }}

  // Recipes
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    Color dark(20, 28, 38);
    c.set_background_color(Color(236, 239, 241));
    c.set_border_color(Color(55, 71, 79));
    c.set_border_width(0.06f);
    c.set_hour_markers(make_clock_opt(0.72f, 0.94f, 0.070f, 0.070f, 0.0f, dark, true));
    c.set_quarter_markers(make_clock_opt(0.70f, 0.94f, 0.080f, 0.080f, 0.0f, dark, true));
    c.set_second_hand(make_clock_opt(-0.30f, 0.65f, 0.032f, 0.028f, 0.105f, Color(229, 25, 25), true, true, 1500));
    c.set_minute_hand(make_clock_opt(-0.24f, 0.88f, 0.095f, 0.062f, 0.0f, dark, true));
    c.set_hour_hand(make_clock_opt(-0.22f, 0.60f, 0.115f, 0.085f, 0.0f, dark, true));
    render_clock_seconds_anim("clock_ex_railway", c, rtc, true, true, 10);
  }}
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
    c.set_background_color(Color(13, 27, 42));
    c.set_border_color(Color(79, 195, 247));
    c.set_border_width(0.06f);
    c.set_minute_markers(make_clock_opt(0.88f, 0.96f, 0.025f, 0.025f, 0.0f, Color(30, 58, 95), true));
    c.set_second_hand(make_clock_opt(-0.30f, 0.85f, 0.032f, 0.028f, 0.0f, Color(229, 25, 25), true, true, 0));
    render_clock_seconds_anim("clock_ex_neon", c, rtc, true, false);
  }}
  {{
    ClockElement c(nullptr, nullptr);
    apply_baseline_clock(c, rtc);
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
    render_clock_minutes_anim("clock_ex_minimal", c, rtc);
  }}
}}

// ---------------------------------------------------------------------------
// Flex, Overlay & Select Previews
// ---------------------------------------------------------------------------

void render_flex_and_overlay_previews() {{
  auto init_box = [](RectangleElement& r, const ColorScheme& scheme) {{
    r.fill_binding()->set_scheme(&scheme);
    r.set_border_width(0);
  }};

  // Direction: ROW vs COLUMN
  for (auto [key, dir] : std::vector<std::pair<const char*, FlexDirection>>{{
           {{"flex_prop_dir_row", FlexDirection::ROW}},
           {{"flex_prop_dir_col", FlexDirection::COLUMN}},
       }}) {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_red); init_box(b, kScheme_flex_green); init_box(c, kScheme_flex_blue);
    FlexElement f(nullptr, nullptr);
    f.set_direction(dir);
    f.set_gap(1);
    f.add_element(&a, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&b, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&c, FlexItem{{1.0f, 1.0f, 0}});
    render_key_once(key, f);
  }}

  // Gap: 0, 2, 5
  for (auto [key, gap] : std::vector<std::pair<const char*, int>>{{
           {{"flex_prop_gap_0", 0}},
           {{"flex_prop_gap_2", 2}},
           {{"flex_prop_gap_5", 5}},
       }}) {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_red); init_box(b, kScheme_flex_green); init_box(c, kScheme_flex_blue);
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::ROW);
    f.set_gap(gap);
    f.add_element(&a, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&b, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&c, FlexItem{{1.0f, 1.0f, 0}});
    render_key_once(key, f);
  }}

  // JustifyContent: all 6 modes (3 boxes of flex_basis: 6 inside 32px)
  for (auto [key, jc] : std::vector<std::pair<const char*, JustifyContent>>{{
           {{"flex_prop_justify_start", JustifyContent::START}},
           {{"flex_prop_justify_center", JustifyContent::CENTER}},
           {{"flex_prop_justify_end", JustifyContent::END}},
           {{"flex_prop_justify_between", JustifyContent::SPACE_BETWEEN}},
           {{"flex_prop_justify_around", JustifyContent::SPACE_AROUND}},
           {{"flex_prop_justify_evenly", JustifyContent::SPACE_EVENLY}},
       }}) {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_coral); init_box(b, kScheme_flex_yellow); init_box(c, kScheme_flex_green);
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::ROW);
    f.set_justify_content(jc);
    f.add_element(&a, FlexItem{{0.0f, 1.0f, 6}});
    f.add_element(&b, FlexItem{{0.0f, 1.0f, 6}});
    f.add_element(&c, FlexItem{{0.0f, 1.0f, 6}});
    render_key_once(key, f);
  }}

  // collapse_inactive: true vs false
  for (auto [key, collapse] : std::vector<std::pair<const char*, bool>>{{
           {{"flex_prop_collapse_true", true}},
           {{"flex_prop_collapse_false", false}},
       }}) {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_red); init_box(b, kScheme_flex_green); init_box(c, kScheme_flex_blue);
    b.set_condition([](Element&) {{ return false; }});
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::ROW);
    f.set_gap(1);
    f.set_collapse_inactive(collapse);
    f.add_element(&a, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&b, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&c, FlexItem{{1.0f, 1.0f, 0}});
    render_key_once(key, f);
  }}

  // flex / flex_grow: equal (1:1:1) vs weighted (1:2:1)
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_purple); init_box(b, kScheme_flex_teal); init_box(c, kScheme_flex_orange);
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::ROW);
    f.set_gap(1);
    f.add_element(&a, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&b, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&c, FlexItem{{1.0f, 1.0f, 0}});
    render_key_once("flex_prop_grow_equal", f);
  }}
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_purple); init_box(b, kScheme_flex_teal); init_box(c, kScheme_flex_orange);
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::ROW);
    f.set_gap(1);
    f.add_element(&a, FlexItem{{1.0f, 1.0f, 0}});
    f.add_element(&b, FlexItem{{2.0f, 1.0f, 0}});
    f.add_element(&c, FlexItem{{1.0f, 1.0f, 0}});
    render_key_once("flex_prop_grow_weighted", f);
  }}

  // flex_basis: fixed 8px header + growing body
  {{
    RectangleElement hdr(nullptr, nullptr), body(nullptr, nullptr);
    init_box(hdr, kScheme_header_blue); init_box(body, kScheme_flex_teal);
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::COLUMN);
    f.set_gap(1);
    f.add_element(&hdr, FlexItem{{0.0f, 1.0f, 8}});
    f.add_element(&body, FlexItem{{1.0f, 1.0f, 0}});
    render_key_once("flex_prop_basis_fixed", f);
  }}

  // flex_shrink: equal vs zero on first item (3 items of basis 16 inside 32px)
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_red); init_box(b, kScheme_flex_green); init_box(c, kScheme_flex_blue);
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::ROW);
    f.add_element(&a, FlexItem{{0.0f, 1.0f, 16}});
    f.add_element(&b, FlexItem{{0.0f, 1.0f, 16}});
    f.add_element(&c, FlexItem{{0.0f, 1.0f, 16}});
    render_key_once("flex_prop_shrink_equal", f);
  }}
  {{
    RectangleElement a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
    init_box(a, kScheme_flex_red); init_box(b, kScheme_flex_green); init_box(c, kScheme_flex_blue);
    FlexElement f(nullptr, nullptr);
    f.set_direction(FlexDirection::ROW);
    f.add_element(&a, FlexItem{{0.0f, 0.0f, 16}});
    f.add_element(&b, FlexItem{{0.0f, 1.0f, 16}});
    f.add_element(&c, FlexItem{{0.0f, 1.0f, 16}});
    render_key_once("flex_prop_shrink_zero", f);
  }}

  // Flex recipes
  {{
    RealTimeClock rtc;
    rtc.set_time(ESPTime{{.second = 35, .minute = 9, .hour = 10, .valid = true}});
    RectangleElement hdr_bg(nullptr, nullptr);
    init_box(hdr_bg, kScheme_header_blue);
    TextElement hdr_txt(nullptr, nullptr);
    hdr_txt.set_font(&kFont_roboto_sdf);
    hdr_txt.set_font_size(9.0f);
    hdr_txt.set_color(Color::WHITE);
    hdr_txt.set_text("TIME");
    OverlayElement hdr(nullptr, nullptr);
    hdr.add_element(&hdr_bg);
    hdr.add_element(&hdr_txt);

    RectangleElement body_bg(nullptr, nullptr);
    init_box(body_bg, kScheme_navy_fill);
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
    flex.add_element(&hdr, FlexItem{{0.0f, 1.0f, 10}});
    flex.add_element(&body, FlexItem{{1.0f, 1.0f, 0}});
    render_key_once("flex_ex_header_clock", flex);
  }}
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_bolt);
    ic.set_size(10.0f);
    ic.set_color(Color(255, 213, 79));

    TextElement txt(nullptr, nullptr);
    txt.set_font(&kFont_roboto_sdf);
    txt.set_font_size(8.5f);
    txt.set_color(Color::WHITE);
    txt.set_text("4.2k");

    FlexElement row(nullptr, nullptr);
    row.set_direction(FlexDirection::ROW);
    row.set_gap(1);
    row.add_element(&ic, FlexItem{{0.0f, 1.0f, 11}});
    row.add_element(&txt, FlexItem{{1.0f, 1.0f, 0}});

    BarElement bar(nullptr, nullptr);
    bar.set_min(0.0f);
    bar.set_max(10.0f);
    bar.set_value(4.2f);
    bar.fill_binding()->set_scheme(&kScheme_grad_amber);
    bar.background_binding()->set_scheme(&kScheme_bar_track);
    bar.set_border_radius(2);

    FlexElement col(nullptr, nullptr);
    col.set_direction(FlexDirection::COLUMN);
    col.set_gap(2);
    col.add_element(&row, FlexItem{{1.0f, 1.0f, 0}});
    col.add_element(&bar, FlexItem{{0.0f, 1.0f, 6}});

    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{4, 2, 4, 2}});
    pad.set_element(&col);
    render_key_once("flex_ex_sensor_row", pad);
  }}

  // Overlay: stacking order (back-to-front)
  {{
    RectangleElement base(nullptr, nullptr);
    init_box(base, kScheme_navy_fill);
    RectangleElement mid(nullptr, nullptr);
    mid.set_fill_color(Color(21, 101, 192));
    mid.set_border_radius(4);
    mid.set_border_width(0);
    PaddingElement mid_pad(nullptr, nullptr);
    mid_pad.set_insets(Insets{{4, 4, 4, 4}});
    mid_pad.set_element(&mid);
    RectangleElement top(nullptr, nullptr);
    top.set_fill_color(Color(0, 229, 255));
    top.set_border_radius(3);
    top.set_border_width(0);
    PaddingElement top_pad(nullptr, nullptr);
    top_pad.set_insets(Insets{{9, 9, 9, 9}});
    top_pad.set_element(&top);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&base);
    ov.add_element(&mid_pad);
    ov.add_element(&top_pad);
    render_key_once("overlay_prop_stack", ov);
  }}
  // Overlay: sub-box placement
  {{
    RectangleElement bg(nullptr, nullptr);
    init_box(bg, kScheme_dark_card);
    RectangleElement pip(nullptr, nullptr);
    pip.set_fill_color(Color(255, 82, 82));
    pip.set_border_width(0);
    pip.set_border_radius(1);
    RectangleElement strip(nullptr, nullptr);
    strip.set_fill_color(Color(0, 229, 255));
    strip.set_border_width(0);

    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    OverlayItem pip_item;
    pip_item.width = 5;
    pip_item.height = 5;
    pip_item.anchor = Anchor{{.offset = {{-2, 2}}, .fraction = {{1.0f, 0.0f}}}};
    pip_item.align = Align::TOP_RIGHT;
    pip_item.has_placement = true;
    ov.add_element(&pip, pip_item);

    OverlayItem strip_item;
    strip_item.height = 3;
    strip_item.anchor = Anchor{{.offset = {{0, 0}}, .fraction = {{0.5f, 1.0f}}}};
    strip_item.align = Align::BOTTOM_CENTER;
    strip_item.has_placement = true;
    ov.add_element(&strip, strip_item);
    render_key_once("overlay_prop_placement", ov);
  }}
  // Overlay: alpha (1.0, 0.45, wave)
  for (auto [key, alpha_val] : std::vector<std::pair<const char*, float>>{{
           {{"overlay_prop_alpha_full", 1.0f}},
           {{"overlay_prop_alpha_half", 0.45f}},
       }}) {{
    RectangleElement bg(nullptr, nullptr);
    init_box(bg, kScheme_grad_amber);
    RectangleElement card(nullptr, nullptr);
    card.set_fill_color(Color(0, 229, 255));
    card.set_border_radius(5);
    card.set_border_width(0);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{5, 5, 5, 5}});
    pad.set_element(&card);
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    ov.add_element(&pad, OverlayItem{{BlendMode::NORMAL, alpha_val}});
    render_key_once(key, ov);
  }}
  {{
    RectangleElement bg(nullptr, nullptr);
    init_box(bg, kScheme_grad_amber);
    RectangleElement card(nullptr, nullptr);
    card.set_fill_color(Color(0, 229, 255));
    card.set_border_radius(5);
    card.set_border_width(0);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{5, 5, 5, 5}});
    pad.set_element(&card);
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    ov.add_element(&pad, OverlayItem{{BlendMode::NORMAL, 1.0f}});
    WaveConfig wc;
    wc.type = WaveType::SINE;
    wc.min = 0.05f;
    wc.max = 1.0f;
    wc.period_ms = 1920;
    ov.alpha_binding(1)->set_wave(wc);
    render_key_frames("overlay_prop_alpha_wave", ov, 32, 60);
  }}
  // Overlay recipes
  {{
    WaveAnimationElement wave(nullptr, nullptr);
    wave.set_color_scheme(&kScheme_grad_amber);
    RectangleElement card(nullptr, nullptr);
    card.fill_binding()->set_scheme(&kScheme_navy_fill);
    card.border_binding()->set_scheme(&kScheme_cyan_border);
    card.set_border_width(1);
    card.set_border_radius(5);
    PaddingElement padded_card(nullptr, nullptr);
    padded_card.set_insets(Insets{{6, 3, 6, 3}});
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
    render_key_once("overlay_ex_card", ov, 2500);
  }}
  {{
    RectangleElement bg(nullptr, nullptr);
    init_box(bg, kScheme_dark_card);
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
    pip_item.blend_mode = BlendMode::SCREEN;
    pip_item.alpha = 0.9f;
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
    render_key_once("overlay_ex_badge", ov);
  }}

  // Select behavioral demos: Sequence A->B->C and Priority preemption
  if (should_render("select_prop_sequence")) {{
    auto mk_page = [&](const char* txt, Color bgc, Color fgc) -> std::pair<RectangleElement*, TextElement*> {{
      auto* r = new RectangleElement(nullptr, nullptr);
      r->set_fill_color(bgc);
      r->set_border_width(0);
      auto* t = new TextElement(nullptr, nullptr);
      t->set_font(&kFont_roboto_sdf);
      t->set_font_size(14.0f);
      t->set_color(fgc);
      t->set_text(txt);
      return {{r, t}};
    }};
    auto [r1, t1] = mk_page("1", Color(5, 22, 51), Color(0, 229, 255));
    auto [r2, t2] = mk_page("2", Color(4, 36, 43), Color(105, 240, 174));
    auto [r3, t3] = mk_page("3", Color(36, 24, 0), Color(255, 213, 79));
    OverlayElement p1(nullptr, nullptr), p2(nullptr, nullptr), p3(nullptr, nullptr);
    p1.add_element(r1); p1.add_element(t1);
    p2.add_element(r2); p2.add_element(t2);
    p3.add_element(r3); p3.add_element(t3);
    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(false);
    seq.set_transition(TransitionType::SLIDE_LEFT, 600, TransitionEasing::EASE_IN_OUT, true);
    seq.add_element(&p1);
    seq.add_element(&p2);
    seq.add_element(&p3);

    constexpr int kSize = {tile_px};
    constexpr uint32_t kDt = 75;
    constexpr int kFrames = 48;
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(kFrames) * kSize * kSize * 3u);
    esphome::test::g_mock_millis = 1000;
    seq.update_visibility(true);
    seq.update_state(FrameContext{{1000, 0.0f, false}});
    for (int f = 0; f < kFrames; ++f) {{
      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kDt;
      if (f == 8 || f == 24 || f == 40) {{
        esphome::test::g_mock_millis = ms;
        seq.next();
      }}
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx{{ms, static_cast<float>(kDt) * 0.001f, false}};
      seq.update_state(ctx);
      seq.draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    write_rgb_bytes("{out_dir_str}/select_prop_sequence.rgb", rgb);
    record_timing("select_prop_sequence", kDt);
    delete r1; delete t1; delete r2; delete t2; delete r3; delete t3;
  }}

  if (should_render("select_prop_priority")) {{
    bool alert_active = false;
    RectangleElement alert_bg(nullptr, nullptr);
    alert_bg.set_fill_color(Color(54, 10, 15));
    TextElement alert_txt(nullptr, nullptr);
    alert_txt.set_font(&StrokeFont::instance());
    alert_txt.set_font_size(9.0f);
    alert_txt.set_color(Color(255, 82, 82));
    alert_txt.set_text("ALERT");
    OverlayElement alert(nullptr, nullptr);
    alert.set_condition([&](Element&) {{ return alert_active; }});
    alert.add_element(&alert_bg);
    alert.add_element(&alert_txt);

    RectangleElement norm_bg(nullptr, nullptr);
    norm_bg.set_fill_color(Color(5, 22, 51));
    TextElement norm_txt(nullptr, nullptr);
    norm_txt.set_font(&kFont_roboto_sdf);
    norm_txt.set_font_size(10.0f);
    norm_txt.set_color(Color(0, 229, 255));
    norm_txt.set_text("OK");
    OverlayElement norm(nullptr, nullptr);
    norm.add_element(&norm_bg);
    norm.add_element(&norm_txt);

    PriorityElement prio(nullptr, nullptr);
    prio.set_transition(TransitionType::FADE, 450, TransitionEasing::EASE_IN_OUT, false);
    prio.add_element(&alert);
    prio.add_element(&norm);

    constexpr int kSize = {tile_px};
    constexpr uint32_t kDt = 75;
    constexpr int kFrames = 48;
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(kFrames) * kSize * kSize * 3u);
    esphome::test::g_mock_millis = 1000;
    prio.update_visibility(true);
    for (int f = 0; f < kFrames; ++f) {{
      alert_active = (f >= 12 && f < 34);
      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * kDt;
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx{{ms, static_cast<float>(kDt) * 0.001f, false}};
      prio.update_state(ctx);
      prio.update_visibility(true);
      prio.draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    write_rgb_bytes("{out_dir_str}/select_prop_priority.rgb", rgb);
    record_timing("select_prop_priority", kDt);
  }}
}}

// ---------------------------------------------------------------------------
// Text Previews (Isolated Properties + Recipes)
// ---------------------------------------------------------------------------

void render_text_previews() {{
  auto init_text = [](TextElement& el, const char* txt = "Hi!") {{
    el.set_font(&kFont_roboto_sdf);
    el.set_font_size(10.0f);
    el.set_color(Color::WHITE);
    el.set_text(txt);
  }};

  // font: stroke vs sdf
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&StrokeFont::instance());
    el.set_font_size(11.0f);
    el.set_color(Color::WHITE);
    el.set_text("ABC");
    render_key_once("text_prop_font_stroke", el);
  }}
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "ABC");
    el.set_font_size(11.0f);
    render_key_once("text_prop_font_sdf", el);
  }}

  // font_size: 7, 11, 16
  for (auto [key, sz] : std::vector<std::pair<const char*, float>>{{
           {{"text_prop_size_sm", 7.0f}},
           {{"text_prop_size_md", 11.0f}},
           {{"text_prop_size_lg", 16.0f}},
       }}) {{
    TextElement el(nullptr, nullptr);
    init_text(el, "21°");
    el.set_font_size(sz);
    render_key_once(key, el);
  }}

  // weight: -0.8, 0.0, 1.2
  for (auto [key, wt] : std::vector<std::pair<const char*, float>>{{
           {{"text_prop_weight_thin", -0.8f}},
           {{"text_prop_weight_normal", 0.0f}},
           {{"text_prop_weight_bold", 1.2f}},
       }}) {{
    TextElement el(nullptr, nullptr);
    init_text(el, "HI");
    el.set_font_size(14.0f);
    el.set_weight(wt);
    render_key_once(key, el);
  }}

  // letter_spacing: -1, 0, 2
  for (auto [key, ls] : std::vector<std::pair<const char*, float>>{{
           {{"text_prop_spacing_tight", -1.0f}},
           {{"text_prop_spacing_normal", 0.0f}},
           {{"text_prop_spacing_wide", 2.0f}},
       }}) {{
    TextElement el(nullptr, nullptr);
    init_text(el, "ABCD");
    el.set_font_size(8.5f);
    el.set_letter_spacing(ls);
    render_key_once(key, el);
  }}

  // color + color_direction
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "21.4°");
    el.set_font_size(10.5f);
    el.set_color(Color(0, 229, 255));
    render_key_once("text_prop_color_solid", el);
  }}
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "21.4°");
    el.set_font_size(10.5f);
    el.color_binding()->set_scheme(&kScheme_grad_sun);
    el.set_color_direction(GradientDirection::HORIZONTAL);
    render_key_once("text_prop_color_gradient", el);
  }}

  // background_color
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "LIVE");
    el.set_font_size(9.0f);
    el.set_background_color(Color(21, 101, 192));
    render_key_once("text_prop_bg", el);
  }}
  // outline
  {{
    RectangleElement card(nullptr, nullptr);
    card.fill_binding()->set_scheme(&kScheme_grad_sky);
    card.set_fill_direction(GradientDirection::VERTICAL);
    TextElement el(nullptr, nullptr);
    init_text(el, "21.4°");
    el.set_outline_color(Color(5, 10, 25));
    el.set_outline_width(0.8f);
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&card);
    ov.add_element(&el);
    render_key_once("text_prop_outline", ov);
  }}
  // glow
  {{
    TextElement el(nullptr, nullptr);
    el.set_font(&StrokeFont::instance());
    el.set_font_size(13.0f);
    el.set_color(Color(200, 248, 255));
    el.set_glow_color(Color(0, 140, 255));
    el.set_glow_radius(3.0f);
    el.set_glow_alpha(0.85f);
    el.set_text("HI!");
    render_key_once("text_prop_glow", el);
  }}
  // anchor & align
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
    render_key_once("text_prop_align", ov);
  }}

  // wrap: NONE vs WORD vs CHAR
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "MAX\\n21.4°");
    el.set_font_size(8.0f);
    render_key_once("text_prop_wrap_none", el);
  }}
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "HELLO WORLD");
    el.set_font_size(7.5f);
    el.set_wrap(WrapMode::WORD);
    render_key_once("text_prop_wrap_word", el);
  }}
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "ABCDEFGH");
    el.set_font_size(8.0f);
    el.set_wrap(WrapMode::CHAR);
    render_key_once("text_prop_wrap_char", el);
  }}
  // line_spacing
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "TOP\\nBTM");
    el.set_font_size(8.0f);
    el.set_line_spacing(4.0f);
    render_key_once("text_prop_line_spacing", el);
  }}
  // max_lines + ellipsis
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "ZURICH MAIN STATION");
    el.set_font_size(7.5f);
    el.set_wrap(WrapMode::WORD);
    el.set_max_lines(2);
    el.set_ellipsis(true);
    el.set_color(Color(255, 213, 79));
    render_key_once("text_prop_ellipsis", el);
  }}

  // scroll_mode directions (LTR, RTL, BTT, TTB)
  auto mk_scroll_dir = [&](const char* key, ScrollMode mode, const char* txt) {{
    TextElement el(nullptr, nullptr);
    init_text(el, txt);
    el.set_font_size(8.5f);
    el.set_color(Color(0, 229, 255));
    el.set_scroll_mode(mode);
    TextStyle ts;
    ts.size = 8.5f;
    const bool horiz = (mode == ScrollMode::LEFT_TO_RIGHT || mode == ScrollMode::RIGHT_TO_LEFT);
    if (horiz) {{
      const TextMetrics m = kFont_roboto_sdf.measure(txt, ts);
      const float k_reset = std::floor(32.0f + m.width) + 1.0f;
      el.set_scroll_speed((k_reset + 0.002f) / (36.0f * 0.065f));
      render_key_frames(key, el, 36, 65, 1000, 10);
    }} else {{
      el.set_wrap(WrapMode::WORD);
      el.set_scroll_speed(24.0f);
      render_key_frames(key, el, 40, 65, 1000, 8);
    }}
  }};
  mk_scroll_dir("text_prop_scroll_ltr", ScrollMode::LEFT_TO_RIGHT, "HELLO WORLD");
  mk_scroll_dir("text_prop_scroll_rtl", ScrollMode::RIGHT_TO_LEFT, "HELLO WORLD");
  mk_scroll_dir("text_prop_scroll_btt", ScrollMode::BOTTOM_TO_TOP, "ONE TWO THREE FOUR");
  mk_scroll_dir("text_prop_scroll_ttb", ScrollMode::TOP_TO_BOTTOM, "ONE TWO THREE FOUR");

  // scroll_style: RESET, MARQUEE, BOUNCE
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "HELLO WORLD");
    el.set_font_size(9.0f);
    el.set_color(Color(206, 147, 216));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::RESET);
    TextStyle ts; ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("HELLO WORLD", ts);
    const float k_reset = std::floor(32.0f + m.width) + 1.0f;
    el.set_scroll_speed((k_reset + 0.002f) / (44.0f * 0.065f));
    render_key_frames("text_prop_style_reset", el, 44, 65, 1000, 12);
  }}
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "MARQUEE");
    el.set_font_size(9.0f);
    el.set_color(Color(105, 240, 174));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::MARQUEE);
    el.set_scroll_gap(8.0f);
    TextStyle ts; ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("MARQUEE", ts);
    const float period = std::max(1.0f, m.width + 8.0f);
    el.set_scroll_speed(period / (static_cast<float>({TEXT_FRAMES}) * ({TEXT_DT_MS} * 0.001f)));
    render_key_frames("text_prop_style_marquee", el, {TEXT_FRAMES}, {TEXT_DT_MS});
  }}
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "BOUNCE TEXT");
    el.set_font_size(9.0f);
    el.set_color(Color(255, 138, 101));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::BOUNCE);
    TextStyle ts; ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("BOUNCE TEXT", ts);
    const float travel = std::max(1.0f, m.width - 32.0f);
    el.set_scroll_pause(325);
    el.set_scroll_speed(travel / (15.0f * 0.065f));
    render_key_frames("text_prop_style_bounce", el, 40, 65);
  }}
  // scroll_edge_fade
  {{
    RectangleElement card(nullptr, nullptr);
    card.set_fill_color(Color(5, 22, 51));
    card.set_border_width(0);
    TextElement el(nullptr, nullptr);
    init_text(el, "EDGE FADE");
    el.set_font_size(9.0f);
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::MARQUEE);
    el.set_scroll_gap(8.0f);
    el.set_scroll_edge_fade(5.0f);
    TextStyle ts; ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("EDGE FADE", ts);
    const float period = std::max(1.0f, m.width + 8.0f);
    el.set_scroll_speed(period / (static_cast<float>({TEXT_FRAMES}) * ({TEXT_DT_MS} * 0.001f)));
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&card);
    ov.add_element(&el);
    render_key_frames("text_prop_edge_fade", ov, {TEXT_FRAMES}, {TEXT_DT_MS});
  }}

  // Text recipes
  {{
    TextElement el(nullptr, nullptr);
    init_text(el, "21.4°");
    el.set_font_size(10.5f);
    el.set_color(Color(255, 152, 0));
    render_key_once("text_ex_temp", el);
  }}
  {{
    RectangleElement card(nullptr, nullptr);
    card.set_fill_color(Color(5, 22, 51));
    TextElement el(nullptr, nullptr);
    init_text(el, "ZURICH HB");
    el.set_font_size(9.0f);
    el.set_color(Color(105, 240, 174));
    el.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    el.set_scroll_style(ScrollStyle::MARQUEE);
    el.set_scroll_gap(8.0f);
    el.set_scroll_edge_fade(3.0f);
    TextStyle ts; ts.size = 9.0f;
    const TextMetrics m = kFont_roboto_sdf.measure("ZURICH HB", ts);
    const float period = std::max(1.0f, m.width + 8.0f);
    el.set_scroll_speed(period / (static_cast<float>({TEXT_FRAMES}) * ({TEXT_DT_MS} * 0.001f)));
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&card);
    ov.add_element(&el);
    render_key_frames("text_ex_ticker", ov, {TEXT_FRAMES}, {TEXT_DT_MS});
  }}
}}

// ---------------------------------------------------------------------------
// Icon & Image Previews
// ---------------------------------------------------------------------------

void render_icon_and_image_previews() {{
  // Icon size
  for (auto [key, sz] : std::vector<std::pair<const char*, float>>{{
           {{"icon_prop_size_sm", 14.0f}},
           {{"icon_prop_size_md", 22.0f}},
           {{"icon_prop_size_lg", 30.0f}},
       }}) {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_home);
    ic.set_color(Color(79, 195, 247));
    ic.set_size(sz);
    render_key_once(key, ic);
  }}
  // Icon weight
  for (auto [key, wt] : std::vector<std::pair<const char*, float>>{{
           {{"icon_prop_weight_thin", -0.8f}},
           {{"icon_prop_weight_bold", 1.2f}},
       }}) {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_home);
    ic.set_color(Color(79, 195, 247));
    ic.set_size(22.0f);
    ic.set_weight(wt);
    render_key_once(key, ic);
  }}
  // Icon gradient
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_bolt);
    ic.color_binding()->set_scheme(&kScheme_grad_sun);
    ic.set_gradient_direction(GradientDirection::VERTICAL);
    ic.set_size(24.0f);
    render_key_once("icon_prop_gradient", ic);
  }}
  // Icon outline
  {{
    RectangleElement card(nullptr, nullptr);
    card.set_fill_color(Color(5, 22, 51));
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_star);
    ic.set_color(Color::WHITE);
    ic.set_outline_color(Color(255, 111, 0));
    ic.set_outline_width(1.25f);
    ic.set_size(22.0f);
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&card);
    ov.add_element(&ic);
    render_key_once("icon_prop_outline", ov);
  }}
  // Icon glow
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_bolt);
    ic.set_color(Color(200, 248, 255));
    ic.set_glow_color(Color(0, 176, 255));
    ic.set_glow_radius(3.5f);
    ic.set_glow_alpha(0.85f);
    ic.set_size(20.0f);
    render_key_once("icon_prop_glow", ic);
  }}
  // Icon anchor/align
  {{
    IconElement tl(nullptr, nullptr), br(nullptr, nullptr);
    tl.set_icon(&kIcon_home);
    tl.set_size(12.0f);
    tl.set_color(Color(0, 229, 255));
    tl.set_anchor(Anchor{{.offset = {{2, 2}}, .fraction = {{0.0f, 0.0f}}}});
    tl.set_align(Align::TOP_LEFT);
    br.set_icon(&kIcon_bolt);
    br.set_size(12.0f);
    br.set_color(Color(255, 213, 79));
    br.set_anchor(Anchor{{.offset = {{-2, -2}}, .fraction = {{1.0f, 1.0f}}}});
    br.set_align(Align::BOTTOM_RIGHT);
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&tl);
    ov.add_element(&br);
    render_key_once("icon_prop_align", ov);
  }}
  // Icon recipe
  {{
    IconElement ic(nullptr, nullptr);
    ic.set_icon(&kIcon_star);
    ic.set_color(Color(255, 213, 79));
    ic.set_glow_color(Color(255, 143, 0));
    ic.set_glow_radius(2.5f);
    ic.set_glow_alpha(0.55f);
    ic.set_size(24.0f);
    render_key_once("icon_ex_svg_star", ic);
  }}

  // Image previews
  Image cat16 = make_cat_image_16();
  Image cat32 = make_cat_image_32();
  {{ ImageElement el(nullptr, nullptr); el.set_image(&cat32); el.set_scale(0.5f); render_key_once("image_prop_scale_down", el); }}
  {{ ImageElement el(nullptr, nullptr); el.set_image(&cat16); el.set_scale(1.0f); render_key_once("image_prop_scale_native", el); }}
  {{ ImageElement el(nullptr, nullptr); el.set_image(&cat16); el.set_scale(1.5f); render_key_once("image_prop_scale_up", el); }}
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat16);
    el.set_anchor(Anchor{{.offset = {{1, 1}}, .fraction = {{0.0f, 0.0f}}}});
    el.set_align(Align::TOP_LEFT);
    render_key_once("image_prop_align_tl", el);
  }}
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat16);
    el.set_anchor(Anchor{{.offset = {{-1, -1}}, .fraction = {{1.0f, 1.0f}}}});
    el.set_align(Align::BOTTOM_RIGHT);
    render_key_once("image_prop_align_br", el);
  }}
  {{
    ImageElement el(nullptr, nullptr);
    el.set_image(&cat32);
    el.set_scale(0.5f);
    el.set_anchor(Anchor{{.offset = {{0, 0}}, .fraction = {{0.5f, 0.5f}}}});
    el.set_align(Align::CENTER);
    render_key_once("image_ex_centered_badge", el);
  }}
}}

// ---------------------------------------------------------------------------
// Weather extra property & recipe previews
// ---------------------------------------------------------------------------

void render_weather_extra_previews() {{
  for (auto [key, spd] : std::vector<std::pair<const char*, float>>{{
           {{"weather_prop_speed_slow", 0.4f}},
           {{"weather_prop_speed_fast", 2.2f}},
       }}) {{
    WeatherElement w(nullptr, nullptr);
    w.set_condition("rainy");
    w.set_speed(spd);
    render_key_frames(key, w, 32, 65);
  }}
  // Weather + temp split card recipe
  {{
    WeatherElement w(nullptr, nullptr);
    w.set_condition("partlycloudy");
    TextElement t(nullptr, nullptr);
    t.set_font(&kFont_roboto_sdf);
    t.set_font_size(8.5f);
    t.set_color(Color(255, 213, 79));
    t.set_text("18.2°");
    FlexElement col(nullptr, nullptr);
    col.set_direction(FlexDirection::COLUMN);
    col.set_gap(1);
    col.add_element(&w, FlexItem{{1.0f, 1.0f, 0}});
    col.add_element(&t, FlexItem{{0.0f, 1.0f, 10}});
    render_key_frames("weather_ex_card", col, 36, 90);
  }}
}}

// ---------------------------------------------------------------------------
// Rectangle, Bar, Gauge, Graph Previews
// ---------------------------------------------------------------------------

void render_shape_and_chart_previews() {{
  // Rectangle
  {{ RectangleElement r(nullptr, nullptr); r.fill_binding()->set_scheme(&kScheme_cyan_solid); render_key_once("rect_prop_fill_solid", r); }}
  {{ RectangleElement r(nullptr, nullptr); r.fill_binding()->set_scheme(&kScheme_grad_cyan); r.set_fill_direction(GradientDirection::DIAGONAL); render_key_once("rect_prop_fill_grad", r); }}
  {{ RectangleElement r(nullptr, nullptr); r.border_binding()->set_scheme(&kScheme_cyan_border); r.set_border_width(1); render_key_once("rect_prop_border_thin", r); }}
  {{ RectangleElement r(nullptr, nullptr); r.border_binding()->set_scheme(&kScheme_amber_border); r.set_border_width(3); render_key_once("rect_prop_border_thick", r); }}
  {{ RectangleElement r(nullptr, nullptr); r.border_binding()->set_scheme(&kScheme_rainbow_conic); r.set_border_direction(GradientDirection::CONIC); r.set_border_width(2); r.set_border_radius(6); render_key_once("rect_prop_border_conic", r); }}
  {{ RectangleElement r(nullptr, nullptr); r.fill_binding()->set_scheme(&kScheme_grad_cyan); r.set_border_radius(0); render_key_once("rect_prop_radius_0", r); }}
  {{ RectangleElement r(nullptr, nullptr); r.fill_binding()->set_scheme(&kScheme_grad_cyan); r.set_border_radius(6); render_key_once("rect_prop_radius_6", r); }}
  {{ RectangleElement r(nullptr, nullptr); r.fill_binding()->set_scheme(&kScheme_grad_cyan); r.set_border_radius(16); render_key_once("rect_prop_radius_16", r); }}
  {{
    RectangleElement r(nullptr, nullptr);
    r.fill_binding()->set_scheme(&kScheme_navy_fill);
    r.border_binding()->set_scheme(&kScheme_rainbow_conic);
    r.set_border_direction(GradientDirection::CONIC);
    r.set_border_width(2);
    r.set_border_radius(6);
    render_key_once("rect_ex_neon_card", r);
  }}

  // Bar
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
  auto render_bar_h = [](const char* key, BarElement& b) {{
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{12, 2, 12, 2}});
    pad.set_element(&b);
    render_key_frames(key, pad, 24, 65);
  }};
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.value_binding()->set_fn(sweep_unit);
    render_bar_h("bar_prop_dir_horiz", b);
  }}
  {{
    BarElement b(nullptr, nullptr);
    b.set_direction(BarDirection::VERTICAL);
    b.set_fill_direction(GradientDirection::VERTICAL);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.value_binding()->set_fn(sweep_unit);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{2, 12, 2, 12}});
    pad.set_element(&b);
    render_key_frames("bar_prop_dir_vert", pad, 24, 65);
  }}
  {{
    BarElement b(nullptr, nullptr);
    b.set_reverse(true);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.value_binding()->set_fn(sweep_unit);
    render_bar_h("bar_prop_reverse", b);
  }}
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_grad_cyan_white);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.value_binding()->set_fn(sweep_unit);
    render_bar_h("bar_prop_fill_grad", b);
  }}
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_navy_fill);
    b.set_value(0.55f);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{12, 2, 12, 2}});
    pad.set_element(&b);
    render_key_once("bar_prop_background", pad);
  }}
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.set_border_radius(4);
    b.set_value(0.7f);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_key_once("bar_prop_radius", pad);
  }}
  {{
    BarElement b(nullptr, nullptr);
    b.fill_binding()->set_scheme(&kScheme_cyan_solid);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(2.0f);
    b.value_binding()->set_fn(sweep_unit);
    render_bar_h("bar_prop_tip", b);
  }}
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
    render_key_frames("bar_prop_segments_5", pad, 24, 65);
  }}
  for (auto [key, gap] : std::vector<std::pair<const char*, int>>{{
           {{"bar_prop_gap_0", 0}},
           {{"bar_prop_gap_3", 3}},
       }}) {{
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(5.0f);
    b.set_segments(5);
    b.set_gap(gap);
    b.fill_binding()->set_scheme(&kScheme_bar_danger_orange);
    b.background_binding()->set_scheme(&kScheme_bar_seg_bg);
    b.set_value(3.0f);
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_key_once(key, pad);
  }}
  // Bar recipes
  {{
    BarElement b(nullptr, nullptr);
    b.set_min(0.0f);
    b.set_max(100.0f);
    b.set_border_radius(4);
    b.fill_binding()->set_scheme(&kScheme_grad_cyan_white);
    b.background_binding()->set_scheme(&kScheme_bar_track);
    b.set_tip_color(Color::WHITE);
    b.set_tip_width(1.5f);
    b.value_binding()->set_fn([]() -> float {{
      const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                       (esphome::elements::TWO_PI_F / 1560.0f);
      return 55.0f + 40.0f * std::sin(ph);
    }});
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{11, 2, 11, 2}});
    pad.set_element(&b);
    render_key_frames("bar_ex_battery", pad, 24, 65);
  }}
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
    b.value_binding()->set_fn([]() -> float {{
      const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                       (esphome::elements::TWO_PI_F / 1560.0f);
      return 4.0f + 4.0f * std::sin(ph);
    }});
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{2, 10, 2, 10}});
    pad.set_element(&b);
    render_key_frames("bar_ex_vu_vertical", pad, 24, 65);
  }}

  // Gauge
  auto gauge_sweep = []() -> float {{
    const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) *
                     (esphome::elements::TWO_PI_F / 1560.0f);
    return 50.0f + 45.0f * std::sin(ph);
  }};
  {{ GaugeElement g(nullptr, nullptr); g.set_value(70.0f); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_arc_270", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(70.0f); g.set_start_angle(180.0f); g.set_sweep_angle(180.0f); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_arc_180", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(70.0f); g.set_start_angle(-90.0f); g.set_sweep_angle(360.0f); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_arc_360", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(70.0f); g.set_thickness(2.0f); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_thick_thin", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(70.0f); g.set_thickness(5.0f); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_thick_wide", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(65.0f); g.set_thickness(4.5f); g.set_cap(LineCap::ROUND); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_cap_round", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(65.0f); g.set_thickness(4.5f); g.set_cap(LineCap::BUTT); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_cap_butt", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(65.0f); g.set_track_color(Color(26, 29, 36)); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_track_on", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(65.0f); g.set_track_color(std::nullopt); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_track_off", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(85.0f); g.set_thickness(4.0f); g.color_binding()->set_scheme(&kScheme_rainbow_conic); g.set_color_direction(GradientDirection::CONIC); render_key_once("gauge_prop_color_conic", g); }}
  {{ GaugeElement g(nullptr, nullptr); g.value_binding()->set_fn(gauge_sweep); g.set_needle(true); g.set_needle_color(Color::WHITE); g.set_color(Color(0, 229, 255)); render_key_frames("gauge_prop_needle", g, 24, 65); }}
  {{ GaugeElement g(nullptr, nullptr); g.set_value(70.0f); g.set_ticks(9); g.set_tick_color(Color(255, 213, 79)); g.set_color(Color(0, 229, 255)); render_key_once("gauge_prop_ticks", g); }}
  // Gauge recipes
  {{
    GaugeElement g(nullptr, nullptr);
    g.value_binding()->set_fn(gauge_sweep);
    g.color_binding()->set_scheme(&kScheme_grad_sun);
    g.set_color_direction(GradientDirection::CONIC);
    g.set_ticks(7);
    g.set_needle(true);
    g.set_needle_color(Color::WHITE);
    g.set_thickness(3.5f);
    render_key_frames("gauge_ex_solar", g, 24, 65);
  }}
  {{
    GaugeElement g(nullptr, nullptr);
    g.set_value(78.0f);
    g.set_start_angle(-90.0f);
    g.set_sweep_angle(360.0f);
    g.set_thickness(3.5f);
    g.set_color(Color(105, 240, 174));
    TextElement t(nullptr, nullptr);
    t.set_font(&kFont_roboto_sdf);
    t.set_font_size(9.0f);
    t.set_color(Color::WHITE);
    t.set_text("78%");
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&g);
    ov.add_element(&t);
    render_key_once("gauge_ex_ring_value", ov);
  }}

  // Graph
  auto sample_wave = [](uint32_t step) -> float {{
    const float t = esphome::elements::TWO_PI_F * static_cast<float>(step % 24u) / 24.0f;
    return 18.0f + 5.0f * std::sin(t) + 2.0f * std::cos(t * 2.0f);
  }};
  auto render_graph_cfg = [&](const char* key, GraphElement& g, bool fixed_range, bool animated) {{
    if (!should_render(key)) return;
    g.set_sample_interval(65);
    g.set_max_samples(24);
    if (fixed_range) {{
      g.set_min(10.0f);
      g.set_max(26.0f);
    }}
    for (uint32_t i = 0; i < 24; ++i) g.push_sample(sample_wave(i));
    if (!animated) {{
      render_key_once(key, g);
      return;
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
      FrameContext ctx{{ms, static_cast<float>(kGraphDt) * 0.001f, false}};
      static_cast<Element&>(g).update_state(ctx);
      static_cast<Element&>(g).draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    std::string out_path = std::string("{out_dir_str}/") + key + ".rgb";
    write_rgb_bytes(out_path.c_str(), rgb);
    record_timing(key, kGraphDt);
  }};

  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_style_line", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::AREA); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_style_area", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::BARS); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_style_bars", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_line_width(0.8f); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_line_width_thin", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_line_width(2.5f); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_line_width_thick", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::AREA); g.set_fill_alpha(0.15f); g.set_color(Color(105, 240, 174)); render_graph_cfg("graph_prop_fill_alpha_low", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::AREA); g.set_fill_alpha(0.65f); g.set_color(Color(105, 240, 174)); render_graph_cfg("graph_prop_fill_alpha_high", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_show_current_dot(true); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_dot_on", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_show_current_dot(false); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_dot_off", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_background_color(Color(6, 14, 24)); g.set_grid_color(Color(38, 60, 88)); g.set_color(Color(0, 229, 255)); render_graph_cfg("graph_prop_bg_grid", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_color(Color(206, 147, 216)); render_graph_cfg("graph_prop_range_fixed", g, true, false); }}
  {{ GraphElement g(nullptr, nullptr); g.set_style(GraphStyle::LINE); g.set_color(Color(206, 147, 216)); render_graph_cfg("graph_prop_range_auto", g, false, false); }}
  {{
    GraphElement g(nullptr, nullptr);
    g.set_style(GraphStyle::AREA);
    g.set_fill_alpha(0.45f);
    g.set_background_color(Color(6, 14, 24));
    g.set_grid_color(Color(30, 44, 64));
    g.color_binding()->set_scheme(&kScheme_grad_sun);
    g.set_color_direction(GradientDirection::VERTICAL);
    render_graph_cfg("graph_ex_temp_area", g, true, true);
  }}
}}

// ---------------------------------------------------------------------------
// Delegates: Padding, Effect, Transform
// ---------------------------------------------------------------------------

void render_delegate_previews() {{
  // Padding
  struct PadSpec {{ const char* key; Insets insets; }};
  constexpr PadSpec kPads[] = {{
      {{"pad_prop_all", Insets{{4, 4, 4, 4}}}},
      {{"pad_prop_horiz", Insets{{0, 6, 0, 6}}}},
      {{"pad_prop_vert", Insets{{6, 0, 6, 0}}}},
      {{"pad_prop_asym", Insets{{2, 6, 8, 4}}}},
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
    render_key_once(spec.key, ov);
  }}

  // Effect
  {{
    RectangleElement bg(nullptr, nullptr); bg.set_fill_color(Color(5, 22, 51));
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_home); ic.set_size(20.0f); ic.set_color(Color(0, 229, 255));
    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::PULSE); fx.set_period(1560); fx.set_min_alpha(0.05f); fx.set_max_alpha(1.0f); fx.set_element(&ic);
    OverlayElement ov(nullptr, nullptr); ov.add_element(&bg); ov.add_element(&fx);
    render_key_frames("effect_prop_pulse", ov, 24, 65);
  }}
  {{
    RectangleElement bg(nullptr, nullptr); bg.set_fill_color(Color(5, 22, 51));
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_home); ic.set_size(20.0f); ic.set_color(Color(0, 229, 255));
    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::BLINK); fx.set_period(780); fx.set_duty_cycle(0.5f); fx.set_min_alpha(0.05f); fx.set_max_alpha(1.0f); fx.set_element(&ic);
    OverlayElement ov(nullptr, nullptr); ov.add_element(&bg); ov.add_element(&fx);
    render_key_frames("effect_prop_blink", ov, 24, 65);
  }}
  {{
    RectangleElement card(nullptr, nullptr); card.fill_binding()->set_scheme(&kScheme_grad_cyan); card.set_border_radius(5);
    PaddingElement pad(nullptr, nullptr); pad.set_insets(Insets{{4, 4, 4, 4}}); pad.set_element(&card);
    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::FADE_IN); fx.set_duration(975); fx.set_easing(TransitionEasing::EASE_IN_OUT); fx.set_element(&pad);
    render_key_frames("effect_prop_fade_in", fx, 28, 65);
  }}
  {{
    RectangleElement card(nullptr, nullptr); card.fill_binding()->set_scheme(&kScheme_grad_cyan); card.set_border_radius(5);
    PaddingElement pad(nullptr, nullptr); pad.set_insets(Insets{{4, 4, 4, 4}}); pad.set_element(&card);
    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::FADE_OUT); fx.set_duration(975); fx.set_easing(TransitionEasing::EASE_IN_OUT); fx.set_element(&pad);
    render_key_frames("effect_prop_fade_out", fx, 28, 65);
  }}
  {{
    RectangleElement bg(nullptr, nullptr); bg.set_fill_color(Color(5, 22, 51));
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_home); ic.set_size(20.0f); ic.set_color(Color(105, 240, 174));
    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::PULSE); fx.set_period(1560); fx.set_min_alpha(0.40f); fx.set_max_alpha(1.0f); fx.set_element(&ic);
    OverlayElement ov(nullptr, nullptr); ov.add_element(&bg); ov.add_element(&fx);
    render_key_frames("effect_prop_alpha_range", ov, 24, 65);
  }}
  for (auto [key, dc] : std::vector<std::pair<const char*, float>>{{
           {{"effect_prop_duty_low", 0.2f}},
           {{"effect_prop_duty_high", 0.8f}},
       }}) {{
    RectangleElement bg(nullptr, nullptr); bg.set_fill_color(Color(5, 22, 51));
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_bolt); ic.set_size(20.0f); ic.set_color(Color(255, 213, 79));
    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::BLINK); fx.set_period(1040); fx.set_duty_cycle(dc); fx.set_min_alpha(0.05f); fx.set_max_alpha(1.0f); fx.set_element(&ic);
    OverlayElement ov(nullptr, nullptr); ov.add_element(&bg); ov.add_element(&fx);
    render_key_frames(key, ov, 24, 65);
  }}
  // Effect recipe: blinking red alert badge
  {{
    RectangleElement bg(nullptr, nullptr); bg.set_fill_color(Color(54, 10, 15));
    TextElement txt(nullptr, nullptr); txt.set_font(&StrokeFont::instance()); txt.set_font_size(8.5f); txt.set_color(Color(255, 82, 82)); txt.set_text("ALERT");
    OverlayElement badge(nullptr, nullptr); badge.add_element(&bg); badge.add_element(&txt);
    EffectElement fx(nullptr, nullptr);
    fx.set_effect(EffectType::BLINK); fx.set_period(780); fx.set_duty_cycle(0.6f); fx.set_min_alpha(0.15f); fx.set_element(&badge);
    render_key_frames("effect_ex_alert", fx, 24, 65);
  }}

  // Transform
  {{
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_home); ic.set_size(14.0f); ic.set_color(Color(0, 229, 255));
    TransformElement tx(nullptr, nullptr);
    tx.offset_x()->set_static(6.0f);
    tx.offset_y()->set_static(-5.0f);
    tx.set_element(&ic);
    render_key_once("tx_prop_offset", tx);
  }}
  {{
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_home); ic.set_size(16.0f); ic.set_color(Color(105, 240, 174));
    TransformElement tx(nullptr, nullptr);
    tx.set_scale(1.5f);
    tx.set_element(&ic);
    render_key_once("tx_prop_scale_uniform", tx);
  }}
  {{
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_home); ic.set_size(18.0f); ic.set_color(Color(255, 213, 79));
    TransformElement tx(nullptr, nullptr);
    tx.scale_x()->set_static(1.4f);
    tx.scale_y()->set_static(0.6f);
    tx.set_element(&ic);
    render_key_once("tx_prop_scale_nonuniform", tx);
  }}
  {{
    IconElement ic(nullptr, nullptr); ic.set_icon(&kIcon_home); ic.set_size(20.0f); ic.set_color(Color(79, 195, 247));
    TransformElement tx(nullptr, nullptr);
    tx.angle()->set_static(35.0f);
    tx.set_element(&ic);
    render_key_once("tx_prop_angle", tx);
  }}
  {{
    RectangleElement pendulum(nullptr, nullptr);
    pendulum.fill_binding()->set_scheme(&kScheme_grad_sky);
    pendulum.set_fill_direction(GradientDirection::VERTICAL);
    pendulum.set_border_radius(2);
    PaddingElement bar(nullptr, nullptr); bar.set_insets(Insets{{4, 14, 6, 14}}); bar.set_element(&pendulum);
    TransformElement tx(nullptr, nullptr);
    tx.set_pivot(Anchor{{.offset = {{0, 6}}, .fraction = {{0.5f, 0.0f}}}});
    tx.angle()->set_fn([]() -> float {{
      const float ph = static_cast<float>(esphome::test::g_mock_millis - 1000u) * (esphome::elements::TWO_PI_F / 1560.0f);
      return 42.0f * std::sin(ph);
    }});
    tx.set_element(&bar);
    RectangleElement pin(nullptr, nullptr); pin.set_fill_color(Color::WHITE); pin.set_border_radius(1);
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&tx);
    OverlayItem pin_item; pin_item.width = 2; pin_item.height = 2;
    pin_item.anchor = Anchor{{.offset = {{0, 6}}, .fraction = {{0.5f, 0.0f}}}};
    pin_item.align = Align::CENTER; pin_item.has_placement = true;
    ov.add_element(&pin, pin_item);
    render_key_frames("tx_prop_pivot_corner", ov, 24, 65);
  }}
  for (auto [key, fmode] : std::vector<std::pair<const char*, FilterMode>>{{
           {{"tx_prop_filter_nearest", FilterMode::NEAREST}},
           {{"tx_prop_filter_bilinear", FilterMode::BILINEAR}},
       }}) {{
    Image cat16 = make_cat_image_16();
    ImageElement im(nullptr, nullptr); im.set_image(&cat16);
    TransformElement tx(nullptr, nullptr);
    tx.set_filter(fmode);
    tx.set_scale(1.5f);
    tx.angle()->set_static(22.0f);
    tx.set_element(&im);
    render_key_once(key, tx);
  }}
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
    render_key_frames("tx_ex_spin_icon", tx, 24, 65);
  }}
}}

// ---------------------------------------------------------------------------
// Custom & Animation Parameter Delta Previews
// ---------------------------------------------------------------------------

void render_custom_and_anim_extra_previews() {{
  // Custom default + fast
  {{
    CustomAnimationElement el(nullptr, nullptr);
    render_key_frames("custom_prop_default", el, 1, 65, 1000, 40);
  }}
  {{
    CustomAnimationElement el(nullptr, nullptr);
    el.set_speed(2.5f);
    render_key_frames("custom_prop_speed_fast", el, 24, 65, 1000, 10);
  }}
  {{
    CustomAnimationElement el(nullptr, nullptr);
    el.set_draw([](CustomAnimationElement&, Canvas& canvas, const Rect<float>& bounds, float) {{
      canvas.fill_circle(bounds.center(), 8.0f, Color(255, 255, 0));
    }});
    render_key_once("custom_ex_sunny", el);
  }}
  {{
    CustomAnimationElement el(nullptr, nullptr);
    el.set_draw([](CustomAnimationElement&, Canvas& canvas, const Rect<float>& bounds, float) {{
      const float cx = bounds.x + bounds.w * 0.5f;
      const float cy = bounds.y + bounds.h * 0.5f;
      canvas.fill_rect({{cx - 8.0f, cy - 8.0f, 16.0f, 16.0f}}, Color(0, 0, 255));
    }});
    render_key_once("custom_ex_cloudy", el);
  }}

  // AnimationElement base properties: color_scheme & speed
  {{
    WaveAnimationElement el(nullptr, nullptr);
    render_key_frames("anim_prop_scheme_default", el, 32, 80, 1000, 40);
  }}
  {{
    WaveAnimationElement el(nullptr, nullptr);
    el.set_color_scheme(&kScheme_grad_cyan);
    render_key_frames("anim_prop_scheme_custom", el, 32, 80, 1000, 40);
  }}
  {{
    WaveAnimationElement el(nullptr, nullptr);
    el.set_color_scheme(&kScheme_grad_cyan);
    el.set_speed(0.35f);
    render_key_frames("anim_prop_speed_slow", el, 32, 80, 1000, 40);
  }}
  {{
    WaveAnimationElement el(nullptr, nullptr);
    el.set_color_scheme(&kScheme_grad_cyan);
    el.set_speed(2.2f);
    render_key_frames("anim_prop_speed_fast", el, 32, 80, 1000, 40);
  }}

  // Parameter comparison deltas
  for (auto [key, cnt] : std::vector<std::pair<const char*, int>>{{
           {{"anim_meatballs_count_2", 2}},
           {{"anim_meatballs_count_8", 8}},
       }}) {{
    MetaballsAnimationElement el(nullptr, nullptr);
    el.set_color_scheme(&kScheme_meatballs);
    el.set_count(cnt);
    render_key_frames(key, el, 32, 80, 1000, 60);
  }}
  for (auto [key, cool] : std::vector<std::pair<const char*, float>>{{
           {{"anim_fire_cool_low", 0.01f}},
           {{"anim_fire_cool_high", 0.08f}},
       }}) {{
    FireAnimationElement el(nullptr, nullptr);
    el.set_color_scheme(&kScheme_fire);
    el.set_cooling(cool);
    render_key_frames(key, el, 32, 65, 1000, 100);
  }}
  for (auto [key, dens] : std::vector<std::pair<const char*, float>>{{
           {{"anim_matrix_density_low", 0.15f}},
           {{"anim_matrix_density_high", 0.90f}},
       }}) {{
    MatrixAnimationElement el(nullptr, nullptr);
    el.set_color_scheme(&kScheme_matrix);
    el.set_density(dens);
    render_key_frames(key, el, 32, 65, 1000, 90);
  }}
  for (auto [key, cnt] : std::vector<std::pair<const char*, int>>{{
           {{"anim_kaleidoscope_count_4", 4}},
           {{"anim_kaleidoscope_count_12", 12}},
       }}) {{
    KaleidoscopeAnimationElement el(nullptr, nullptr);
    el.set_color_scheme(&kScheme_kaleidoscope);
    el.set_count(cnt);
    render_key_frames(key, el, 32, 65, 1000, 60);
  }}

  // Animation recipe: subtle dark wave backdrop behind crisp white text
  {{
    WaveAnimationElement bg(nullptr, nullptr);
    bg.set_color_scheme(&kScheme_grad_cyan);
    bg.set_speed(0.6f);
    TextElement txt(nullptr, nullptr);
    txt.set_font(&StrokeFont::instance());
    txt.set_font_size(9.0f);
    txt.set_color(Color::WHITE);
    txt.set_outline_color(Color(0, 8, 24));
    txt.set_outline_width(1.0f);
    txt.set_text("HELLO");
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&bg);
    ov.add_element(&txt);
    render_key_frames("anim_ex_backdrop", ov, 32, 80, 1000, 40);
  }}
}}

void render_remaining_example_previews() {{
  auto render_custom_loop = [&](const char* key, int frames, uint32_t dt_ms,
                                Element& root,
                                std::function<void(int)> per_frame) {{
    if (!should_render(key)) return;
    constexpr int kSize = {tile_px};
    const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
    Surface surf;
    surf.resize(kSize, kSize, Surface::Format::RGB888);
    SurfacePool pool;
    std::vector<uint8_t> rgb;
    rgb.reserve(static_cast<size_t>(frames) * kSize * kSize * 3u);
    esphome::test::g_mock_millis = 1000;
    esphome::test::g_mock_random_state = 42;
    root.update_visibility(true);
    for (int f = 0; f < frames; ++f) {{
      if (per_frame) per_frame(f);
      const uint32_t ms = 1000u + static_cast<uint32_t>(f) * dt_ms;
      esphome::test::g_mock_millis = ms;
      surf.clear({{0, 0, 0, 255}});
      Canvas canvas(surf, &pool);
      FrameContext ctx{{ms, static_cast<float>(dt_ms) * 0.001f, false}};
      root.update_state(ctx);
      root.update_visibility(true);
      root.draw(canvas, bounds, ctx);
      append_surface_rgb(rgb, surf, kSize);
    }}
    std::string out_path = std::string("{out_dir_str}/") + key + ".rgb";
    write_rgb_bytes(out_path.c_str(), rgb);
    record_timing(key, dt_ms);
  }};

  auto make_card = [&](OverlayElement& ov, RectangleElement& bg, TextElement& txt,
                       Color bg_col, Color fg_col, const char* label, float sz = 9.0f) {{
    bg.set_fill_color(bg_col);
    txt.set_font(&StrokeFont::instance());
    txt.set_font_size(sz);
    txt.set_color(fg_col);
    txt.set_text(label);
    ov.add_element(&bg);
    ov.add_element(&txt);
  }};

  // 1. element_ex_when: conditional ONLINE banner gating via when:
  {{
    bool system_ready = true;
    OverlayElement online_ov(nullptr, nullptr);
    RectangleElement online_bg(nullptr, nullptr);
    TextElement online_txt(nullptr, nullptr);
    make_card(online_ov, online_bg, online_txt, Color(8, 24, 16), Color(105, 240, 174), "ONLINE", 8.5f);
    online_ov.set_condition([&](Element&) {{ return system_ready; }});

    RectangleElement off_bg(nullptr, nullptr);
    off_bg.set_fill_color(Color(8, 12, 18));
    off_bg.set_border_color(Color(38, 50, 56));
    off_bg.set_border_width(1);

    PriorityElement prio(nullptr, nullptr);
    prio.set_transition(TransitionType::FADE, 250, TransitionEasing::EASE_IN_OUT, false);
    prio.add_element(&online_ov);
    prio.add_element(&off_bg);
    render_custom_loop("element_ex_when", 44, 75, prio, [&](int f) {{
      system_ready = (f < 18 || f >= 34);
    }});
  }}

  // 2. container_ex_scroll_lines: Flex vertical ActiveMode::ANY + CompleteMode::ALL
  {{
    FlexElement col(nullptr, nullptr);
    col.set_direction(FlexDirection::COLUMN);
    col.set_active_mode(ActiveMode::ANY);
    col.set_complete_mode(CompleteMode::ALL);
    TextElement t1(nullptr, &col);
    t1.set_font(&StrokeFont::instance());
    t1.set_font_size(8.0f);
    t1.set_color(Color(0, 229, 255));
    t1.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    t1.set_scroll_style(ScrollStyle::RESET);
    t1.set_scroll_speed(26.0f);
    t1.set_text("LINE 1");
    TextElement t2(nullptr, &col);
    t2.set_font(&StrokeFont::instance());
    t2.set_font_size(8.0f);
    t2.set_color(Color(105, 240, 174));
    t2.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    t2.set_scroll_style(ScrollStyle::RESET);
    t2.set_scroll_speed(26.0f);
    t2.set_text("SCROLLING 2");
    col.add_element(&t1);
    col.add_element(&t2);
    render_key_frames("container_ex_scroll_lines", col, 48, 75, 1000, 8);
  }}

  // 3. delegate_ex_composed: Timeout -> Padding -> Effect(pulse) -> Text
  {{
    TimeoutElement to(nullptr, nullptr);
    to.set_duration(15000);
    PaddingElement pad(nullptr, &to);
    pad.set_insets(Insets{{2, 2, 2, 2}});
    EffectElement eff(nullptr, &pad);
    eff.set_effect(EffectType::PULSE);
    eff.set_period(1600);
    eff.set_min_alpha(0.4f);
    TextElement txt(nullptr, &eff);
    txt.set_font(&StrokeFont::instance());
    txt.set_font_size(8.5f);
    txt.set_color(Color(0, 229, 255));
    txt.set_text("PULSE");
    eff.set_element(&txt);
    pad.set_element(&eff);
    to.set_element(&pad);
    render_key_frames("delegate_ex_composed", to, 32, 75);
  }}

  // 4. pad_ex_cpu_bar: Padding insets around BarElement with frame reference
  {{
    RectangleElement frame(nullptr, nullptr);
    frame.set_border_color(Color(69, 90, 100));
    frame.set_border_width(1);
    BarElement bar(nullptr, nullptr);
    bar.set_min(0.0f);
    bar.set_max(100.0f);
    bar.fill_binding()->set_scheme(&kScheme_cyan_solid);
    bar.background_binding()->set_scheme(&kScheme_bar_track);
    bar.value_binding()->set_fn([]() -> float {{
      const float p = static_cast<float>(esphome::test::g_mock_millis - 1000u) / 1800.0f;
      return 25.0f + 65.0f * (0.5f - 0.5f * std::cos(p * 2.0f * 3.14159265f));
    }});
    PaddingElement pad(nullptr, nullptr);
    pad.set_insets(Insets{{2, 4, 4, 4}});
    pad.set_element(&bar);
    OverlayElement ov(nullptr, nullptr);
    ov.add_element(&frame);
    ov.add_element(&pad);
    render_key_frames("pad_ex_cpu_bar", ov, 24, 75);
  }}

  // Shared RTC helper for clock/selector examples
  RealTimeClock rtc;
  rtc.set_time(ESPTime{{.second = 35, .minute = 9, .hour = 10, .valid = true}});

  // 5. priority_ex_smoke_preempt: blinking SMOKE alert preempting clock/weather carousel
  {{
    bool smoke_alarm = false;
    PriorityElement prio(nullptr, nullptr);
    prio.set_transition(TransitionType::FADE, 400, TransitionEasing::EASE_IN_OUT, false);

    EffectElement alert_eff(nullptr, &prio);
    alert_eff.set_condition([&](Element&) {{ return smoke_alarm; }});
    alert_eff.set_effect(EffectType::BLINK);
    alert_eff.set_period(700);
    OverlayElement alert_ov(nullptr, &alert_eff);
    RectangleElement alert_bg(nullptr, nullptr);
    TextElement alert_txt(nullptr, nullptr);
    make_card(alert_ov, alert_bg, alert_txt, Color(54, 10, 15), Color(255, 82, 82), "SMOKE", 8.5f);
    alert_eff.set_element(&alert_ov);

    SequenceElement seq(nullptr, &prio);
    seq.set_auto_advance(true);
    seq.set_transition(TransitionType::SLIDE_LEFT, 350, TransitionEasing::EASE_IN_OUT, false);
    TimeoutElement t1(nullptr, &seq); t1.set_duration(1200);
    ClockElement clk(nullptr, &t1); apply_baseline_clock(clk, rtc);
    t1.set_element(&clk);
    TimeoutElement t2(nullptr, &seq); t2.set_duration(1200);
    WeatherElement w(nullptr, &t2); w.set_condition(std::string("partlycloudy")); w.set_night(false);
    t2.set_element(&w);
    seq.add_element(&t1);
    seq.add_element(&t2);

    prio.add_element(&alert_eff);
    prio.add_element(&seq);
    render_custom_loop("priority_ex_smoke_preempt", 56, 80, prio, [&](int f) {{
      smoke_alarm = (f >= 16 && f < 40);
      rtc.set_time(ESPTime{{.second = static_cast<uint8_t>((35 + f) % 60), .minute = 9, .hour = 10, .valid = true}});
    }});
  }}

  // 6. select_ex_carousel: Sequence sliding between clock & weather
  {{
    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(true);
    seq.set_transition(TransitionType::SLIDE_LEFT, 400, TransitionEasing::EASE_IN_OUT, true);
    TimeoutElement t1(nullptr, &seq); t1.set_duration(1600);
    ClockElement clk(nullptr, &t1); apply_baseline_clock(clk, rtc);
    t1.set_element(&clk);
    TimeoutElement t2(nullptr, &seq); t2.set_duration(1600);
    WeatherElement w(nullptr, &t2); w.set_condition(std::string("partlycloudy")); w.set_night(false);
    t2.set_element(&w);
    seq.add_element(&t1);
    seq.add_element(&t2);
    render_custom_loop("select_ex_carousel", 48, 80, seq, [&](int f) {{
      rtc.set_time(ESPTime{{.second = static_cast<uint8_t>((35 + f) % 60), .minute = 9, .hour = 10, .valid = true}});
    }});
  }}

  // 7. sequence_ex_weather_carousel: Sequence cycling clock -> weather -> temp graph
  {{
    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(true);
    seq.set_transition(TransitionType::SLIDE_LEFT, 350, TransitionEasing::EASE_IN_OUT_CUBIC, true);
    TimeoutElement t1(nullptr, &seq); t1.set_duration(1200);
    ClockElement clk(nullptr, &t1); apply_baseline_clock(clk, rtc);
    t1.set_element(&clk);
    TimeoutElement t2(nullptr, &seq); t2.set_duration(1200);
    WeatherElement w(nullptr, &t2); w.set_condition(std::string("rainy")); w.set_night(false);
    t2.set_element(&w);
    TimeoutElement t3(nullptr, &seq); t3.set_duration(1200);
    GraphElement g(nullptr, &t3);
    g.set_style(GraphStyle::AREA);
    g.set_fill_alpha(0.45f);
    g.set_min(10.0f); g.set_max(26.0f); g.set_max_samples(24);
    g.color_binding()->set_scheme(&kScheme_grad_sun);
    g.set_color_direction(GradientDirection::VERTICAL);
    for (uint32_t i = 0; i < 24; ++i) {{
      const float tt = static_cast<float>(i) * 0.28f;
      g.push_sample(18.0f + 5.0f * std::sin(tt) + 2.0f * std::cos(tt * 2.0f));
    }}
    t3.set_element(&g);
    seq.add_element(&t1);
    seq.add_element(&t2);
    seq.add_element(&t3);
    render_custom_loop("sequence_ex_weather_carousel", 60, 80, seq, [&](int f) {{
      rtc.set_time(ESPTime{{.second = static_cast<uint8_t>((35 + f) % 60), .minute = 9, .hour = 10, .valid = true}});
    }});
  }}

  // 8. random_ex_ambient: Random shuffling clock, weather, and plasma
  {{
    RandomElement rnd(nullptr, nullptr);
    rnd.set_auto_advance(true);
    rnd.set_transition(TransitionType::FADE, 450, TransitionEasing::EASE_IN_OUT, false);
    TimeoutElement t1(nullptr, &rnd); t1.set_duration(1200);
    ClockElement clk(nullptr, &t1); apply_baseline_clock(clk, rtc);
    t1.set_element(&clk);
    TimeoutElement t2(nullptr, &rnd); t2.set_duration(1200);
    WeatherElement w(nullptr, &t2); w.set_condition(std::string("sunny")); w.set_night(false);
    t2.set_element(&w);
    TimeoutElement t3(nullptr, &rnd); t3.set_duration(1200);
    PlasmaAnimationElement pl(nullptr, &t3); pl.set_color_scheme(&kScheme_plasma);
    t3.set_element(&pl);
    rnd.add_element(&t1);
    rnd.add_element(&t2);
    rnd.add_element(&t3);
    render_custom_loop("random_ex_ambient", 60, 80, rnd, [&](int f) {{
      rtc.set_time(ESPTime{{.second = static_cast<uint8_t>((35 + f) % 60), .minute = 9, .hour = 10, .valid = true}});
    }});
  }}

  // 9. timeout_ex_clock: fixed timeout clock holding then advancing to NEXT
  {{
    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(true);
    seq.set_transition(TransitionType::SLIDE_LEFT, 350, TransitionEasing::EASE_IN_OUT, false);
    TimeoutElement t1(nullptr, &seq); t1.set_duration(1500);
    ClockElement clk(nullptr, &t1); apply_baseline_clock(clk, rtc);
    t1.set_element(&clk);
    TimeoutElement t2(nullptr, &seq); t2.set_duration(1100);
    OverlayElement nxt_ov(nullptr, &t2);
    RectangleElement nxt_bg(nullptr, nullptr);
    TextElement nxt_txt(nullptr, nullptr);
    make_card(nxt_ov, nxt_bg, nxt_txt, Color(5, 22, 51), Color(0, 229, 255), "NEXT", 9.0f);
    t2.set_element(&nxt_ov);
    seq.add_element(&t1);
    seq.add_element(&t2);
    render_custom_loop("timeout_ex_clock", 42, 80, seq, [&](int f) {{
      rtc.set_time(ESPTime{{.second = static_cast<uint8_t>((35 + f) % 60), .minute = 9, .hour = 10, .valid = true}});
    }});
  }}

  // 10. timeout_ex_bounded_ticker: min/max bounded scrolling text inside Sequence
  {{
    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(true);
    seq.set_transition(TransitionType::FADE, 300, TransitionEasing::EASE_IN_OUT, false);
    TimeoutElement t1(nullptr, &seq);
    t1.set_min_duration(1800);
    t1.set_max_duration(4500);
    TextElement txt(nullptr, &t1);
    txt.set_font(&kFont_roboto_sdf);
    txt.set_font_size(9.0f);
    txt.set_color(Color::WHITE);
    txt.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    txt.set_scroll_style(ScrollStyle::RESET);
    txt.set_scroll_speed(28.0f);
    txt.set_text("NEW ALERT");
    t1.set_element(&txt);
    TimeoutElement t2(nullptr, &seq); t2.set_duration(1000);
    OverlayElement ok_ov(nullptr, &t2);
    RectangleElement ok_bg(nullptr, nullptr);
    TextElement ok_txt(nullptr, nullptr);
    make_card(ok_ov, ok_bg, ok_txt, Color(4, 36, 43), Color(105, 240, 174), "OK", 10.0f);
    t2.set_element(&ok_ov);
    seq.add_element(&t1);
    seq.add_element(&t2);
    // Use 8-frame warmup so scrolled text enters frame immediately
    if (should_render("timeout_ex_bounded_ticker")) {{
      constexpr int kSize = {tile_px};
      constexpr uint32_t kDt = 75;
      const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
      Surface surf; surf.resize(kSize, kSize, Surface::Format::RGB888);
      SurfacePool pool;
      std::vector<uint8_t> rgb;
      esphome::test::g_mock_millis = 1000;
      seq.update_visibility(true);
      for (int w = 0; w < 8; ++w) {{
        esphome::test::g_mock_millis += kDt;
        surf.clear({{0, 0, 0, 255}});
        Canvas c(surf, &pool);
        FrameContext ctx{{esphome::test::g_mock_millis, 0.075f, false}};
        seq.update_state(ctx);
        seq.draw(c, bounds, ctx);
      }}
      for (int f = 0; f < 46; ++f) {{
        esphome::test::g_mock_millis += kDt;
        surf.clear({{0, 0, 0, 255}});
        Canvas c(surf, &pool);
        FrameContext ctx{{esphome::test::g_mock_millis, 0.075f, false}};
        seq.update_state(ctx);
        seq.draw(c, bounds, ctx);
        append_surface_rgb(rgb, surf, kSize);
      }}
      write_rgb_bytes("{out_dir_str}/timeout_ex_bounded_ticker.rgb", rgb);
      record_timing("timeout_ex_bounded_ticker", kDt);
    }}
  }}

  // 11. repeat_ex_double_scroll: RepeatElement(count: 2) before advancing to DONE
  {{
    SequenceElement seq(nullptr, nullptr);
    seq.set_auto_advance(true);
    seq.set_transition(TransitionType::FADE, 300, TransitionEasing::EASE_IN_OUT, false);
    TimeoutElement to(nullptr, &seq);
    to.set_max_duration(6000);
    RepeatElement rep(nullptr, &to);
    rep.set_count(2);
    TextElement txt(nullptr, &rep);
    txt.set_font(&kFont_roboto_sdf);
    txt.set_font_size(9.0f);
    txt.set_color(Color(0, 229, 255));
    txt.set_scroll_mode(ScrollMode::LEFT_TO_RIGHT);
    txt.set_scroll_style(ScrollStyle::RESET);
    txt.set_scroll_speed(38.0f);
    txt.set_text("PASS 1-2");
    rep.set_element(&txt);
    to.set_element(&rep);
    TimeoutElement t2(nullptr, &seq); t2.set_duration(900);
    OverlayElement done_ov(nullptr, &t2);
    RectangleElement done_bg(nullptr, nullptr);
    TextElement done_txt(nullptr, nullptr);
    make_card(done_ov, done_bg, done_txt, Color(4, 36, 43), Color(105, 240, 174), "DONE", 8.5f);
    t2.set_element(&done_ov);
    seq.add_element(&to);
    seq.add_element(&t2);
    if (should_render("repeat_ex_double_scroll")) {{
      constexpr int kSize = {tile_px};
      constexpr uint32_t kDt = 75;
      const Rect<float> bounds{{0.0f, 0.0f, static_cast<float>(kSize), static_cast<float>(kSize)}};
      Surface surf; surf.resize(kSize, kSize, Surface::Format::RGB888);
      SurfacePool pool;
      std::vector<uint8_t> rgb;
      esphome::test::g_mock_millis = 1000;
      seq.update_visibility(true);
      for (int w = 0; w < 6; ++w) {{
        esphome::test::g_mock_millis += kDt;
        surf.clear({{0, 0, 0, 255}});
        Canvas c(surf, &pool);
        FrameContext ctx{{esphome::test::g_mock_millis, 0.075f, false}};
        seq.update_state(ctx);
        seq.draw(c, bounds, ctx);
      }}
      for (int f = 0; f < 58; ++f) {{
        esphome::test::g_mock_millis += kDt;
        surf.clear({{0, 0, 0, 255}});
        Canvas c(surf, &pool);
        FrameContext ctx{{esphome::test::g_mock_millis, 0.075f, false}};
        seq.update_state(ctx);
        seq.draw(c, bounds, ctx);
        append_surface_rgb(rgb, surf, kSize);
      }}
      write_rgb_bytes("{out_dir_str}/repeat_ex_double_scroll.rgb", rgb);
      record_timing("repeat_ex_double_scroll", kDt);
    }}
  }}

  // 12. weather_ex_forecast_night: partlycloudy shifting from day to night (+3h sunset offset)
  {{
    bool is_night = false;
    WeatherElement w(nullptr, nullptr);
    w.set_condition(std::string("partlycloudy"));
    w.set_night_fn([&]() {{ return is_night; }});
    render_custom_loop("weather_ex_forecast_night", 48, 75, w, [&](int f) {{
      is_night = (f >= 24);
    }});
  }}
}}

}}  // namespace

int main() {{
  g_timings_file = std::fopen("{out_dir_str}/timings.txt", "w");
{calls_block}
{weather_day_str}
{weather_night_str}
  render_concept_previews();
  render_transition_previews();
  render_clock_previews();
  render_flex_and_overlay_previews();
  render_text_previews();
  render_icon_and_image_previews();
  render_weather_extra_previews();
  render_shape_and_chart_previews();
  render_delegate_previews();
  render_custom_and_anim_extra_previews();
  render_remaining_example_previews();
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
    fractal_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    out_dir: Path,
    selected_keys: set[str] | None = None,
    tile_px: int = 32,
) -> tuple[dict[str, list[Image.Image]], dict[str, int]]:
    cpp_path = out_dir / "render_previews.cpp"
    bin_path = out_dir / "render_previews"
    cpp_src, output_keys = generate_cpp_renderer(
        anim_palettes,
        shape_configs,
        fractal_configs,
        out_dir,
        selected_keys=selected_keys,
        tile_px=tile_px,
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
        "components/elements/animation_fractal.cpp",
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
    parser = argparse.ArgumentParser(description="Export ESPHome Elements preview WebP tiles.")
    parser.add_argument("--list", action="store_true", help="List all preview keys and exit.")
    parser.add_argument("--filter", default=None, help="Glob pattern to render only matching keys.")
    args = parser.parse_args()

    keys = all_preview_keys()
    if args.list:
        for k in keys:
            print(k)
        return

    selected: set[str] | None = None
    if args.filter:
        selected = {k for k in keys if fnmatch.fnmatch(k, args.filter)}
        if not selected:
            print(f"No preview keys match '{args.filter}'", file=sys.stderr)
            sys.exit(1)

    anim_palettes, shape_configs, fractal_configs = load_configs()
    with tempfile.TemporaryDirectory() as tmp_dir:
        frames, timings = render_all_via_cpp(
            anim_palettes,
            shape_configs,
            fractal_configs,
            Path(tmp_dir),
            selected_keys=selected,
            tile_px=32,
        )

    out_dir = PROJECT_ROOT / "docs" / "images"
    if selected is None and out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    tile_size = 96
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
