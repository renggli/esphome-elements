[← Docs](../README.md) · **Shape** · Inherits: [`Element`](element.md)

# Rectangle (`type: rectangle`)

Draws filled and/or inset-bordered rectangles with rounded corners and independent [`ColorBinding`](../colors.md#color-binding-colorbinding) / [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) axes on `fill` and `border`.

Always active unless gated by `when:`; never emits `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `rectangle`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `fill` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | transparent | Interior fill color, `ColorScheme`, or `{ color_map, source? }`. |
| `border` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | transparent | Inset border stroke color, `ColorScheme`, or `{ color_map, source? }`. |
| `fill_direction` | [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis across the filled interior. |
| `border_direction` | [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis across the border stroke. |
| `border_width` | int (`>= 0`) | `1` | Inset border thickness in pixels (ignored when `border` is unset). |
| `border_radius` | int (`>= 0`) | `0` | Corner radius in pixels (clamped to half the shorter side). |
<!-- END:GENERATED_PROPS -->

Runtime C++ helpers: `set_fill_color(Color)`, `clear_fill()`, `set_border_color(Color)`, `clear_border()`.

### Property Visuals

#### `fill` & `fill_direction`
| Solid `fill` | Gradient `fill` (`DIAGONAL`) |
| :---: | :---: |
| <img src="../images/rect_prop_fill_solid.webp" width="64" alt="solid fill"> | <img src="../images/rect_prop_fill_grad.webp" width="64" alt="gradient fill"> |

See [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) for all 5 sweep axes (`HORIZONTAL`, `VERTICAL`, `DIAGONAL`, `RADIAL`, `CONIC`).

#### `border`, `border_width` & `border_direction`
| `border_width: 1` | `border_width: 3` | `border_direction: CONIC` (rainbow) |
| :---: | :---: | :---: |
| <img src="../images/rect_prop_border_thin.webp" width="64" alt="thin border"> | <img src="../images/rect_prop_border_thick.webp" width="64" alt="thick border"> | <img src="../images/rect_prop_border_conic.webp" width="64" alt="conic rainbow border"> |

#### `border_radius`
| `border_radius: 0` | `border_radius: 6` | `border_radius: 16` (circle / pill) |
| :---: | :---: | :---: |
| <img src="../images/rect_prop_radius_0.webp" width="64" alt="radius 0"> | <img src="../images/rect_prop_radius_6.webp" width="64" alt="radius 6"> | <img src="../images/rect_prop_radius_16.webp" width="64" alt="radius 16"> |

---

## Examples

### Dark Card with Rainbow Conic Border

<img src="../images/rect_ex_neon_card.webp" width="64" alt="neon rainbow border card">

```yaml
type: rectangle
fill: "#0d1b2a"
border_direction: conic
border:
  type: rainbow
border_width: 2
border_radius: 6
```
