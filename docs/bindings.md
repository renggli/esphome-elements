[← Back to README](../README.md)

# Bindings, Conditions & Color Maps

_ESPHome Elements_ shares reusable condition predicates, numeric value bindings, smoothing filters, color palettes, and layout anchors consistently across elements.

## Universal Element Options & Triggers

Every element accepts the following fields regardless of type:

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | — | Optional identifier used for actions (`elements.select`), conditions, or C++ calls |
| `when` | Condition | active | Declarative activeness gate (`is_active()` returns `false` when unsatisfied) |
| `on_show` | Automation | — | Triggered when the element transitions from hidden to visible |
| `on_hide` | Automation | — | Triggered when the element transitions from visible to hidden (transient caches released) |
| `on_complete` | Automation | — | Triggered when finite behavior finishes (for example `timeout`, `repeat`, scrolling `text`, `fade_in`/`fade_out`) |

### `when` Condition Variants

| Form | Fields | Evaluates Active When |
| :--- | :--- | :--- |
| Shorthand ID | `when: smoke_alarm` | Referenced `binary_sensor` has state `true` |
| Lambda | `when: !lambda 'return ...;'` | Lambda returns `true` (receives `Element& element`) |
| `binary_sensor` | `binary_sensor` (ID), `state` (`bool`, default `true`) | `binary_sensor` state equals `state` |
| `sensor` | `sensor` (ID), `above` (float), `below` (float) — at least one required | Finite sensor state satisfies `above` (`>=`) and/or `below` (`<=`) |
| `text_sensor` | `text_sensor` (ID), `state` (string) and/or `non_empty` (`bool`) | Text sensor matches exact `state` and/or `non_empty` requirement |
| Boolean logic | `all` (list), `any` (list), `not` (condition) | Composes nested conditions with AND, OR, or NOT |

```yaml
when:
  all:
    - binary_sensor: display_night_mode
      state: false
    - sensor: outside_temperature
      above: 25.0
```

## Numeric Bindings (`FloatBinding`) & Smoothing

Numeric inputs on `bar`, `gauge`, `graph`, `transform`, and `light.brightness` accept either a bare `float` or a structured binding:

| Source | Option | Description |
| :--- | :--- | :--- |
| Static | `value` (or bare `float`) | Constant finite number |
| Sensor | `sensor` (ID) | Live `sensor->state` (`NAN` when unavailable; `bar` and `gauge` mark themselves inactive) |
| Lambda | `lambda` | C++ lambda returning `float` |

Any source can be post-processed with `curve:` and (except `graph`) `smoothing:`:

| Option | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `curve` | list of `[x, y]` | identity | Piecewise-linear mapping sorted by `x`, clamping outside the outer knots |
| `smoothing` | Smoothing block | `mode: none` | Temporal filter smoothing noisy updates and discrete sensor steps |

### Smoothing Modes (`smoothing:`)

| Mode | Fields | Behavior |
| :--- | :--- | :--- |
| `none` | — | Immediate pass-through (default when omitted) |
| `exponential` | `duration`, `snap_on_show` | Exponential first-order approach toward target |
| `linear` | `duration`, `snap_on_show` | Constant-speed slew limited by full-span `duration` |
| `spring` | `duration` (default `350ms`), `snap_on_show` (default `true`) | Critically damped spring response without overshoot |

## Color Maps (`color_maps:`)

Top-level `color_maps:` define reusable Flash LUTs referenced from `text`, `icon`, `rectangle`, `bar`, `gauge`, and `graph`:

| Mode | Required Keys | Optional Keys | Mapping Behavior |
| :--- | :--- | :--- | :--- |
| Stepped thresholds | `stops`: list of `{ value, color }` | `mode: stepped`, `default` (`#ffffff`) | Picks color of highest stop `<= value` (clamps below first stop) |
| Continuous gradient | `color_scheme`, `min`, `max` | `mode: interpolate`, `default` (`#ffffff`) | Normalizes `value` into `[min, max]` and samples the `ColorScheme` |
| Exact string cases | `cases`: map of `string: color` | `default` (`#ffffff`) | Matches `text_sensor` / `TextElement` string (for example weather/air-quality states) |

