"""Declarative documentation ownership and human descriptions for ESPHome Elements.

Every schema property across all abstract elements, concrete elements, and top-level
configuration blocks is assigned to exactly one owning document so properties are
documented once without duplication. Defaults, types, enum values, and bounds are
introspected directly from `components/elements/*.py` by `bin/generate_docs.py`.
"""

from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True)
class PropDoc:
    type_md: str
    desc: str
    default_override: str | None = None
    applies_to: str | None = None


@dataclass(frozen=True)
class ElementDocSpec:
    id: str
    title: str
    doc_path: str  # relative to docs/
    category: str
    parent: str | None
    abstract: bool
    summary: str
    yaml_types: tuple[str, ...] = ()
    own_props: tuple[str, ...] = ()
    subprops: dict[str, tuple[str, ...]] | None = None


# ---------------------------------------------------------------------------
# General concept & setup guides (under docs/)
# ---------------------------------------------------------------------------

GENERAL_GUIDES: tuple[dict[str, str], ...] = (
    {
        "id": "setup",
        "title": "Setup, Output & Web Preview",
        "path": "setup.md",
        "topics": "Top-level `elements:`, direct `light:` output (`pixel_map:`, dithering, gamma), `display:` mode, power actions, and `/preview` + Home Assistant card",
    },
    {
        "id": "layout",
        "title": "Layout & Positioning",
        "path": "layout.md",
        "topics": "Bounds flow, `anchor` & `align` geometry, flex sizing (`flex`, `flex_basis`, `justify_content`), overlay placement, and `padding`",
    },
    {
        "id": "events",
        "title": "Lifecycle & Events",
        "path": "events.md",
        "topics": "`is_active()`, `when:`, `on_show`, `on_hide`, `on_complete`, `on_change`, `ActiveMode`, `CompleteMode`, and completion bubbling",
    },
    {
        "id": "bindings",
        "title": "Bindings, Conditions & Smoothing",
        "path": "bindings.md",
        "topics": "`FloatBinding` (`sensor`, `number`, `time`, `wave`, `lambda`, `curve`), `Smoothing`, `TextBinding`, and `Condition` predicates",
    },
    {
        "id": "colors",
        "title": "Colors, Gradients & Blend Modes",
        "path": "colors.md",
        "topics": "Linear-light rendering, `Color` formats, 12 `ColorScheme` generators, `GradientDirection`, `color_maps:`, `ColorBinding`, and 6 `BlendMode`s",
    },
    {
        "id": "transitions",
        "title": "Transitions & Easing",
        "path": "transitions.md",
        "topics": "All 43 animated `TransitionType` effects (plus `none`), `reverse_on_prev`, and 6 `TransitionEasing` curves",
    },
    {
        "id": "typography_and_icons",
        "title": "Fonts & Vector Icons",
        "path": "typography_and_icons.md",
        "topics": "`sdf_fonts:`, built-in zero-atlas `font: stroke`, ESPHome bitmap `font:`, and `sdf_icons:` (`mdi:*` and `.svg`)",
    },
    {
        "id": "canvas",
        "title": "Custom Drawing & Canvas API",
        "path": "canvas.md",
        "topics": "C++ `Canvas` coordinate model, RAII guards (`push_clip`, `push_translate`, `push_layer`), vector shapes, and `sdf.h` primitives",
    },
    {
        "id": "architecture",
        "title": "Engine Architecture",
        "path": "architecture.md",
        "topics": "Header layering, adaptive `RGB888`/`RGB565` `Surface`, `SurfacePool`, Flash tables, concurrency, and binary HTTP streaming",
    },
)


# ---------------------------------------------------------------------------
# Element hierarchy specifications (abstract + concrete)
# ---------------------------------------------------------------------------

