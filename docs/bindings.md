[← Docs](README.md) · **Concepts:** [Setup](setup.md) · [Layout](layout.md) · [Events](events.md) · **Bindings** · [Colors](colors.md) · [Transitions](transitions.md) · [Fonts & Icons](typography_and_icons.md) · [Canvas](canvas.md) · [Architecture](architecture.md)

# Bindings, Conditions & Smoothing

How elements bind dynamically to Home Assistant sensors, numbers, text entities, clocks, periodic waveforms, and C++ lambdas.

---

## Numeric Bindings (`FloatBinding`)

Numeric inputs accept either a bare `float` or a structured binding. Used as **flat attributes** directly on [`bar`](elements/bar.md), [`gauge`](elements/gauge.md), and [`graph`](elements/graph.md) (no `smoothing` on `graph`), and **nested** under [`transform`](elements/transform.md) (`offset_x`, `offset_y`, `scale`, `scale_x`, `scale_y`, `angle`), [`overlay`](elements/overlay.md) (`alpha`), and [`setup`](setup.md#direct-addressable-light-output-light) (`brightness`, `brightness_scale`).

| Field | Accepted Value | Description |
| :--- | :--- | :--- |
| `value` (or bare `float`) | finite `float` | Constant numeric value |
| `sensor` | `sensor` ID | Reads `sensor->state` (`NAN` when unavailable; `bar` marks inactive, `gauge` hides active arc, `graph` skips sample) |
| `number` | `number` ID | Reads `esphome::number::Number->state` (`NAN` when unavailable) |
| `time` | [`TimeFloat`](#clock-parts-time) | Extracts a live numeric clock component |
| `wave` | [`Wave`](#periodic-waveforms-wave) | Generates a periodic procedural waveform |
| `lambda` (or bare `!lambda`) | C++ lambda returning `float` | Custom runtime computation |
| `curve` | list of `[in, out]` pairs | Piecewise-linear remapping (`>= 2` points with strictly increasing `in`; clamps outside outer knots) |
| `smoothing` | [`Smoothing`](#smoothing-modes-smoothing) | Temporal filter smoothing transitions (not supported on `graph`) |

### Clock Parts (`time:`)

<!-- BEGIN:GENERATED_SUBPROPS:time_float -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | ESPHome `time:` (`RealTimeClock`) ID. |
| `part` | `SECOND` \| `MINUTE` \| `HOUR` \| `HOUR_12` \| `DAY_OF_MONTH` \| `DAY_OF_WEEK` \| `MONTH` \| `DAY_PROGRESS` | **Required** | Calendar or clock component extracted as a `float`. |
| `smooth` | boolean | `false` | Include sub-unit fractional progress (for example fractional seconds or minutes). |
<!-- END:GENERATED_SUBPROPS:time_float -->

Ranges: `second` (`0..60`), `minute` (`0..60`), `hour` (`0..24`), `hour_12` (`0..12`), `day_of_month` (`1..31`), `day_of_week` (`1..7`), `month` (`1..12`), `day_progress` (`0..1`).

### Periodic Waveforms (`wave:`)

<!-- BEGIN:GENERATED_SUBPROPS:wave -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `type` | `SINE` \| `COSINE` \| `TRIANGLE` \| `RAMP` \| `SQUARE` | `SINE` | Periodic waveform shape. |
| `min` | float | `0.0` | Lower wave output value. |
| `max` | float | `1.0` | Upper wave output value. |
| `period` | time (`>= 1ms`) | `1000ms` | Duration of one complete wave cycle. |
| `phase` | float | `0.0` | Normalized initial phase offset (`0.0..1.0` = one cycle). |
| `duty_cycle` | float (`0.0..1.0`) | `0.5` | Fraction of period spent at `max` in `SQUARE` wave mode. |
| `reset_on_show` | boolean | `false` | Reset wave phase back to `phase` whenever the owning element becomes visible. |
<!-- END:GENERATED_SUBPROPS:wave -->

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | `type` | Waveform |
| :---: | :--- | :--- |
| <img src="images/concept_wave_sine.webp" width="64" alt="sine wave"> | `SINE` | Smooth sinusoidal oscillation (default) |
| <img src="images/concept_wave_cosine.webp" width="64" alt="cosine wave"> | `COSINE` | Quarter-cycle phase-shifted sinusoid starting at maximum |
| <img src="images/concept_wave_triangle.webp" width="64" alt="triangle wave"> | `TRIANGLE` | Constant-speed linear rise and fall |
| <img src="images/concept_wave_ramp.webp" width="64" alt="ramp wave"> | `RAMP` | Linear ramp from `min` to `max` with instant wrap back to `min` |
| <img src="images/concept_wave_square.webp" width="64" alt="square wave"> | `SQUARE` | Binary step between `max` and `min` controlled by `duty_cycle` |

### Smoothing Modes (`smoothing:`)

Each preview jumps a [`bar`](elements/bar.md) back and forth between `15%` and `90%` using `duration: 450ms`:

<!-- BEGIN:GENERATED_SUBPROPS:smoothing -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `mode` | `NONE` \| `EXPONENTIAL` \| `LINEAR` \| `SPRING` | `SPRING` | Filter algorithm (`NONE` when `smoothing:` is omitted; `SPRING` when `smoothing:` is present without `mode:`). |
| `duration` | time | `350ms` | Response time constant (`EXPONENTIAL`/`SPRING`) or full-span slew duration (`LINEAR`). |
| `snap_on_show` | boolean | `true` | Jump immediately to the first live value on `on_show` instead of ramping from zero/stale state. |
<!-- END:GENERATED_SUBPROPS:smoothing -->

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | `mode` | Response |
| :---: | :--- | :--- |
| <img src="images/concept_smooth_none.webp" width="64" alt="none smoothing"> | `NONE` | Instant jump with no temporal filtering |
| <img src="images/concept_smooth_exponential.webp" width="64" alt="exponential smoothing"> | `EXPONENTIAL` | Fast initial attack with asymptotic exponential settle |
| <img src="images/concept_smooth_linear.webp" width="64" alt="linear smoothing"> | `LINEAR` | Constant-rate slew capped by `duration` |
| <img src="images/concept_smooth_spring.webp" width="64" alt="spring smoothing"> | `SPRING` | Critically damped physics spring with smooth acceleration and deceleration |

> [!NOTE]
> When `smoothing:` is omitted entirely, `mode` defaults to `NONE`. When a `smoothing:` block is present without `mode:`, `mode` defaults to `SPRING`.

```yaml
# Smooth lux curve driving display brightness or a gauge
type: gauge
sensor: room_lux
min: 0
max: 100
curve:
  - [0, 0]
  - [50, 25]
  - [500, 100]
smoothing:
  mode: spring
  duration: 400ms
```

```yaml
# Trapezoid pulse using wave + piecewise curve synced to element show
type: bar
wave:
  type: ramp
  min: 0.0
  max: 1.0
  period: 10s
  reset_on_show: true
curve:
  - [0.0, 0.0]
  - [0.1, 0.0]
  - [0.4, 1.0]
  - [0.6, 1.0]
  - [0.9, 0.0]
  - [1.0, 0.0]
```

---

## String Bindings (`TextBinding`)

Used on [`text`](elements/text.md) (`text:`) and [`weather`](elements/weather.md) (`condition:`, which accepts static strings, `text_sensor`, `text_entity`, and 0-arg `lambda` only — `sensor`, `number`, `time`, and `format` are not supported). Accepts a bare string, bare `!lambda`, or structured map:

| Source | Fields & Defaults | Behavior |
| :--- | :--- | :--- |
| Static | `value` (or bare string), `case` (`none`) | Fixed string with optional ASCII `case` (`none`, `upper`, `lower`) |
| Text sensor | `text_sensor` (ID), `fallback` (`""`), `case` (`none`) | Reads `text_sensor->state` (`fallback` when unavailable/empty) |
| Text entity | `text_entity` (ID), `fallback` (`""`), `case` (`none`) | Reads `text::Text->state` (`fallback` when unavailable/empty) |
| Numeric sensor / number | `sensor` or `number` (ID), `format` (`"%.1f"`), `fallback` (`""`), `case` (`none`) | Formats numeric `state` with a single-float `printf` specifier (`%f`/`%e`/`%g`/`%a`, `fallback` when `NaN`); also feeds `color_map:` on `text` |
| Time | `time` (`RealTimeClock` ID), `format` (`"%H:%M"`), `fallback` (`""`), `case` (`none`) | Formats `clock->now()` via `strftime`, supporting unpadded `%-d`/`%-m`/`%-H`/`%-I`/`%-M`/`%-S` safely on ESP-IDF newlib |
| Lambda | `lambda` (or bare `!lambda`), `case` (`none`) | C++ lambda returning `std::string` (`TextElement& element` on `text`; 0 arguments on `weather.condition`) |

```yaml
type: text
font: font_roboto_sdf
font_size: 10
text:
  time: current_time
  format: "%a %-d"
  case: upper
  fallback: "--"
```

---

## Conditions (`when:`)

Used by [`when:`](elements/element.md) on every element, [`night:`](elements/weather.md) on `weather`, and `fallback:` on sun schedules:

| Form | Syntax & Fields | Evaluates True When |
| :--- | :--- | :--- |
| Shorthand ID | `when: smoke_alarm` | Referenced `binary_sensor` has state `true` |
| Lambda | `when: !lambda 'return true;'` | Lambda returns `true` (receives `Element& element` on `when:`, 0 arguments on `weather.night`) |
| `binary_sensor` | `{ binary_sensor: <id>, state?: <bool>, has_state?: <bool> }` | Matches `state` (defaults to `state: true` if `has_state` is omitted) |
| `sensor` / `number` | `{ sensor\|number: <id>, above?: <float>, below?: <float>, has_state?: <bool> }` | Finite state satisfies `above` (`>`) and/or `below` (`<`, `above < below`), or `has_state` |
| `text_sensor` / `text_entity` | `{ text_sensor\|text_entity: <id>, state?: <str>, non_empty?: <bool>, has_state?: <bool> }` | Matches exact `state`, `non_empty`, and/or `has_state` |
| Boolean logic | `{ all: [...] }`, `{ any: [...] }`, `{ not: <cond> }` | Recursive AND, OR, or NOT |

```yaml
type: text
font: stroke
font_size: 9
text: "HOT"
when:
  all:
    - binary_sensor: display_night_mode
      state: false
    - sensor: outside_temperature
      above: 25.0
```
