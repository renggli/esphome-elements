[← Docs](../README.md) · **Widget** · Inherits: [`Element`](element.md)

# Clock (`type: clock`)

Draws an anti-aliased analog clock inside a square centered on `bounds`, with a cached static dial, configurable marker rings, tapered hands with counterweight tails, and an optional sweeping second hand with top-of-minute dwell (`pause:`).

Automatically reports inactive until its `time:` clock synchronizes; continuous animation (never emits `on_complete`).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `clock`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `time` | ID | **Required** | ESPHome `time:` (`RealTimeClock`) ID (clock reports inactive until time synchronizes). |
| `background_color` | [`Color`](../colors.md#color-formats) | transparent | Circular dial interior fill color. |
| `border_color` | [`Color`](../colors.md#color-formats) | hidden | Outer circular bezel stroke color. |
| `border_width` | float (`0.0..1.0`) | `0.04` | Outer bezel thickness as a fraction of dial radius. |
| `center_color` | [`Color`](../colors.md#color-formats) | top visible hand | Center pivot disc color. |
| `center_radius` | float (`0.0..1.0`) | `0.055` | Center pivot disc radius as a fraction of dial radius. |
| `minute_markers` | [`ClockOptions`](#clockoptions-sub-fields) | `visible: false` | 60-tick minute ring configuration. |
| `hour_markers` | [`ClockOptions`](#clockoptions-sub-fields) | `visible: true` | 12-tick hour ring configuration. |
| `quarter_markers` | [`ClockOptions`](#clockoptions-sub-fields) | `visible: true` | 4-tick cardinal (12/3/6/9 o'clock) ring configuration. |
| `second_hand` | [`ClockOptions`](#clockoptions-sub-fields) | `visible: true` | Second hand configuration (includes `tip_radius`, `smooth`, `pause`). |
| `minute_hand` | [`ClockOptions`](#clockoptions-sub-fields) | `visible: true` | Minute hand configuration. |
| `hour_hand` | [`ClockOptions`](#clockoptions-sub-fields) | `visible: true` | Hour hand configuration. |
<!-- END:GENERATED_PROPS -->

### `ClockOptions` Sub-Fields

Every marker ring (`minute_markers`, `hour_markers`, `quarter_markers`) and hand (`second_hand`, `minute_hand`, `hour_hand`) accepts the following options:

<!-- BEGIN:GENERATED_SUBPROPS:clock_options -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `start` | float (`-1.0..1.0`) | per item | Radial start fraction from center (`< 0` adds a counterweight tail past the pivot). |
| `end` | float (`-1.0..1.0`) | per item | Radial tip distance as a fraction of dial radius. |
| `width` | float (`0.0..1.0`) | per item | Base stroke thickness at `start` as a fraction of dial radius. |
| `tip_width` | float (`0.0..1.0`) | `width` | Tapered stroke thickness at `end` (defaults to `width`). |
| `tip_radius` | float (`0.0..1.0`) | `0.105` (`second_hand`) | Circular disc radius at the hand tip (`second_hand` only). |
| `color` | [`Color`](../colors.md#color-formats) | `#ffffff` / `#e51919` | Marker or hand color. |
| `visible` | boolean | per item | Show or hide this marker ring or hand. |
| `smooth` | boolean | per hand | Continuous sub-unit sweep vs discrete integer steps (`second_hand`, `minute_hand`, `hour_hand`). |
| `pause` | time (`0ms..30s`) | `1500ms` (`second_hand`) | Top-of-minute dwell at 12 o'clock (`second_hand` only; completes revolution in `60s - pause`). |
<!-- END:GENERATED_SUBPROPS:clock_options -->

### Property Visuals

Each row below changes **only one property** against the clean neutral baseline (`10:09:35`) so you can see exactly what each setting controls:

#### Dial Backdrop, Border, Pivot & Markers

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/clock_prop_baseline.webp" width="64" alt="baseline clock"> | Neutral baseline | Plain black dial, 4% subtle border, no minute markers, `10:09:35`. |
| <img src="../images/clock_prop_bg.webp" width="64" alt="clock background"> | `background_color: "#0d1b2a"` | Fills the circular clock face behind ticks and hands. |
| <img src="../images/clock_prop_border_thin.webp" width="64" alt="thin border"> | `border_width: 0.04` | Draws a subtle thin outer ring (4% of radius). |
| <img src="../images/clock_prop_border_thick.webp" width="64" alt="thick border"> | `border_width: 0.12` | Draws a thick prominent outer bezel (12% of radius). |
| <img src="../images/clock_prop_center_small.webp" width="64" alt="small center"> | `center_radius: 0.055` | Small pivot cap over the center shaft (default). |
| <img src="../images/clock_prop_center_large.webp" width="64" alt="large center"> | `center_radius: 0.16` | Oversized center cap overlapping the hand bases. |
| <img src="../images/clock_prop_minute_markers.webp" width="64" alt="minute markers"> | `minute_markers: { visible: true }` | Adds 60 fine perimeter tick marks around the dial. |
| <img src="../images/clock_prop_quarter_markers.webp" width="64" alt="quarter markers"> | `quarter_markers` emphasized | Highlights 12, 3, 6, and 9 o'clock markers (`start: 0.62`, `width: 0.10`). |

#### Hand Geometry & Second-Hand Motion

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/clock_prop_start_zero.webp" width="64" alt="start zero"> | `start: 0.0` | Hands begin directly at the center hub with no counterweight tail. |
| <img src="../images/clock_prop_start_tail.webp" width="64" alt="start tail"> | `start: -0.35` | Extends counterweight tails behind the center pivot. |
| <img src="../images/clock_prop_end_short.webp" width="64" alt="end short"> | Short `end` (`0.55` / `0.42`) | Pulls hand tips well inside the tick rings. |
| <img src="../images/clock_prop_end_long.webp" width="64" alt="end long"> | Long `end` (`0.94` / `0.72`) | Reaches hands almost to the outer rim markers. |
| <img src="../images/clock_prop_taper_flat.webp" width="64" alt="flat hand"> | `width == tip_width` | Parallel rectangular hands with blunt ends. |
| <img src="../images/clock_prop_taper_pointed.webp" width="64" alt="pointed hand"> | `width > tip_width` | Strongly tapered hands narrowing toward pointed tips. |
| <img src="../images/clock_prop_tip_radius_off.webp" width="64" alt="no tip disc"> | `second_hand.tip_radius: 0.0` | Plain needle second hand without a tip circle. |
| <img src="../images/clock_prop_tip_radius_on.webp" width="64" alt="with tip disc"> | `second_hand.tip_radius: 0.13` | Adds a circular tip disc at the end of the hand. |
| <img src="../images/clock_prop_smooth_off.webp" width="64" alt="step second hand"> | `second_hand.smooth: false` | Discrete one-second tick steps. |
| <img src="../images/clock_prop_smooth_on.webp" width="64" alt="smooth second hand"> | `second_hand.smooth: true` | Continuous smooth sweep across sub-second frames. |
| <img src="../images/clock_prop_pause_off.webp" width="64" alt="pause 0ms"> | `second_hand.pause: 0ms` | Second hand sweeps continuously across 12 o'clock without stopping. |
| <img src="../images/clock_prop_pause_on.webp" width="64" alt="pause 1500ms"> | `second_hand.pause: 1500ms` | Sweeps slightly faster and dwells at 12 o'clock before the next minute. |

<details>
<summary>Built-In Default Clock Geometry</summary>

```yaml
type: clock
time: current_time
border_width: 0.04
center_radius: 0.055
minute_markers:
  start: 0.88
  end: 0.96
  width: 0.025
  color: "#cccccc"
  visible: false
hour_markers:
  start: 0.72
  end: 0.96
  width: 0.070
  color: "#ffffff"
  visible: true
quarter_markers:
  start: 0.72
  end: 0.96
  width: 0.070
  color: "#ffffff"
  visible: true
second_hand:
  start: -0.30
  end: 0.65
  width: 0.032
  tip_width: 0.028
  tip_radius: 0.105
  color: "#e51919"
  visible: true
  smooth: true
  pause: 1500ms
minute_hand:
  start: -0.24
  end: 0.90
  width: 0.095
  tip_width: 0.062
  color: "#ffffff"
  visible: true
  smooth: false
hour_hand:
  start: -0.22
  end: 0.62
  width: 0.115
  tip_width: 0.085
  color: "#ffffff"
  visible: true
  smooth: true
```

</details>

---

## Examples

### Railway Clock

<img src="../images/clock_ex_railway.webp" width="64" alt="railway clock">

```yaml
# Light dial with bold hour/quarter markers, paddle second hand with red tip disc, and 1500ms top-of-minute pause.
type: clock
time: current_time
background_color: "#eceff1"
border_color: "#37474f"
border_width: 0.06
hour_markers:
  color: "#141c26"
  start: 0.72
  end: 0.94
quarter_markers:
  color: "#141c26"
  start: 0.70
  end: 0.94
  width: 0.080
second_hand:
  color: "#e51919"
  tip_radius: 0.105
  smooth: true
  pause: 1500ms
minute_hand:
  color: "#141c26"
  end: 0.88
hour_hand:
  color: "#141c26"
  end: 0.60
```

### Dark Neon Clock

<img src="../images/clock_ex_neon.webp" width="64" alt="neon clock">

```yaml
# Deep navy dial with cyan bezel, subtle minute ticks, tapered white hands, and a plain sweeping red second needle.
type: clock
time: current_time
background_color: "#0d1b2a"
border_color: "#4fc3f7"
border_width: 0.06
minute_markers:
  visible: true
  color: "#1e3a5f"
second_hand:
  end: 0.85
  tip_radius: 0.0
  pause: 0ms
```

### Minimal Amber Clock

<img src="../images/clock_ex_minimal.webp" width="64" alt="minimal amber clock">

```yaml
# Warm amber-on-espresso face with subtle hour markers, bright quarter ticks, and hidden second hand for ambient display.
type: clock
time: current_time
background_color: "#1a1408"
border_color: "#ffb300"
border_width: 0.05
center_color: "#ffb300"
hour_markers:
  start: 0.80
  end: 0.94
  width: 0.045
  color: "#8c6414"
quarter_markers:
  start: 0.72
  end: 0.94
  width: 0.075
  color: "#ffb300"
second_hand:
  visible: false
minute_hand:
  start: -0.20
  end: 0.86
  width: 0.090
  tip_width: 0.055
  color: "#fff3e0"
hour_hand:
  start: -0.18
  end: 0.58
  width: 0.110
  tip_width: 0.080
  color: "#fff3e0"
```
