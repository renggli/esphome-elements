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

See [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) for all 5 sweep axes (`HORIZONTAL`, `VERTICAL`, `DIAGONAL`, `RADIAL`, `CONIC`).

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/rect_prop_fill_solid.webp" width="64" alt="solid fill"> | Solid `fill` | Uniform interior color across the box. |
| <img src="../images/rect_prop_fill_grad.webp" width="64" alt="gradient fill"> | Gradient `fill` (`fill_direction: DIAGONAL`) | Sweeps `ColorScheme` smoothly across the interior axis. |
| <img src="../images/rect_prop_border_thin.webp" width="64" alt="thin border"> | `border_width: 1` | Thin 1-pixel frame along the outer perimeter. |
| <img src="../images/rect_prop_border_thick.webp" width="64" alt="thick border"> | `border_width: 3` | Thick 3-pixel border inset cleanly from `bounds`. |
| <img src="../images/rect_prop_border_conic.webp" width="64" alt="conic rainbow border"> | `border` rainbow + `border_direction: CONIC` | Angular gradient swept smoothly around the border ring. |
| <img src="../images/rect_prop_radius_0.webp" width="64" alt="radius 0"> | `border_radius: 0` | Sharp 90° corners (default). |
| <img src="../images/rect_prop_radius_6.webp" width="64" alt="radius 6"> | `border_radius: 6` | Anti-aliased rounded card corners. |
| <img src="../images/rect_prop_radius_16.webp" width="64" alt="radius 16"> | `border_radius: 16` | Full capsule / circle on square bounds. |

---

## Examples

### Dark Card with Rainbow Conic Border

<img src="../images/rect_ex_neon_card.webp" width="64" alt="neon rainbow border card">

```yaml
# Deep navy card background framed by a rounded 2-pixel conic rainbow border.
type: rectangle
fill: "#0d1b2a"
border_direction: conic
border:
  type: rainbow
border_width: 2
border_radius: 6
```
