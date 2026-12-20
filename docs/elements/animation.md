[← Docs](../README.md) · **Abstract Animation** · Inherits: [`Element`](element.md)

# AnimationElement & Procedural Animations

Abstract base class for time-driven procedural animations and unified reference for all **26 built-in `*_animation` elements** (11 2D shaders, 1 fractal animation, 6 2D SDF effects, 6 simulations, and 2 3D raymarching/polyhedra animations). For custom C++ drawing lambdas, see [`custom`](custom.md).

All `*_animation` elements stay continuously active unless gated by [`when:`](element.md) and never emit `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **Subclasses:** 26 procedural `*_animation` types (below) and [`custom`](custom.md)
<!-- END:GENERATED_INHERITANCE -->

## Base Properties (`AnimationElement`)

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `color_scheme` | [`ColorScheme`](../colors.md#color-schemes-colorscheme) / [`Color`](../colors.md#color-formats) | `#000000` → `#ffffff` | Color palette or solid color sampled by the animation shader/simulation. |
| `speed` | float (`>= 0`) | `1.0` | Time progression multiplier (`0.0` pauses animation cleanly). |
<!-- END:GENERATED_PROPS -->

### Base Property Visuals

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/anim_prop_scheme_default.webp" width="64" alt="default scheme"> | Default `color_scheme` | Uses the built-in black-to-white (`#000000` → `#ffffff`) grayscale gradient when `color_scheme` is omitted. |
| <img src="../images/anim_prop_scheme_custom.webp" width="64" alt="custom scheme"> | Custom `color_scheme` | Replaces palette lookup with a navy-to-cyan linear-light gradient. |
| <img src="../images/anim_prop_speed_slow.webp" width="64" alt="slow speed"> | `speed: 0.35` | Slows animation phase progression for calm ambient motion. |
| <img src="../images/anim_prop_speed_fast.webp" width="64" alt="fast speed"> | `speed: 2.2` | Accelerates animation speed (`2.2×` real time). |

---

## 2D Shader Animations

<!-- BEGIN:GENERATED_ANIMATIONS_TABLE:2d_shaders -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `type:` | Extra Properties & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="../images/anim_caustics.webp" width="64" alt="caustics"> | `caustics_animation` | — | Water caustic light interference |
| <img src="../images/anim_clockwork.webp" width="64" alt="clockwork"> | `clockwork_animation` | `count` (default `3`) | Seeded interlocking clockwork gear trains |
| <img src="../images/anim_interference.webp" width="64" alt="interference"> | `interference_animation` | `count` (default `3`) | Overlapping circular wave emitters |
| <img src="../images/anim_meatballs.webp" width="64" alt="meatballs"> | `meatballs_animation` | `count` (default `3`) | Blobby implicit metaball iso-surfaces |
| <img src="../images/anim_plasma.webp" width="64" alt="plasma"> | `plasma_animation` | — | Classic multi-sine harmonic plasma |
| <img src="../images/anim_ripples.webp" width="64" alt="ripples"> | `ripples_animation` | `count` (default `8`) | Expanding damped drop ripples |
| <img src="../images/anim_spectral.webp" width="64" alt="spectral"> | `spectral_animation` | `length` (float, default `12.0`) | Smooth harmonic equalizer bands |
| <img src="../images/anim_spiral.webp" width="64" alt="spiral"> | `spiral_animation` | — | Rotating Archimedean swirl |
| <img src="../images/anim_tunnel.webp" width="64" alt="tunnel"> | `tunnel_animation` | — | Perspective polar wormhole tunnel |
| <img src="../images/anim_voronoi.webp" width="64" alt="voronoi"> | `voronoi_animation` | `count` (default `5`) | Animated cellular Voronoi tessellation |
| <img src="../images/anim_wave.webp" width="64" alt="wave"> | `wave_animation` | — | Soft undulating color wave background |
<!-- END:GENERATED_ANIMATIONS_TABLE:2d_shaders -->

---

## Fractals (`fractal_animation`)

Animated 2D fractals configured via `formula` (default `julia`) and `coloring` (default `smooth`). All fractal formulas map interiors and outer background valleys to `0.0` so sparse, dark-floor `color_scheme` palettes keep only glowing filaments, braids, and ridges lit on LED matrices.

