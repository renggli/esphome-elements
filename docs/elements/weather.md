[← Docs](../README.md) · **Widget** · Inherits: [`Element`](element.md)

# Weather (`type: weather`)

Procedural animated weather scenes covering all 15 official Home Assistant weather conditions, with dedicated day and night palettes.

Automatically reports inactive when `condition` is unset, empty, or unknown (`NONE`); continuous animation (never emits `on_complete`).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `weather`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `condition` | [`TextBinding`](../bindings.md#string-bindings-textbinding) (subset) | `NONE` | Static HA condition string, `text_sensor`, `text_entity`, or 0-arg `!lambda` (`sensor`/`number`/`time`/`format` unsupported); unknown/empty sets inactive. |
| `night` | boolean \| [`Condition`](../bindings.md#conditions-when) \| sun schedule | `false` | Selects day vs night visual palette (`clear-night` always uses night visuals); accepts a boolean, condition, or `sun.sun` schedule. |
| `speed` | float (`>= 0`) | `1.0` | Animation playback speed multiplier (`0.0` pauses scene motion). |
<!-- END:GENERATED_PROPS -->

### `night:` Sun Schedule Sub-Fields

For live or hourly forecast slots, `night:` accepts a `sun.sun` schedule using ISO-8601 `next_rising` / `next_setting` text sensors and an optional forward `offset:` up to `24h`:

<!-- BEGIN:GENERATED_SUBPROPS:sun_night -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `time` | ID | **Required** | ESPHome `time:` (`RealTimeClock`) ID used to evaluate forecast timestamps. |
| `next_rising` | ID | **Required** | `text_sensor` carrying Home Assistant `sun.sun` `next_rising` ISO-8601 UTC timestamp. |
| `next_setting` | ID | **Required** | `text_sensor` carrying Home Assistant `sun.sun` `next_setting` ISO-8601 UTC timestamp. |
| `offset` | time (`0s..24h`) | `0s` | Forward time offset added to current time when evaluating hourly forecast slots. |
| `fallback` | [`Condition`](../bindings.md#conditions-when) | — | Fallback condition used before `time:` or sun timestamps synchronize. |
<!-- END:GENERATED_SUBPROPS:sun_night -->

### Property Visuals

#### `condition` & `night` (`false` vs. `true`)

Day (`night: false`, left) and night (`night: true`, right) scenes for every Home Assistant weather condition:

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Condition (`condition:`) | Scene Description |
| :---: | :---: | :--- | :--- |
| <img src="../images/weather_day_sunny.webp" width="64" alt="sunny day"> | <img src="../images/weather_night_clear-night.webp" width="64" alt="clear night"> | `sunny` / `clear-night` | Radiating sun vs twinkling crescent moon and stars |
| <img src="../images/weather_day_partlycloudy.webp" width="64" alt="partlycloudy day"> | <img src="../images/weather_night_partlycloudy.webp" width="64" alt="partlycloudy night"> | `partlycloudy` | Drifting cloud partially covering sun or moon |
| <img src="../images/weather_day_cloudy.webp" width="64" alt="cloudy day"> | <img src="../images/weather_night_cloudy.webp" width="64" alt="cloudy night"> | `cloudy` | Layered drifting cloud banks |
| <img src="../images/weather_day_fog.webp" width="64" alt="fog day"> | <img src="../images/weather_night_fog.webp" width="64" alt="fog night"> | `fog` | Soft oscillating horizontal mist bands |
| <img src="../images/weather_day_rainy.webp" width="64" alt="rainy day"> | <img src="../images/weather_night_rainy.webp" width="64" alt="rainy night"> | `rainy` | Falling rain streaks beneath cloud |
| <img src="../images/weather_day_pouring.webp" width="64" alt="pouring day"> | <img src="../images/weather_night_pouring.webp" width="64" alt="pouring night"> | `pouring` | Dense heavy downpour |
| <img src="../images/weather_day_hail.webp" width="64" alt="hail day"> | <img src="../images/weather_night_hail.webp" width="64" alt="hail night"> | `hail` | Falling ice pellets beneath storm cloud |
| <img src="../images/weather_day_snowy.webp" width="64" alt="snowy day"> | <img src="../images/weather_night_snowy.webp" width="64" alt="snowy night"> | `snowy` | Soft swaying snowflakes |
| <img src="../images/weather_day_snowy-rainy.webp" width="64" alt="snowy-rainy day"> | <img src="../images/weather_night_snowy-rainy.webp" width="64" alt="snowy-rainy night"> | `snowy-rainy` | Interleaved rain streaks and snowflakes |
| <img src="../images/weather_day_lightning.webp" width="64" alt="lightning day"> | <img src="../images/weather_night_lightning.webp" width="64" alt="lightning night"> | `lightning` | Flashing lightning bolt beneath dark cloud |
| <img src="../images/weather_day_lightning-rainy.webp" width="64" alt="lightning-rainy day"> | <img src="../images/weather_night_lightning-rainy.webp" width="64" alt="lightning-rainy night"> | `lightning-rainy` | Flashing storm bolt paired with falling rain |
| <img src="../images/weather_day_windy.webp" width="64" alt="windy day"> | <img src="../images/weather_night_windy.webp" width="64" alt="windy night"> | `windy` | Curled animated wind streams |
| <img src="../images/weather_day_windy-variant.webp" width="64" alt="windy-variant day"> | <img src="../images/weather_night_windy-variant.webp" width="64" alt="windy-variant night"> | `windy-variant` | Cloud combined with swirling gusts |
| <img src="../images/weather_day_exceptional.webp" width="64" alt="exceptional day"> | <img src="../images/weather_night_exceptional.webp" width="64" alt="exceptional night"> | `exceptional` | Pulsing severe-weather alert emblem |

#### `speed`

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/weather_prop_speed_slow.webp" width="64" alt="weather slow"> | `speed: 0.4` | Gentle slow particle and cloud motion. |
| <img src="../images/weather_prop_speed_fast.webp" width="64" alt="weather fast"> | `speed: 2.2` | Accelerated storm, rain, and wind motion. |

---

## Examples

### Weather Icon + Live Temperature Split Card

<img src="../images/weather_ex_card.webp" width="64" alt="weather split card example">

```yaml
# Vertical split combining an expanding live weather scene with a fixed-height outdoor temperature label.
type: vertical
gap: 1
elements:
  - type: weather
    flex: 1
    condition:
      text_sensor: ha_weather_condition
      fallback: partlycloudy
    night: is_night_mode
  - type: text
    flex_basis: 10
    font: font_roboto_sdf
    font_size: 8.5
    color: "#ffd54f"
    text:
      sensor: outside_temperature
      format: "%.1f°"
```

### Hourly Forecast Slot Using `sun.sun` Day/Night Schedule

<img src="../images/weather_ex_forecast_night.webp" width="64" alt="forecast sun schedule day to night example">

```yaml
# Forecast +3h ahead; switches automatically from day to night rendering when sunset falls within the offset window.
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
