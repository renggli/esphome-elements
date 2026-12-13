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

| Preview | YAML `shape:` | Description |
| :---: | :--- | :--- |
| <img src="images/shape_tetrahedron.webp" width="64" alt="tetrahedron"> | `tetrahedron` | Platonic solid with 4 equilateral triangular faces (a triangular pyramid). |
| <img src="images/shape_cube.webp" width="64" alt="cube"> | `cube` | Platonic solid with 6 square faces meeting at right angles. |
| <img src="images/shape_octahedron.webp" width="64" alt="octahedron"> | `octahedron` | Platonic solid with 8 equilateral triangular faces (two square pyramids joined base-to-base). |
| <img src="images/shape_icosahedron.webp" width="64" alt="icosahedron"> | `icosahedron` | Platonic solid with 20 equilateral triangular faces (default `shape`). |
| <img src="images/shape_dodecahedron.webp" width="64" alt="dodecahedron"> | `dodecahedron` | Platonic solid with 12 regular pentagonal faces. |
| <img src="images/shape_stella_octangula.webp" width="64" alt="stella_octangula"> | `stella_octangula` | Compound of two interlocking tetrahedra forming an 8-pointed 3D star (stellated octahedron). |
| <img src="images/shape_star.webp" width="64" alt="star"> | `star` | Faceted 5-pointed 3D star built from 20 triangular faces meeting at front and back peaks. |
| <img src="images/shape_triakis_tetrahedron.webp" width="64" alt="triakis_tetrahedron"> | `triakis_tetrahedron` | Catalan solid with 12 isosceles triangular faces, formed by raising a low pyramid on each face of a tetrahedron. |
| <img src="images/shape_small_stellated_dodecahedron.webp" width="64" alt="small_stellated_dodecahedron"> | `small_stellated_dodecahedron` | Kepler–Poinsot star polyhedron formed by extending the 12 pentagonal faces of a dodecahedron into 12 star spikes. |
| <img src="images/shape_great_stellated_dodecahedron.webp" width="64" alt="great_stellated_dodecahedron"> | `great_stellated_dodecahedron` | Kepler–Poinsot star polyhedron with 20 sharp triangular spikes radiating from an icosahedral core. |

#### Archimedean Solids

| Preview | YAML `shape:` | Description |
| :---: | :--- | :--- |
| <img src="images/shape_truncated_tetrahedron.webp" width="64" alt="truncated_tetrahedron"> | `truncated_tetrahedron` | Archimedean solid with 4 triangles and 4 hexagons, formed by slicing off the 4 corners of a tetrahedron. |
| <img src="images/shape_cuboctahedron.webp" width="64" alt="cuboctahedron"> | `cuboctahedron` | Archimedean solid with 8 triangles and 6 squares, formed by slicing a cube or octahedron down to its edge midpoints. |
| <img src="images/shape_truncated_cube.webp" width="64" alt="truncated_cube"> | `truncated_cube` | Archimedean solid with 8 triangles and 6 octagons, formed by slicing off the 8 corners of a cube. |
| <img src="images/shape_truncated_octahedron.webp" width="64" alt="truncated_octahedron"> | `truncated_octahedron` | Archimedean solid with 6 squares and 8 hexagons, formed by slicing off the 6 corners of an octahedron. |
| <img src="images/shape_rhombicuboctahedron.webp" width="64" alt="rhombicuboctahedron"> | `rhombicuboctahedron` | Archimedean solid with 8 triangles and 18 squares arranged in a rounded polyhedron. |
| <img src="images/shape_truncated_cuboctahedron.webp" width="64" alt="truncated_cuboctahedron"> | `truncated_cuboctahedron` | Archimedean solid with 12 squares, 8 hexagons, and 6 octagons (great rhombicuboctahedron). |
| <img src="images/shape_snub_cube.webp" width="64" alt="snub_cube"> | `snub_cube` | Chiral Archimedean solid with 32 triangles and 6 squares arranged with a slight twist. |
| <img src="images/shape_icosidodecahedron.webp" width="64" alt="icosidodecahedron"> | `icosidodecahedron` | Archimedean solid with 20 triangles and 12 pentagons, formed by slicing a dodecahedron or icosahedron down to its edge midpoints. |
| <img src="images/shape_truncated_dodecahedron.webp" width="64" alt="truncated_dodecahedron"> | `truncated_dodecahedron` | Archimedean solid with 20 triangles and 12 decagons, formed by slicing off the 20 corners of a dodecahedron. |
| <img src="images/shape_truncated_icosahedron.webp" width="64" alt="truncated_icosahedron"> | `truncated_icosahedron` | Archimedean solid with 12 pentagons and 20 hexagons — the classic soccer-ball polyhedron. |
| <img src="images/shape_rhombicosidodecahedron.webp" width="64" alt="rhombicosidodecahedron"> | `rhombicosidodecahedron` | Archimedean solid with 20 triangles, 30 squares, and 12 pentagons forming a nearly spherical 62-face polyhedron. |
| <img src="images/shape_truncated_icosidodecahedron.webp" width="64" alt="truncated_icosidodecahedron"> | `truncated_icosidodecahedron` | Archimedean solid with 30 squares, 20 hexagons, and 12 decagons (great rhombicosidodecahedron). |
| <img src="images/shape_snub_dodecahedron.webp" width="64" alt="snub_dodecahedron"> | `snub_dodecahedron` | Chiral Archimedean solid with 80 triangles and 12 pentagons arranged with a subtle twist. |