### Coloring Modes (`coloring:`)

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Mode | Rendering Behavior |
| :---: | :--- | :--- |
| <img src="../images/fractal_prop_smooth.webp" width="64" alt="fractal smooth"> | `SMOOTH` | Continuous smooth escape-time or ridge shading via `fast_log2` (default). |
| <img src="../images/fractal_prop_orbit_trap.webp" width="64" alt="fractal orbit trap"> | `ORBIT_TRAP` | Highlights closest orbit approach to geometric axis/point traps for crisp filigree. |

### All 6 `fractal_animation` Formulas (`formula:`)

<!-- BEGIN:GENERATED_FRACTALS_TABLE -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `formula:` | Description |
| :---: | :--- | :--- |
| <img src="../images/fractal_julia.webp" width="64" alt="julia"> | `julia` | Connected quadratic Julia set with 2×2 supersampling and 180° rotational symmetry (default `formula`). |
| <img src="../images/fractal_mandelbrot.webp" width="64" alt="mandelbrot"> | `mandelbrot` | Seamless zoom across curated Mandelbrot boundary landmarks (Seahorse Valley, upper Douady bud, and West period-2 antenna). |
| <img src="../images/fractal_sierpinski.webp" width="64" alt="sierpinski"> | `sierpinski` | Infinite-zoom Sierpiński triangle gasket rendered with anti-aliased recursive edges. |
| <img src="../images/fractal_tree.webp" width="64" alt="tree"> | `tree` | Swaying recursive binary fractal tree rendered with anti-aliased glowing branches. |
| <img src="../images/fractal_newton.webp" width="64" alt="newton"> | `newton` | Cubic Newton root-finder with three orbiting roots colored across the three thirds of `color_scheme` along glowing braided basin boundaries. |
| <img src="../images/fractal_koch.webp" width="64" alt="koch"> | `koch` | Breathing nested Koch snowflake rendered with counter-rotating anti-aliased fractal rings. |
<!-- END:GENERATED_FRACTALS_TABLE -->

---

## 2D SDF Animations

<!-- BEGIN:GENERATED_ANIMATIONS_TABLE:2d_sdf -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `type:` | Extra Properties & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="../images/anim_kaleidoscope.webp" width="64" alt="kaleidoscope"> | `kaleidoscope_animation` | `count` (default `6`) | Symmetric folded geometric mandala |
| <img src="../images/anim_lavalamp.webp" width="64" alt="lavalamp"> | `lavalamp_animation` | `count` (default `5`) | Smoothly blended rising wax blobs |
| <img src="../images/anim_morph.webp" width="64" alt="morph"> | `morph_animation` | — | Continuous SDF morph across circle, star, and rounded box |
| <img src="../images/anim_shadows.webp" width="64" alt="shadows"> | `shadows_animation` | `count` (default `4`) | Orbiting light casting analytic SDF soft shadows |
| <img src="../images/anim_topo.webp" width="64" alt="topo"> | `topo_animation` | `count` (default `5`) | Topographic elevation contour isolines |
| <img src="../images/anim_truchet.webp" width="64" alt="truchet"> | `truchet_animation` | `count` (default `4`) | Animated quarter-circle Truchet maze tiles |
<!-- END:GENERATED_ANIMATIONS_TABLE:2d_sdf -->

---

## Simulations

<!-- BEGIN:GENERATED_ANIMATIONS_TABLE:simulations -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `type:` | Extra Properties & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="../images/anim_fire.webp" width="64" alt="fire"> | `fire_animation` | `strength` (float, default `0.98`), `cooling` (float, default `0.02`) | Rising turbulent flame simulation |
| <img src="../images/anim_frizzle.webp" width="64" alt="frizzle"> | `frizzle_animation` | `count` (default `6`) | Wandering multi-walker glowing trails |
| <img src="../images/anim_lorenz.webp" width="64" alt="lorenz"> | `lorenz_animation` | `length` (default `300`), `sigma` (float, default `10.0`), `rho` (float, default `28.0`), `beta` (float, default `2.6667`) | 3D chaotic Lorenz attractor trajectory |
| <img src="../images/anim_matrix.webp" width="64" alt="matrix"> | `matrix_animation` | `length` (float, default `10.0`), `density` (float, default `0.5`) | Digital rain falling streaks |
| <img src="../images/anim_splatter.webp" width="64" alt="splatter"> | `splatter_animation` | `count` (default `5`) | Expanding paint drops and rings |
| <img src="../images/anim_stars.webp" width="64" alt="stars"> | `stars_animation` | `density` (float, default `0.05`) | Perspective 3D starfield warp |
<!-- END:GENERATED_ANIMATIONS_TABLE:simulations -->

