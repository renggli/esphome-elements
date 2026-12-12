[← Back to README](../README.md)

# Shapes, Bars, Gauges & Graphs

Structured data visualization and geometric primitives: `rectangle`, continuous or segmented `bar`, radial `gauge`, and PSRAM-buffered sparkline `graph`. All four share `ColorScheme` gradients and `ColorMap` bindings ([see Bindings](bindings.md)).

---

## Rectangle Element (`type: rectangle`)

Draws filled and/or bordered rectangles with optional gradient axes and rounded corners. When both `fill` and `border` gradients are active, each can sweep along an independent `GradientDirection`.

### Previews

| Preview | Style | Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/rect_solid.png" width="64" alt="solid rect"> | **Solid fill** | `fill: "#00a8e8"`, `border_width: 0` |
| <img src="../assets/previews/rect_horiz.png" width="64" alt="horizontal gradient"> | **Horizontal gradient** | `fill_direction: horizontal` |
| <img src="../assets/previews/rect_vert.png" width="64" alt="vertical gradient"> | **Vertical gradient** | `fill_direction: vertical` |
| <img src="../assets/previews/rect_diag.png" width="64" alt="diagonal gradient"> | **Diagonal gradient** | `fill_direction: diagonal` |
| <img src="../assets/previews/rect_radial.png" width="64" alt="radial gradient"> | **Radial gradient** | `fill_direction: radial` |
| <img src="../assets/previews/rect_conic.png" width="64" alt="conic gradient"> | **Conic gradient** | `fill_direction: conic` |
| <img src="../assets/previews/rect_border.png" width="64" alt="border only"> | **Border only** | `border: "#00e5ff"`, `border_width: 1` |
| <img src="../assets/previews/rect_thick_border.png" width="64" alt="thick border"> | **Thick border** | `border_width: 4` |
| <img src="../assets/previews/rect_rounded.png" width="64" alt="rounded border"> | **Rounded outline** | `border_radius: 8` |
| <img src="../assets/previews/rect_fill_border.png" width="64" alt="fill plus border"> | **Fill + border** | Combined fill & inset border |
| <img src="../assets/previews/rect_conic_border.png" width="64" alt="conic rainbow border"> | **Rainbow conic border** | `border: { type: rainbow }`, `border_direction: conic` |
| <img src="../assets/previews/rect_circle.png" width="64" alt="circle rect"> | **Pill / Circle** | `border_radius: 16` |

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `fill` | ColorBinding | transparent | Interior fill color, `ColorScheme`, or `{ color_map, source? }` |
| `border` | ColorBinding | transparent | Inset border color, `ColorScheme`, or `{ color_map, source? }` |
| `fill_direction` | GradientDirection | `HORIZONTAL` | Gradient sweep axis for `fill` |
| `border_direction` | GradientDirection | `HORIZONTAL` | Gradient sweep axis for `border` |
| `border_width` | int (`>= 0`) | `1` | Border stroke thickness in pixels |
| `border_radius` | int (`>= 0`) | `0` | Outer corner radius in pixels (clamped to half shorter side) |

Runtime C++ helpers: `set_fill_color(Color)`, `clear_fill()`, `set_border_color(Color)`, `clear_border()`.

```yaml
type: rectangle
fill_direction: diagonal
border_direction: conic
border:
  type: rainbow
border_width: 2
border_radius: 4
fill:
  type: gradient
  from: "#001030"
  to: "#00e5ff"
```

---

## Bar Element (`type: bar`)

Continuous progress bar or discrete segmented meter along a horizontal or vertical axis. Values outside `[min, max]` clamp cleanly; `NaN` or unavailable sensors mark the bar inactive (`is_active() == false`).

### Previews