#### Primitives, Prisms & Others

| Preview | YAML `shape:` | Description |
| :---: | :--- | :--- |
| <img src="images/shape_pyramid.webp" width="64" alt="pyramid"> | `pyramid` | Square pyramid with 1 square base and 4 triangular side faces meeting at an apex. |
| <img src="images/shape_cylinder.webp" width="64" alt="cylinder"> | `cylinder` | 8-sided prism approximation of a cylinder with 8 rectangular sides and flat caps. |
| <img src="images/shape_cone.webp" width="64" alt="cone"> | `cone` | 8-sided faceted cone tapering from an octagonal base to a single apex. |
| <img src="images/shape_torus.webp" width="64" alt="torus"> | `torus` | Low-poly doughnut-shaped ring with 8 segments around the loop and 4 sides around the tube. |
| <img src="images/shape_diamond.webp" width="64" alt="diamond"> | `diamond` | Brilliant-cut gemstone polyhedron with an octagonal flat crown and a pointed pavilion base. |
| <img src="images/shape_rhombic_dodecahedron.webp" width="64" alt="rhombic_dodecahedron"> | `rhombic_dodecahedron` | Catalan solid with 12 congruent diamond-shaped (rhombic) faces that tiles 3D space without gaps. |
| <img src="images/shape_triangular_prism.webp" width="64" alt="triangular_prism"> | `triangular_prism` | Uniform prism with 2 equilateral triangular bases joined by 3 square side faces. |
| <img src="images/shape_pentagonal_prism.webp" width="64" alt="pentagonal_prism"> | `pentagonal_prism` | Uniform prism with 2 regular pentagonal bases joined by 5 square side faces. |
| <img src="images/shape_square_antiprism.webp" width="64" alt="square_antiprism"> | `square_antiprism` | Uniform antiprism with 2 twisted square bases joined by a band of 8 equilateral triangles. |
| <img src="images/shape_pentagonal_antiprism.webp" width="64" alt="pentagonal_antiprism"> | `pentagonal_antiprism` | Uniform antiprism with 2 twisted pentagonal bases joined by a band of 10 equilateral triangles. |
| <img src="images/shape_triangular_bipyramid.webp" width="64" alt="triangular_bipyramid"> | `triangular_bipyramid` | Johnson solid with 6 equilateral triangular faces formed by two tetrahedra joined base-to-base. |
| <img src="images/shape_square_bipyramid.webp" width="64" alt="square_bipyramid"> | `square_bipyramid` | Bipyramid with 8 equilateral triangular faces formed by two square pyramids joined base-to-base (geometrically equivalent to an octahedron). |
| <img src="images/shape_pentagonal_bipyramid.webp" width="64" alt="pentagonal_bipyramid"> | `pentagonal_bipyramid` | Johnson solid with 10 equilateral triangular faces formed by two pentagonal pyramids joined base-to-base. |
| <img src="images/shape_sphere.webp" width="64" alt="sphere"> | `sphere` | Faceted latitude-longitude globe approximation of a sphere with 120 triangular faces. |