---

## Parameter Effect Visuals

Representative previews isolating animation-specific parameters (`count`, `cooling`, `density`) around their defaults:

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/anim_meatballs_count_2.webp" width="64" alt="meatballs count 2"> | `meatballs_animation` (`count: 2`) | Fewer, larger coalescing metaball blobs. |
| <img src="../images/anim_meatballs_count_8.webp" width="64" alt="meatballs count 8"> | `meatballs_animation` (`count: 8`) | Dense cluster of finer organic blobs. |
| <img src="../images/anim_fire_cool_low.webp" width="64" alt="fire cooling 0.01"> | `fire_animation` (`cooling: 0.01`) | Tall bright flames reaching higher toward the top edge. |
| <img src="../images/anim_fire_cool_high.webp" width="64" alt="fire cooling 0.08"> | `fire_animation` (`cooling: 0.08`) | Short embers that cool and fade rapidly near the base. |
| <img src="../images/anim_matrix_density_low.webp" width="64" alt="matrix density 0.15"> | `matrix_animation` (`density: 0.15`) | Sparse isolated digital rain columns. |
| <img src="../images/anim_matrix_density_high.webp" width="64" alt="matrix density 0.90"> | `matrix_animation` (`density: 0.90`) | Heavy packed falling code streaks. |
| <img src="../images/anim_kaleidoscope_count_4.webp" width="64" alt="kaleidoscope count 4"> | `kaleidoscope_animation` (`count: 4`) | Broad 4-fold mirror symmetry pattern. |
| <img src="../images/anim_kaleidoscope_count_12.webp" width="64" alt="kaleidoscope count 12"> | `kaleidoscope_animation` (`count: 12`) | Intricate 12-fold angular mandala tiling. |

---

## 3D Raymarching & Polyhedra (`blackhole_animation`, `solid_animation`)

<!-- BEGIN:GENERATED_ANIMATIONS_TABLE:3d -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `type:` | Extra Properties & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="../images/anim_blackhole.webp" width="64" alt="blackhole"> | `blackhole_animation` | — | Raymarched gravitational lensing & accretion disc |
| <img src="../images/solid_prop_solid.webp" width="64" alt="solid"> | `solid_animation` | `shape` (default `icosahedron`), `mode` (default `wire`) | Spinning 3D polyhedral meshes (`wire`, `hidden`, `solid`) |
<!-- END:GENERATED_ANIMATIONS_TABLE:3d -->

### `solid_animation` Rendering Modes (`mode:`)

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Mode | Rendering Behavior |
| :---: | :--- | :--- |
| <img src="../images/solid_prop_wire.webp" width="64" alt="solid wire"> | `WIRE` | Draws all mesh edges transparently without hidden-line culling (default). |
| <img src="../images/solid_prop_hidden.webp" width="64" alt="solid hidden"> | `HIDDEN` | Culls back-facing and occluded edges for crisp wireframe silhouettes. |
| <img src="../images/solid_prop_solid.webp" width="64" alt="solid shaded"> | `SOLID` | Renders anti-aliased lit polygonal faces mapped across `color_scheme`. |

### All 37 `solid_animation` Shapes (`shape:`)

#### Platonic & Star Polyhedra

