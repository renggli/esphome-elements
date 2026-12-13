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

#### `start_angle` & `sweep_angle`
| `start_angle: 135`, `sweep_angle: 270` (default) | `start_angle: 180`, `sweep_angle: 180` | `start_angle: -90`, `sweep_angle: 360` |
| :---: | :---: | :---: |
| <img src="../images/gauge_prop_arc_270.webp" width="64" alt="270 arc"> | <img src="../images/gauge_prop_arc_180.webp" width="64" alt="180 semi"> | <img src="../images/gauge_prop_arc_360.webp" width="64" alt="360 ring"> |

#### `thickness`, `cap` & `track_color`
| `thickness: 2.0` | `thickness: 5.0` | `cap: ROUND` | `cap: BUTT` | `track_color` set | `track_color: null` |
| :---: | :---: | :---: | :---: | :---: | :---: |
| <img src="../images/gauge_prop_thick_thin.webp" width="64" alt="thin arc"> | <img src="../images/gauge_prop_thick_wide.webp" width="64" alt="wide arc"> | <img src="../images/gauge_prop_cap_round.webp" width="64" alt="round cap"> | <img src="../images/gauge_prop_cap_butt.webp" width="64" alt="butt cap"> | <img src="../images/gauge_prop_track_on.webp" width="64" alt="track on"> | <img src="../images/gauge_prop_track_off.webp" width="64" alt="track off"> |

#### `color`/`color_direction`, `needle` & `ticks`
| Conic Rainbow `color` | `needle: true` | `ticks: 9` |
| :---: | :---: | :---: |
| <img src="../images/gauge_prop_color_conic.webp" width="64" alt="conic gauge"> | <img src="../images/gauge_prop_needle.webp" width="64" alt="needle gauge"> | <img src="../images/gauge_prop_ticks.webp" width="64" alt="ticks gauge"> |

---

## Examples

| Solar Power Dial (`needle` + `ticks` + `spring`) | 360° Ring + Centered Percentage |
| :---: | :---: |
| <img src="../images/gauge_ex_solar.webp" width="64" alt="solar gauge example"> | <img src="../images/gauge_ex_ring_value.webp" width="64" alt="ring value example"> |

```yaml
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

```yaml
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
