[← Back to README](../README.md)

# Images, Weather & Clocks

Built-in rich widgets for raster images (`image`), animated Home Assistant weather glyphs (`weather`), and anti-aliased analog clocks (`clock`).

## Image Element (`type: image`)

Draws static or animated ESPHome `image:` assets with pixel-exact integer blits at native scale, linear-light bilinear upscaling (`scale > 1.0`), and area-weighted 2D box-filter downscaling (`scale < 1.0` cached automatically).

### Previews

| Preview | Variant | Key Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/image_native.png" width="64" alt="native"> | **Native 1:1** | Centered (`scale: 1.0`, `anchor: CENTER`) |
| <img src="../assets/previews/image_top_left.png" width="64" alt="top left"> | **Top-left aligned** | `anchor: { fraction: {x: 0, y: 0}, offset: {x: 1, y: 1} }`, `align: TOP_LEFT` |
| <img src="../assets/previews/image_bottom_right.png" width="64" alt="bottom right"> | **Bottom-right aligned** | `anchor: { fraction: {x: 1, y: 1}, offset: {x: -1, y: -1} }`, `align: BOTTOM_RIGHT` |
| <img src="../assets/previews/image_scale_up.png" width="64" alt="scale 1.5x"> | **Bilinear upscale** | `scale: 1.5` (16×16 → 24×24) |
| <img src="../assets/previews/image_scale_down.png" width="64" alt="scale 0.5x"> | **Box-filtered downscale** | `scale: 0.5` (32×32 → 16×16) |

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `image` | ID | — | ESPHome `image:` component ID |
| `scale` | float (`> 0`) | `1.0` | Uniform scale factor (`> 1` bilinear, `< 1` cached box filter) |
| `anchor` | Anchor | `{0.5, 0.5}` | Reference point inside container bounds |
| `align` | enum | `CENTER` | `TOP`, `CENTER_VERTICAL`, `BOTTOM`, `LEFT`, `CENTER_HORIZONTAL`, `RIGHT`, `TOP_LEFT`, `TOP_CENTER`, `TOP_RIGHT`, `CENTER_LEFT`, `CENTER`, `CENTER_RIGHT`, `BOTTOM_LEFT`, `BOTTOM_CENTER`, `BOTTOM_RIGHT`, `HORIZONTAL_ALIGNMENT`, `VERTICAL_ALIGNMENT` |

---

## Weather Element (`type: weather`)