ELEMENT_DOCS: tuple[ElementDocSpec, ...] = (
    # Abstract base elements
    ElementDocSpec(
        id="element",
        title="Element (Abstract)",
        doc_path="elements/element.md",
        category="Abstract",
        parent=None,
        abstract=True,
        summary="Universal base class of every element in the display tree; owns identifiers, `when:` activeness gating, and lifecycle hooks.",
        own_props=("id", "when", "on_show", "on_hide", "on_complete"),
    ),
    ElementDocSpec(
        id="container",
        title="ContainerElement (Abstract)",
        doc_path="elements/container.md",
        category="Abstract",
        parent="element",
        abstract=True,
        summary="Base class for multi-child layout and stacking containers that roll up child activeness (`active_mode`) and completions (`complete_mode`).",
        own_props=("elements", "active_mode", "complete_mode"),
    ),
    ElementDocSpec(
        id="select",
        title="SelectElement (Abstract)",
        doc_path="elements/select.md",
        category="Abstract",
        parent="element",
        abstract=True,
        summary="Base class for screen-switching containers that display one active child at a time, skip inactive children, and animate transitions.",
        own_props=(
            "elements",
            "transition",
            "transition_duration",
            "transition_easing",
            "on_change",
            "auto_advance",
            "reset_on_hide",
            "reverse_on_prev",
        ),
    ),
    ElementDocSpec(
        id="delegate",
        title="DelegateElement (Abstract)",
        doc_path="elements/delegate.md",
        category="Abstract",
        parent="element",
        abstract=True,
        summary="Base class for single-child wrapper elements that modify timing, repeat counts, bounds, opacity, or transforms without altering the wrapped widget.",
        own_props=("element",),
    ),
    ElementDocSpec(
        id="animation",
        title="AnimationElement & Procedural Animations",
        doc_path="elements/animation.md",
        category="Abstract / Animation",
        parent="element",
        abstract=True,
        summary="Base class for time-based procedural animations (`color_scheme`, `speed`) and reference for all 26 built-in shader, SDF, simulation, and 3D animations.",
        yaml_types=(
            "blackhole_animation",
            "caustics_animation",
            "clockwork_animation",
            "fire_animation",
            "fractal_animation",
            "frizzle_animation",
            "interference_animation",
            "kaleidoscope_animation",
            "lavalamp_animation",
            "lorenz_animation",
            "matrix_animation",
            "meatballs_animation",
            "morph_animation",
            "plasma_animation",
            "ripples_animation",
            "shadows_animation",
            "solid_animation",
            "spectral_animation",
            "spiral_animation",
            "splatter_animation",
            "stars_animation",
            "topo_animation",
            "truchet_animation",
            "tunnel_animation",
            "voronoi_animation",
            "wave_animation",
        ),
        own_props=("color_scheme", "speed"),
    ),
    # Concrete Content & Widget Elements
    ElementDocSpec(
        id="text",
        title="Text",
        doc_path="elements/text.md",
        category="Content",
        parent="element",
        abstract=False,
        yaml_types=("text",),
        summary="Renders single-line, wrapped multi-line, or scrolling text using `sdf_fonts:`, built-in `font: stroke`, or ESPHome bitmap fonts.",
        own_props=(
            "font",
            "text",
            "font_size",
            "weight",
            "letter_spacing",
            "color",
            "color_direction",
            "background_color",
            "outline_color",
            "outline_width",
            "glow_color",
            "glow_radius",
            "glow_alpha",
            "anchor",
            "align",
            "wrap",
            "line_spacing",
            "max_lines",
            "ellipsis",
            "scroll_mode",
            "scroll_style",
            "scroll_speed",
            "scroll_gap",
            "scroll_pause",
            "scroll_edge_fade",
            "scroll_overflow_only",
            "scroll_overflow_pause",
        ),
    ),
    ElementDocSpec(
        id="icon",
        title="Icon",
        doc_path="elements/icon.md",
        category="Content",
        parent="element",
        abstract=False,
        yaml_types=("icon",),
        summary="Renders scalable anti-aliased vector glyphs from `sdf_icons:` (`mdi:<name>` or `.svg`) with gradients, `color_maps:`, outlines, and glow.",
        own_props=(
            "icon",
            "color",
            "direction",
            "size",
            "anchor",
            "align",
            "weight",
            "outline_color",
            "outline_width",
            "glow_color",
            "glow_radius",
            "glow_alpha",
        ),
    ),
    ElementDocSpec(
        id="image",
        title="Image",
        doc_path="elements/image.md",
        category="Content",
        parent="element",
        abstract=False,
        yaml_types=("image",),
        summary="Draws static or animated ESPHome `image:` assets with exact 1:1 integer blits, linear-light bilinear upscaling, or cached box-filtered downscaling.",
        own_props=("image", "scale", "anchor", "align"),
    ),
    ElementDocSpec(
        id="weather",
        title="Weather",
        doc_path="elements/weather.md",
        category="Widget",
        parent="element",
        abstract=False,
        yaml_types=("weather",),
        summary="Animated procedural day and night scenes covering all 15 official Home Assistant weather conditions.",
        own_props=("condition", "night", "speed"),
        subprops={
            "sun_night": ("time", "next_rising", "next_setting", "offset", "fallback"),
        },
    ),
    ElementDocSpec(
        id="clock",
        title="Clock",
        doc_path="elements/clock.md",
        category="Widget",
        parent="element",
        abstract=False,
        yaml_types=("clock",),
        summary="Anti-aliased analog clock with cached dial, configurable tick rings, tapered hands with counterweight tails, and smooth second-hand pause.",
        own_props=(
            "time",
            "background_color",
            "border_color",
            "border_width",
            "center_color",
            "center_radius",
            "minute_markers",
            "hour_markers",
            "quarter_markers",
            "second_hand",
            "minute_hand",
            "hour_hand",
        ),
        subprops={
            "clock_options": (
                "start",
                "end",
                "width",
                "tip_width",
                "tip_radius",
                "color",
                "visible",
                "smooth",
                "pause",
            ),
        },
    ),
    ElementDocSpec(
        id="rectangle",
        title="Rectangle",
        doc_path="elements/rectangle.md",
        category="Shape / Chart",
        parent="element",
        abstract=False,
        yaml_types=("rectangle",),
        summary="Draws filled and/or inset-bordered rectangles with rounded corners and independent fill and border `ColorBinding` gradients.",
        own_props=(
            "fill",
            "border",
            "fill_direction",
            "border_direction",
            "border_width",
            "border_radius",
        ),
    ),
    ElementDocSpec(
        id="bar",
        title="Bar",
        doc_path="elements/bar.md",
        category="Shape / Chart",
        parent="element",
        abstract=False,
        yaml_types=("bar",),
        summary="Continuous progress bar or segmented level meter driven by any flat `FloatBinding` with smoothing and leading-tip highlights.",
        own_props=(
            "min",
            "max",
            "direction",
            "reverse",
            "fill",
            "fill_direction",
            "background",
            "segments",
            "gap",
            "tip_color",
            "tip_width",
            "border_radius",
        ),
    ),
    ElementDocSpec(
        id="gauge",
        title="Gauge",
        doc_path="elements/gauge.md",
        category="Shape / Chart",
        parent="element",
        abstract=False,
        yaml_types=("gauge",),
        summary="Anti-aliased radial arc meter with configurable span, ticks, tapered needle, smoothing, and dynamic color gradients.",
        own_props=(
            "min",
            "max",
            "start_angle",
            "sweep_angle",
            "thickness",
            "color",
            "color_direction",
            "track_color",
            "cap",
            "needle",
            "needle_color",
            "ticks",
            "tick_color",
        ),
    ),
    ElementDocSpec(
        id="graph",
        title="Graph",
        doc_path="elements/graph.md",
        category="Shape / Chart",
        parent="element",
        abstract=False,
        yaml_types=("graph",),
        summary="Continuously samples a numeric source into a background ring buffer and plots `LINE`, `AREA`, or `BARS` sparkline charts.",
        own_props=(
            "sample_interval",
            "max_samples",
            "duration",
            "min",
            "max",
            "min_span",
            "style",
            "line_width",
            "fill_alpha",
            "show_current_dot",
            "background",
            "grid_color",
            "color",
            "color_direction",
        ),
    ),
    ElementDocSpec(
        id="custom",
        title="Custom",
        doc_path="elements/custom.md",
        category="Custom",
        parent="animation",
        abstract=False,
        yaml_types=("custom",),
        summary="Executes a custom C++ `draw:` lambda directly against `Canvas` (defaults to a built-in multicolor Lissajous curve when `draw:` is omitted).",
        own_props=("draw",),
    ),
    # Concrete Layout Containers
    ElementDocSpec(
        id="flex",
        title="Flex, Horizontal & Vertical",
        doc_path="elements/flex.md",
        category="Layout",
        parent="container",
        abstract=False,
        yaml_types=("flex", "horizontal", "vertical"),
        summary="Distributes bounds along a row or column axis across active children (`horizontal` fixes `direction: ROW`; `vertical` fixes `direction: COLUMN`).",
        own_props=("direction", "gap", "justify_content", "collapse_inactive"),
        subprops={
            "flex_item": ("flex", "flex_grow", "flex_shrink", "flex_basis"),
        },
    ),
    ElementDocSpec(
        id="overlay",
        title="Overlay",
        doc_path="elements/overlay.md",
        category="Layout",
        parent="container",
        abstract=False,
        yaml_types=("overlay",),
        summary="Stacks children back-to-front with optional sub-box placement, opacity `alpha`, and linear-light `blend_mode` compositing.",
        own_props=(),
        subprops={
            "overlay_item": (
                "blend_mode",
                "alpha",
                "width",
                "height",
                "anchor",
                "align",
                "offset",
            ),
        },
    ),
    # Concrete Selection Containers
    ElementDocSpec(
        id="priority",
        title="Priority",
        doc_path="elements/priority.md",
        category="Screen Selection",
        parent="select",
        abstract=False,
        yaml_types=("priority",),
        summary="Always displays the first active child in declaration order so alerts and high-priority screens immediately preempt background carousels.",
        own_props=(),
    ),
    ElementDocSpec(
        id="sequence",
        title="Sequence",
        doc_path="elements/sequence.md",
        category="Screen Selection",
        parent="select",
        abstract=False,
        yaml_types=("sequence",),
        summary="Cycles deterministically forward and backward through active children, advancing automatically on `on_complete` or navigation actions.",
        own_props=(),
    ),
    ElementDocSpec(
        id="random",
        title="Random",
        doc_path="elements/random.md",
        category="Screen Selection",
        parent="select",
        abstract=False,
        yaml_types=("random",),
        summary="Selects uniformly among active children using a non-repeating shuffle bag with history navigation and priority override queuing (`elements.push`).",
        own_props=(),
    ),
    # Concrete Delegates
    ElementDocSpec(
        id="timeout",
        title="Timeout",
        doc_path="elements/timeout.md",
        category="Delegate",
        parent="delegate",
        abstract=False,
        yaml_types=("timeout",),
        summary="Enforces exact (`duration`) or bounded (`min_duration` / `max_duration`) display times before emitting `on_complete`.",
        own_props=("duration", "min_duration", "max_duration"),
    ),
    ElementDocSpec(
        id="repeat",
        title="Repeat",
        doc_path="elements/repeat.md",
        category="Delegate",
        parent="delegate",
        abstract=False,
        yaml_types=("repeat",),
        summary="Counts child `on_complete` emissions (such as scrolling text or timeouts) and emits its own `on_complete` after `count` cycles.",
        own_props=("count",),
    ),
    ElementDocSpec(
        id="padding",
        title="Padding",
        doc_path="elements/padding.md",
        category="Delegate",
        parent="delegate",
        abstract=False,
        yaml_types=("padding",),
        summary="Insets the drawing bounds passed to its wrapped child by pixel margins on each edge.",
        own_props=("all", "horizontal", "vertical", "top", "right", "bottom", "left"),
    ),
    ElementDocSpec(
        id="effect",
        title="Effect",
        doc_path="elements/effect.md",
        category="Delegate",
        parent="delegate",
        abstract=False,
        yaml_types=("effect",),
        summary="Animates child layer opacity with continuous `PULSE`/`BLINK` modulation or one-shot completing `FADE_IN`/`FADE_OUT` transitions.",
        own_props=(
            "effect",
            "period",
            "min_alpha",
            "max_alpha",
            "duty_cycle",
            "duration",
            "easing",
        ),
    ),
    ElementDocSpec(
        id="transform",
        title="Transform",
        doc_path="elements/transform.md",
        category="Delegate",
        parent="delegate",
        abstract=False,
        yaml_types=("transform",),
        summary="Applies static or live `FloatBinding` 2D translation, scaling, and clockwise rotation around a configurable `pivot`.",
        own_props=(
            "pivot",
            "offset_x",
            "offset_y",
            "scale",
            "scale_x",
            "scale_y",
            "angle",
            "filter",
        ),
    ),
)


# ---------------------------------------------------------------------------
# Procedural animation groups & descriptions (documented in elements/animation.md)
# ---------------------------------------------------------------------------

