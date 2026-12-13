[← Docs](README.md) · **Concepts:** [Setup](setup.md) · [Layout](layout.md) · [Events](events.md) · [Bindings](bindings.md) · **Colors** · [Transitions](transitions.md) · [Fonts & Icons](typography_and_icons.md) · [Canvas](canvas.md) · [Architecture](architecture.md)

# Colors, Gradients & Blend Modes

Defines `Color`, `ColorScheme`, `GradientDirection`, `color_maps:`, `ColorBinding`, and `BlendMode` shared across [`text`](elements/text.md), [`icon`](elements/icon.md), [`rectangle`](elements/rectangle.md), [`bar`](elements/bar.md), [`gauge`](elements/gauge.md), [`graph`](elements/graph.md), [`overlay`](elements/overlay.md), and [`animation`](elements/animation.md).

_ESPHome Elements_ evaluates color stops, gradients, anti-aliased edges, and alpha compositing in **linear light** so blends remain smooth and free of dark fringes.

---

## Color Formats

Wherever an attribute expects a `Color`, pass any of:

| Format | Example | Notes |
| :--- | :--- | :--- |
| Hex string | `"#00e5ff"` | 3-, 4-, 6-, or 8-digit hex color (`#RGB`, `#RGBW`, `#RRGGBB`, `#RRGGBBWW`; the 4th channel sets ESPHome `Color`'s white `w` channel, not alpha) |
| ESPHome `color:` ID | `my_accent_color` | Reference to a top-level `color:` block |
| RGB map | `{ r: 0, g: 229, b: 255 }` | Integer channels (`0..255`, optional `w: 0..255`) |
| HSV map | `{ h: 190, s: 1.0, v: 1.0 }` | Hue (`0..360`), saturation (`0..1`), value (`0..1`) |

> [!TIP]
> On emissive RGB LED matrices, use pure black (`#000000`) or very dark tinted backdrops (`#051633`, `#360a0f`) behind white or bright foregrounds so LED bloom never washes out text or icons.

---

## Color Schemes (`ColorScheme`)

Every procedural [`*_animation`](elements/animation.md) (`color_scheme:`) and colorable widget (`color:`, `fill:`, `border:`, `background:`) accepts either a solid `Color` or one of the 12 typed generators below. Each swatch shows the exact YAML snippet rendered horizontally:

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | `type` | Parameters & Preview YAML |
| :---: | :--- | :--- |
| <img src="images/concept_scheme_static.webp" width="64" alt="static"> | `static` | `color` (**Required**), `steps` (`1`), `fraction` (`1.0`)<br>`"#00c8ff"` (or `{ type: static, color: "#00c8ff" }`) |
| <img src="images/concept_scheme_gradient.webp" width="64" alt="gradient"> | `gradient` | `from`, `to` (**Required**), `steps` (`32`), `fraction` (`1.0`)<br>`{ type: gradient, from: "#001030", to: "#00e5ff" }` |
| <img src="images/concept_scheme_sequence.webp" width="64" alt="sequence"> | `sequence` | `schemes` (non-empty list of schemes)<br>`{ type: sequence, schemes: [{ type: gradient, from: "#001030", to: "#00e5ff" },`<br>`  { type: gradient, from: "#00e5ff", to: "#ffffff" }] }` |
| <img src="images/concept_scheme_mirror.webp" width="64" alt="mirror"> | `mirror` | `scheme` (**Required**)<br>`{ type: mirror, scheme: { type: gradient, from: "#0d47a1", to: "#ff8f00" } }` |
| <img src="images/concept_scheme_inverse.webp" width="64" alt="inverse"> | `inverse` | `scheme` (**Required**)<br>`{ type: inverse, scheme: { type: gradient, from: "#001030", to: "#00e5ff" } }` |
| <img src="images/concept_scheme_rainbow.webp" width="64" alt="rainbow"> | `rainbow` | `hue_offset` (`0`), `saturation_scale` (`1.0`), `value_scale` (`1.0`)<br>`{ type: rainbow }` |
| <img src="images/concept_scheme_monochromatic.webp" width="64" alt="monochromatic"> | `monochromatic` | `color` (**Required**), `min_brightness` (`0.2`)<br>`{ type: monochromatic, color: "#00b0ff" }` |
| <img src="images/concept_scheme_analogous.webp" width="64" alt="analogous"> | `analogous` | `color` (**Required**), `sweep` (`30`, `0..180`)<br>`{ type: analogous, color: "#ff6d00", sweep: 45 }` |
| <img src="images/concept_scheme_complementary.webp" width="64" alt="complementary"> | `complementary` | `color` (**Required**), `sweep` (`20`, `0..90`)<br>`{ type: complementary, color: "#00b0ff" }` |
| <img src="images/concept_scheme_split_complementary.webp" width="64" alt="split complementary"> | `split_complementary` | `color` (**Required**), `sweep` (`20`, `0..45`)<br>`{ type: split_complementary, color: "#ff3d00" }` |
| <img src="images/concept_scheme_triadic.webp" width="64" alt="triadic"> | `triadic` | `color` (**Required**), `sweep` (`20`, `0..45`)<br>`{ type: triadic, color: "#00e676" }` |
| <img src="images/concept_scheme_square.webp" width="64" alt="square"> | `square` | `color` (**Required**), `sweep` (`15`, `0..45`)<br>`{ type: square, color: "#2979ff" }` |

---

## Gradient Directions (`GradientDirection`)

Elements with spatial color fills ([`rectangle`](elements/rectangle.md), [`bar`](elements/bar.md), [`gauge`](elements/gauge.md), [`graph`](elements/graph.md), [`text`](elements/text.md), [`icon`](elements/icon.md)) map element coordinates to `[0, 1]` along an axis:

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Value | Axis Mapping (`0 → 1`) | YAML Option |
| :---: | :--- | :--- | :--- |
| <img src="images/concept_dir_horiz.webp" width="64" alt="horizontal"> | `HORIZONTAL` | Left edge (`x`) to right edge (`x2`) | `fill_direction: horizontal` |
| <img src="images/concept_dir_vert.webp" width="64" alt="vertical"> | `VERTICAL` | Top edge (`y`) to bottom edge (`y2`) | `fill_direction: vertical` |
| <img src="images/concept_dir_diag.webp" width="64" alt="diagonal"> | `DIAGONAL` | Top-left corner to bottom-right corner | `fill_direction: diagonal` |
| <img src="images/concept_dir_radial.webp" width="64" alt="radial"> | `RADIAL` | Center (`0`) outward to outer radius (`1`) | `fill_direction: radial` |
| <img src="images/concept_dir_conic.webp" width="64" alt="conic"> | `CONIC` | Clockwise angular sweep around center | `fill_direction: conic` |

---

## Color Maps (`color_maps:`)

Declare reusable value-to-color lookup tables under top-level `elements:` `color_maps:` and bind them anywhere a [`ColorBinding`](#color-binding-colorbinding) is accepted.

<!-- BEGIN:GENERATED_SUBPROPS:color_map -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Lookup table ID referenced by `{ color_map: <id> }`. |
| `mode` | `STEPPED` \| `INTERPOLATE` | inferred | Lookup mode (inferred from `stops` vs `color_scheme`; omitted for `cases`). |
| `stops` | list[`{ value, color }`] | — | Sorted threshold stops for `stepped` lookup. |
| `min` | float | — | Lower input value for `interpolate` normalization (`< max`). |
| `max` | float | — | Upper input value for `interpolate` normalization (`> min`). |
| `color_scheme` | [`ColorScheme`](#color-schemes-colorscheme) | — | Palette sampled continuously across `[min, max]` in `interpolate` mode. |
| `cases` | map[string, Color] | — | Exact string-to-color mapping for `text_sensor` / `TextElement`. |
| `default` | [`Color`](#color-formats) | `#ffffff` | Fallback color when a `cases` value has no matching key. |
<!-- END:GENERATED_SUBPROPS:color_map -->

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Mode | Behavior |
| :---: | :--- | :--- |
| <img src="images/concept_cmap_stepped.webp" width="64" alt="stepped color map"> | `stepped` | Picks the first ascending stop with `value <= stop.value`, clamping outside range |
| <img src="images/concept_cmap_interpolate.webp" width="64" alt="interpolated color map"> | `interpolate` | Normalizes `value` into `[min, max]` and samples `color_scheme` continuously |
| <img src="images/concept_cmap_cases.webp" width="64" alt="cases color map"> | `cases` | Exact string match on `text_sensor` / `TextElement`, falling back to `default` |

```yaml
elements:
  light:
    id: led_light
    width: 32
    height: 32
  color_maps:
    - id: temp_scale
      mode: interpolate
      min: 0
      max: 35
      color_scheme:
        type: sequence
        schemes:
          - type: gradient
            from: "#40c4ff"
            to: "#ffd54f"
          - type: gradient
            from: "#ffd54f"
            to: "#ff5252"
    - id: aq_cases
      cases:
        GOOD: "#69f0ae"
        MOD: "#ffd54f"
        POOR: "#ff5252"
      default: "#ffffff"
  element:
    type: bar
    sensor: outside_temperature
    min: 0
    max: 35
    fill:
      color_map: temp_scale
```

---

## Color Binding (`ColorBinding`)

Attributes typed as `ColorBinding` accept any of three forms:

| Form | Syntax Example | Source Behavior |
| :--- | :--- | :--- |
| Solid `Color` | `color: "#00e5ff"` | Static single color |
| `ColorScheme` | `color: { type: rainbow }` | Spatial gradient swept along the element's `*direction` axis |
| `{ color_map, source? }` | `color: { color_map: temp_scale }` | Samples the referenced `color_maps:` LUT from the element's own `sensor`/`number`/`text` or an explicit `source: <sensor_or_number_or_text_id>` |

---

## Blend Modes (`BlendMode`)

Used by [`overlay`](elements/overlay.md) child layers (`blend_mode:`). Each preview sweeps **Source** `alpha` from `0.0` to `1.0` over `2s` and holds `1s` over **Target**:

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Layer / Mode | Compositing Behavior |
| :---: | :--- | :--- |
| <img src="images/concept_blend_target.webp" width="64" alt="target"> | **Target** (backdrop) | Underlying background layer |
| <img src="images/concept_blend_source.webp" width="64" alt="source"> | **Source** (foreground) | Overlaid foreground layer sweeping `alpha` from `0.0` to `1.0` |
| <img src="images/concept_blend_normal.webp" width="64" alt="normal"> | `NORMAL` | Standard Porter-Duff alpha-over compositing (default) |
| <img src="images/concept_blend_add.webp" width="64" alt="add"> | `ADD` | Additive light glow (`target + source`), clamped at white |
| <img src="images/concept_blend_screen.webp" width="64" alt="screen"> | `SCREEN` | Photographic bright blend (`1 - (1 - a)(1 - b)`), avoiding harsh clipping |
| <img src="images/concept_blend_multiply.webp" width="64" alt="multiply"> | `MULTIPLY` | Darkening tint (`a * b`), preserving black shadows |
| <img src="images/concept_blend_lighten.webp" width="64" alt="lighten"> | `LIGHTEN` | Keeps the brighter RGB channel value per pixel |
| <img src="images/concept_blend_darken.webp" width="64" alt="darken"> | `DARKEN` | Keeps the darker RGB channel value per pixel |
