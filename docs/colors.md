[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Colors, Gradients & Color Maps

> **Concept Guide** — Defines `Color`, `ColorScheme`, `GradientDirection`, `color_maps:`, and `ColorBinding` used across `text`, `icon`, `rectangle`, `bar`, `gauge`, `graph`, and all procedural `*_animation` elements.

_ESPHome Elements_ evaluates all color stops, gradients, and anti-aliased edges in linear light so fades stay smooth and free of dark fringes.

---

## Color Formats

Wherever an attribute expects a `Color`, pass any of:

| Format | Example | Notes |
| :--- | :--- | :--- |
| Hex string | `"#00e5ff"` | 3-, 4-, 6-, or 8-digit hex color (`#RGB`, `#RGBW`, `#RRGGBB`, `#RRGGBBWW`; the 4th channel sets ESPHome `Color`'s white `w` channel, not alpha) |
| ESPHome `color:` ID | `my_accent_color` | Reference to a top-level `color:` block |
| RGB map | `{ r: 0, g: 229, b: 255 }` | Integer component channels (`0..255`, optional `w: 0..255`) |
| HSV map | `{ h: 190, s: 1.0, v: 1.0 }` | Hue (`0..360`), saturation (`0..1`), value (`0..1`) |

> [!TIP]
> On emissive RGB LED matrices, use pure black (`#000000`) or dark tinted backdrops (`#051633`, `#300a0f`) behind white/bright foregrounds so LED bloom never washes out glyphs.

---

## Color Schemes (`ColorScheme`)

Every procedural `*_animation` (`color_scheme:`) and fillable shape/text element (`color:`, `fill:`, `border:`, `background:`) accepts either a solid `Color` or one of the 12 typed generators below. Each swatch shows the exact YAML snippet that renders it horizontally on a `rectangle`:

| Preview | `type` | Fields & Defaults | Exact Preview YAML |
| :---: | :--- | :--- | :--- |
| <img src="images/scheme_static.webp" width="64" alt="static"> | `static` | `color` (Required), `steps` (`1`), `fraction` | `"#00c8ff"` (or `{ type: static, color: "#00c8ff" }`) |
| <img src="images/scheme_gradient.webp" width="64" alt="gradient"> | `gradient` | `from`, `to` (Required), `steps` (`32`), `fraction` | `{ type: gradient, from: "#001030", to: "#00e5ff" }` |
| <img src="images/scheme_sequence.webp" width="64" alt="sequence"> | `sequence` | `schemes` (non-empty list of schemes) | `{ type: sequence, schemes: [{ type: gradient, from: "#001030", to: "#00e5ff" }, { type: gradient, from: "#00e5ff", to: "#ffffff" }] }` |
| <img src="images/scheme_mirror.webp" width="64" alt="mirror"> | `mirror` | `scheme` (Required) | `{ type: mirror, scheme: { type: gradient, from: "#0d47a1", to: "#ff8f00" } }` |
| <img src="images/scheme_inverse.webp" width="64" alt="inverse"> | `inverse` | `scheme` (Required) | `{ type: inverse, scheme: { type: gradient, from: "#001030", to: "#00e5ff" } }` |
| <img src="images/scheme_rainbow.webp" width="64" alt="rainbow"> | `rainbow` | `hue_offset` (`0`), `saturation_scale` (`1.0`), `value_scale` (`1.0`) | `{ type: rainbow }` |
| <img src="images/scheme_monochromatic.webp" width="64" alt="monochromatic"> | `monochromatic` | `color` (Required), `min_brightness` (`0.2`) | `{ type: monochromatic, color: "#00b0ff" }` |
| <img src="images/scheme_analogous.webp" width="64" alt="analogous"> | `analogous` | `color` (Required), `sweep` (`30`, `0..180`) | `{ type: analogous, color: "#ff6d00", sweep: 45 }` |
| <img src="images/scheme_complementary.webp" width="64" alt="complementary"> | `complementary` | `color` (Required), `sweep` (`20`, `0..90`) | `{ type: complementary, color: "#00b0ff" }` |
| <img src="images/scheme_split_complementary.webp" width="64" alt="split complementary"> | `split_complementary` | `color` (Required), `sweep` (`20`, `0..45`) | `{ type: split_complementary, color: "#ff3d00" }` |
| <img src="images/scheme_triadic.webp" width="64" alt="triadic"> | `triadic` | `color` (Required), `sweep` (`20`, `0..45`) | `{ type: triadic, color: "#00e676" }` |
| <img src="images/scheme_square.webp" width="64" alt="square"> | `square` | `color` (Required), `sweep` (`15`, `0..45`) | `{ type: square, color: "#2979ff" }` |

```yaml
# Multi-stop icy gradient reused in color_scheme: or fill:
type: rectangle
fill:
  type: sequence
  schemes:
    - type: gradient
      from: "#001030"
      to: "#00e5ff"
    - type: gradient
      from: "#00e5ff"
      to: "#ffffff"
```

---

## Gradient Directions (`GradientDirection`)

Elements with spatial color fills ([`rectangle`](shapes_and_charts.md#rectangle-element-type-rectangle), [`bar`](shapes_and_charts.md#bar-element-type-bar), [`gauge`](shapes_and_charts.md#gauge-element-type-gauge), [`graph`](shapes_and_charts.md#graph-element-type-graph), [`text`](text_and_icons.md#text-element-type-text), [`icon`](text_and_icons.md#icon-element-type-icon)) pair any `ColorScheme` with a direction axis mapping coordinates to `[0, 1]`:

| Preview | Value | Axis Mapping (`0 -> 1`) | YAML Option |
| :---: | :--- | :--- | :--- |
| <img src="images/rect_horiz.webp" width="64" alt="horizontal"> | `HORIZONTAL` | Left edge (`x`) to right edge (`x2`) | `fill_direction: horizontal` |
| <img src="images/rect_vert.webp" width="64" alt="vertical"> | `VERTICAL` | Top edge (`y`) to bottom edge (`y2`) | `fill_direction: vertical` |
| <img src="images/rect_diag.webp" width="64" alt="diagonal"> | `DIAGONAL` | Top-left corner to bottom-right corner | `fill_direction: diagonal` |
| <img src="images/rect_radial.webp" width="64" alt="radial"> | `RADIAL` | Center (`0`) outward to outer radius (`1`) | `fill_direction: radial` |
| <img src="images/rect_conic.webp" width="64" alt="conic"> | `CONIC` | Clockwise angular sweep around center | `fill_direction: conic` |

---

## Color Maps (`color_maps:`)

Declare reusable value-to-color lookup tables under top-level `elements:` `color_maps:` and bind them anywhere a [`ColorBinding`](#color-binding-colorbinding) is accepted.

| Preview | Mode | Required Keys | Optional Keys | Behavior & Preview Snippet |
| :---: | :--- | :--- | :--- | :--- |
| <img src="images/cmap_stepped.webp" width="64" alt="stepped color map"> | `stepped` | `stops` (`{ value, color }` list) | `mode: stepped` | Picks first ascending stop with `value <= stop.value`, clamping outside range (`25: cyan`, `55: green`, `80: yellow`, `100: red`) |
| <img src="images/cmap_interpolate.webp" width="64" alt="interpolated color map"> | `interpolate` | `color_scheme`, `min`, `max` | `mode: interpolate` | Normalizes `value` into `[min, max]` and samples `color_scheme` (`0..100` blue → amber → red) |
| <img src="images/cmap_cases.webp" width="64" alt="cases color map"> | `cases` | `cases` (`string: color` map) | `default` (`#ffffff`) | Exact string match on `text_sensor` / `TextElement` (`GOOD`, `MOD`, `POOR`), falling back to `default` |

```yaml
elements:
  light: ...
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

Attributes documented as `ColorBinding` (`rectangle.fill`/`border`, `bar.fill`/`background`, `gauge.color`, `graph.color`, `text.color`, `icon.color`) accept any of three forms:

| Form | Syntax Example | Source Behavior |
| :--- | :--- | :--- |
| Solid `Color` | `color: "#00e5ff"` | Static single color |
| `ColorScheme` | `color: { type: rainbow }` | Spatial gradient swept along the element's `*direction` axis |
| `{ color_map, source? }` | `color: { color_map: temp_scale }` | Samples the referenced `color_maps:` LUT from the element's own `sensor`/`number`/`text` or an explicit `source: <sensor_or_number_or_text_id>` |