Use `color_map:` directly (inherits the element's bound `sensor`) or with an explicit `source: <sensor_id>`:

```yaml
elements:
  color_maps:
    - id: aq_colors
      cases:
        Good: "#69f0ae"
        Moderate: "#ffd54f"
      default: "#ff5252"
    - id: temp_scale
      mode: interpolate
      min: 0
      max: 35
      color_scheme:
        type: gradient
        from: "#40c4ff"
        to: "#ff5252"
  element:
    type: bar
    sensor: outside_temperature
    fill:
      color_map: temp_scale
```

## Color Schemes & Gradient Directions

Whenever an attribute accepts a `ColorScheme`, pass either a single color (hex `#rrggbb`, ESPHome `color:` ID, RGB/HSV object) or a typed scheme:

| Scheme `type` | Fields | Description |
| :--- | :--- | :--- |
| `static` | `color`, `steps` (default `1`), `fraction` | Solid color |
| `gradient` | `from`, `to`, `steps` (default `32`), `fraction` | HSV interpolation between `from` and `to` |
| `sequence` | `schemes` (non-empty list of ColorSchemes) | Stitches multiple schemes end-to-end |
| `mirror` | `scheme` | Appends a reversed copy for seamless symmetric loops |
| `inverse` | `scheme` | Reverses palette order (`1.0 -> 0.0`) |
| `rainbow` | `hue_offset` (`0..360`), `saturation_scale` (`0..1`), `value_scale` (`0..1`) | Full 360° HSV spectrum |
| `monochromatic` | `color`, `min_brightness` (default `0.2`) | Tints/shades of one hue |
| `analogous` | `color`, `sweep` (`0..180`, default `30`) | Adjacent hues within `±sweep` |
| `complementary` | `color`, `sweep` (`0..90`, default `20`) | Opposite-wheel complement pair |
| `split_complementary` | `color`, `sweep` (`0..45`, default `20`) | Base hue plus two near-complements |
| `triadic` | `color`, `sweep` (`0..45`, default `20`) | Three hues spaced 120° apart |
| `square` | `color`, `sweep` (`0..45`, default `15`) | Four hues spaced 90° apart |

### `GradientDirection` Values

| Direction | Gradient Axis Mapping (`0 -> 1`) |
| :--- | :--- |
| `horizontal` | Left edge (`x`) to right edge (`x2`) |
| `vertical` | Top edge (`y`) to bottom edge (`y2`) |
| `diagonal` | Top-left corner to bottom-right corner |
| `radial` | Center (`0`) outward to inscribed/corner radius (`1`) |
| `conic` | Clockwise sweep around center |

## Anchor & Align

`Anchor` defines a reference point within parent bounds: `point = bounds.origin + bounds.size * fraction + offset`.

| Field | Subfields | Default | Description |
| :--- | :--- | :--- | :--- |
| `fraction` | `{ x: float, y: float }` | `{ x: 0.5, y: 0.5 }` | Relative coordinate inside bounds (`0.0` top/left, `1.0` bottom/right) |
| `offset` | `{ x: int, y: int }` | `{ x: 0, y: 0 }` | Fixed pixel offset added after fraction scaling |
| Named shorthand | `TOP_LEFT`, `CENTER`, `BOTTOM_RIGHT`, etc. | — | Can replace full `{ fraction: ... }` when zero offset is needed |

`align:` determines which part of the element sits at the resolved `anchor` point:

`TOP`, `CENTER_VERTICAL`, `BASELINE`, `BOTTOM`, `LEFT`, `CENTER_HORIZONTAL`, `RIGHT`, `TOP_LEFT`, `TOP_CENTER`, `TOP_RIGHT`, `CENTER_LEFT`, `CENTER` (default), `CENTER_RIGHT`, `BASELINE_LEFT`, `BASELINE_CENTER`, `BASELINE_RIGHT`, `BOTTOM_LEFT`, `BOTTOM_CENTER`, `BOTTOM_RIGHT`.
