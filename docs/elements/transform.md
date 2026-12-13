[← Docs](../README.md) · **Delegate** · Inherits: [`DelegateElement`](delegate.md)

# Transform (`type: transform`)

Applies static or live [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) 2D translation (`offset_x`, `offset_y`), uniform or anisotropic scaling (`scale` / `scale_x`, `scale_y`), and clockwise rotation (`angle` in degrees) around `pivot`.

Pure translations execute with zero offscreen allocation via `Canvas::push_translate`; scaled or rotated transforms isolate into a pooled layer and resample in linear light (`BILINEAR` or `NEAREST`). Forwards child activeness and `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`DelegateElement`](delegate.md)
- **YAML `type:`:** `transform`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `pivot` | [`Anchor`](../layout.md#anchor--align) | `{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }` | Origin inside bounds around which scaling and rotation occur. |
| `offset_x` | [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | `0.0` | Post-transform horizontal translation in pixels. |
| `offset_y` | [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | `0.0` | Post-transform vertical translation in pixels. |
| `scale` | [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | `1.0` | Uniform scale factor shorthand (mutually exclusive with `scale_x`/`scale_y`). |
| `scale_x` | [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | `1.0` | Horizontal scale factor. |
| `scale_y` | [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | `1.0` | Vertical scale factor. |
| `angle` | [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) | `0.0` | Clockwise rotation angle in degrees around `pivot`. |
| `filter` | `NEAREST` \| `BILINEAR` | `BILINEAR` | Resampling filter when scaling or rotating (`BILINEAR` anti-aliases; `NEAREST` keeps crisp pixels). |
<!-- END:GENERATED_PROPS -->

### Property Visuals

#### Translation (`offset_x`/`offset_y`), Scaling (`scale`, `scale_x`/`scale_y`) & Rotation (`angle`)
| `offset_x: 6`, `offset_y: -5` | `scale: 1.5` (uniform) | `scale_x: 1.4`, `scale_y: 0.6` | `angle: 35` |
| :---: | :---: | :---: | :---: |
| <img src="../images/tx_prop_offset.webp" width="64" alt="offset transform"> | <img src="../images/tx_prop_scale_uniform.webp" width="64" alt="uniform scale"> | <img src="../images/tx_prop_scale_nonuniform.webp" width="64" alt="nonuniform scale"> | <img src="../images/tx_prop_angle.webp" width="64" alt="angle transform"> |

#### `pivot` & `filter` (`NEAREST` vs. `BILINEAR`)
| Off-Center `pivot` Pendulum | `filter: NEAREST` (22° + 1.5×) | `filter: BILINEAR` (22° + 1.5×) |
| :---: | :---: | :---: |
| <img src="../images/tx_prop_pivot_corner.webp" width="64" alt="pivot pendulum"> | <img src="../images/tx_prop_filter_nearest.webp" width="64" alt="nearest filter"> | <img src="../images/tx_prop_filter_bilinear.webp" width="64" alt="bilinear filter"> |

---

## Examples

### Continuously Spinning Star Icon

<img src="../images/tx_ex_spin_icon.webp" width="64" alt="spinning icon example">

```yaml
type: transform
angle:
  wave:
    type: ramp
    min: 0
    max: 360
    period: 4s
element:
  type: icon
  icon: star_icon
  size: 20
  direction: vertical
  color:
    type: gradient
    from: "#ffe066"
    to: "#c92a2a"
```
