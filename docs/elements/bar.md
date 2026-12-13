[← Docs](../README.md) · **Shape / Chart** · Inherits: [`Element`](element.md)

# Bar (`type: bar`)

Renders a continuous progress bar or discrete segmented meter along a horizontal or vertical axis. Values outside `[min, max]` clamp cleanly; `NaN` or unavailable sensors automatically mark the bar inactive (`is_active() == false`). Does not emit `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `bar`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `number` / `time` / `wave` / `lambda` / `curve` / `smoothing` | Flat [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | — | Numeric data source (including `smoothing`); lambda receives ``BarElement& element`` |
| `min` | float | `0.0` | Minimum scale endpoint (`max > min`). |
| `max` | float | `1.0` | Maximum scale endpoint (`max > min`). |
| `direction` | `HORIZONTAL` \| `VERTICAL` | `HORIZONTAL` | Primary bar axis (`HORIZONTAL` fills left-to-right; `VERTICAL` fills bottom-to-top). |
| `reverse` | boolean | `false` | Reverse fill origin (`right-to-left` or `top-to-bottom`). |
| `fill` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | `#ffffff` | Filled bar color, `ColorScheme`, or `{ color_map, source? }`. |
| `fill_direction` | [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) | matches `direction` | Gradient sweep axis across the filled region. |
| `background` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | transparent | Unfilled track or inactive segment color. |
| `segments` | int (`0..64`) | `0` | Discrete segment count (`0` renders a continuous bar). |
| `gap` | int (`>= 0`) | `1` | Pixel gap between discrete segments when `segments > 0`. |
| `tip_color` | [`Color`](../colors.md#color-formats) | — | Optional leading-edge highlight color in continuous mode. |
| `tip_width` | float (`>= 0`) | `2.0` | Leading-edge highlight width in pixels. |
| `border_radius` | int (`>= 0`) | `0` | Outer corner radius in pixels. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

All previews inset `bar` inside [`padding`](padding.md) (`12px` across the bar's minor axis, `2px` at major ends) over a slate track:

#### `direction` & `reverse`
| `direction: HORIZONTAL` | `direction: VERTICAL` | `reverse: true` |
| :---: | :---: | :---: |
| <img src="../images/bar_prop_dir_horiz.webp" width="64" alt="horizontal bar"> | <img src="../images/bar_prop_dir_vert.webp" width="64" alt="vertical bar"> | <img src="../images/bar_prop_reverse.webp" width="64" alt="reversed bar"> |

#### `fill`, `background`, `border_radius` & `tip_color`/`tip_width`
| Gradient `fill` | Custom `background` | `border_radius: 4` | `tip_color` + `tip_width` |
| :---: | :---: | :---: | :---: |
| <img src="../images/bar_prop_fill_grad.webp" width="64" alt="gradient bar"> | <img src="../images/bar_prop_background.webp" width="64" alt="bar background"> | <img src="../images/bar_prop_radius.webp" width="64" alt="rounded bar"> | <img src="../images/bar_prop_tip.webp" width="64" alt="leading tip"> |

#### `segments` & `gap`
| `segments: 5` (`gap: 1`) | `gap: 0` | `gap: 3` |
| :---: | :---: | :---: |
| <img src="../images/bar_prop_segments_5.webp" width="64" alt="5 segments"> | <img src="../images/bar_prop_gap_0.webp" width="64" alt="gap 0"> | <img src="../images/bar_prop_gap_3.webp" width="64" alt="gap 3"> |

---

## Examples

| Battery Level (`color_map` + Spring Smoothing) | Vertical Segmented VU / CO2 Meter |
| :---: | :---: |
| <img src="../images/bar_ex_battery.webp" width="64" alt="battery bar example"> | <img src="../images/bar_ex_vu_vertical.webp" width="64" alt="vu vertical example"> |

```yaml
type: padding
vertical: 11
horizontal: 2
element:
  type: bar
  sensor: battery_level
  min: 0
  max: 100
  border_radius: 4
  background: "#142638"
  tip_color: "#ffffff"
  tip_width: 1.5
  smoothing:
    mode: spring
    duration: 350ms
  fill:
    color_map: battery_colors
```

```yaml
type: padding
vertical: 2
horizontal: 10
element:
  type: bar
  sensor: co2_level
  min: 400
  max: 2000
  direction: vertical
  fill_direction: vertical
  segments: 8
  gap: 1
  background: "#202026"
  fill:
    type: rainbow
```
