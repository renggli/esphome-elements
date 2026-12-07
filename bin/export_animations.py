#!/usr/bin/env python3
"""Render all animations and 3D solid shapes using common/animations.yaml color
schemes and export grouped transparent overview images to assets/animations.png
and assets/shapes.png.

Usage:
  ./bin/export_animations.py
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


# Overview 1: All animation types and solid rendering modes (28 tiles).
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

# Overview 2: All 37 polyhedral shapes in solid_animation (37 tiles).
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


def _sample_lut(color_scheme_cfg: dict) -> list[tuple[int, int, int]]:
    scheme_cfg = color_mod.COLOR_SCHEME_SCHEMA(color_scheme_cfg)
    sampler = color_mod._scheme_config_to_sampler(scheme_cfg)
    return [color_mod._hsv_to_rgb8(*sampler(i / 255.0)) for i in range(256)]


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


def generate_cpp_renderer(
    anim_palettes: dict[str, list[tuple[int, int, int]]],
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    out_dir: Path,
    tile_px: int = 32,
) -> str:
    """Build C++ source that renders all animations, solid modes, and 37 shapes."""
    palette_defs = []
    mesh_defs = []
    render_calls = []

    for name, (cpp_class, frames) in ANIMATION_SPECS.items():
        colors = ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in anim_palettes[name])
        palette_defs.append(
            f"const Color kPal_{name}[256] = {{{colors}}};\n"
            f"const ColorScheme kScheme_{name}(kPal_{name}, 256);"
        )
        out_path = (out_dir / f"anim_{name}.rgb").as_posix()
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
        out_path = (out_dir / f"shape_{shape_name}.rgb").as_posix()
        render_calls.append(
            f'  render_solid("{out_path}", kShapeScheme_{shape_name}, SolidMode::{mode},\n'
            f"               kVerts_{shape_name}, {len(mesh['verts'])},\n"
            f"               kEdges_{shape_name}, {len(mesh['edges'])},\n"
            f"               kFaces_{shape_name}, kNorms_{shape_name}, kFEdges_{shape_name},\n"
            f"               {len(mesh['faces'])}, {SOLID_FRAMES});"
        )

    # Representative 3D mode tiles on animations sheet using icosahedron.
    ico_mesh = animation_data.SHAPE_DATA["icosahedron"]
    for mode_key, cpp_mode in (("wire", "WIRE"), ("hidden", "HIDDEN"), ("solid", "SOLID")):
        out_path = (out_dir / f"anim_solid_{mode_key}.rgb").as_posix()
        render_calls.append(
            f'  render_solid("{out_path}", kShapeScheme_icosahedron, SolidMode::{cpp_mode},\n'
            f"               kVerts_icosahedron, {len(ico_mesh['verts'])},\n"
            f"               kEdges_icosahedron, {len(ico_mesh['edges'])},\n"
            f"               kFaces_icosahedron, kNorms_icosahedron, kFEdges_icosahedron,\n"
            f"               {len(ico_mesh['faces'])}, {SOLID_FRAMES});"
        )

    palettes_block = "\n".join(palette_defs)
    meshes_block = "\n".join(mesh_defs)
    calls_block = "\n".join(render_calls)

    return f"""#include <cstdint>
#include <cstdio>
#include <deque>
#include <vector>

#include "animation_3d.h"
#include "animation_element.h"
#include "animation_sdf.h"
#include "animation_shader.h"
#include "animation_simulation.h"
#include "esphome/core/color.h"
#include "mocks/test_helpers.h"

namespace esphome::test {{
uint32_t g_mock_millis = 1000;
std::deque<uint32_t> g_mock_random_queue;
uint32_t g_mock_random_state = 42;
}}  // namespace esphome::test