ANIMATION_GROUPS: tuple[tuple[str, str, tuple[tuple[str, str, str], ...]], ...] = (
    (
        "2d_shaders",
        "2D Shader Animations",
        (
            ("caustics_animation", "anim_caustics", "Water caustic light interference"),
            ("clockwork_animation", "anim_clockwork", "Seeded interlocking clockwork gear trains"),
            ("interference_animation", "anim_interference", "Overlapping circular wave emitters"),
            ("meatballs_animation", "anim_meatballs", "Blobby implicit metaball iso-surfaces"),
            ("plasma_animation", "anim_plasma", "Classic multi-sine harmonic plasma"),
            ("ripples_animation", "anim_ripples", "Expanding damped drop ripples"),
            ("spectral_animation", "anim_spectral", "Smooth harmonic equalizer bands"),
            ("spiral_animation", "anim_spiral", "Rotating Archimedean swirl"),
            ("tunnel_animation", "anim_tunnel", "Perspective polar wormhole tunnel"),
            ("voronoi_animation", "anim_voronoi", "Animated cellular Voronoi tessellation"),
            ("wave_animation", "anim_wave", "Soft undulating color wave background"),
        ),
    ),
    (
        "fractals",
        "Fractals",
        (
            ("fractal_animation", "fractal_julia", "Animated 2D fractals (`julia`, `mandelbrot`, `sierpinski`, `tree`, `newton`, `koch`)"),
        ),
    ),
    (
        "2d_sdf",
        "2D SDF Animations",
        (
            ("kaleidoscope_animation", "anim_kaleidoscope", "Symmetric folded geometric mandala"),
            ("lavalamp_animation", "anim_lavalamp", "Smoothly blended rising wax blobs"),
            ("morph_animation", "anim_morph", "Continuous SDF morph across circle, star, and rounded box"),
            ("shadows_animation", "anim_shadows", "Orbiting light casting analytic SDF soft shadows"),
            ("topo_animation", "anim_topo", "Topographic elevation contour isolines"),
            ("truchet_animation", "anim_truchet", "Animated quarter-circle Truchet maze tiles"),
        ),
    ),
    (
        "simulations",
        "Simulations",
        (
            ("fire_animation", "anim_fire", "Rising turbulent flame simulation"),
            ("frizzle_animation", "anim_frizzle", "Wandering multi-walker glowing trails"),
            ("lorenz_animation", "anim_lorenz", "3D chaotic Lorenz attractor trajectory"),
            ("matrix_animation", "anim_matrix", "Digital rain falling streaks"),
            ("splatter_animation", "anim_splatter", "Expanding paint drops and rings"),
            ("stars_animation", "anim_stars", "Perspective 3D starfield warp"),
        ),
    ),
    (
        "3d",
        "3D Raymarching & Polyhedra",
        (
            ("blackhole_animation", "anim_blackhole", "Raymarched gravitational lensing & accretion disc"),
            ("solid_animation", "solid_prop_solid", "Spinning 3D polyhedral meshes (`wire`, `hidden`, `solid`)"),
        ),
    ),
)

FRACTAL_FORMULAS: tuple[tuple[str, str], ...] = (
    ("julia", "Connected quadratic Julia set with 2×2 supersampling and 180° rotational symmetry (default `formula`)."),
    ("mandelbrot", "Seamless zoom across curated Mandelbrot boundary landmarks (Seahorse Valley, upper Douady bud, and West period-2 antenna)."),
    ("sierpinski", "Infinite-zoom Sierpiński triangle gasket rendered with anti-aliased recursive edges."),
    ("tree", "Swaying recursive binary fractal tree rendered with anti-aliased glowing branches."),
    ("newton", "Cubic Newton root-finder with three orbiting roots colored across the three thirds of `color_scheme` along glowing braided basin boundaries."),
    ("koch", "Breathing nested Koch snowflake rendered with counter-rotating anti-aliased fractal rings."),
)

SOLID_SHAPE_GROUPS: tuple[tuple[str, str, tuple[tuple[str, str], ...]], ...] = (
    (
        "platonic_star",
        "Platonic & Star Polyhedra",
        (
            ("tetrahedron", "Platonic solid with 4 equilateral triangular faces."),
            ("cube", "Platonic solid with 6 square faces meeting at right angles."),
            ("octahedron", "Platonic solid with 8 equilateral triangular faces."),
            ("icosahedron", "Platonic solid with 20 equilateral triangular faces (default `shape`)."),
            ("dodecahedron", "Platonic solid with 12 regular pentagonal faces."),
            ("stella_octangula", "Compound of two interlocking tetrahedra forming an 8-pointed 3D star."),
            ("star", "Faceted 5-pointed 3D star built from 20 triangular faces."),
            ("triakis_tetrahedron", "Catalan solid with 12 isosceles triangular faces."),
            ("small_stellated_dodecahedron", "Kepler–Poinsot star polyhedron with 12 pentagonal star spikes."),
            ("great_stellated_dodecahedron", "Kepler–Poinsot star polyhedron with 20 triangular spikes."),
        ),
    ),
    (
        "archimedean",
        "Archimedean Solids",
        (
            ("truncated_tetrahedron", "4 triangles and 4 hexagons."),
            ("cuboctahedron", "8 triangles and 6 squares."),
            ("truncated_cube", "8 triangles and 6 octagons."),
            ("truncated_octahedron", "6 squares and 8 hexagons."),
            ("rhombicuboctahedron", "8 triangles and 18 squares."),
            ("truncated_cuboctahedron", "12 squares, 8 hexagons, and 6 octagons."),
            ("snub_cube", "Chiral solid with 32 triangles and 6 squares."),
            ("icosidodecahedron", "20 triangles and 12 pentagons."),
            ("truncated_dodecahedron", "20 triangles and 12 decagons."),
            ("truncated_icosahedron", "12 pentagons and 20 hexagons (soccer-ball polyhedron)."),
            ("rhombicosidodecahedron", "20 triangles, 30 squares, and 12 pentagons."),
            ("truncated_icosidodecahedron", "30 squares, 20 hexagons, and 12 decagons."),
            ("snub_dodecahedron", "Chiral solid with 80 triangles and 12 pentagons."),
        ),
    ),
    (
        "primitives",
        "Primitives, Prisms & Others",
        (
            ("pyramid", "Square pyramid with 1 square base and 4 triangular sides."),
            ("cylinder", "8-sided prism approximation of a cylinder with flat caps."),
            ("cone", "8-sided faceted cone tapering from an octagonal base to an apex."),
            ("torus", "Low-poly ring with 8 loop segments and 4 tube sides."),
            ("diamond", "Brilliant-cut gemstone polyhedron with an octagonal crown and pointed pavilion."),
            ("rhombic_dodecahedron", "Catalan solid with 12 congruent rhombic faces."),
            ("triangular_prism", "Prism with 2 triangular bases and 3 square sides."),
            ("pentagonal_prism", "Prism with 2 pentagonal bases and 5 square sides."),
            ("square_antiprism", "Antiprism with 2 twisted square bases joined by 8 triangles."),
            ("pentagonal_antiprism", "Antiprism with 2 twisted pentagonal bases joined by 10 triangles."),
            ("triangular_bipyramid", "6 equilateral triangular faces (two tetrahedra base-to-base)."),
            ("square_bipyramid", "8 equilateral triangular faces (two square pyramids base-to-base)."),
            ("pentagonal_bipyramid", "10 equilateral triangular faces (two pentagonal pyramids base-to-base)."),
            ("sphere", "Faceted latitude-longitude sphere with 120 triangular faces."),
        ),
    ),
)


# ---------------------------------------------------------------------------
# Property metadata keyed by (owner_id, prop_name)
# ---------------------------------------------------------------------------