| Preview | Variant | Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/bar_solid.png" width="64" alt="solid bar"> | **Solid progress** | Horizontal bar with `background` track |
| <img src="../assets/previews/bar_gradient.png" width="64" alt="gradient bar"> | **Gradient fill** | Multi-stop sequence gradient fill |
| <img src="../assets/previews/bar_tip.png" width="64" alt="leading tip"> | **Leading tip highlight** | `tip_color: "#ffffff"`, `tip_width: 2.0` |
| <img src="../assets/previews/bar_vertical.png" width="64" alt="vertical bar"> | **Vertical bar** | `direction: vertical`, bottom-to-top |
| <img src="../assets/previews/bar_reversed.png" width="64" alt="reversed bar"> | **Reversed direction** | `reverse: true` (fills right-to-left) |
| <img src="../assets/previews/bar_rounded.png" width="64" alt="rounded pill bar"> | **Rounded pill** | `border_radius: 4` |
| <img src="../assets/previews/bar_seg_danger.png" width="64" alt="5-segment meter"> | **Segmented meter** | `segments: 5`, `gap: 1`, `min: 0`, `max: 5` |
| <img src="../assets/previews/bar_seg_grad.png" width="64" alt="8-segment vertical"> | **8-segment gradient** | `direction: vertical`, `segments: 8` |

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `lambda` | FloatBinding | — | Static value, bound `sensor`, or lambda (`BarElement& element`) |
| `curve` | list of `[x, y]` | identity | Piecewise-linear value remapping |
| `smoothing` | Smoothing | `none` | Temporal smoothing filter (`exponential`, `linear`, `spring`) |
| `min` / `max` | float | `0.0` / `1.0` | Scale endpoints (`max > min`) |
| `direction` | enum | `HORIZONTAL` | `HORIZONTAL` (left-to-right) or `VERTICAL` (bottom-to-top) |
| `reverse` | boolean | `false` | Flip fill direction (`right-to-left` / `top-to-bottom`) |
| `fill` | ColorBinding | `#ffffff` | Filled region color, `ColorScheme`, or `{ color_map, source? }` |
| `fill_direction` | GradientDirection | matches `direction` | Gradient sweep axis across filled region |
| `background` | ColorBinding | transparent | Unfilled track / inactive segment fill |
| `segments` | int (`0..64`) | `0` | Discrete meter segment count (`0` draws a continuous bar) |
| `gap` | int (`>= 0`) | `1` | Pixel gap between segments when `segments > 0` |
| `tip_color` | Color | — | Optional bright leading-edge tip in continuous mode |
| `tip_width` | float (`>= 0`) | `2.0` | Leading tip width in pixels |
| `border_radius` | int (`>= 0`) | `0` | Outer corner radius in pixels |

---

## Gauge Element (`type: gauge`)

Anti-aliased radial arc meter inside its bounding square with configurable angular span, ticks, indicator needle, `FloatBinding` smoothing, and dynamic gradients / `color_maps:`. Unavailable (`NaN`) values mark the gauge inactive.

### Previews

| Preview | Variant | Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/gauge_arc.webp" width="64" alt="270 arc gauge"> | **Standard 270° arc** | Default `start_angle: 135`, `sweep_angle: 270` |
| <img src="../assets/previews/gauge_semi.webp" width="64" alt="semi circle gauge"> | **Semi-circle** | `start_angle: 180`, `sweep_angle: 180` |
| <img src="../assets/previews/gauge_ring.webp" width="64" alt="360 ring gauge"> | **Full 360° ring** | `start_angle: -90`, `sweep_angle: 360`, `thickness: 4` |
| <img src="../assets/previews/gauge_gradient.webp" width="64" alt="conic gradient gauge"> | **Conic rainbow** | `color: { type: rainbow }`, `color_direction: conic` |
| <img src="../assets/previews/gauge_needle.webp" width="64" alt="needle and ticks gauge"> | **Needle + ticks** | `ticks: 7`, `needle: true`, `needle_color: "#ffffff"` |
| <img src="../assets/previews/gauge_smooth.webp" width="64" alt="smoothed gauge"> | **Spring smoothing** | Step jumps smoothed with `smoothing: { mode: spring, duration: 450ms }` |

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `lambda` | FloatBinding | — | Static value, bound `sensor`, or lambda (`GaugeElement& element`) |
| `curve` | list of `[x, y]` | identity | Piecewise-linear value remapping |
| `smoothing` | Smoothing | `none` | Temporal smoothing filter |
| `min` / `max` | float | `0.0` / `100.0` | Scale endpoints (`max > min`) |
| `start_angle` | float | `135.0` | Arc start angle in degrees clockwise from 3 o'clock |
| `sweep_angle` | float (`1.0..360.0`) | `270.0` | Angular span of full scale |
| `thickness` | float (`> 0`) | `3.0` | Arc stroke thickness in pixels |
| `color` | ColorBinding | `#00e5ff` | Active arc color, `ColorScheme`, or `{ color_map, source? }` |
| `color_direction` | GradientDirection | `HORIZONTAL` | Gradient sweep axis |
| `track_color` | Color / `null` | `#1a1d24` | Background track arc (`null` disables track) |
| `cap` | enum | `ROUND` | End-cap geometry (`ROUND` or `BUTT`) |
| `needle` | boolean | `false` | Draw tapered pointer from dial center to active value angle |
| `needle_color` | Color | `#ffffff` | Indicator needle color |
| `ticks` | int (`0..24`) | `0` | Rim tick mark count (`0` hides ticks) |
| `tick_color` | Color | `#666677` | Tick mark color |