<!-- BEGIN:GENERATED_SHAPES_TABLE:platonic_star -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `shape:` | Description |
| :---: | :--- | :--- |
| <img src="../images/shape_tetrahedron.webp" width="64" alt="tetrahedron"> | `tetrahedron` | Platonic solid with 4 equilateral triangular faces. |
| <img src="../images/shape_cube.webp" width="64" alt="cube"> | `cube` | Platonic solid with 6 square faces meeting at right angles. |
| <img src="../images/shape_octahedron.webp" width="64" alt="octahedron"> | `octahedron` | Platonic solid with 8 equilateral triangular faces. |
| <img src="../images/shape_icosahedron.webp" width="64" alt="icosahedron"> | `icosahedron` | Platonic solid with 20 equilateral triangular faces (default `shape`). |
| <img src="../images/shape_dodecahedron.webp" width="64" alt="dodecahedron"> | `dodecahedron` | Platonic solid with 12 regular pentagonal faces. |
| <img src="../images/shape_stella_octangula.webp" width="64" alt="stella_octangula"> | `stella_octangula` | Compound of two interlocking tetrahedra forming an 8-pointed 3D star. |
| <img src="../images/shape_star.webp" width="64" alt="star"> | `star` | Faceted 5-pointed 3D star built from 20 triangular faces. |
| <img src="../images/shape_triakis_tetrahedron.webp" width="64" alt="triakis_tetrahedron"> | `triakis_tetrahedron` | Catalan solid with 12 isosceles triangular faces. |
| <img src="../images/shape_small_stellated_dodecahedron.webp" width="64" alt="small_stellated_dodecahedron"> | `small_stellated_dodecahedron` | Kepler–Poinsot star polyhedron with 12 pentagonal star spikes. |
| <img src="../images/shape_great_stellated_dodecahedron.webp" width="64" alt="great_stellated_dodecahedron"> | `great_stellated_dodecahedron` | Kepler–Poinsot star polyhedron with 20 triangular spikes. |
<!-- END:GENERATED_SHAPES_TABLE:platonic_star -->

#### Archimedean Solids

<!-- BEGIN:GENERATED_SHAPES_TABLE:archimedean -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `shape:` | Description |
| :---: | :--- | :--- |
| <img src="../images/shape_truncated_tetrahedron.webp" width="64" alt="truncated_tetrahedron"> | `truncated_tetrahedron` | 4 triangles and 4 hexagons. |
| <img src="../images/shape_cuboctahedron.webp" width="64" alt="cuboctahedron"> | `cuboctahedron` | 8 triangles and 6 squares. |
| <img src="../images/shape_truncated_cube.webp" width="64" alt="truncated_cube"> | `truncated_cube` | 8 triangles and 6 octagons. |
| <img src="../images/shape_truncated_octahedron.webp" width="64" alt="truncated_octahedron"> | `truncated_octahedron` | 6 squares and 8 hexagons. |
| <img src="../images/shape_rhombicuboctahedron.webp" width="64" alt="rhombicuboctahedron"> | `rhombicuboctahedron` | 8 triangles and 18 squares. |
| <img src="../images/shape_truncated_cuboctahedron.webp" width="64" alt="truncated_cuboctahedron"> | `truncated_cuboctahedron` | 12 squares, 8 hexagons, and 6 octagons. |
| <img src="../images/shape_snub_cube.webp" width="64" alt="snub_cube"> | `snub_cube` | Chiral solid with 32 triangles and 6 squares. |
| <img src="../images/shape_icosidodecahedron.webp" width="64" alt="icosidodecahedron"> | `icosidodecahedron` | 20 triangles and 12 pentagons. |
| <img src="../images/shape_truncated_dodecahedron.webp" width="64" alt="truncated_dodecahedron"> | `truncated_dodecahedron` | 20 triangles and 12 decagons. |
| <img src="../images/shape_truncated_icosahedron.webp" width="64" alt="truncated_icosahedron"> | `truncated_icosahedron` | 12 pentagons and 20 hexagons (soccer-ball polyhedron). |
| <img src="../images/shape_rhombicosidodecahedron.webp" width="64" alt="rhombicosidodecahedron"> | `rhombicosidodecahedron` | 20 triangles, 30 squares, and 12 pentagons. |
| <img src="../images/shape_truncated_icosidodecahedron.webp" width="64" alt="truncated_icosidodecahedron"> | `truncated_icosidodecahedron` | 30 squares, 20 hexagons, and 12 decagons. |
| <img src="../images/shape_snub_dodecahedron.webp" width="64" alt="snub_dodecahedron"> | `snub_dodecahedron` | Chiral solid with 80 triangles and 12 pentagons. |
<!-- END:GENERATED_SHAPES_TABLE:archimedean -->

