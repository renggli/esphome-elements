[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Images, Weather & Clocks

> **Element Reference** — All elements below also accept universal attributes (`id`, [`when`](events_and_bindings.md#conditions-when), `on_show`, `on_hide`, `on_complete`).

---

## Image Element (`type: image`)

Draws static or animated ESPHome `image:` assets using pixel-exact integer blits at native scale, linear-light bilinear upscaling (`scale > 1.0`), and cached area-weighted 2D box-filter downscaling (`scale < 1.0`). Reports inactive only when `image` is unset or `when:` evaluates false.

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/image_native.webp" width="64" alt="native"> | **Native 1:1** | `scale: 1.0`, default centered `anchor` (`{ fraction: { x: 0.5, y: 0.5 } }`), `align: CENTER` |
| <img src="images/image_top_left.webp" width="64" alt="top left"> | **Top-left aligned** | `anchor: { fraction: { x: 0, y: 0 }, offset: { x: 1, y: 1 } }`, `align: TOP_LEFT` |
| <img src="images/image_bottom_right.webp" width="64" alt="bottom right"> | **Bottom-right aligned** | `anchor: { fraction: { x: 1, y: 1 }, offset: { x: -1, y: -1 } }`, `align: BOTTOM_RIGHT` |
| <img src="images/image_scale_up.webp" width="64" alt="scale 1.5x"> | **Bilinear upscale** | `scale: 1.5` (16×16 → 24×24) |
| <img src="images/image_scale_down.webp" width="64" alt="scale 0.5x"> | **Box-filtered downscale** | `scale: 0.5` (32×32 → 16×16 cached downsample) |

### Example

```yaml
image:
  - file: "assets/badge.png"
    id: badge_img
    type: RGBA

elements:
  light: ...
  element:
    type: image
    image: badge_img
    scale: 0.5
    anchor: { fraction: { x: 0.5, y: 0.5 } }
    align: CENTER
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `image` | ID | — | ESPHome `image:` component ID |
| `scale` | float (`> 0`) | `1.0` | Uniform scale factor (`> 1` bilinear upscale, `< 1` cached box-filter downscale) |
| `anchor` | [`Anchor`](positioning_and_transitions.md#positioning-anchor--align) | `{0.5, 0.5}` | Reference point inside container bounds |
| `align` | [`Align`](positioning_and_transitions.md#positioning-anchor--align) | `CENTER` | Image point placed on `anchor` |

---

## Weather Element (`type: weather`)

Procedural animated weather scenes covering all 15 official [Home Assistant weather conditions](https://contributors.home-assistant.io/core/entities/weather/#conditions), with dedicated day and night palettes. Automatically reports inactive when `condition` is unset or `NONE`; continuous animation (never emits `on_complete`).

### Gallery

Each condition renders identically when passed literally as `condition: <name>` (set `night: true` or a [`Condition`](events_and_bindings.md#conditions-when) for the night column; `clear-night` always uses night visuals):

| Condition (`condition:`) | Day (`night: false`) | Night (`night: true`) | Scene Description |
| :--- | :---: | :---: | :--- |
| `sunny` / `clear-night` | <img src="images/weather_day_sunny.webp" width="64" alt="sunny day"> | <img src="images/weather_night_clear-night.webp" width="64" alt="clear night"> | Radiating sun vs twinkling crescent moon and stars |
| `partlycloudy` | <img src="images/weather_day_partlycloudy.webp" width="64" alt="partlycloudy day"> | <img src="images/weather_night_partlycloudy.webp" width="64" alt="partlycloudy night"> | Drifting cloud partially covering sun or moon |
| `cloudy` | <img src="images/weather_day_cloudy.webp" width="64" alt="cloudy day"> | <img src="images/weather_night_cloudy.webp" width="64" alt="cloudy night"> | Layered drifting cloud banks |
| `fog` | <img src="images/weather_day_fog.webp" width="64" alt="fog day"> | <img src="images/weather_night_fog.webp" width="64" alt="fog night"> | Soft oscillating horizontal mist bands |
| `rainy` | <img src="images/weather_day_rainy.webp" width="64" alt="rainy day"> | <img src="images/weather_night_rainy.webp" width="64" alt="rainy night"> | Falling rain streaks beneath cloud |
| `pouring` | <img src="images/weather_day_pouring.webp" width="64" alt="pouring day"> | <img src="images/weather_night_pouring.webp" width="64" alt="pouring night"> | Dense heavy downpour |
| `hail` | <img src="images/weather_day_hail.webp" width="64" alt="hail day"> | <img src="images/weather_night_hail.webp" width="64" alt="hail night"> | Falling ice pellets beneath storm cloud |
| `snowy` | <img src="images/weather_day_snowy.webp" width="64" alt="snowy day"> | <img src="images/weather_night_snowy.webp" width="64" alt="snowy night"> | Soft swaying snowflakes |
| `snowy-rainy` | <img src="images/weather_day_snowy-rainy.webp" width="64" alt="snowy-rainy day"> | <img src="images/weather_night_snowy-rainy.webp" width="64" alt="snowy-rainy night"> | Interleaved rain streaks and snowflakes |
| `lightning` | <img src="images/weather_day_lightning.webp" width="64" alt="lightning day"> | <img src="images/weather_night_lightning.webp" width="64" alt="lightning night"> | Flashing lightning bolt beneath dark cloud |
| `lightning-rainy` | <img src="images/weather_day_lightning-rainy.webp" width="64" alt="lightning-rainy day"> | <img src="images/weather_night_lightning-rainy.webp" width="64" alt="lightning-rainy night"> | Flashing storm bolt paired with falling rain |
| `windy` | <img src="images/weather_day_windy.webp" width="64" alt="windy day"> | <img src="images/weather_night_windy.webp" width="64" alt="windy night"> | Curled animated wind streams |
| `windy-variant` | <img src="images/weather_day_windy-variant.webp" width="64" alt="windy-variant day"> | <img src="images/weather_night_windy-variant.webp" width="64" alt="windy-variant night"> | Cloud combined with swirling gusts |
| `exceptional` | <img src="images/weather_day_exceptional.webp" width="64" alt="exceptional day"> | <img src="images/weather_night_exceptional.webp" width="64" alt="exceptional night"> | Pulsing severe-weather alert emblem |

### Example

```yaml
type: weather
condition:
  text_sensor: ha_weather_condition
  fallback: cloudy
night:
  binary_sensor: is_night_mode
speed: 1.0
```

### Forecast Day/Night Schedule

For current or hourly forecast slots, `night:` also accepts a Home Assistant `sun.sun` schedule (`next_rising` / `next_setting` ISO-8601 text sensors) with a forward `offset:` up to `24h` and optional `fallback:` condition:

```yaml
type: weather
condition:
  text_sensor: weather_condition_3h
night:
  time: current_time
  next_rising: sun_next_rising
  next_setting: sun_next_setting
  offset: 3h
  fallback:
    sensor: sun_elevation
    below: 0.0
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `condition` | [`TextBinding`](events_and_bindings.md#string-bindings-textbinding) | `NONE` | Condition string (`-` or `_`, case-insensitive) or dynamic `TextBinding`; unknown/empty marks element inactive |
| `night` | boolean / [`Condition`](events_and_bindings.md#conditions-when) / sun schedule | `false` | Static boolean, live condition (`binary_sensor`, `sensor` threshold, etc.), or `{time, next_rising, next_setting, offset, fallback}` sun schedule |
| `speed` | float (`>= 0`) | `1.0` | Motion speed multiplier (`0.0` pauses animation) |

---

## Clock Element (`type: clock`)

Draws an anti-aliased analog clock with cached static dial, tapered hands, counterweight tails, tick markers, and smooth sweeping second hand with top-of-minute pause (`pause: 1500ms`). Automatically reports inactive until `time:` synchronizes; continuous animation.

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/clock_default.webp" width="64" alt="default clock"> | **Default dark** | `time: current_time` (dark backdrop, white markers/hands, red second-hand disc) |
| <img src="images/clock_dial_border.webp" width="64" alt="dial and border"> | **Dial & bezel** | `background_color: "#0d1b2a"`, `border_color: "#4fc3f7"`, `border_width: 0.06` |
| <img src="images/clock_minute_ticks.webp" width="64" alt="minute ticks"> | **Minute ticks** | `minute_markers: { visible: true, color: "#1565c0" }`, `hour_markers: { color: "#1565c0" }` |
| <img src="images/clock_light.webp" width="64" alt="light dial"> | **Light dial** | `background_color: "#eceff1"`, `border_color: "#37474f"`, dark hands, `second_hand: { color: "#e51919", pause: 1500ms }` |
| <img src="images/clock_minimal.webp" width="64" alt="minimal clock"> | **Minimal amber** | `background_color: "#1a1408"`, `border_color: "#ffb300"`, `second_hand: { visible: false }`, `center_color: "#ffb300"` |

### Example

```yaml
type: clock
time: current_time
background_color: "#0d1b2a"
border_color: "#4fc3f7"
border_width: 0.06
minute_markers:
  visible: true
  color: "#1e3a5f"
second_hand:
  color: "#e51919"
  smooth: true
  pause: 1500ms
```

### Attributes

#### `clock` Element

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `time` | ID | **Required** | ESPHome `time:` component ID |
| `background_color` | [`Color`](colors.md#color-formats) | transparent | Circular dial fill color |
| `border_color` | [`Color`](colors.md#color-formats) | hidden | Outer ring bezel color |
| `border_width` | float (`0.0..1.0`) | `0.04` | Outer bezel thickness as fraction of dial radius |
| `center_color` | [`Color`](colors.md#color-formats) | top visible hand | Center pivot disc color |
| `center_radius` | float (`0.0..1.0`) | `0.055` | Center pivot disc radius fraction |
| `minute_markers` | `AnalogClockOptions` | hidden | Minute tick configuration |
| `hour_markers` | `AnalogClockOptions` | visible | Hour tick configuration |
| `quarter_markers` | `AnalogClockOptions` | visible | 12/3/6/9 o'clock tick configuration |
| `second_hand` | `AnalogClockOptions` | visible | Second sweep hand (`pause: 1500ms` default) |
| `minute_hand` | `AnalogClockOptions` | visible | Minute hand |
| `hour_hand` | `AnalogClockOptions` | visible | Hour hand |

#### `AnalogClockOptions` Sub-Fields

| Attribute | Type | Default Range | Description |
| :--- | :--- | :--- | :--- |
| `start` | float (`-1.0..1.0`) | per item | Radial start (`< 0` forms counterweight tail past dial center) |
| `end` | float (`-1.0..1.0`) | per item | Radial tip distance |
| `width` | float (`0.0..1.0`) | per item | Full width at `start` as dial radius fraction |
| `tip_width` | float (`0.0..1.0`) | `width` | Tapered width at `end` |
| `tip_radius` | float (`0.0..1.0`) | `0.105` (second hand) | Circular tip disc radius (`second_hand` tip dot) |
| `color` | [`Color`](colors.md#color-formats) | `#ffffff` / `#e51919` | Marker or hand color |
| `visible` | boolean | per item | Toggle visibility |
| `smooth` | boolean | per hand | Continuous motion vs discrete steps |
| `pause` | time (`0..30000ms`) | `1500ms` | Top-of-minute dwell (`second_hand` only; completes sweep in `60s - pause`) |

<details>
<summary>Full Default Analog Clock Reference</summary>

```yaml
type: clock
time: current_time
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