namespace {{

using esphome::Color;
using esphome::display::Rect;
using esphome::elements::BlackholeAnimationElement;
using esphome::elements::CausticsAnimationElement;
using esphome::elements::ClockworkAnimationElement;
using esphome::elements::ColorScheme;
using esphome::elements::Edge;
using esphome::elements::Element;
using esphome::elements::Face;
using esphome::elements::FaceEdges;
using esphome::elements::FireAnimationElement;
using esphome::elements::FrameContext;
using esphome::elements::FrizzleAnimationElement;
using esphome::elements::InterferenceAnimationElement;
using esphome::elements::JuliaAnimationElement;
using esphome::elements::KaleidoscopeAnimationElement;
using esphome::elements::LavaLampAnimationElement;
using esphome::elements::LorenzAnimationElement;
using esphome::elements::MatrixAnimationElement;
using esphome::elements::MetaballsAnimationElement;
using esphome::elements::MorphAnimationElement;
using esphome::elements::PlasmaAnimationElement;
using esphome::elements::RipplesAnimationElement;
using esphome::elements::ShadowsAnimationElement;
using esphome::elements::SolidAnimationElement;
using esphome::elements::SolidMode;
using esphome::elements::SpectralAnimationElement;
using esphome::elements::SpiralAnimationElement;
using esphome::elements::SplatterAnimationElement;
using esphome::elements::StarsAnimationElement;
using esphome::elements::TopoAnimationElement;
using esphome::elements::TruchetAnimationElement;
using esphome::elements::TunnelAnimationElement;
using esphome::elements::Vec3;
using esphome::elements::VoronoiAnimationElement;
using esphome::elements::WaveAnimationElement;
using esphome::elements::test::MockDisplay;

{palettes_block}

{meshes_block}

void write_display_rgb(const char* out_path, const MockDisplay& disp, int size) {{
  std::vector<uint8_t> rgb(size * size * 3);
  size_t idx = 0;
  for (int y = 0; y < size; ++y) {{
    for (int x = 0; x < size; ++x) {{
      Color c = disp.get_pixel(x, y);
      rgb[idx++] = c.r;
      rgb[idx++] = c.g;
      rgb[idx++] = c.b;
    }}
  }}
  FILE* f = std::fopen(out_path, "wb");
  std::fwrite(rgb.data(), 1, rgb.size(), f);
  std::fclose(f);
}}

template <typename T>
void render_animation(const char* out_path, const ColorScheme& scheme, int frames) {{
  esphome::test::g_mock_millis = 1000;
  esphome::test::g_mock_random_state = 42;

  T anim(nullptr, nullptr);
  anim.set_color_scheme(&scheme);
  anim.update_visibility(true);

  constexpr int kSize = {tile_px};
  const Rect bounds(0, 0, kSize, kSize);
  MockDisplay disp(kSize, kSize);

  for (int i = 0; i < frames; ++i) {{
    esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 33u;
    disp.clear_records();
    FrameContext ctx;
    ctx.frame_time = esphome::test::g_mock_millis;
    ctx.dt = 0.033f;
    static_cast<Element&>(anim).draw(disp, bounds, ctx);
  }}
  write_display_rgb(out_path, disp, kSize);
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
  const Rect bounds(0, 0, kSize, kSize);
  MockDisplay disp(kSize, kSize);

  for (int i = 0; i < frames; ++i) {{
    esphome::test::g_mock_millis = 1000u + static_cast<uint32_t>(i) * 33u;
    disp.clear_records();
    FrameContext ctx;
    ctx.frame_time = esphome::test::g_mock_millis;
    ctx.dt = 0.033f;
    static_cast<Element&>(anim).draw(disp, bounds, ctx);
  }}
  write_display_rgb(out_path, disp, kSize);
}}

}}  // namespace

int main() {{
{calls_block}
  return 0;
}}
"""


def render_all_via_cpp(
    anim_palettes: dict[str, list[tuple[int, int, int]]],
    shape_configs: dict[str, tuple[str, list[tuple[int, int, int]]]],
    out_dir: Path,
    tile_px: int = 32,
) -> tuple[dict[str, Image.Image], dict[str, Image.Image]]:
    """Compile and execute the C++ renderer, returning (anim_frames, shape_frames)."""
    cpp_path = out_dir / "render_animations.cpp"
    bin_path = out_dir / "render_animations"
    cpp_path.write_text(
        generate_cpp_renderer(anim_palettes, shape_configs, out_dir, tile_px),
        encoding="utf-8",
    )

    cxx = os.environ.get("CXX", "c++")
    sources = [
        "components/elements/element.cpp",
        "components/elements/display.cpp",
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

    anim_keys = [*ANIMATION_SPECS.keys(), "solid_wire", "solid_hidden", "solid_solid"]
    anim_frames = {
        key: Image.frombytes("RGB", (tile_px, tile_px), (out_dir / f"anim_{key}.rgb").read_bytes())
        for key in anim_keys
    }
    shape_frames = {
        name: Image.frombytes("RGB", (tile_px, tile_px), (out_dir / f"shape_{name}.rgb").read_bytes())
        for name in shape_configs
    }
    return anim_frames, shape_frames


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
) -> None:
    """Arrange grouped rounded 32x32 LED tiles onto a transparent overview PNG."""
    num_cols = 7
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

    canvas_w = pad_x * 2 + (num_cols - 1) * col_pitch + tile_size

    title_font = load_font(38, bold=True)
    label_font = load_font(22, bold=False)
    scratch_draw = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    max_label_w = col_pitch - 16

    # Pre-wrap labels and measure vertical layout height.
    wrapped_labels: dict[str, list[str]] = {}
    y = pad_top
    for group_idx, (_, items) in enumerate(groups):
        if group_idx > 0:
            y += group_gap
        y += 42 + title_gap
        chunks = [items[i : i + num_cols] for i in range(0, len(items), num_cols)]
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
    text_color = (17, 24, 39, 255)  # Deep charcoal matching shapes typography

    y = pad_top
    for group_idx, (group_title, items) in enumerate(groups):
        if group_idx > 0:
            y += group_gap

        draw.text(
            (canvas_w / 2.0, y),
            group_title.upper(),
            fill=text_color,
            font=title_font,
            anchor="ma",
        )
        y += 42 + title_gap

        chunks = [items[i : i + num_cols] for i in range(0, len(items), num_cols)]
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
        anim_frames, shape_frames = render_all_via_cpp(
            anim_palettes, shape_configs, Path(tmp_dir), tile_px=32
        )

    anim_out = PROJECT_ROOT / "assets" / "animations.png"
    compose_sheet(ANIMATION_GROUPS, anim_frames, anim_out)
    print(f"Rendered animations overview to {anim_out.relative_to(PROJECT_ROOT)}")

    shape_groups = [
        (title, [(name, name.replace("_", " ")) for name in names])
        for title, names in SHAPE_GROUPS
    ]
    shape_out = PROJECT_ROOT / "assets" / "shapes.png"
    compose_sheet(shape_groups, shape_frames, shape_out)
    print(f"Rendered shapes overview to {shape_out.relative_to(PROJECT_ROOT)}")


if __name__ == "__main__":
    main()