#### Primitives, Prisms & Others

<!-- BEGIN:GENERATED_SHAPES_TABLE:primitives -->
| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | YAML `shape:` | Description |
| :---: | :--- | :--- |
| <img src="../images/shape_pyramid.webp" width="64" alt="pyramid"> | `pyramid` | Square pyramid with 1 square base and 4 triangular sides. |
| <img src="../images/shape_cylinder.webp" width="64" alt="cylinder"> | `cylinder` | 8-sided prism approximation of a cylinder with flat caps. |
| <img src="../images/shape_cone.webp" width="64" alt="cone"> | `cone` | 8-sided faceted cone tapering from an octagonal base to an apex. |
| <img src="../images/shape_torus.webp" width="64" alt="torus"> | `torus` | Low-poly ring with 8 loop segments and 4 tube sides. |
| <img src="../images/shape_diamond.webp" width="64" alt="diamond"> | `diamond` | Brilliant-cut gemstone polyhedron with an octagonal crown and pointed pavilion. |
| <img src="../images/shape_rhombic_dodecahedron.webp" width="64" alt="rhombic_dodecahedron"> | `rhombic_dodecahedron` | Catalan solid with 12 congruent rhombic faces. |
| <img src="../images/shape_triangular_prism.webp" width="64" alt="triangular_prism"> | `triangular_prism` | Prism with 2 triangular bases and 3 square sides. |
| <img src="../images/shape_pentagonal_prism.webp" width="64" alt="pentagonal_prism"> | `pentagonal_prism` | Prism with 2 pentagonal bases and 5 square sides. |
| <img src="../images/shape_square_antiprism.webp" width="64" alt="square_antiprism"> | `square_antiprism` | Antiprism with 2 twisted square bases joined by 8 triangles. |
| <img src="../images/shape_pentagonal_antiprism.webp" width="64" alt="pentagonal_antiprism"> | `pentagonal_antiprism` | Antiprism with 2 twisted pentagonal bases joined by 10 triangles. |
| <img src="../images/shape_triangular_bipyramid.webp" width="64" alt="triangular_bipyramid"> | `triangular_bipyramid` | 6 equilateral triangular faces (two tetrahedra base-to-base). |
| <img src="../images/shape_square_bipyramid.webp" width="64" alt="square_bipyramid"> | `square_bipyramid` | 8 equilateral triangular faces (two square pyramids base-to-base). |
| <img src="../images/shape_pentagonal_bipyramid.webp" width="64" alt="pentagonal_bipyramid"> | `pentagonal_bipyramid` | 10 equilateral triangular faces (two pentagonal pyramids base-to-base). |
| <img src="../images/shape_sphere.webp" width="64" alt="sphere"> | `sphere` | Faceted latitude-longitude sphere with 120 triangular faces. |
<!-- END:GENERATED_SHAPES_TABLE:primitives -->

---

## Examples

### Subtle Animated Backdrop Behind High-Contrast Text

<img src="../images/anim_ex_backdrop.webp" width="64" alt="animation backdrop example">

```yaml
# Slowed dark navy-to-cyan wave_animation layer behind outlined white stroke text for clear LED matrix legibility.
type: overlay
elements:
  - type: wave_animation
    speed: 0.6
    color_scheme:
      type: gradient
      from: "#001030"
      to: "#00e5ff"
  - type: text
    font: stroke
    font_size: 9
    color: "#ffffff"
    outline_color: "#000818"
    outline_width: 1.0
    text: "HELLO"
```

### Spinning Shaded 3D Polyhedron

<img src="../images/anim_ex_solid_3d.webp" width="64" alt="spinning shaded 3d polyhedron example">

```yaml
# Small stellated dodecahedron rendered with solid polygon face shading mapped across a navy-to-cyan gradient.
type: solid_animation
shape: small_stellated_dodecahedron
mode: solid
speed: 0.8
color_scheme:
  type: gradient
  from: "#001030"
  to: "#00e5ff"
```