PROP_DOCS: dict[tuple[str, str], PropDoc] = {
    # Element (abstract)
    ("element", "id"): PropDoc(
        "ID",
        "Optional C++ / YAML identifier used by `elements.go_to`, `elements.push`, conditions, or lambdas.",
    ),
    ("element", "when"): PropDoc(
        "[`Condition`](../bindings.md#conditions-when)",
        "Declarative activeness gate (`is_active()` returns `false` when unsatisfied).",
        default_override="always active",
    ),
    ("element", "on_show"): PropDoc(
        "[`Automation`](../events.md#lifecycle-hooks)",
        "Runs when the element transitions from hidden to visible (receives `Element& element`).",
    ),
    ("element", "on_hide"): PropDoc(
        "[`Automation`](../events.md#lifecycle-hooks)",
        "Runs when the element transitions from visible to hidden and transient caches are released.",
    ),
    ("element", "on_complete"): PropDoc(
        "[`Automation`](../events.md#lifecycle-hooks)",
        "Runs when finite element behavior completes and notifies the parent via `on_child_complete()`.",
    ),
    # ContainerElement (abstract)
    ("container", "elements"): PropDoc(
        "list[[`Element`](element.md)]",
        "Non-empty ordered list of child elements.",
    ),
    ("container", "active_mode"): PropDoc(
        "`ALWAYS` \\| `ANY` \\| `ALL` \\| `NEVER`",
        "How child activeness rolls up (`ANY` default on `overlay`, `ALL` default on `flex`/`horizontal`/`vertical`).",
        default_override="per container",
    ),
    ("container", "complete_mode"): PropDoc(
        "`ALL` \\| `ANY` \\| `NEVER`",
        "How child `on_complete` notifications combine into container completion.",
        default_override="`ALL`",
    ),
    # SelectElement (abstract)
    ("select", "elements"): PropDoc(
        "list[[`Element`](element.md)]",
        "Non-empty ordered list of candidate screen elements.",
    ),
    ("select", "transition"): PropDoc(
        "[`TransitionType`](../transitions.md#transition-types-transitiontype)",
        "Visual animation played when switching between active children.",
    ),
    ("select", "transition_duration"): PropDoc(
        "time",
        "Duration of screen change transitions.",
    ),
    ("select", "transition_easing"): PropDoc(
        "[`TransitionEasing`](../transitions.md#easing-curves-transitioneasing)",
        "Easing curve applied to transition progress.",
    ),
    ("select", "on_change"): PropDoc(
        "[`Automation`](../events.md#lifecycle-hooks)",
        "Runs when the active child changes (`SelectElement& element`, `int from_index`, `int to_index`).",
    ),
    ("select", "auto_advance"): PropDoc(
        "boolean",
        "Automatically advance when the currently visible child emits `on_complete`.",
        applies_to="`sequence`, `random`",
    ),
    ("select", "reset_on_hide"): PropDoc(
        "boolean",
        "Reset selection state when the selector becomes hidden (`sequence` restarts at first active child; `random` records history and re-rolls).",
        applies_to="`sequence`, `random`",
    ),
    ("select", "reverse_on_prev"): PropDoc(
        "boolean",
        "Automatically invert directional/in-out transitions when stepping backward via `elements.prev`.",
        applies_to="`sequence`, `random`",
    ),
    # DelegateElement (abstract)
    ("delegate", "element"): PropDoc(
        "[`Element`](element.md)",
        "Single wrapped child element receiving forwarded visibility, state updates, and draws.",
    ),
    # AnimationElement (abstract)
    ("animation", "color_scheme"): PropDoc(
        "[`ColorScheme`](../colors.md#color-schemes-colorscheme) / [`Color`](../colors.md#color-formats)",
        "Color palette or solid color sampled by the animation shader/simulation.",
        default_override="`#000000` → `#ffffff`",
    ),
    ("animation", "speed"): PropDoc(
        "float (`>= 0`)",
        "Time progression multiplier (`0.0` pauses animation cleanly).",
    ),
    # Animation concrete extra props (in animation.md)
    ("anim_count", "count"): PropDoc("int", "Number of active emitters, blobs, walkers, sectors, or contour rings."),
    ("anim_length", "length"): PropDoc("float / int", "Trail length, band count, or trajectory history depth."),
    ("anim_density", "density"): PropDoc("float (`0.0..1.0`)", "Spawn probability or active particle density."),
    ("anim_fire", "strength"): PropDoc("float (`0.0..5.0`)", "Heat injection intensity at the flame base."),
    ("anim_fire", "cooling"): PropDoc("float (`0.0..1.0`)", "Upward heat decay per simulation step."),
    ("anim_lorenz", "sigma"): PropDoc("float (`0.1..50.0`)", "Lorenz system $\\sigma$ parameter."),
    ("anim_lorenz", "rho"): PropDoc("float (`0.1..100.0`)", "Lorenz system $\\rho$ parameter."),
    ("anim_lorenz", "beta"): PropDoc("float (`0.1..20.0`)", "Lorenz system $\\beta$ parameter."),
    ("anim_solid", "shape"): PropDoc("enum (37 shapes)", "3D polyhedron or geometric mesh to render."),
    ("anim_solid", "mode"): PropDoc("`WIRE` \\| `HIDDEN` \\| `SOLID`", "Render all edges (`WIRE`), front-occluded wireframe (`HIDDEN`), or lit polygonal faces (`SOLID`)."),
    # Text
    ("text", "font"): PropDoc(
        "ID / `stroke`",
        "[`sdf_fonts:`](../typography_and_icons.md#sdf-fonts-sdf_fonts) ID, ESPHome `font:` ID, or built-in zero-atlas `stroke`.",
    ),
    ("text", "text"): PropDoc(
        "[`TextBinding`](../bindings.md#string-bindings-textbinding)",
        "Static text, sensor/number/time format, text entity, or lambda (`TextElement& element`).",
    ),
    ("text", "font_size"): PropDoc(
        "float (`>= 1.0`)",
        "Target em height in pixels (`SdfFont` and `stroke` only).",
        default_override="native / `12.0` (`stroke`)",
    ),
    ("text", "weight"): PropDoc(
        "float (`-4.0..4.0`)",
        "Morphological SDF boldness (`> 0` thickens, `< 0` thins; `SdfFont` and `stroke`).",
        default_override="`0.0`",
    ),
    ("text", "letter_spacing"): PropDoc(
        "float (`-8.0..16.0`)",
        "Extra horizontal tracking between glyphs in pixels.",
        default_override="`0.0`",
    ),
    ("text", "color"): PropDoc(
        "[`ColorBinding`](../colors.md#color-binding-colorbinding)",
        "Solid color, `ColorScheme` gradient, or `{ color_map, source? }`.",
    ),
    ("text", "color_direction"): PropDoc(
        "[`GradientDirection`](../colors.md#gradient-directions-gradientdirection)",
        "Gradient sweep axis across the rendered text bounds.",
    ),
    ("text", "background_color"): PropDoc(
        "[`Color`](../colors.md#color-formats)",
        "Optional solid backdrop rectangle drawn behind the text bounding box.",
        default_override="transparent",
    ),
    ("text", "outline_color"): PropDoc(
        "[`Color`](../colors.md#color-formats)",
        "Outline stroke color (`SdfFont` and `stroke` only).",
        default_override="`#000000`",
    ),
    ("text", "outline_width"): PropDoc(
        "float (`0.0..8.0`)",
        "Outline thickness in pixels (`SdfFont` and `stroke` only).",
        default_override="`0.0`",
    ),
    ("text", "glow_color"): PropDoc(
        "[`Color`](../colors.md#color-formats)",
        "Outer glow color (`SdfFont` and `stroke` only).",
        default_override="`#000000`",
    ),
    ("text", "glow_radius"): PropDoc(
        "float (`0.0..16.0`)",
        "Outer glow falloff radius in pixels.",
        default_override="`0.0`",
    ),
    ("text", "glow_alpha"): PropDoc(
        "float (`0.0..1.0`)",
        "Peak outer glow opacity multiplier.",
        default_override="`0.0`",
    ),
    ("text", "anchor"): PropDoc(
        "[`Anchor`](../layout.md#anchor--align)",
        "Reference point inside parent bounds.",
        default_override="`{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }`",
    ),
    ("text", "align"): PropDoc(
        "[`Align`](../layout.md#anchor--align)",
        "Text box and per-line alignment relative to `anchor` (supports `BASELINE_*`).",
    ),
    ("text", "wrap"): PropDoc(
        "`NONE` \\| `WORD` \\| `CHAR`",
        "Line breaking mode (`NONE` honors explicit `\\n`; `WORD` wraps at whitespace with character fallback; `CHAR` wraps per glyph).",
    ),
    ("text", "line_spacing"): PropDoc(
        "float",
        "Extra vertical pixel spacing added between wrapped lines.",
    ),
    ("text", "max_lines"): PropDoc(
        "int (`>= 1`)",
        "Maximum number of rendered lines before clamping.",
        default_override="unlimited",
    ),
    ("text", "ellipsis"): PropDoc(
        "boolean",
        "Appends `\"...\"` onto the final kept line when `max_lines` truncates text.",
    ),
    ("text", "scroll_mode"): PropDoc(
        "`NONE` \\| `LEFT_TO_RIGHT` \\| `RIGHT_TO_LEFT` \\| `BOTTOM_TO_TOP` \\| `TOP_TO_BOTTOM`",
        "Scroll axis and travel direction.",
        default_override="`NONE`",
    ),
    ("text", "scroll_style"): PropDoc(
        "`RESET` \\| `MARQUEE` \\| `BOUNCE`",
        "Looping pattern when `scroll_mode` is active (`RESET` exits & restarts; `MARQUEE` loops continuously; `BOUNCE` ping-pongs).",
    ),
    ("text", "scroll_speed"): PropDoc(
        "float (`>= 0`)",
        "Scroll velocity in pixels per second.",
        default_override="`10.0`",
    ),
    ("text", "scroll_gap"): PropDoc(
        "float (`>= 0`)",
        "Pixel separation between repeated copies in `MARQUEE` mode.",
    ),
    ("text", "scroll_pause"): PropDoc(
        "time",
        "Dwell duration at each endpoint in `BOUNCE` mode before reversing.",
        default_override="`0ms`",
    ),
    ("text", "scroll_edge_fade"): PropDoc(
        "float (`>= 0`)",
        "Linear-light alpha fade width in pixels along active scrolling viewport edges.",
    ),
    ("text", "scroll_overflow_only"): PropDoc(
        "boolean",
        "Scroll only when rendered text exceeds `bounds` along the scroll axis; fitting text draws statically.",
    ),
    ("text", "scroll_overflow_pause"): PropDoc(
        "time",
        "Dwell duration before firing `on_complete` when fitting text draws statically via `scroll_overflow_only`.",
        default_override="`0ms`",
    ),
    # Icon
    ("icon", "icon"): PropDoc(
        "ID",
        "Reference to an [`sdf_icons:`](../typography_and_icons.md#sdf-icons-sdf_icons) entry.",
    ),
    ("icon", "color"): PropDoc(
        "[`ColorBinding`](../colors.md#color-binding-colorbinding)",
        "Solid color, `ColorScheme` gradient, or `{ color_map, source? }`.",
    ),
    ("icon", "direction"): PropDoc(
        "[`GradientDirection`](../colors.md#gradient-directions-gradientdirection)",
        "Gradient sweep axis across icon bounds.",
    ),
    ("icon", "size"): PropDoc(
        "float (`>= 0`)",
        "Rendered icon square size in pixels (`0.0` fits `min(bounds.w, bounds.h)`).",
    ),
    ("icon", "anchor"): PropDoc(
        "[`Anchor`](../layout.md#anchor--align)",
        "Reference point inside parent bounds.",
        default_override="`{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }`",
    ),
    ("icon", "align"): PropDoc(
        "[`Align`](../layout.md#anchor--align)",
        "Icon alignment relative to `anchor`.",
    ),
    ("icon", "weight"): PropDoc(
        "float (`-4.0..4.0`)",
        "Morphological SDF edge bias (`> 0` thickens strokes, `< 0` thins).",
    ),
    ("icon", "outline_color"): PropDoc(
        "[`Color`](../colors.md#color-formats)",
        "Outer outline color.",
        default_override="`#000000`",
    ),
    ("icon", "outline_width"): PropDoc(
        "float (`0.0..8.0`)",
        "Outer outline thickness in pixels.",
    ),
    ("icon", "glow_color"): PropDoc(
        "[`Color`](../colors.md#color-formats)",
        "Outer glow color.",
        default_override="`#000000`",
    ),
    ("icon", "glow_radius"): PropDoc(
        "float (`0.0..16.0`)",
        "Outer glow falloff radius in pixels.",
    ),
    ("icon", "glow_alpha"): PropDoc(
        "float (`0.0..1.0`)",
        "Peak outer glow opacity multiplier.",
    ),
    # Image
    ("image", "image"): PropDoc(
        "ID",
        "ESPHome `image:` component ID (reports inactive when unset).",
    ),
    ("image", "scale"): PropDoc(
        "float (`> 0`)",
        "Uniform scale factor (`1.0` native integer blit, `> 1.0` bilinear upscale, `< 1.0` cached box-filter downscale).",
    ),
    ("image", "anchor"): PropDoc(
        "[`Anchor`](../layout.md#anchor--align)",
        "Reference point inside parent bounds.",
        default_override="`{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }`",
    ),
    ("image", "align"): PropDoc(
        "[`Align`](../layout.md#anchor--align)",
        "Image box point placed onto `anchor`.",
    ),
    # Weather
    ("weather", "condition"): PropDoc(
        "[`TextBinding`](../bindings.md#string-bindings-textbinding) (subset)",
        "Static HA condition string, `text_sensor`, `text_entity`, or 0-arg `!lambda` (`sensor`/`number`/`time`/`format` unsupported); unknown/empty sets inactive.",
        default_override="`NONE`",
    ),
    ("weather", "night"): PropDoc(
        "boolean \\| [`Condition`](../bindings.md#conditions-when) \\| sun schedule",
        "Selects day vs night visual palette (`clear-night` always uses night visuals); accepts a boolean, condition, or `sun.sun` schedule.",
    ),
    ("weather", "speed"): PropDoc(
        "float (`>= 0`)",
        "Animation playback speed multiplier (`0.0` pauses scene motion).",
    ),
    ("sun_night", "time"): PropDoc("ID", "ESPHome `time:` (`RealTimeClock`) ID used to evaluate forecast timestamps."),
    ("sun_night", "next_rising"): PropDoc("ID", "`text_sensor` carrying Home Assistant `sun.sun` `next_rising` ISO-8601 UTC timestamp."),
    ("sun_night", "next_setting"): PropDoc("ID", "`text_sensor` carrying Home Assistant `sun.sun` `next_setting` ISO-8601 UTC timestamp."),
    ("sun_night", "offset"): PropDoc("time (`0s..24h`)", "Forward time offset added to current time when evaluating hourly forecast slots."),
    ("sun_night", "fallback"): PropDoc("[`Condition`](../bindings.md#conditions-when)", "Fallback condition used before `time:` or sun timestamps synchronize."),
    # Clock
    ("clock", "time"): PropDoc("ID", "ESPHome `time:` (`RealTimeClock`) ID (clock reports inactive until time synchronizes)."),
    ("clock", "background_color"): PropDoc("[`Color`](../colors.md#color-formats)", "Circular dial interior fill color.", default_override="transparent"),
    ("clock", "border_color"): PropDoc("[`Color`](../colors.md#color-formats)", "Outer circular bezel stroke color.", default_override="hidden"),
    ("clock", "border_width"): PropDoc("float (`0.0..1.0`)", "Outer bezel thickness as a fraction of dial radius."),
    ("clock", "center_color"): PropDoc("[`Color`](../colors.md#color-formats)", "Center pivot disc color.", default_override="top visible hand"),
    ("clock", "center_radius"): PropDoc("float (`0.0..1.0`)", "Center pivot disc radius as a fraction of dial radius."),
    ("clock", "minute_markers"): PropDoc("[`ClockOptions`](#clockoptions-sub-fields)", "60-tick minute ring configuration.", default_override="`visible: false`"),
    ("clock", "hour_markers"): PropDoc("[`ClockOptions`](#clockoptions-sub-fields)", "12-tick hour ring configuration.", default_override="`visible: true`"),
    ("clock", "quarter_markers"): PropDoc("[`ClockOptions`](#clockoptions-sub-fields)", "4-tick cardinal (12/3/6/9 o'clock) ring configuration.", default_override="`visible: true`"),
    ("clock", "second_hand"): PropDoc("[`ClockOptions`](#clockoptions-sub-fields)", "Second hand configuration (includes `tip_radius`, `smooth`, `pause`).", default_override="`visible: true`"),
    ("clock", "minute_hand"): PropDoc("[`ClockOptions`](#clockoptions-sub-fields)", "Minute hand configuration.", default_override="`visible: true`"),
    ("clock", "hour_hand"): PropDoc("[`ClockOptions`](#clockoptions-sub-fields)", "Hour hand configuration.", default_override="`visible: true`"),
    ("clock_options", "start"): PropDoc("float (`-1.0..1.0`)", "Radial start fraction from center (`< 0` adds a counterweight tail past the pivot).", default_override="per item"),
    ("clock_options", "end"): PropDoc("float (`-1.0..1.0`)", "Radial tip distance as a fraction of dial radius.", default_override="per item"),
    ("clock_options", "width"): PropDoc("float (`0.0..1.0`)", "Base stroke thickness at `start` as a fraction of dial radius.", default_override="per item"),
    ("clock_options", "tip_width"): PropDoc("float (`0.0..1.0`)", "Tapered stroke thickness at `end` (defaults to `width`).", default_override="`width`"),
    ("clock_options", "tip_radius"): PropDoc("float (`0.0..1.0`)", "Circular disc radius at the hand tip (`second_hand` only).", default_override="`0.105` (`second_hand`)"),
    ("clock_options", "color"): PropDoc("[`Color`](../colors.md#color-formats)", "Marker or hand color.", default_override="`#ffffff` / `#e51919`"),
    ("clock_options", "visible"): PropDoc("boolean", "Show or hide this marker ring or hand.", default_override="per item"),
    ("clock_options", "smooth"): PropDoc("boolean", "Continuous sub-unit sweep vs discrete integer steps (`second_hand`, `minute_hand`, `hour_hand`).", default_override="per hand"),
    ("clock_options", "pause"): PropDoc("time (`0ms..30s`)", "Top-of-minute dwell at 12 o'clock (`second_hand` only; completes revolution in `60s - pause`).", default_override="`1500ms` (`second_hand`)"),
    # Rectangle
    ("rectangle", "fill"): PropDoc("[`ColorBinding`](../colors.md#color-binding-colorbinding)", "Interior fill color, `ColorScheme`, or `{ color_map, source? }`.", default_override="transparent"),
    ("rectangle", "border"): PropDoc("[`ColorBinding`](../colors.md#color-binding-colorbinding)", "Inset border stroke color, `ColorScheme`, or `{ color_map, source? }`.", default_override="transparent"),
    ("rectangle", "fill_direction"): PropDoc("[`GradientDirection`](../colors.md#gradient-directions-gradientdirection)", "Gradient sweep axis across the filled interior."),
    ("rectangle", "border_direction"): PropDoc("[`GradientDirection`](../colors.md#gradient-directions-gradientdirection)", "Gradient sweep axis across the border stroke."),
    ("rectangle", "border_width"): PropDoc("int (`>= 0`)", "Inset border thickness in pixels (ignored when `border` is unset)."),
    ("rectangle", "border_radius"): PropDoc("int (`>= 0`)", "Corner radius in pixels (clamped to half the shorter side)."),
    # Bar
    ("bar", "min"): PropDoc("float", "Minimum scale endpoint (`max > min`)."),
    ("bar", "max"): PropDoc("float", "Maximum scale endpoint (`max > min`)."),
    ("bar", "direction"): PropDoc("`HORIZONTAL` \\| `VERTICAL`", "Primary bar axis (`HORIZONTAL` fills left-to-right; `VERTICAL` fills bottom-to-top)."),
    ("bar", "reverse"): PropDoc("boolean", "Reverse fill origin (`right-to-left` or `top-to-bottom`)."),
    ("bar", "fill"): PropDoc("[`ColorBinding`](../colors.md#color-binding-colorbinding)", "Filled bar color, `ColorScheme`, or `{ color_map, source? }`."),
    ("bar", "fill_direction"): PropDoc("[`GradientDirection`](../colors.md#gradient-directions-gradientdirection)", "Gradient sweep axis across the filled region.", default_override="matches `direction`"),
    ("bar", "background"): PropDoc("[`ColorBinding`](../colors.md#color-binding-colorbinding)", "Unfilled track or inactive segment color.", default_override="transparent"),
    ("bar", "segments"): PropDoc("int (`0..64`)", "Discrete segment count (`0` renders a continuous bar)."),
    ("bar", "gap"): PropDoc("int (`>= 0`)", "Pixel gap between discrete segments when `segments > 0`."),
    ("bar", "tip_color"): PropDoc("[`Color`](../colors.md#color-formats)", "Optional leading-edge highlight color in continuous mode."),
    ("bar", "tip_width"): PropDoc("float (`>= 0`)", "Leading-edge highlight width in pixels."),
    ("bar", "border_radius"): PropDoc("int (`>= 0`)", "Outer corner radius in pixels."),
    # Gauge
    ("gauge", "min"): PropDoc("float", "Minimum scale endpoint (`max > min`)."),
    ("gauge", "max"): PropDoc("float", "Maximum scale endpoint (`max > min`)."),
    ("gauge", "start_angle"): PropDoc("float", "Arc start angle in degrees clockwise from 3 o'clock."),
    ("gauge", "sweep_angle"): PropDoc("float (`1.0..360.0`)", "Total angular span from `min` to `max` in degrees."),
    ("gauge", "thickness"): PropDoc("float (`> 0`)", "Arc stroke width in pixels."),
    ("gauge", "color"): PropDoc("[`ColorBinding`](../colors.md#color-binding-colorbinding)", "Active value arc color, `ColorScheme`, or `{ color_map, source? }`."),
    ("gauge", "color_direction"): PropDoc("[`GradientDirection`](../colors.md#gradient-directions-gradientdirection)", "Gradient sweep axis across the gauge."),
    ("gauge", "track_color"): PropDoc("[`Color`](../colors.md#color-formats) \\| `null`", "Full-span background track arc (`null` hides track)."),
    ("gauge", "cap"): PropDoc("`ROUND` \\| `BUTT`", "End-cap geometry for track and active value arcs."),
    ("gauge", "needle"): PropDoc("boolean", "Draw a tapered pointer needle from dial center to the active value angle."),
    ("gauge", "needle_color"): PropDoc("[`Color`](../colors.md#color-formats)", "Indicator needle color."),
    ("gauge", "ticks"): PropDoc("int (`0..24`)", "Number of evenly spaced rim tick marks (`< 2` hides ticks)."),
    ("gauge", "tick_color"): PropDoc("[`Color`](../colors.md#color-formats)", "Rim tick mark color."),
    # Graph
    ("graph", "sample_interval"): PropDoc("time (`>= 10ms`)", "Background sampling period (continues sampling while hidden or disabled)."),
    ("graph", "max_samples"): PropDoc("int (`2..256`)", "Ring buffer sample depth (mutually exclusive with `duration`).", default_override="`32`"),
    ("graph", "duration"): PropDoc("time (`>= 1ms`)", "Time window mapped to `max_samples = clamp(duration / sample_interval, 2, 256)` (mutually exclusive with `max_samples`)."),
    ("graph", "min"): PropDoc("float", "Fixed lower vertical bound (must be paired with `max`; omit both to auto-scale).", default_override="auto"),
    ("graph", "max"): PropDoc("float", "Fixed upper vertical bound (must be paired with `min`; omit both to auto-scale).", default_override="auto"),
    ("graph", "min_span"): PropDoc("float (`> 0`)", "Minimum vertical range enforced when auto-scaling flat series."),
    ("graph", "style"): PropDoc("`LINE` \\| `AREA` \\| `BARS`", "Sparkline rendering style."),
    ("graph", "line_width"): PropDoc("float (`0.1..8.0`)", "Polyline stroke thickness in `LINE` and `AREA` modes."),
    ("graph", "fill_alpha"): PropDoc("float (`0.0..1.0`)", "Shaded area fill opacity underneath the curve in `AREA` mode."),
    ("graph", "show_current_dot"): PropDoc("boolean", "Highlight the newest buffered sample point in `LINE` and `AREA` modes."),
    ("graph", "background"): PropDoc("[`Color`](../colors.md#color-formats)", "Optional solid chart background fill.", default_override="transparent"),
    ("graph", "grid_color"): PropDoc("[`Color`](../colors.md#color-formats)", "Optional baseline and midline reference lines.", default_override="hidden"),
    ("graph", "color"): PropDoc("[`ColorBinding`](../colors.md#color-binding-colorbinding)", "Line, area, or bar color, `ColorScheme`, or `{ color_map, source? }`."),
    ("graph", "color_direction"): PropDoc("[`GradientDirection`](../colors.md#gradient-directions-gradientdirection)", "Gradient sweep axis across graph bounds."),
    # Custom
    ("custom", "draw"): PropDoc(
        "[`Canvas`](../canvas.md) lambda",
        "C++ lambda `(CustomAnimationElement& element, Canvas& canvas, const Rect<float>& bounds, float time)`.",
        default_override="built-in Lissajous curve",
    ),
    # Flex
    ("flex", "direction"): PropDoc(
        "`ROW` \\| `COLUMN`",
        "Main layout axis (`flex` only; fixed to `ROW` on `horizontal` and `COLUMN` on `vertical`).",
    ),
    ("flex", "gap"): PropDoc("int (`>= 0`)", "Pixel spacing inserted between adjacent active children."),
    ("flex", "justify_content"): PropDoc(
        "`START` \\| `CENTER` \\| `END` \\| `SPACE_BETWEEN` \\| `SPACE_AROUND` \\| `SPACE_EVENLY`",
        "Distribution of leftover main-axis space when total child size is smaller than the container.",
    ),
    ("flex", "collapse_inactive"): PropDoc(
        "boolean",
        "Omit inactive children from layout (`false` preserves their allocated slot as blank space).",
    ),
    ("flex_item", "flex"): PropDoc("float (`>= 0`)", "Shorthand setting `flex_grow` with `flex_basis: 0` (mutually exclusive with `flex_grow`).", default_override="`1.0` (if no `flex_basis`)"),
    ("flex_item", "flex_grow"): PropDoc("float (`>= 0`)", "Proportional share of positive leftover space.", default_override="`1.0` (or `0.0` with `flex_basis`)"),
    ("flex_item", "flex_shrink"): PropDoc("float (`>= 0`)", "Proportional shrink factor when children overflow the main axis.", default_override="`1.0`"),
    ("flex_item", "flex_basis"): PropDoc("int (`>= 0`)", "Initial fixed main-axis size in pixels before grow/shrink distribution.", default_override="`0`"),
    # Overlay
    ("overlay_item", "blend_mode"): PropDoc("[`BlendMode`](../colors.md#blend-modes-blendmode)", "Porter-Duff / photographic compositing mode used for this layer.", default_override="`NORMAL`"),
    ("overlay_item", "alpha"): PropDoc("[`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) (`0.0..1.0`)", "Static or dynamic layer opacity (clamped `0.0..1.0`).", default_override="`1.0`"),
    ("overlay_item", "width"): PropDoc("int (`>= 1`)", "Placed sub-box width in pixels (triggers offscreen clip/placement).", default_override="parent width"),
    ("overlay_item", "height"): PropDoc("int (`>= 1`)", "Placed sub-box height in pixels (triggers offscreen clip/placement).", default_override="parent height"),
    ("overlay_item", "anchor"): PropDoc("[`Anchor`](../layout.md#anchor--align) / preset string", "Reference point inside parent bounds (`TOP_LEFT`..`BOTTOM_RIGHT`, `TOP`, `BOTTOM`, `LEFT`, `RIGHT`, or `{ fraction, offset }`).", default_override="`{0.0, 0.0}`"),
    ("overlay_item", "align"): PropDoc("[`Align`](../layout.md#anchor--align)", "Sub-box point aligned onto `anchor`.", default_override="`TOP_LEFT` (or preset)"),
    ("overlay_item", "offset"): PropDoc("`{ x: int, y: int }`", "Pixel offset convenience shorthand added to `anchor.offset`.", default_override="`{0, 0}`"),
    # Timeout
    ("timeout", "duration"): PropDoc("time (`>= 1ms`)", "Exact display time after which `on_complete` fires (ignores child completions; mutually exclusive with `min_duration`/`max_duration`)."),
    ("timeout", "min_duration"): PropDoc("time (`>= 1ms`)", "Minimum elapsed time before a child `on_complete` propagates upward (must be `<= max_duration`)."),
    ("timeout", "max_duration"): PropDoc("time (`>= 1ms`)", "Maximum elapsed time after which `on_complete` fires even if the child has not completed."),
    # Repeat
    ("repeat", "count"): PropDoc("int (`>= 1`)", "Number of child `on_complete` events required before `repeat` emits `on_complete`."),
    # Padding
    ("padding", "all"): PropDoc("int (`>= 0`)", "Uniform fallback pixel inset applied to all four edges.", default_override="`0`"),
    ("padding", "horizontal"): PropDoc("int (`>= 0`)", "Shared pixel inset for `left` and `right` (overrides `all`).", default_override="`all`"),
    ("padding", "vertical"): PropDoc("int (`>= 0`)", "Shared pixel inset for `top` and `bottom` (overrides `all`).", default_override="`all`"),
    ("padding", "top"): PropDoc("int (`>= 0`)", "Top edge inset in pixels.", default_override="`vertical`"),
    ("padding", "right"): PropDoc("int (`>= 0`)", "Right edge inset in pixels.", default_override="`horizontal`"),
    ("padding", "bottom"): PropDoc("int (`>= 0`)", "Bottom edge inset in pixels.", default_override="`vertical`"),
    ("padding", "left"): PropDoc("int (`>= 0`)", "Left edge inset in pixels.", default_override="`horizontal`"),
    # Effect
    ("effect", "effect"): PropDoc("`PULSE` \\| `BLINK` \\| `FADE_IN` \\| `FADE_OUT`", "Opacity animation curve (`PULSE`/`BLINK` loop indefinitely; `FADE_IN`/`FADE_OUT` complete once)."),
    ("effect", "period"): PropDoc("time (`>= 1ms`)", "Full oscillation cycle duration for `PULSE` and `BLINK`."),
    ("effect", "min_alpha"): PropDoc("float (`0.0..1.0`)", "Minimum opacity endpoint (`<= max_alpha`)."),
    ("effect", "max_alpha"): PropDoc("float (`0.0..1.0`)", "Maximum opacity endpoint (`>= min_alpha`)."),
    ("effect", "duty_cycle"): PropDoc("float (`0.0..1.0`)", "Fraction of `period` spent at `max_alpha` in `BLINK` mode."),
    ("effect", "duration"): PropDoc("time (`>= 1ms`)", "One-shot transition length for `FADE_IN` and `FADE_OUT`."),
    ("effect", "easing"): PropDoc("[`TransitionEasing`](../transitions.md#easing-curves-transitioneasing)", "Easing curve applied to `FADE_IN` and `FADE_OUT`."),
    # Transform
    ("transform", "pivot"): PropDoc("[`Anchor`](../layout.md#anchor--align)", "Origin inside bounds around which scaling and rotation occur.", default_override="`{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }`"),
    ("transform", "offset_x"): PropDoc("[`FloatBinding`](../bindings.md#numeric-bindings-floatbinding)", "Post-transform horizontal translation in pixels.", default_override="`0.0`"),
    ("transform", "offset_y"): PropDoc("[`FloatBinding`](../bindings.md#numeric-bindings-floatbinding)", "Post-transform vertical translation in pixels.", default_override="`0.0`"),
    ("transform", "scale"): PropDoc("[`FloatBinding`](../bindings.md#numeric-bindings-floatbinding)", "Uniform scale factor shorthand (mutually exclusive with `scale_x`/`scale_y`).", default_override="`1.0`"),
    ("transform", "scale_x"): PropDoc("[`FloatBinding`](../bindings.md#numeric-bindings-floatbinding)", "Horizontal scale factor.", default_override="`1.0`"),
    ("transform", "scale_y"): PropDoc("[`FloatBinding`](../bindings.md#numeric-bindings-floatbinding)", "Vertical scale factor.", default_override="`1.0`"),
    ("transform", "angle"): PropDoc("[`FloatBinding`](../bindings.md#numeric-bindings-floatbinding)", "Clockwise rotation angle in degrees around `pivot`.", default_override="`0.0`"),
    ("transform", "filter"): PropDoc("`NEAREST` \\| `BILINEAR`", "Resampling filter when scaling or rotating (`BILINEAR` anti-aliases; `NEAREST` keeps crisp pixels)."),
    # Top-level component (`elements:`)
    ("component", "id"): PropDoc("ID", "Optional `ElementComponent` ID required for power actions, conditions, or C++ calls."),
    ("component", "light"): PropDoc("[`LightOutput`](#direct-addressable-light-output-light)", "Direct `AddressableLightState` output (mutually exclusive with `display`)."),
    ("component", "display"): PropDoc("ID", "Target `display::Display` ID for LCDs or buffered displays (mutually exclusive with `light`)."),
    ("component", "element"): PropDoc("[`Element`](elements/element.md)", "Root element of the display tree."),
    ("component", "enabled"): PropDoc("boolean", "Initial power state on boot (`false` skips drawing until `elements.enable`)."),
    ("component", "enable_transition"): PropDoc("[`TransitionType`](transitions.md#transition-types-transitiontype)", "Transition played from black to the active root on `elements.enable`."),
    ("component", "disable_transition"): PropDoc("[`TransitionType`](transitions.md#transition-types-transitiontype)", "Transition played to black on `elements.disable`.", default_override="inverse of `enable_transition`"),
    ("component", "transition_duration"): PropDoc("time", "Duration of enable/disable power transitions."),
    ("component", "transition_easing"): PropDoc("[`TransitionEasing`](transitions.md#easing-curves-transitioneasing)", "Easing curve for power transitions."),
    ("component", "sdf_fonts"): PropDoc("list[[`SdfFont`](typography_and_icons.md#sdf-fonts-sdf_fonts)]", "Pre-rendered FreeType SDF glyph atlas definitions."),
    ("component", "sdf_icons"): PropDoc("list[[`SdfIcon`](typography_and_icons.md#sdf-icons-sdf_icons)]", "Pre-rendered MDI or `.svg` vector icon definitions."),
    ("component", "color_maps"): PropDoc("list[[`ColorMap`](colors.md#color-maps-color_maps)]", "Reusable numeric/categorical value-to-color lookup tables."),
    # LightOutput (`elements.light:`)
    ("light", "id"): PropDoc("ID", "Target `light::AddressableLightState` ID (must use `gamma_correct: 1.0`, `default_transition_length: 0s`)."),
    ("light", "width"): PropDoc("int (`>= 1`)", "Matrix width in pixels."),
    ("light", "height"): PropDoc("int (`>= 1`)", "Matrix height in pixels."),
    ("light", "update_interval"): PropDoc("time", "Target frame refresh interval."),
    ("light", "pixel_map"): PropDoc("[`PixelMap`](#declarative-pixel-mapping-pixel_map)", "Declarative single- or multi-panel wiring layout compiled into a `PROGMEM` LUT (mutually exclusive with `pixel_mapper`)."),
    ("light", "pixel_mapper"): PropDoc("lambda", "Custom C++ `(int x, int y) -> int` LED index function (mutually exclusive with `pixel_map`)."),
    ("light", "dither"): PropDoc("`NONE` \\| `SPATIAL` \\| `TEMPORAL`", "4×4 Bayer dithering mode (`TEMPORAL` rotates across 4 frames with dark-pixel strobe suppression)."),
    ("light", "color_balance"): PropDoc("list[3 pct/float]", "Per-channel `[R, G, B]` linear gain applied alongside brightness."),
    ("light", "brightness"): PropDoc("[`FloatBinding`](bindings.md#numeric-bindings-floatbinding) / pct", "Perceptual `0.0..1.0` (`0%..100%`) brightness mapped via `gamma`."),
    ("light", "brightness_scale"): PropDoc("[`FloatBinding`](bindings.md#numeric-bindings-floatbinding) / pct", "Dynamic multiplier (`0.0..1.0`) applied on top of `brightness`."),
    ("light", "gamma"): PropDoc("float (`0.5..4.0`)", "Shared Flash `LinearLut` exponent used for anti-aliasing and LED output."),
    # PixelMap
    ("pixel_map", "order"): PropDoc("`ROW_PROGRESSIVE` \\| `ROW_SERPENTINE` \\| `COLUMN_PROGRESSIVE` \\| `COLUMN_SERPENTINE`", "LED scan order within each panel."),
    ("pixel_map", "origin"): PropDoc("`TOP_LEFT` \\| `TOP_RIGHT` \\| `BOTTOM_LEFT` \\| `BOTTOM_RIGHT`", "Corner containing LED `0` of each panel."),
    ("pixel_map", "panels"): PropDoc("list[Panel]", "Tiled sub-panels in strip wiring order.", default_override="single full-grid panel"),
    ("pixel_map_panel", "x"): PropDoc("int (`>= 0`)", "Panel left pixel origin in display coordinates."),
    ("pixel_map_panel", "y"): PropDoc("int (`>= 0`)", "Panel top pixel origin in display coordinates."),
    ("pixel_map_panel", "width"): PropDoc("int (`>= 1`)", "Panel width in pixels."),
    ("pixel_map_panel", "height"): PropDoc("int (`>= 1`)", "Panel height in pixels."),
    ("pixel_map_panel", "order"): PropDoc("Scan order enum", "Overrides top-level `pixel_map.order` for this panel.", default_override="inherited"),
    ("pixel_map_panel", "origin"): PropDoc("Origin enum", "Overrides top-level `pixel_map.origin` for this panel.", default_override="inherited"),
    ("pixel_map_panel", "offset"): PropDoc("int (`>= 0`)", "Starting LED strip index for this panel.", default_override="running pixel sum"),
    # SDF Fonts & Icons
    ("sdf_font", "id"): PropDoc("ID", "Font ID referenced by [`type: text`](elements/text.md)."),
    ("sdf_font", "file"): PropDoc("FontFile", "Local `.ttf`/`.otf` path, URL, or `\"gfonts://<Family>\"`."),
    ("sdf_font", "atlas_size"): PropDoc("int (`8..64`)", "Baked raster size in pixels per glyph (`24` gives crisp edges down to `6px`)."),
    ("sdf_font", "spread"): PropDoc("int (`2..16`)", "Signed distance field padding radius around glyphs."),
    ("sdf_font", "glyphs"): PropDoc("list[str] / str", "Explicit characters to include (**replaces** default ASCII + `°` set when non-empty)."),
    ("sdf_font", "glyphsets"): PropDoc("list[str]", "ESPHome glyphset names (for example `GF_Latin_Core`)."),
    ("sdf_icon", "id"): PropDoc("ID", "Icon ID referenced by [`type: icon`](elements/icon.md)."),
    ("sdf_icon", "source"): PropDoc("string", "Pictogrammers `mdi:<name>` or local `.svg` file path."),
    ("sdf_icon", "atlas_size"): PropDoc("int (`16..64`)", "Baked SDF bitmap size in pixels."),
    ("sdf_icon", "spread"): PropDoc("int (`1..16`)", "Distance field spread radius in pixels."),
    # ColorMap
    ("color_map", "id"): PropDoc("ID", "Lookup table ID referenced by `{ color_map: <id> }`."),
    ("color_map", "mode"): PropDoc("`STEPPED` \\| `INTERPOLATE`", "Lookup mode (inferred from `stops` vs `color_scheme`; omitted for `cases`).", default_override="inferred"),
    ("color_map", "stops"): PropDoc("list[`{ value, color }`]", "Sorted threshold stops for `stepped` lookup."),
    ("color_map", "min"): PropDoc("float", "Lower input value for `interpolate` normalization (`< max`)."),
    ("color_map", "max"): PropDoc("float", "Upper input value for `interpolate` normalization (`> min`)."),
    ("color_map", "color_scheme"): PropDoc("[`ColorScheme`](#color-schemes-colorscheme)", "Palette sampled continuously across `[min, max]` in `interpolate` mode."),
    ("color_map", "cases"): PropDoc("map[string, Color]", "Exact string-to-color mapping for `text_sensor` / `TextElement`."),
    ("color_map", "default"): PropDoc("[`Color`](#color-formats)", "Fallback color when a `cases` value has no matching key.", default_override="`#ffffff`"),
    # Bindings sub-schemas
    ("smoothing", "mode"): PropDoc("`NONE` \\| `EXPONENTIAL` \\| `LINEAR` \\| `SPRING`", "Filter algorithm (`NONE` when `smoothing:` is omitted; `SPRING` when `smoothing:` is present without `mode:`)."),
    ("smoothing", "duration"): PropDoc("time", "Response time constant (`EXPONENTIAL`/`SPRING`) or full-span slew duration (`LINEAR`)."),
    ("smoothing", "snap_on_show"): PropDoc("boolean", "Jump immediately to the first live value on `on_show` instead of ramping from zero/stale state."),
    ("wave", "type"): PropDoc("`SINE` \\| `COSINE` \\| `TRIANGLE` \\| `RAMP` \\| `SQUARE`", "Periodic waveform shape."),
    ("wave", "min"): PropDoc("float", "Lower wave output value."),
    ("wave", "max"): PropDoc("float", "Upper wave output value."),
    ("wave", "period"): PropDoc("time (`>= 1ms`)", "Duration of one complete wave cycle."),
    ("wave", "phase"): PropDoc("float", "Normalized initial phase offset (`0.0..1.0` = one cycle)."),
    ("wave", "duty_cycle"): PropDoc("float (`0.0..1.0`)", "Fraction of period spent at `max` in `SQUARE` wave mode."),
    ("wave", "reset_on_show"): PropDoc("boolean", "Reset wave phase back to `phase` whenever the owning element becomes visible."),
    ("time_float", "id"): PropDoc("ID", "ESPHome `time:` (`RealTimeClock`) ID."),
    ("time_float", "part"): PropDoc("`SECOND` \\| `MINUTE` \\| `HOUR` \\| `HOUR_12` \\| `DAY_OF_MONTH` \\| `DAY_OF_WEEK` \\| `MONTH` \\| `DAY_PROGRESS`", "Calendar or clock component extracted as a `float`."),
    ("time_float", "smooth"): PropDoc("boolean", "Include sub-unit fractional progress (for example fractional seconds or minutes)."),
}


FLAT_FLOAT_BINDING_KEYS = frozenset(
    {"value", "sensor", "number", "time", "wave", "lambda", "curve", "smoothing"}
)
