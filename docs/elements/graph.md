[← Docs](../README.md) · **Shape / Chart** · Inherits: [`Element`](element.md)

# Graph (`type: graph`)

Maintains a history ring buffer sampled continuously in the background even while hidden or disabled, and plots `LINE`, `AREA`, or `BARS` charts.

Always active unless gated by `when:` (renders `background` and `grid_color` while awaiting the first finite sample). Never emits `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `graph`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `number` / `time` / `wave` / `lambda` / `curve` | Flat [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | — | Numeric data source (`smoothing` is not supported); lambda receives ``GraphElement& element`` |
| `sample_interval` | time (`>= 10ms`) | `60s` | Background sampling period (continues sampling while hidden or disabled). |
| `max_samples` | int (`2..256`) | `32` | Ring buffer sample depth (mutually exclusive with `duration`). |
| `duration` | time (`>= 1ms`) | — | Time window mapped to `max_samples = clamp(duration / sample_interval, 2, 256)` (mutually exclusive with `max_samples`). |
| `min` | float | auto | Fixed lower vertical bound (must be paired with `max`; omit both to auto-scale). |
| `max` | float | auto | Fixed upper vertical bound (must be paired with `min`; omit both to auto-scale). |
| `min_span` | float (`> 0`) | `1.0` | Minimum vertical range enforced when auto-scaling flat series. |
| `style` | `LINE` \| `AREA` \| `BARS` | `LINE` | Sparkline rendering style. |
| `line_width` | float (`0.1..8.0`) | `1.25` | Polyline stroke thickness in `LINE` and `AREA` modes. |
| `fill_alpha` | float (`0.0..1.0`) | `0.35` | Shaded area fill opacity underneath the curve in `AREA` mode. |
| `show_current_dot` | boolean | `true` | Highlight the newest buffered sample point in `LINE` and `AREA` modes. |
| `background` | [`Color`](../colors.md#color-formats) | transparent | Optional solid chart background fill. |
| `grid_color` | [`Color`](../colors.md#color-formats) | hidden | Optional baseline and midline reference lines. |
| `color` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | `#00e5ff` | Line, area, or bar color, `ColorScheme`, or `{ color_map, source? }`. |
| `color_direction` | [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) | `VERTICAL` | Gradient sweep axis across graph bounds. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/graph_prop_style_line.webp" width="64" alt="line style"> | `style: LINE` | Crisp anti-aliased polyline curve (default). |
| <img src="../images/graph_prop_style_area.webp" width="64" alt="area style"> | `style: AREA` | Polylined trace paired with a translucent shaded fill underneath. |
| <img src="../images/graph_prop_style_bars.webp" width="64" alt="bars style"> | `style: BARS` | Vertical column bars anchored from the chart baseline. |
| <img src="../images/graph_prop_line_width_thin.webp" width="64" alt="thin line"> | `line_width: 0.8` | Fine stroke suited for dense multi-point series. |
| <img src="../images/graph_prop_line_width_thick.webp" width="64" alt="thick line"> | `line_width: 2.5` | Bold stroke for high contrast on small LED matrices. |
| <img src="../images/graph_prop_fill_alpha_low.webp" width="64" alt="low fill alpha"> | `style: AREA`, `fill_alpha: 0.15` | Subtle translucent area tint beneath the line. |
| <img src="../images/graph_prop_fill_alpha_high.webp" width="64" alt="high fill alpha"> | `style: AREA`, `fill_alpha: 0.65` | Stronger solid-looking area fill beneath the line. |
| <img src="../images/graph_prop_dot_on.webp" width="64" alt="current dot on"> | `show_current_dot: true` | Highlights the newest sample on the right with a dot (default). |
| <img src="../images/graph_prop_dot_off.webp" width="64" alt="current dot off"> | `show_current_dot: false` | Renders a plain line without a terminal dot. |
| <img src="../images/graph_prop_bg_grid.webp" width="64" alt="grid and background"> | `background` + `grid_color` | Adds a backdrop fill plus subtle horizontal baseline/midline guides. |
| <img src="../images/graph_prop_range_fixed.webp" width="64" alt="fixed range"> | Fixed `min: 10`, `max: 26` | Locks Y-axis bounds to a fixed range across time. |
| <img src="../images/graph_prop_range_auto.webp" width="64" alt="auto range"> | `min` / `max` omitted | Auto-scales Y-axis dynamically to fit visible min/max samples. |

---

## Examples

### Gradient Area Temperature Sparkline

<img src="../images/graph_ex_temp_area.webp" width="64" alt="temperature area graph example">

```yaml
# Four-hour rolling temperature history with vertical warm gradient, area shading, backdrop, and gridlines.
type: graph
sensor: outside_temperature
style: area
sample_interval: 10min
duration: 4h
fill_alpha: 0.45
background: "#060e18"
grid_color: "#1e2c40"
color_direction: vertical
color:
  type: gradient
  from: "#ffe066"
  to: "#c92a2a"
```
