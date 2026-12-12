[← Back to README](../README.md)

# Delegates (Timing, Insets, Effects & Transforms)

Delegates wrap a single required `element:` child to modify timing, repeats, drawing insets, temporal opacity, or 2D affine transforms without duplicating child logic.

## Common Delegate Field

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | Element | **Required** | Wrapped child element receiving forwarded visibility, updates, and draws |

---

## Timing & Repetitions (`timeout`, `repeat`)

### `type: timeout`

Constrains visible duration before firing `on_complete`. The timer resets on every `on_show` or completion. At least one of `duration`, `min_duration`, or `max_duration` is required (`duration` cannot be combined with `min_duration`/`max_duration`).

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `duration` | time | — | Exact time after which `on_complete` fires |
| `min_duration` | time | — | Minimum visible duration before child `on_complete` propagates (or before non-completing child completes when `max_duration` is unset) |
| `max_duration` | time | — | Maximum visible duration after which `on_complete` fires even if child has not completed |

### `type: repeat`

Counts child `on_complete` emissions and fires its own `on_complete` once `count` completions occur.

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `count` | int (`>= 1`) | `1` | Number of child completions required per parent completion |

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

---

## Layout Insets (`padding`)

Insets child drawing bounds (at least one key required).

| Preview | Variant | Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/pad_all.png" width="64" alt="pad all"> | **Uniform inset** | `all: 4` |
| <img src="../assets/previews/pad_horiz.png" width="64" alt="pad horizontal"> | **Horizontal inset** | `horizontal: 6` |
| <img src="../assets/previews/pad_vert.png" width="64" alt="pad vertical"> | **Vertical inset** | `vertical: 6` |
| <img src="../assets/previews/pad_asym.png" width="64" alt="pad asymmetric"> | **Asymmetric insets** | `top: 2`, `right: 6`, `bottom: 8`, `left: 4` |

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `all` | int (`>= 0`) | `0` | Base inset on all four sides |
| `horizontal` | int (`>= 0`) | `all` | Overrides `left` and `right` insets |
| `vertical` | int (`>= 0`) | `all` | Overrides `top` and `bottom` insets |
| `top` / `right` / `bottom` / `left` | int (`>= 0`) | `vertical`/`horizontal` | Per-side pixel insets |

---

## Temporal Opacity (`effect`)

Modulates child opacity cleanly via pooled `Canvas::push_layer` compositing (`alpha <= 0` culls child draw calls completely; `alpha >= 1` draws directly with zero buffer overhead).

| Preview | Mode | Description |
| :---: | :--- | :--- |
| <img src="../assets/previews/fx_pulse.webp" width="64" alt="pulse effect"> | **`PULSE`** | Smooth cosine breathing between `min_alpha` and `max_alpha` |
| <img src="../assets/previews/fx_blink.webp" width="64" alt="blink effect"> | **`BLINK`** | Crisp square-wave toggle with configurable `duty_cycle` |
| <img src="../assets/previews/fx_fade_in.webp" width="64" alt="fade in effect"> | **`FADE_IN`** / **`FADE_OUT`** | One-shot eased fade on show; fires `on_complete` at end |

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `effect` | enum | `PULSE` | `PULSE`, `BLINK`, `FADE_IN`, or `FADE_OUT` |
| `period` | time | `2000ms` | Oscillation period for `PULSE` and `BLINK` |
| `min_alpha` / `max_alpha` | float (`0.0..1.0`) | `0.0` / `1.0` | Opacity endpoints (`min_alpha <= max_alpha`) |
| `duty_cycle` | float (`0.0..1.0`) | `0.5` | Fraction of `period` spent at `max_alpha` in `BLINK` mode |
| `duration` | time | `500ms` | Transition duration for `FADE_IN` / `FADE_OUT` |
| `easing` | TransitionEasing | `EASE_IN_OUT` | Easing curve (`LINEAR`, `EASE_IN`, `EASE_OUT`, `EASE_IN_OUT`, `EASE_IN_OUT_CUBIC`, `EASE_OUT_BACK`) |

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

---

## 2D Affine Transform (`transform`)

Applies live or static 2D offset, anisotropic scaling, and clockwise rotation around a `pivot` anchor. Pure translations (`scale == 1`, `angle == 0`) execute on a zero-allocation `ScopedTransform` fast path; scaled/rotated renders isolate into a pooled `RGBA8888_PREMUL` surface and resample in linear light.

| Preview | Variant | Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/tx_rotate.webp" width="64" alt="rotate transform"> | **Continuous rotation** | Dynamic `angle:` lambda spinning centered star |
| <img src="../assets/previews/tx_scale.webp" width="64" alt="scale transform"> | **Pulsing scale** | Dynamic uniform `scale:` lambda |
| <img src="../assets/previews/tx_pivot.webp" width="64" alt="pivot transform"> | **Off-center pendulum pivot** | `pivot: { fraction: { x: 0.5, y: 0.0 }, offset: { x: 0, y: 2 } }` |

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `pivot` | Anchor | `{0.5, 0.5}` | Origin in bounds coordinates around which scaling and rotation occur |
| `offset_x` / `offset_y` | FloatBinding | `0.0` | Post-transform pixel translation |
| `scale` | FloatBinding | `1.0` | Uniform scale shorthand (cannot be combined with `scale_x`/`scale_y`) |
| `scale_x` / `scale_y` | FloatBinding | `1.0` | Independent horizontal / vertical scale factors |
| `angle` | FloatBinding | `0.0` | Clockwise rotation in degrees |
| `filter` | enum | `BILINEAR` | Resampling mode (`BILINEAR` smooth AA edges, or `NEAREST` crisp pixels) |

```yaml
type: transform
angle:
  lambda: "return fmodf(millis() * 0.09f, 360.0f);"
element:
  type: icon
  icon: gear_icon
  size: 16
  color: "#ffca28"
```
