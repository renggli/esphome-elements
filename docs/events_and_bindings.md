[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Events, Bindings & Conditions

> **Concept Guide** — Shared element lifecycle attributes (`id`, `when`, `on_show`, `on_hide`, `on_complete`), numeric [`FloatBinding`](#numeric-bindings-floatbinding) + [`Smoothing`](#smoothing-modes-smoothing), and string [`TextBinding`](#string-bindings-textbinding).

---

## Element Events & Triggers

Every element accepts these shared identifiers, predicates, and `Automation` lifecycle hooks regardless of `type:`:

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | — | Optional identifier used for actions ([`elements.go_to`](layout_and_selection.md#navigation-actions)), conditions, or C++ calls |
| `when` | [`Condition`](#conditions-when) | always active | Declarative activeness gate (`is_active()` returns `false` when unsatisfied) |
| `on_show` | Automation | — | Runs when the element transitions from hidden to visible |
| `on_hide` | Automation | — | Runs when the element transitions from visible to hidden (transient caches released) |
| `on_complete` | Automation | — | Runs when finite behavior completes (used by [`timeout`](delegates.md#timeout-delegate-type-timeout), [`repeat`](delegates.md#repeat-delegate-type-repeat), scrolling [`text`](text_and_icons.md#text-element-type-text), [`effect`](delegates.md#effect-delegate-type-effect) `FADE_IN`/`FADE_OUT`, layout containers, and [`priority`](layout_and_selection.md#selection-containers-type-priority-sequence-random)) |

---

## Conditions (`when`)

Use `when:` on any element (and `night:` on [`weather`](media_and_widgets.md#weather-element-type-weather)) to activate or deactivate it declaratively. [`priority`](layout_and_selection.md#selection-containers-type-priority-sequence-random), [`sequence`](layout_and_selection.md#selection-containers-type-priority-sequence-random), and [`random`](layout_and_selection.md#selection-containers-type-priority-sequence-random) skip inactive children automatically, while [`flex`](layout_and_selection.md#flex-containers-type-flex-horizontal-vertical) collapses their space by default.

| Form | Syntax & Fields | Evaluates Active When |
| :--- | :--- | :--- |
| Shorthand ID | `when: smoke_alarm` | Referenced `binary_sensor` has state `true` |
| Lambda | `when: !lambda 'return ...;'` | Lambda returns `true` (receives `Element& element`) |
| `binary_sensor` | `{ binary_sensor: <id>, state: <bool=true> }` | `binary_sensor` state equals `state` |
| `sensor` | `{ sensor: <id>, above?: <float>, below?: <float> }` | Finite sensor state satisfies `above` (`>`) and/or `below` (`<`, with `above < below` when both set) |
| `text_sensor` | `{ text_sensor: <id>, state?: <str>, non_empty?: <bool> }` | Text sensor matches exact `state` and/or `non_empty` check |
| Boolean logic | `{ all: [...] }`, `{ any: [...] }`, `{ not: <cond> }` | Recursive AND, OR, or NOT over nested conditions |

```yaml
when:
  all:
    - binary_sensor: display_night_mode
      state: false
    - sensor: outside_temperature
      above: 25.0
```

---

## Numeric Bindings (`FloatBinding`)

Numeric sources on [`bar`](shapes_and_charts.md#bar-element-type-bar), [`gauge`](shapes_and_charts.md#gauge-element-type-gauge), [`graph`](shapes_and_charts.md#graph-element-type-graph) (flat attributes directly on the element), [`transform`](delegates.md#transform-delegate-type-transform), and [`light.brightness`](setup.md#direct-addressable-light-output-light) (nested under the attribute key) accept a bare `float` or binding fields:

| Field | Accepted Value | Description |
| :--- | :--- | :--- |
| Static | Bare `float` or `value: <float>` | Constant finite number |
| Sensor | `sensor: <sensor_id>` | Reads `sensor->state` (`NAN` when unavailable; `bar` marks itself inactive, while `gauge` draws track/ticks only and `graph` skips `NaN` samples) |
| Lambda | `lambda: !lambda 'return ...;'` | C++ lambda returning `float` |
| `curve` | List of `[in, out]` pairs | Piecewise-linear mapping (`>= 2` points with strictly increasing `in`), clamping outside the outer knots |
| `smoothing` | [`Smoothing`](#smoothing-modes-smoothing) | Temporal filter (supported on `bar`, `gauge`, `transform`, and `light.brightness`) |

```yaml
# Smooth an external lux sensor onto display brightness or a gauge
sensor: room_lux
curve:
  - [0, 0]
  - [50, 25]
  - [500, 100]
smoothing:
  mode: spring
  duration: 400ms
```

### Smoothing Modes (`smoothing:`)

| Mode | Fields & Defaults | Motion Behavior |
| :--- | :--- | :--- |
| `none` | — | Immediate pass-through (default when `smoothing:` is omitted; when `smoothing:` is present without `mode:`, `mode:` defaults to `SPRING`) |
| `exponential` | `duration` (`350ms`), `snap_on_show` (`true`) | Exponential first-order approach toward target |
| `linear` | `duration` (`350ms`), `snap_on_show` (`true`) | Constant-speed slew limited by full-span `duration` |
| `spring` | `duration` (`350ms`), `snap_on_show` (`true`) | Critically damped spring response without overshoot |

---

## String Bindings (`TextBinding`)

String inputs on [`text`](text_and_icons.md#text-element-type-text) (`text:`) and [`weather`](media_and_widgets.md#weather-element-type-weather) (`condition:`) accept either a bare string or a structured binding:

| Source | Fields & Defaults | Behavior |
| :--- | :--- | :--- |
| Static | `value` (or bare string) | Fixed string |
| Text sensor | `text_sensor` (ID), `fallback` (`""`) | Reads `text_sensor->state` when valid (`fallback` when unavailable/empty) |
| Numeric sensor | `sensor` (ID), `format` (`"%.1f"`), `fallback` (`""`) | Formats `sensor->state` with a single-float `printf` specifier (`%f`/`%e`/`%g`/`%a`, `fallback` when `NaN`); also drives `color_map:` on `text` |
| Lambda | `lambda` (or bare `!lambda '...'`) | C++ lambda returning `std::string` (receives `TextElement& element` on `text`) |

```yaml
- type: text
  font: stroke
  font_size: 9
  text:
    sensor: outside_humidity
    format: "%.0f%%"
    fallback: "--"

- type: weather
  condition:
    text_sensor: ha_weather_condition
    fallback: cloudy
  night: is_night_mode
```
