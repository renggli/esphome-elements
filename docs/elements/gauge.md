[← Docs](../README.md) · **Shape / Chart** · Inherits: [`Element`](element.md)

# Gauge (`type: gauge`)

Anti-aliased radial arc meter inside its bounding square with configurable angular span, rim ticks, indicator needle, `FloatBinding` smoothing, and dynamic gradients / `color_maps:`.

Always active unless gated by `when:` (unavailable `NaN` values omit the active arc and needle while keeping track and ticks visible). Never emits `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `gauge`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `number` / `time` / `wave` / `lambda` / `curve` / `smoothing` | Flat [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | — | Numeric data source (including `smoothing`); lambda receives ``GaugeElement& element`` |
| `min` | float | `0.0` | Minimum scale endpoint (`max > min`). |
| `max` | float | `100.0` | Maximum scale endpoint (`max > min`). |
| `start_angle` | float | `135.0` | Arc start angle in degrees clockwise from 3 o'clock. |
| `sweep_angle` | float (`1.0..360.0`) | `270.0` | Total angular span from `min` to `max` in degrees. |
| `thickness` | float (`> 0`) | `3.0` | Arc stroke width in pixels. |
| `color` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | `#00e5ff` | Active value arc color, `ColorScheme`, or `{ color_map, source? }`. |
| `color_direction` | [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis across the gauge. |
| `track_color` | [`Color`](../colors.md#color-formats) \| `null` | `#1a1d24` | Full-span background track arc (`null` hides track). |
| `cap` | `ROUND` \| `BUTT` | `ROUND` | End-cap geometry for track and active value arcs. |
| `needle` | boolean | `false` | Draw a tapered pointer needle from dial center to the active value angle. |
| `needle_color` | [`Color`](../colors.md#color-formats) | `#ffffff` | Indicator needle color. |
| `ticks` | int (`0..24`) | `0` | Number of evenly spaced rim tick marks (`< 2` hides ticks). |
| `tick_color` | [`Color`](../colors.md#color-formats) | `#666677` | Rim tick mark color. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/gauge_prop_arc_270.webp" width="64" alt="270 arc"> | `start_angle: 135`, `sweep_angle: 270` | Classic 270° dial opening at the bottom (default). |
| <img src="../images/gauge_prop_arc_180.webp" width="64" alt="180 semi"> | `start_angle: 180`, `sweep_angle: 180` | Top 180° semicircular arch gauge. |
| <img src="../images/gauge_prop_arc_360.webp" width="64" alt="360 ring"> | `start_angle: -90`, `sweep_angle: 360` | Full 360° ring starting at 12 o'clock. |
| <img src="../images/gauge_prop_thick_thin.webp" width="64" alt="thin arc"> | `thickness: 2.0` | Slim ring stroke leaving generous center space for labels. |
| <img src="../images/gauge_prop_thick_wide.webp" width="64" alt="wide arc"> | `thickness: 5.0` | Bold high-visibility ring band. |
| <img src="../images/gauge_prop_cap_round.webp" width="64" alt="round cap"> | `cap: ROUND` | Rounded circular endpoints on track and active fill (default). |
| <img src="../images/gauge_prop_cap_butt.webp" width="64" alt="butt cap"> | `cap: BUTT` | Crisp flat radial cut endpoints. |
| <img src="../images/gauge_prop_track_on.webp" width="64" alt="track on"> | `track_color` set | Renders a muted background arc showing total range (default `#262630`). |
| <img src="../images/gauge_prop_track_off.webp" width="64" alt="track off"> | `track_color: null` | Hides the background track, leaving only the active arc. |
| <img src="../images/gauge_prop_color_conic.webp" width="64" alt="conic gauge"> | `color` + `color_direction: CONIC` | Sweeps a `ColorScheme` or rainbow cleanly around the arc angle. |
| <img src="../images/gauge_prop_needle.webp" width="64" alt="needle gauge"> | `needle: true` | Adds a crisp radial pointer needle at the current value. |
| <img src="../images/gauge_prop_ticks.webp" width="64" alt="ticks gauge"> | `ticks: 9` | Draws evenly spaced rim tick marks around the dial. |

---

## Examples

### Solar Power Dial (`needle` + `ticks` + `spring`)

<img src="../images/gauge_ex_solar.webp" width="64" alt="solar gauge example">

```yaml
# 270-degree conic gradient gauge with rim ticks, white needle, and spring smoothing.
type: gauge
sensor: solar_power_kw
min: 0
max: 10
start_angle: 135
sweep_angle: 270
thickness: 3.5
ticks: 7
needle: true
needle_color: "#ffffff"
smoothing:
  mode: spring
  duration: 450ms
color_direction: conic
color:
  type: gradient
  from: "#ffe066"
  to: "#c92a2a"
```

### 360° Ring + Centered Percentage

<img src="../images/gauge_ex_ring_value.webp" width="64" alt="ring value example">

```yaml
# Full-circle battery ring overlaid with centered percentage text.
type: overlay
elements:
  - type: gauge
    sensor: battery_level
    min: 0
    max: 100
    start_angle: -90
    sweep_angle: 360
    thickness: 3.5
    color: "#69f0ae"
  - type: text
    font: font_roboto_sdf
    font_size: 9
    color: "#ffffff"
    text:
      sensor: battery_level
      format: "%.0f%%"
```
