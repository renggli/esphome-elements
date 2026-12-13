[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Procedural Animations

> **Element Reference** — All elements below accept universal attributes (`id`, [`when`](events_and_bindings.md#conditions-when), `on_show`, `on_hide`, `on_complete`), stay continuously active unless gated by `when:`, and never emit `on_complete`.

26 procedural shader, SDF, simulation, and 3D animations (`solid_animation` includes 37 polyhedral and geometric meshes). For programmable lambda drawing, see [`custom`](canvas.md#custom-element-type-custom).

---

## Shared Animation Attributes

Every `*_animation` element accepts these base options:

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `color_scheme` | [`ColorScheme`](colors.md#color-schemes-colorscheme) / [`Color`](colors.md#color-formats) | per animation | Color palette or shorthand solid color |
| `speed` | float (`>= 0`) | `1.0` | Time multiplier (`0.0` pauses frame progression cleanly) |

### Example

```yaml
# Ambient ocean wave background behind text in an overlay
type: wave_animation
color_scheme:
  type: gradient
  from: "#06142e"
  to: "#00e5ff"
```

---

## 2D Shader Animations

### Gallery & Options

| Preview | YAML `type:` | Extra Options & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="images/caustics.webp" width="64" alt="caustics"> | `caustics_animation` | — | Water caustic light interference |
| <img src="images/clockwork.webp" width="64" alt="clockwork"> | `clockwork_animation` | `count` (`int 1..3`, default `3`) | Rotating interlocked geometric rings |
| <img src="images/interference.webp" width="64" alt="interference"> | `interference_animation` | `count` (`int 1..12`, default `3`) | Overlapping circular wave emitters |
| <img src="images/julia.webp" width="64" alt="julia"> | `julia_animation` | — | Smooth orbit-colored Julia set fractal |
| <img src="images/meatballs.webp" width="64" alt="meatballs"> | `meatballs_animation` | `count` (`int 1..32`, default `3`) | Blobby implicit metaball iso-surfaces |
| <img src="images/plasma.webp" width="64" alt="plasma"> | `plasma_animation` | — | Classic multi-sine harmonic plasma |
| <img src="images/ripples.webp" width="64" alt="ripples"> | `ripples_animation` | `count` (`int 1..32`, default `8`) | Expanding damped drop ripples |
| <img src="images/spectral.webp" width="64" alt="spectral"> | `spectral_animation` | `length` (`float >= 1.0`, default `12.0`) | Smooth harmonic equalizer bands |
| <img src="images/spiral.webp" width="64" alt="spiral"> | `spiral_animation` | — | Rotating Archimedean swirl |
| <img src="images/tunnel.webp" width="64" alt="tunnel"> | `tunnel_animation` | — | Perspective polar wormhole tunnel |
| <img src="images/voronoi.webp" width="64" alt="voronoi"> | `voronoi_animation` | `count` (`int 1..32`, default `5`) | Animated cellular Voronoi tessellation |
| <img src="images/wave.webp" width="64" alt="wave"> | `wave_animation` | — | Soft undulating color wave background |

---

## 2D SDF Animations

### Gallery & Options

| Preview | YAML `type:` | Extra Options & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="images/kaleidoscope.webp" width="64" alt="kaleidoscope"> | `kaleidoscope_animation` | `count` (`int 3..16`, default `6`) | Symmetric folded geometric mandala |
| <img src="images/lavalamp.webp" width="64" alt="lavalamp"> | `lavalamp_animation` | `count` (`int 1..10`, default `5`) | Smoothly blended rising wax blobs |
| <img src="images/morph.webp" width="64" alt="morph"> | `morph_animation` | — | Continuous SDF morph across circle, star, and rounded box |
| <img src="images/shadows.webp" width="64" alt="shadows"> | `shadows_animation` | `count` (`int 1..8`, default `4`) | Orbiting light casting analytic SDF soft shadows |
| <img src="images/topo.webp" width="64" alt="topo"> | `topo_animation` | `count` (`int 2..12`, default `5`) | Topographic elevation contour isolines |
| <img src="images/truchet.webp" width="64" alt="truchet"> | `truchet_animation` | `count` (`int 1..12`, default `4`) | Animated quarter-circle Truchet maze tiles |

---

## Simulations

### Gallery & Options

| Preview | YAML `type:` | Extra Options & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="images/fire.webp" width="64" alt="fire"> | `fire_animation` | `strength` (`0.0..5.0`, default `0.98`), `cooling` (`0.0..1.0`, default `0.02`) | Rising turbulent flame simulation |
| <img src="images/frizzle.webp" width="64" alt="frizzle"> | `frizzle_animation` | `count` (`int 1..12`, default `6`) | Wandering multi-walker glowing trails |
| <img src="images/lorenz.webp" width="64" alt="lorenz"> | `lorenz_animation` | `length` (`10..1000`, default `300`), `sigma` (`0.1..50.0`, default `10.0`), `rho` (`0.1..100.0`, default `28.0`), `beta` (`0.1..20.0`, default `2.667`) | 3D chaotic Lorenz attractor trajectory |
| <img src="images/matrix.webp" width="64" alt="matrix"> | `matrix_animation` | `length` (`>= 1.0`, default `10.0`), `density` (`0.0..1.0`, default `0.5`) | Digital rain falling streaks |
| <img src="images/splatter.webp" width="64" alt="splatter"> | `splatter_animation` | `count` (`int 1..8`, default `5`) | Expanding paint drops and rings |
| <img src="images/stars.webp" width="64" alt="stars"> | `stars_animation` | `density` (`0.0..1.0`, default `0.05`) | Perspective 3D starfield warp |

---

## 3D Raymarching & Polyhedra (`blackhole_animation`, `solid_animation`)

### Gallery & Options

| Preview | YAML `type:` | Extra Options & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="images/blackhole.webp" width="64" alt="blackhole"> | `blackhole_animation` | Base options (`color_scheme`, `speed`) | Raymarched gravitational lensing & accretion disc |
| <img src="images/solid_wire.webp" width="64" alt="solid wire"> | `solid_animation` | `shape` (default `icosahedron`), `mode: wire` (default) | Wireframe showing all mesh edges |
| <img src="images/solid_hidden.webp" width="64" alt="solid hidden"> | `solid_animation` | `shape`, `mode: hidden` | Back-face & edge-occluded crisp wireframe |
| <img src="images/solid_solid.webp" width="64" alt="solid shaded"> | `solid_animation` | `shape`, `mode: solid` | Anti-aliased lit polygonal faces mapped to `color_scheme` |

### Example

```yaml
type: solid_animation
shape: small_stellated_dodecahedron # pick any shape below
mode: solid
speed: 0.8
color_scheme:
  type: gradient
  from: "#001030"
  to: "#00e5ff"
```

### All 37 `solid_animation` Shapes (`shape:`)

#### Platonic & Star Polyhedra

| <img src="images/shape_tetrahedron.webp" width="56" alt="tetrahedron"><br>`tetrahedron` | <img src="images/shape_cube.webp" width="56" alt="cube"><br>`cube` | <img src="images/shape_octahedron.webp" width="56" alt="octahedron"><br>`octahedron` | <img src="images/shape_icosahedron.webp" width="56" alt="icosahedron"><br>`icosahedron` | <img src="images/shape_dodecahedron.webp" width="56" alt="dodecahedron"><br>`dodecahedron` |
| :---: | :---: | :---: | :---: | :---: |
| <img src="images/shape_stella_octangula.webp" width="56" alt="stella_octangula"><br>`stella_octangula` | <img src="images/shape_star.webp" width="56" alt="star"><br>`star` | <img src="images/shape_triakis_tetrahedron.webp" width="56" alt="triakis_tetrahedron"><br>`triakis_tetrahedron` | <img src="images/shape_small_stellated_dodecahedron.webp" width="56" alt="small_stellated_dodecahedron"><br>`small_stellated_dodecahedron` | <img src="images/shape_great_stellated_dodecahedron.webp" width="56" alt="great_stellated_dodecahedron"><br>`great_stellated_dodecahedron` |

#### Archimedean Solids

| | | | | |
| :---: | :---: | :---: | :---: | :---: |
| <img src="images/shape_truncated_tetrahedron.webp" width="56" alt="truncated_tetrahedron"><br>`truncated_tetrahedron` | <img src="images/shape_cuboctahedron.webp" width="56" alt="cuboctahedron"><br>`cuboctahedron` | <img src="images/shape_truncated_cube.webp" width="56" alt="truncated_cube"><br>`truncated_cube` | <img src="images/shape_truncated_octahedron.webp" width="56" alt="truncated_octahedron"><br>`truncated_octahedron` | <img src="images/shape_rhombicuboctahedron.webp" width="56" alt="rhombicuboctahedron"><br>`rhombicuboctahedron` |
| <img src="images/shape_truncated_cuboctahedron.webp" width="56" alt="truncated_cuboctahedron"><br>`truncated_cuboctahedron` | <img src="images/shape_snub_cube.webp" width="56" alt="snub_cube"><br>`snub_cube` | <img src="images/shape_icosidodecahedron.webp" width="56" alt="icosidodecahedron"><br>`icosidodecahedron` | <img src="images/shape_truncated_dodecahedron.webp" width="56" alt="truncated_dodecahedron"><br>`truncated_dodecahedron` | <img src="images/shape_truncated_icosahedron.webp" width="56" alt="truncated_icosahedron"><br>`truncated_icosahedron` |
| <img src="images/shape_rhombicosidodecahedron.webp" width="56" alt="rhombicosidodecahedron"><br>`rhombicosidodecahedron` | <img src="images/shape_truncated_icosidodecahedron.webp" width="56" alt="truncated_icosidodecahedron"><br>`truncated_icosidodecahedron` | <img src="images/shape_snub_dodecahedron.webp" width="56" alt="snub_dodecahedron"><br>`snub_dodecahedron` | — | — |

#### Primitives, Prisms & Others

| | | | | |
| :---: | :---: | :---: | :---: | :---: |
| <img src="images/shape_pyramid.webp" width="56" alt="pyramid"><br>`pyramid` | <img src="images/shape_cylinder.webp" width="56" alt="cylinder"><br>`cylinder` | <img src="images/shape_cone.webp" width="56" alt="cone"><br>`cone` | <img src="images/shape_torus.webp" width="56" alt="torus"><br>`torus` | <img src="images/shape_diamond.webp" width="56" alt="diamond"><br>`diamond` |
| <img src="images/shape_rhombic_dodecahedron.webp" width="56" alt="rhombic_dodecahedron"><br>`rhombic_dodecahedron` | <img src="images/shape_triangular_prism.webp" width="56" alt="triangular_prism"><br>`triangular_prism` | <img src="images/shape_pentagonal_prism.webp" width="56" alt="pentagonal_prism"><br>`pentagonal_prism` | <img src="images/shape_square_antiprism.webp" width="56" alt="square_antiprism"><br>`square_antiprism` | <img src="images/shape_pentagonal_antiprism.webp" width="56" alt="pentagonal_antiprism"><br>`pentagonal_antiprism` |
| <img src="images/shape_triangular_bipyramid.webp" width="56" alt="triangular_bipyramid"><br>`triangular_bipyramid` | <img src="images/shape_square_bipyramid.webp" width="56" alt="square_bipyramid"><br>`square_bipyramid` | <img src="images/shape_pentagonal_bipyramid.webp" width="56" alt="pentagonal_bipyramid"><br>`pentagonal_bipyramid` | <img src="images/shape_sphere.webp" width="56" alt="sphere"><br>`sphere` | — |