---

## Graph Element (`type: graph`)

Maintains a PSRAM-aware history ring buffer updated continuously by an `ElementComponent` background sampler — keeping history complete even while the screen is hidden or powered off — and plots `LINE`, `AREA`, or `BARS` charts.

### Previews

| Preview | Variant | Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/graph_line.webp" width="64" alt="line graph"> | **Line sparkline** | `style: LINE`, `line_width: 1.5`, baseline + midline `grid_color` |
| <img src="../assets/previews/graph_area.webp" width="64" alt="area graph"> | **Shaded area** | `style: AREA`, `fill_alpha: 0.40` |
| <img src="../assets/previews/graph_bars.webp" width="64" alt="bars graph"> | **Column bars** | `style: BARS` |
| <img src="../assets/previews/graph_gradient.webp" width="64" alt="gradient area graph"> | **Vertical gradient area** | `color: { type: gradient, ... }`, `color_direction: VERTICAL` |
| <img src="../assets/previews/graph_autorange.webp" width="64" alt="auto range graph"> | **Auto-scaled range** | `min`/`max` omitted, `min_span: 1.0` |

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `value` / `sensor` / `lambda` | FloatBinding | — | Sampled numeric source (`GraphElement& element`) with optional `curve` |
| `sample_interval` | time | `60s` | Background sampling cadence (active even when hidden/disabled) |
| `max_samples` | int (`2..256`) | `32` | Ring buffer depth in samples (mutually exclusive with `duration`) |
| `duration` | time | — | Desired history window (`duration / sample_interval` clamped `2..256`) |
| `min` / `max` | float | auto | Fixed vertical bounds (specify both together; omit both to auto-scale) |
| `min_span` | float (`> 0`) | `1.0` | Minimum auto-scaled vertical range centered around buffered min/max |
| `style` | enum | `LINE` | Plot style (`LINE`, `AREA`, or `BARS`) |
| `line_width` | float (`> 0`) | `1.25` | Stroke thickness in `LINE` / `AREA` modes |
| `fill_alpha` | float (`0.0..1.0`) | `0.35` | Under-curve fill opacity in `AREA` mode |
| `color` | ColorBinding | `#00e5ff` | Stroke / bar / fill color, `ColorScheme`, or `{ color_map, source? }` |
| `color_direction` | GradientDirection | `VERTICAL` | Gradient sweep axis across graph bounds |
| `background` | Color | transparent | Optional chart background fill |
| `grid_color` | Color | hidden | Optional faint baseline + midline guide lines |
| `show_current_dot` | boolean | `true` | Highlight newest sample point on `LINE` / `AREA` charts |

```yaml
type: graph
sensor: outside_temperature
style: area
sample_interval: 10min
duration: 4h
fill_alpha: 0.35
grid_color: "#1e2c40"
color: "#00e5ff"
```
