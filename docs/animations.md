[← Back to README](../README.md)

# Animations & Custom Drawing

26 procedural shader, SDF, simulation, and 3D animations alongside `custom` / `custom_animation` (`Canvas` lambda drawing).

## Shared Animation Attributes

Every `*_animation` element accepts these base options (plus universal `when`, `on_show`, `on_hide`, `on_complete` from [Bindings](bindings.md)):

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `color_scheme` | ColorScheme / Color | animation default | Color palette or shorthand solid color ([see ColorSchemes](bindings.md#color-schemes--gradient-directions)) |
| `speed` | float (`>= 0`) | `1.0` | Time multiplier (`0.0` pauses frame progression while rendering cleanly) |

---

## 2D Shader Animations

| Preview | Type | Extra Options & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="../assets/previews/caustics.webp" width="64" alt="caustics"> | `caustics_animation` | — | Animated water caustic light interference |
| <img src="../assets/previews/clockwork.webp" width="64" alt="clockwork"> | `clockwork_animation` | `count` (`int >= 1`, default `3`) | Rotating interlocked geometric rings |
| <img src="../assets/previews/interference.webp" width="64" alt="interference"> | `interference_animation` | `count` (`int >= 1`, default `3`) | Overlapping circular wave emitters |
| <img src="../assets/previews/julia.webp" width="64" alt="julia"> | `julia_animation` | — | Smooth orbit-colored Julia set fractal |
| <img src="../assets/previews/meatballs.webp" width="64" alt="meatballs"> | `meatballs_animation` | `count` (`int >= 1`, default `3`) | Blobby implicit metaball iso-surfaces |
| <img src="../assets/previews/plasma.webp" width="64" alt="plasma"> | `plasma_animation` | — | Classic multi-sine harmonic plasma |
| <img src="../assets/previews/ripples.webp" width="64" alt="ripples"> | `ripples_animation` | `count` (`int >= 1`, default `8`) | Expanding damped drop ripples |
| <img src="../assets/previews/spectral.webp" width="64" alt="spectral"> | `spectral_animation` | `length` (`float >= 1.0`, default `12.0`) | Smooth harmonic equalizer bands |
| <img src="../assets/previews/spiral.webp" width="64" alt="spiral"> | `spiral_animation` | — | Rotating Archimedean swirl |
| <img src="../assets/previews/tunnel.webp" width="64" alt="tunnel"> | `tunnel_animation` | — | Perspective polar wormhole tunnel |
| <img src="../assets/previews/voronoi.webp" width="64" alt="voronoi"> | `voronoi_animation` | `count` (`int >= 1`, default `5`) | Animated cellular Voronoi tessellation |
| <img src="../assets/previews/wave.webp" width="64" alt="wave"> | `wave_animation` | — | Soft undulating color wave background |

## 2D SDF Animations

| Preview | Type | Extra Options & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="../assets/previews/kaleidoscope.webp" width="64" alt="kaleidoscope"> | `kaleidoscope_animation` | `count` (`int 3..16`, default `6`) | Symmetric folded geometric mandala |
| <img src="../assets/previews/lavalamp.webp" width="64" alt="lavalamp"> | `lavalamp_animation` | `count` (`int 1..10`, default `5`) | Smooth-minimum (`sdf_smin`) rising wax blobs |
| <img src="../assets/previews/morph.webp" width="64" alt="morph"> | `morph_animation` | — | Continuous SDF morph across circle, star, and rounded box |
| <img src="../assets/previews/shadows.webp" width="64" alt="shadows"> | `shadows_animation` | `count` (`int 1..8`, default `4`) | Dynamic orbit light casting analytic SDF soft shadows |
| <img src="../assets/previews/topo.webp" width="64" alt="topo"> | `topo_animation` | `count` (`int 2..12`, default `5`) | Topographic elevation contour isolines |
| <img src="../assets/previews/truchet.webp" width="64" alt="truchet"> | `truchet_animation` | `count` (`int 1..12`, default `4`) | Animated quarter-circle Truchet maze tiles |

## Simulations

| Preview | Type | Extra Options & Defaults | Description |
| :---: | :--- | :--- | :--- |
| <img src="../assets/previews/fire.webp" width="64" alt="fire"> | `fire_animation` | `strength` (`0.0..5.0`, default `0.98`), `cooling` (`0.0..1.0`, default `0.02`) | Rising turbulent flame simulation |
| <img src="../assets/previews/frizzle.webp" width="64" alt="frizzle"> | `frizzle_animation` | `count` (`int >= 1`, default `6`) | Wandering multi-walker glowing trails |
| <img src="../assets/previews/lorenz.webp" width="64" alt="lorenz"> | `lorenz_animation` | `length` (`10..1000`, default `300`), `sigma` (`>= 0.1`, default `10.0`), `rho` (`28.0`), `beta` (`2.667`) | 3D chaotic Lorenz attractor trajectory |
| <img src="../assets/previews/matrix.webp" width="64" alt="matrix"> | `matrix_animation` | `length` (`>= 1.0`, default `10.0`), `density` (`0.0..1.0`, default `0.5`) | Digital rain falling streaks |
| <img src="../assets/previews/splatter.webp" width="64" alt="splatter"> | `splatter_animation` | `count` (`int >= 1`, default `5`) | Expanding paint drops and rings |
| <img src="../assets/previews/stars.webp" width="64" alt="stars"> | `stars_animation` | `density` (`0.0..1.0`, default `0.05`) | Perspective 3D starfield warp |

## 3D Raymarching & Polyhedra (`blackhole_animation`, `solid_animation`)

| Preview | Type | Options | Description |
| :---: | :--- | :--- | :--- |
| <img src="../assets/previews/blackhole.webp" width="64" alt="blackhole"> | `blackhole_animation` | Base options (`color_scheme`, `speed`) | Raymarched gravitational lensing & accretion disc |
| <img src="../assets/previews/solid_wire.webp" width="64" alt="solid wire"> | `solid_animation` (`mode: wire`) | `shape` (default `icosahedron`), `mode: wire` | All mesh edges visible wireframe |
| <img src="../assets/previews/solid_hidden.webp" width="64" alt="solid hidden"> | `solid_animation` (`mode: hidden`) | `shape`, `mode: hidden` | Back-face & edge-occluded crisp wireframe |
| <img src="../assets/previews/solid_solid.webp" width="64" alt="solid shaded"> | `solid_animation` (`mode: solid`) | `shape`, `mode: solid` | Anti-aliased lit polygonal faces mapped to `color_scheme` |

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

| <img src="../assets/previews/shape_tetrahedron.png" width="56" alt="tetrahedron"><br>`tetrahedron` | <img src="../assets/previews/shape_cube.png" width="56" alt="cube"><br>`cube` | <img src="../assets/previews/shape_octahedron.png" width="56" alt="octahedron"><br>`octahedron` | <img src="../assets/previews/shape_icosahedron.png" width="56" alt="icosahedron"><br>`icosahedron` | <img src="../assets/previews/shape_dodecahedron.png" width="56" alt="dodecahedron"><br>`dodecahedron` |
| :---: | :---: | :---: | :---: | :---: |
| <img src="../assets/previews/shape_stella_octangula.png" width="56" alt="stella_octangula"><br>`stella_octangula` | <img src="../assets/previews/shape_star.png" width="56" alt="star"><br>`star` | <img src="../assets/previews/shape_triakis_tetrahedron.png" width="56" alt="triakis_tetrahedron"><br>`triakis_tetrahedron` | <img src="../assets/previews/shape_small_stellated_dodecahedron.png" width="56" alt="small_stellated_dodecahedron"><br>`small_stellated_dodecahedron` | <img src="../assets/previews/shape_great_stellated_dodecahedron.png" width="56" alt="great_stellated_dodecahedron"><br>`great_stellated_dodecahedron` |

#### Archimedean Solids

| | | | | |
| :---: | :---: | :---: | :---: | :---: |
| <img src="../assets/previews/shape_truncated_tetrahedron.png" width="56" alt="truncated_tetrahedron"><br>`truncated_tetrahedron` | <img src="../assets/previews/shape_cuboctahedron.png" width="56" alt="cuboctahedron"><br>`cuboctahedron` | <img src="../assets/previews/shape_truncated_cube.png" width="56" alt="truncated_cube"><br>`truncated_cube` | <img src="../assets/previews/shape_truncated_octahedron.png" width="56" alt="truncated_octahedron"><br>`truncated_octahedron` | <img src="../assets/previews/shape_rhombicuboctahedron.png" width="56" alt="rhombicuboctahedron"><br>`rhombicuboctahedron` |
| <img src="../assets/previews/shape_truncated_cuboctahedron.png" width="56" alt="truncated_cuboctahedron"><br>`truncated_cuboctahedron` | <img src="../assets/previews/shape_snub_cube.png" width="56" alt="snub_cube"><br>`snub_cube` | <img src="../assets/previews/shape_icosidodecahedron.png" width="56" alt="icosidodecahedron"><br>`icosidodecahedron` | <img src="../assets/previews/shape_truncated_dodecahedron.png" width="56" alt="truncated_dodecahedron"><br>`truncated_dodecahedron` | <img src="../assets/previews/shape_truncated_icosahedron.png" width="56" alt="truncated_icosahedron"><br>`truncated_icosahedron` |
| <img src="../assets/previews/shape_rhombicosidodecahedron.png" width="56" alt="rhombicosidodecahedron"><br>`rhombicosidodecahedron` | <img src="../assets/previews/shape_truncated_icosidodecahedron.png" width="56" alt="truncated_icosidodecahedron"><br>`truncated_icosidodecahedron` | <img src="../assets/previews/shape_snub_dodecahedron.png" width="56" alt="snub_dodecahedron"><br>`snub_dodecahedron` | — | — |

#### Primitives, Prisms & Others

| | | | | |
| :---: | :---: | :---: | :---: | :---: |
| <img src="../assets/previews/shape_pyramid.png" width="56" alt="pyramid"><br>`pyramid` | <img src="../assets/previews/shape_cylinder.png" width="56" alt="cylinder"><br>`cylinder` | <img src="../assets/previews/shape_cone.png" width="56" alt="cone"><br>`cone` | <img src="../assets/previews/shape_torus.png" width="56" alt="torus"><br>`torus` | <img src="../assets/previews/shape_diamond.png" width="56" alt="diamond"><br>`diamond` |
| <img src="../assets/previews/shape_rhombic_dodecahedron.png" width="56" alt="rhombic_dodecahedron"><br>`rhombic_dodecahedron` | <img src="../assets/previews/shape_triangular_prism.png" width="56" alt="triangular_prism"><br>`triangular_prism` | <img src="../assets/previews/shape_pentagonal_prism.png" width="56" alt="pentagonal_prism"><br>`pentagonal_prism` | <img src="../assets/previews/shape_square_antiprism.png" width="56" alt="square_antiprism"><br>`square_antiprism` | <img src="../assets/previews/shape_pentagonal_antiprism.png" width="56" alt="pentagonal_antiprism"><br>`pentagonal_antiprism` |
| <img src="../assets/previews/shape_triangular_bipyramid.png" width="56" alt="triangular_bipyramid"><br>`triangular_bipyramid` | <img src="../assets/previews/shape_square_bipyramid.png" width="56" alt="square_bipyramid"><br>`square_bipyramid` | <img src="../assets/previews/shape_pentagonal_bipyramid.png" width="56" alt="pentagonal_bipyramid"><br>`pentagonal_bipyramid` | <img src="../assets/previews/shape_sphere.png" width="56" alt="sphere"><br>`sphere` | — |

---

## Custom Element (`type: custom` & `type: custom_animation`)

Render custom graphics or interactive widgets using `Canvas` SDF, pixel, and typography APIs inside `bounds`.

| Preview | Variant | Description |
| :---: | :--- | :--- |
| <img src="../assets/previews/custom_default.png" width="64" alt="custom default"> | **Default (no `draw:`)** | Animated multicolor Lissajous curve when `draw` is omitted |
| <img src="../assets/previews/custom_sunny.png" width="64" alt="custom sunny"> | **Weather `sunny` lambda** | Conditional `canvas.fill_circle(...)` centered inside `bounds` |
| <img src="../assets/previews/custom_cloudy.png" width="64" alt="custom cloudy"> | **Weather `cloudy` lambda** | Conditional `canvas.fill_rect(...)` centered inside `bounds` |

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `draw` | lambda | default lissajous | Receives `element`, `canvas` (`elements::Canvas&`), `bounds` (`const elements::Rect<float>&`), and `time` (`float`, pre-scaled seconds since show) |
| `speed` | float (`>= 0`) | `1.0` | Time multiplier passed to `time` (`custom_animation` / `custom`) |

```yaml
type: custom
when: !lambda 'return id(outside_weather).has_state();'
draw: |-
  auto state = id(outside_weather).state;
  float cx = bounds.x + bounds.w * 0.5f;
  float cy = bounds.y + bounds.h * 0.5f;
  if (state == "sunny") {
    canvas.fill_circle({cx, cy}, 8.0f, Color(0xffff00));
  } else {
    canvas.fill_rect({cx - 8.0f, cy - 8.0f, 16.0f, 16.0f}, Color(0x0000ff));
  }
```
