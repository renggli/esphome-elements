[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Delegates (Timing, Insets, Effects & Transforms)

> **Element Reference** — All delegates wrap one required `element:` child and accept universal attributes (`id`, [`when`](events_and_bindings.md#conditions-when), `on_show`, `on_hide`, `on_complete`).

Delegates forward visibility, state updates, and draws to a single child element, reporting active whenever their wrapped `element:` is active (`and` `when:` holds).

## Common Delegate Field

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | Element | **Required** | Wrapped child element receiving forwarded visibility, updates, and draws |

---

## Timeout Delegate (`type: timeout`)

Constrains how long a child remains visible before emitting `on_complete` (typically consumed by [`sequence`](layout_and_selection.md#selection-containers-type-priority-sequence-random) or [`random`](layout_and_selection.md#selection-containers-type-priority-sequence-random)). Timers reset on every `on_show` or completion.

At least one of `duration`, `min_duration`, or `max_duration` is required (`duration` cannot be combined with `min_duration`/`max_duration`).

### Example

```yaml
type: timeout
duration: 10s
element:
  type: clock
  time: current_time
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | Element | **Required** | Wrapped child element |
| `duration` | time | — | Exact time after which `on_complete` fires (ignores child completions) |
| `min_duration` | time | — | Minimum time before child `on_complete` propagates (or before non-completing child completes when `max_duration` is unset) |
| `max_duration` | time | — | Maximum time after which `on_complete` fires even if the child has not completed |

---

## Repeat Delegate (`type: repeat`)

Counts child `on_complete` emissions (such as marquee/scroll cycles on [`text`](text_and_icons.md#text-element-type-text) or `timeout`) and fires its own `on_complete` after `count` completions.

### Example

```yaml
type: timeout
max_duration: 30s
element:
  type: repeat
  count: 2
  element:
    type: text
    font: font_roboto_sdf
    scroll_mode: LEFT_TO_RIGHT
    text: "Two passes or 30 seconds"
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | Element | **Required** | Completing child element |
| `count` | int (`>= 1`) | `1` | Number of child completions required per parent completion |

---

## Padding Delegate (`type: padding`)

Insets child drawing bounds by pixel margins (at least one inset key required). Passes through child activeness and `on_complete` unchanged.

### Gallery

Each preview places a cyan rounded `rectangle` inside `padding` over a slate 1px frame:

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/pad_all.webp" width="64" alt="pad all"> | **Uniform inset** | `all: 4` |
| <img src="images/pad_horiz.webp" width="64" alt="pad horizontal"> | **Horizontal inset** | `horizontal: 6` |
| <img src="images/pad_vert.webp" width="64" alt="pad vertical"> | **Vertical inset** | `vertical: 6` |
| <img src="images/pad_asym.webp" width="64" alt="pad asymmetric"> | **Asymmetric insets** | `top: 2`, `right: 6`, `bottom: 8`, `left: 4` |

### Example

```yaml
type: padding
top: 2
horizontal: 4
bottom: 4
element:
  type: bar
  sensor: cpu_usage
  max: 100
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | Element | **Required** | Child drawn inside the inset bounds |
| `all` | int (`>= 0`) | `0` | Base inset on all four sides |
| `horizontal` | int (`>= 0`) | `all` | Overrides `left` and `right` insets |
| `vertical` | int (`>= 0`) | `all` | Overrides `top` and `bottom` insets |
| `top` / `right` / `bottom` / `left` | int (`>= 0`) | `vertical` / `horizontal` | Per-side pixel insets |

---

## Effect Delegate (`type: effect`)

Modulates child opacity cleanly via pooled `Canvas::push_layer` compositing (`alpha <= 0` skips drawing the child completely; `alpha >= 1` draws directly with zero offscreen allocation). `FADE_IN` and `FADE_OUT` fire `on_complete` when `duration` finishes; `PULSE` and `BLINK` repeat indefinitely.

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/fx_pulse.webp" width="64" alt="pulse effect"> | **Smooth pulse** | `effect: pulse`, `period: 1560ms`, `min_alpha: 0.15`, `max_alpha: 1.0` |
| <img src="images/fx_blink.webp" width="64" alt="blink effect"> | **Square blink** | `effect: blink`, `period: 780ms`, `duty_cycle: 0.5`, `min_alpha: 0.1` |
| <img src="images/fx_fade_in.webp" width="64" alt="fade in effect"> | **Eased fade-in** | `effect: fade_in`, `duration: 975ms`, `easing: ease_in_out` |

### Example

```yaml
type: effect
effect: blink
period: 1000ms
min_alpha: 0.15
element:
  type: text
  font: stroke
  font_size: 9
  color: "#ff5252"
  text: "ALERT"
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | Element | **Required** | Target element whose opacity is animated |
| `effect` | enum | `PULSE` | `PULSE`, `BLINK`, `FADE_IN`, or `FADE_OUT` |
| `period` | time | `2000ms` | Oscillation period for `PULSE` and `BLINK` |
| `min_alpha` / `max_alpha` | float (`0.0..1.0`) | `0.0` / `1.0` | Opacity endpoints (`min_alpha <= max_alpha`) |
| `duty_cycle` | float (`0.0..1.0`) | `0.5` | Fraction of `period` spent at `max_alpha` in `BLINK` mode |
| `duration` | time | `500ms` | Transition duration for `FADE_IN` / `FADE_OUT` |
| `easing` | [`TransitionEasing`](positioning_and_transitions.md#easing-curves-transitioneasing) | `EASE_IN_OUT` | Easing curve for `FADE_IN` / `FADE_OUT` |

---

## Transform Delegate (`type: transform`)

Applies static or sensor-driven 2D translation (`offset_x`, `offset_y`), anisotropic scaling (`scale` / `scale_x`, `scale_y`), and clockwise rotation (`angle`) around `pivot`. Pure translations execute via zero-allocation `ScopedTransform`; scaled or rotated renders isolate into a pooled `RGBA8888_PREMUL` surface and resample in linear light. Passes through child activeness and `on_complete`.

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/tx_rotate.webp" width="64" alt="rotate transform"> | **Continuous rotation** | `angle:` lambda spinning `0..360` around centered `pivot` |
| <img src="images/tx_scale.webp" width="64" alt="scale transform"> | **Pulsing scale** | `scale:` sine lambda (`0.15..0.95`) around centered `pivot` |
| <img src="images/tx_pivot.webp" width="64" alt="pivot transform"> | **Off-center pendulum** | `pivot: { fraction: { x: 0.5, y: 0.0 }, offset: { x: 0, y: 6 } }`, sinusoidal `angle:` (`±42°`) |

### Example

```yaml
type: transform
pivot: { fraction: { x: 0.5, y: 0.5 } }
angle:
  lambda: "return fmodf(millis() * 0.09f, 360.0f);"
element:
  type: icon
  icon: star_icon
  size: 18
  color: "#ffca28"
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | Element | **Required** | Child element to transform |
| `pivot` | [`Anchor`](positioning_and_transitions.md#positioning-anchor--align) | `{0.5, 0.5}` | Origin inside bounds around which scaling and rotation occur |
| `offset_x` / `offset_y` | [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) | `0.0` | Post-transform pixel translation |
| `scale` | [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) | `1.0` | Uniform scale shorthand (cannot be combined with `scale_x`/`scale_y`) |
| `scale_x` / `scale_y` | [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) | `1.0` | Independent horizontal / vertical scale factors |
| `angle` | [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) | `0.0` | Clockwise rotation in degrees |
| `filter` | enum | `BILINEAR` | Resampling mode (`BILINEAR` smooth edges, or `NEAREST` crisp pixels) |