Procedural animated weather scenes covering all 15 official [Home Assistant weather conditions](https://contributors.home-assistant.io/core/entities/weather/#conditions), with dedicated day and night variants. Automatically reports inactive when `condition` is unset or `NONE`.

### Day & Night Previews

| Condition | Day | Night | Description |
| :--- | :---: | :---: | :--- |
| `sunny` / `clear-night` | <img src="../assets/previews/weather_day_sunny.webp" width="64" alt="sunny day"> | <img src="../assets/previews/weather_night_clear-night.webp" width="64" alt="clear night"> | Radiating sun vs twinkling moon/stars (`clear-night` always renders night) |
| `partlycloudy` | <img src="../assets/previews/weather_day_partlycloudy.webp" width="64" alt="partlycloudy day"> | <img src="../assets/previews/weather_night_partlycloudy.webp" width="64" alt="partlycloudy night"> | Drifting cloud over sun or moon |
| `cloudy` | <img src="../assets/previews/weather_day_cloudy.webp" width="64" alt="cloudy day"> | <img src="../assets/previews/weather_night_cloudy.webp" width="64" alt="cloudy night"> | Layered cloud banks |
| `fog` | <img src="../assets/previews/weather_day_fog.webp" width="64" alt="fog day"> | <img src="../assets/previews/weather_night_fog.webp" width="64" alt="fog night"> | Soft horizontal mist ribbons |
| `rainy` | <img src="../assets/previews/weather_day_rainy.webp" width="64" alt="rainy day"> | <img src="../assets/previews/weather_night_rainy.webp" width="64" alt="rainy night"> | Gentle falling rain streaks |
| `pouring` | <img src="../assets/previews/weather_day_pouring.webp" width="64" alt="pouring day"> | <img src="../assets/previews/weather_night_pouring.webp" width="64" alt="pouring night"> | Dense fast heavy downpour |
| `hail` | <img src="../assets/previews/weather_day_hail.webp" width="64" alt="hail day"> | <img src="../assets/previews/weather_night_hail.webp" width="64" alt="hail night"> | Falling ice pellets |
| `snowy` | <img src="../assets/previews/weather_day_snowy.webp" width="64" alt="snowy day"> | <img src="../assets/previews/weather_night_snowy.webp" width="64" alt="snowy night"> | Drifting soft snowflakes |
| `snowy-rainy` | <img src="../assets/previews/weather_day_snowy-rainy.webp" width="64" alt="snowy-rainy day"> | <img src="../assets/previews/weather_night_snowy-rainy.webp" width="64" alt="snowy-rainy night"> | Alternating rain streaks and snowflakes |
| `lightning` | <img src="../assets/previews/weather_day_lightning.webp" width="64" alt="lightning day"> | <img src="../assets/previews/weather_night_lightning.webp" width="64" alt="lightning night"> | Flashing storm bolt beneath dark cloud |
| `lightning-rainy` | <img src="../assets/previews/weather_day_lightning-rainy.webp" width="64" alt="lightning-rainy day"> | <img src="../assets/previews/weather_night_lightning-rainy.webp" width="64" alt="lightning-rainy night"> | Storm bolt paired with falling rain |
| `windy` | <img src="../assets/previews/weather_day_windy.webp" width="64" alt="windy day"> | <img src="../assets/previews/weather_night_windy.webp" width="64" alt="windy night"> | Sweeping curled wind streams |
| `windy-variant` | <img src="../assets/previews/weather_day_windy-variant.webp" width="64" alt="windy-variant day"> | <img src="../assets/previews/weather_night_windy-variant.webp" width="64" alt="windy-variant night"> | Cloud plus swirling wind gusts |
| `exceptional` | <img src="../assets/previews/weather_day_exceptional.webp" width="64" alt="exceptional day"> | <img src="../assets/previews/weather_night_exceptional.webp" width="64" alt="exceptional night"> | Pulsing severe-weather alert badge |

### Attributes & Binding

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `condition` | enum | `NONE` | Home Assistant condition string (`-` or `_`, case-insensitive); omit to stay inactive until updated at runtime |
| `night` | boolean | `false` | Enables night palette/celestial scene |
| `speed` | float (`>= 0`) | `1.0` | Motion speed multiplier (`0.0` pauses animation) |

```yaml
text_sensor:
  - platform: homeassistant
    entity_id: weather.home
    on_value:
      - lambda: id(weather_now).set_condition(x);

elements:
  ...
  element:
    type: weather
    id: weather_now
```

---

## Clock Element (`type: clock`)

Anti-aliased analog clock with cached static dial, tapered hands, counterweight tails, configurable markers, and smooth Swiss railway sweep (`pause: 1500ms`). Automatically reports inactive until `time` syncs.

### Previews

| Preview | Style | Configuration Highlights |
| :---: | :--- | :--- |
| <img src="../assets/previews/clock_default.png" width="64" alt="default clock"> | **Default** | Dark background, hour/quarter markers, Swiss red second disc |
| <img src="../assets/previews/clock_dial_border.png" width="64" alt="dial and border"> | **Dial & bezel** | Custom `background_color`, `border_color`, `border_width` |
| <img src="../assets/previews/clock_minute_ticks.png" width="64" alt="minute ticks"> | **Minute ticks** | `minute_markers: { visible: true }` |
| <img src="../assets/previews/clock_light.png" width="64" alt="light dial"> | **Light dial** | High-contrast white dial with dark hands |
| <img src="../assets/previews/clock_minimal.png" width="64" alt="minimal clock"> | **Minimal** | Markers & second hand hidden (`visible: false`) |

### `clock` Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `time` | ID | **Required** | ESPHome `time:` component ID |
| `background_color` | Color | transparent | Circular dial fill color |
| `border_color` | Color | hidden | Outer ring bezel color |
| `border_width` | float (`0.0..1.0`) | `0.04` | Outer bezel width as fraction of dial radius |
| `center_color` | Color | top visible hand | Center pivot disc color |
| `center_radius` | float (`0.0..1.0`) | `0.055` | Center pivot disc radius fraction |
| `minute_markers` | AnalogClockOptions | hidden | Minute tick styling |
| `hour_markers` | AnalogClockOptions | visible | Hour tick styling |
| `quarter_markers` | AnalogClockOptions | visible | 12/3/6/9 o'clock tick styling |
| `second_hand` | AnalogClockOptions | visible | Sweep hand (`pause: 1500ms` default) |
| `minute_hand` | AnalogClockOptions | visible | Minute hand |
| `hour_hand` | AnalogClockOptions | visible | Hour hand |

### `AnalogClockOptions` Fields

| Attribute | Type | Default Range | Description |
| :--- | :--- | :--- | :--- |
| `start` | float (`-1.0..1.0`) | hand-specific | Radial start (`< 0` forms counterweight tail past center) |
| `end` | float (`-1.0..1.0`) | hand-specific | Radial tip distance |
| `width` | float (`0.0..1.0`) | hand-specific | Full width at `start` as radius fraction |
| `tip_width` | float (`0.0..1.0`) | `width` | Tapered width at `end` |
| `tip_radius` | float (`0.0..1.0`) | `0.105` (second hand) | Circular tip disc radius (`second_hand` railway dot) |
| `color` | Color | `#ffffff` / `#e51919` | Marker or hand color |
| `visible` | boolean | per item | Toggle visibility |
| `smooth` | boolean | per hand | Continuous sub-second/sub-minute motion vs discrete ticks |
| `pause` | time (`0..30000ms`) | `1500ms` | Top-of-minute dwell duration (`second_hand` only; completes sweep in `60s - pause`) |

<details>
<summary>Default Analog Clock YAML Configuration</summary>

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
