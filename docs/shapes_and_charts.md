[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Shapes, Bars, Gauges & Graphs

> **Element Reference** — All elements below also accept universal attributes (`id`, [`when`](events_and_bindings.md#conditions-when), `on_show`, `on_hide`, `on_complete`).

---

## Rectangle Element (`type: rectangle`)

Draws filled and/or inset-bordered rectangles with optional rounded corners and independent `ColorScheme` / `color_maps:` gradient axes on `fill` and `border`. Always active unless gated by `when:`.

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/rect_solid.webp" width="64" alt="solid rect"> | **Solid fill** | `fill: "#00e5ff"` |
| <img src="images/rect_horiz.webp" width="64" alt="horizontal gradient"> | **Horizontal gradient** | `fill: { type: gradient, from: "#001030", to: "#00e5ff" }`, `fill_direction: horizontal` |
| <img src="images/rect_vert.webp" width="64" alt="vertical gradient"> | **Vertical gradient** | `fill: { type: gradient, from: "#3e1000", to: "#ff8f00" }`, `fill_direction: vertical` |
| <img src="images/rect_diag.webp" width="64" alt="diagonal gradient"> | **Diagonal gradient** | `fill: { type: gradient, from: "#1a0033", to: "#ff00aa" }`, `fill_direction: diagonal` |
| <img src="images/rect_radial.webp" width="64" alt="radial gradient"> | **Radial gradient** | `fill: { type: gradient, from: "#ffe066", to: "#c92a2a" }`, `fill_direction: radial` |
| <img src="images/rect_conic.webp" width="64" alt="conic gradient"> | **Conic gradient** | `fill: { type: rainbow }`, `fill_direction: conic` |
| <img src="images/rect_border.webp" width="64" alt="border only"> | **Border only** | `border: "#00e5ff"`, `border_width: 1` |
| <img src="images/rect_thick_border.webp" width="64" alt="thick border"> | **Thick border** | `border: "#ffb300"`, `border_width: 3` |
| <img src="images/rect_rounded.webp" width="64" alt="rounded fill"> | **Rounded card** | `fill: { type: gradient, from: "#001030", to: "#00e5ff" }`, `fill_direction: diagonal`, `border_radius: 8` |
| <img src="images/rect_fill_border.webp" width="64" alt="fill plus border"> | **Fill + border** | `fill: "#0a1930"`, `border: "#00e5ff"`, `border_width: 2`, `border_radius: 6` |
| <img src="images/rect_conic_border.webp" width="64" alt="conic rainbow border"> | **Rainbow conic border** | `fill_direction: diagonal`, `border: { type: rainbow }`, `border_direction: conic`, `border_width: 2`, `border_radius: 6` |
| <img src="images/rect_circle.webp" width="64" alt="circle rect"> | **Circle / Pill** | `fill_direction: radial`, `border: "#ffffff"`, `border_width: 2`, `border_radius: 16` |

### Example

```yaml
type: rectangle
fill_direction: diagonal
border_direction: conic
border:
  type: rainbow
border_width: 2
border_radius: 6
fill:
  type: gradient
  from: "#001030"
  to: "#00e5ff"
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `fill` | [`ColorBinding`](colors.md#color-binding-colorbinding) | transparent | Interior fill color, `ColorScheme`, or `{ color_map, source? }` |
| `border` | [`ColorBinding`](colors.md#color-binding-colorbinding) | transparent | Inset border color, `ColorScheme`, or `{ color_map, source? }` |
| `fill_direction` | [`GradientDirection`](colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis for `fill` |
| `border_direction` | [`GradientDirection`](colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis for `border` |
| `border_width` | int (`>= 0`) | `1` | Border stroke thickness in pixels (ignored when `border` is unset) |
| `border_radius` | int (`>= 0`) | `0` | Outer corner radius in pixels (clamped to half shorter side) |

Runtime C++ helpers: `set_fill_color(Color)`, `clear_fill()`, `set_border_color(Color)`, `clear_border()`.

---

## Bar Element (`type: bar`)

Renders a continuous progress bar or discrete segmented meter along a horizontal or vertical axis. Values outside `[min, max]` clamp cleanly; `NaN` or unavailable sensors report inactive (`is_active() == false`). Does not emit `on_complete`.

### Gallery

All previews wrap `type: bar` in `padding` (`12px` across the bar's minor axis, `2px` on major ends) and sweep `sensor` across the scale:

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/bar_solid.webp" width="64" alt="solid bar"> | **Solid progress** | `fill: "#00c8ff"`, `background: "#142638"` |
| <img src="images/bar_gradient.webp" width="64" alt="gradient bar"> | **Gradient fill** | `fill: { type: sequence, schemes: [{ type: gradient, from: "#001030", to: "#00e5ff" }, { type: gradient, from: "#00e5ff", to: "#ffffff" }] }`, `background: "#142638"` |
| <img src="images/bar_tip.webp" width="64" alt="leading tip"> | **Leading tip highlight** | `fill: "#00c8ff"`, `background: "#142638"`, `tip_color: "#ffffff"`, `tip_width: 2.0` |
| <img src="images/bar_vertical.webp" width="64" alt="vertical bar"> | **Vertical bar** | `direction: vertical`, `fill_direction: vertical`, `fill: { type: gradient, from: "#3e1000", to: "#ff8f00" }`, `tip_color: "#ffffff"` |
| <img src="images/bar_reversed.webp" width="64" alt="reversed bar"> | **Reversed direction** | `reverse: true`, `fill: { type: gradient, from: "#1a0033", to: "#ff00aa" }`, `tip_color: "#ffffff"` |
| <img src="images/bar_rounded.webp" width="64" alt="rounded pill bar"> | **Rounded pill** | `fill: { type: gradient, from: "#001030", to: "#00e5ff" }`, `background: "#142638"`, `border_radius: 4` |
| <img src="images/bar_seg_danger.webp" width="64" alt="5-segment meter"> | **5-segment meter** | `min: 0`, `max: 5`, `segments: 5`, `gap: 1`, `fill: "#ff9800"`, `background: "#202026"` |
| <img src="images/bar_seg_grad.webp" width="64" alt="8-segment vertical"> | **8-segment vertical** | `direction: vertical`, `fill_direction: vertical`, `min: 0`, `max: 8`, `segments: 8`, `gap: 1`, `fill: { type: rainbow }` |

### Example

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

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `number` / `time` / `wave` / `lambda` | Flat [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) fields | — | Static value, bound `sensor`/`number`, clock `time` part, procedural `wave`, or lambda (`BarElement& element`) |
| `curve` | list of `[x, y]` | identity | Piecewise-linear value remapping |
| `smoothing` | [`Smoothing`](events_and_bindings.md#smoothing-modes-smoothing) | `none` | Temporal smoothing filter (`exponential`, `linear`, `spring`) |
| `min` / `max` | float | `0.0` / `1.0` | Scale endpoints (`max > min`) |
| `direction` | enum | `HORIZONTAL` | `HORIZONTAL` (left-to-right) or `VERTICAL` (bottom-to-top) |
| `reverse` | boolean | `false` | Flip fill direction (`right-to-left` / `top-to-bottom`) |
| `fill` | [`ColorBinding`](colors.md#color-binding-colorbinding) | `#ffffff` | Filled region color, `ColorScheme`, or `{ color_map, source? }` |
| `fill_direction` | [`GradientDirection`](colors.md#gradient-directions-gradientdirection) | matches `direction` | Gradient sweep axis across filled region |
| `background` | [`ColorBinding`](colors.md#color-binding-colorbinding) | transparent | Unfilled track / inactive segment fill |
| `segments` | int (`0..64`) | `0` | Discrete segment count (`0` renders a continuous bar) |
| `gap` | int (`>= 0`) | `1` | Pixel gap between segments when `segments > 0` |
| `tip_color` | [`Color`](colors.md#color-formats) | — | Optional bright leading-edge tip in continuous mode |
| `tip_width` | float (`>= 0`) | `2.0` | Leading tip width in pixels |
| `border_radius` | int (`>= 0`) | `0` | Outer corner radius in pixels |

---

## Gauge Element (`type: gauge`)

Anti-aliased radial arc meter inside its bounding square with configurable angular span, rim ticks, indicator needle, `FloatBinding` smoothing, and dynamic gradients / `color_maps:`. Always active unless gated by `when:` (unavailable `NaN` values omit the active arc and needle while keeping track/ticks visible).

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/gauge_arc.webp" width="64" alt="270 arc gauge"> | **Standard 270° arc** | `color: "#00e5ff"` (`start_angle: 135`, `sweep_angle: 270`, `thickness: 3.0`) |
| <img src="images/gauge_semi.webp" width="64" alt="semi circle gauge"> | **Semi-circle** | `start_angle: 180`, `sweep_angle: 180`, `color: "#69f0ae"` |
| <img src="images/gauge_ring.webp" width="64" alt="360 ring gauge"> | **Full 360° ring** | `start_angle: -90`, `sweep_angle: 360`, `thickness: 4.0`, `color: "#ffa726"` |
| <img src="images/gauge_gradient.webp" width="64" alt="conic gradient gauge"> | **Conic rainbow** | `color: { type: rainbow }`, `color_direction: conic`, `thickness: 4.0` |
| <img src="images/gauge_needle.webp" width="64" alt="needle and ticks gauge"> | **Needle + ticks** | `ticks: 7`, `needle: true`, `needle_color: "#ffffff"`, `color: { type: gradient, from: "#ffe066", to: "#c92a2a" }` |
| <img src="images/gauge_smooth.webp" width="64" alt="smoothed gauge"> | **Spring smoothing** | `color: "#ce93d8"`, `thickness: 3.5`, `smoothing: { mode: spring, duration: 450ms }` |

### Example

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

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `number` / `time` / `wave` / `lambda` | Flat [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) fields | — | Static value, bound `sensor`/`number`, clock `time` part, procedural `wave`, or lambda (`GaugeElement& element`) |
| `curve` | list of `[x, y]` | identity | Piecewise-linear value remapping |
| `smoothing` | [`Smoothing`](events_and_bindings.md#smoothing-modes-smoothing) | `none` | Temporal smoothing filter |
| `min` / `max` | float | `0.0` / `100.0` | Scale endpoints (`max > min`) |
| `start_angle` | float | `135.0` | Arc start angle in degrees clockwise from 3 o'clock |
| `sweep_angle` | float (`1.0..360.0`) | `270.0` | Angular span of full scale |
| `thickness` | float (`> 0`) | `3.0` | Arc stroke thickness in pixels |
| `color` | [`ColorBinding`](colors.md#color-binding-colorbinding) | `#00e5ff` | Active arc color, `ColorScheme`, or `{ color_map, source? }` |
| `color_direction` | [`GradientDirection`](colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis |
| `track_color` | [`Color`](colors.md#color-formats) / `null` | `#1a1d24` | Background track arc (`null` disables track) |
| `cap` | enum | `ROUND` | End-cap geometry (`ROUND` or `BUTT`) |
| `needle` | boolean | `false` | Draw tapered pointer from center to active value angle |
| `needle_color` | [`Color`](colors.md#color-formats) | `#ffffff` | Indicator needle color |
| `ticks` | int (`0..24`) | `0` | Rim tick mark count (`0` or `1` hides ticks; `>= 2` draws ticks) |
| `tick_color` | [`Color`](colors.md#color-formats) | `#666677` | Tick mark color |

---

## Graph Element (`type: graph`)

Maintains a history ring buffer sampled continuously in the background even while hidden or disabled, and plots `LINE`, `AREA`, or `BARS` charts. Always active unless gated by `when:` (renders background/grid while awaiting the first finite sample).

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/graph_line.webp" width="64" alt="line graph"> | **Line sparkline** | `style: line`, `line_width: 1.5`, `color: "#00e5ff"`, `grid_color: "#1e2c40"`, `background: "#060e18"` |
| <img src="images/graph_area.webp" width="64" alt="area graph"> | **Shaded area** | `style: area`, `line_width: 1.25`, `fill_alpha: 0.40`, `color: "#69f0ae"` |
| <img src="images/graph_bars.webp" width="64" alt="bars graph"> | **Column bars** | `style: bars`, `color: "#ffa726"` |
| <img src="images/graph_gradient.webp" width="64" alt="gradient area graph"> | **Vertical gradient area** | `style: area`, `fill_alpha: 0.45`, `color_direction: vertical`, `color: { type: gradient, from: "#ffe066", to: "#c92a2a" }` |
| <img src="images/graph_autorange.webp" width="64" alt="auto range graph"> | **Auto-scaled range** | `style: line`, `color: "#ce93d8"`, `min`/`max` omitted (`min_span: 1.0`) |

### Example

```yaml
type: graph
sensor: outside_temperature
style: area
sample_interval: 10min
duration: 4h
fill_alpha: 0.35
background: "#060e18"
grid_color: "#1e2c40"
color: "#00e5ff"
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `number` / `time` / `wave` / `lambda` | Flat [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) fields | — | Sampled numeric source (`GraphElement& element`) with optional `curve` |
| `sample_interval` | time (`>= 10ms`) | `60s` | Background sampling cadence (active even when screen is hidden or disabled) |
| `max_samples` | int (`2..256`) | `32` | Ring buffer depth in samples (mutually exclusive with `duration`) |
| `duration` | time | — | History window (`duration / sample_interval` clamped `2..256`) |
| `min` / `max` | float | auto | Fixed vertical bounds (specify both together; omit both to auto-scale) |
| `min_span` | float (`> 0`) | `1.0` | Minimum auto-scaled vertical range around buffered min/max |
| `style` | enum | `LINE` | Plot style (`LINE`, `AREA`, or `BARS`) |
| `line_width` | float (`0.1..8.0`) | `1.25` | Stroke thickness in `LINE` / `AREA` modes |
| `fill_alpha` | float (`0.0..1.0`) | `0.35` | Under-curve fill opacity in `AREA` mode |
| `color` | [`ColorBinding`](colors.md#color-binding-colorbinding) | `#00e5ff` | Stroke / bar / fill color, `ColorScheme`, or `{ color_map, source? }` |
| `color_direction` | [`GradientDirection`](colors.md#gradient-directions-gradientdirection) | `VERTICAL` | Gradient sweep axis across graph bounds |
| `background` | [`Color`](colors.md#color-formats) | transparent | Optional chart background fill |
| `grid_color` | [`Color`](colors.md#color-formats) | hidden | Optional faint baseline + midline guide lines |
| `show_current_dot` | boolean | `true` | Highlight newest sample point on `LINE` / `AREA` charts |
