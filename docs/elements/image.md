[← Docs](../README.md) · **Content** · Inherits: [`Element`](element.md)

# Image (`type: image`)

Draws static or animated ESPHome `image:` assets using pixel-exact 1:1 integer blits (`scale: 1.0`), linear-light bilinear upscaling (`scale > 1.0`), and cached area-weighted 2D box-filter downscaling (`scale < 1.0`).

Reports inactive when `image:` is unset or `when:` evaluates `false`; never emits `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `image`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `image` | ID | — | ESPHome `image:` component ID (reports inactive when unset). |
| `scale` | float (`> 0`) | `1.0` | Uniform scale factor (`1.0` native integer blit, `> 1.0` bilinear upscale, `< 1.0` cached box-filter downscale). |
| `anchor` | [`Anchor`](../layout.md#anchor--align) | `{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }` | Reference point inside parent bounds. |
| `align` | [`Align`](../layout.md#anchor--align) | `CENTER` | Image box point placed onto `anchor`. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/image_prop_scale_down.webp" width="64" alt="scale 0.5"> | `scale: 0.5` | Downscales cleanly (`32×32 → 16×16`) via cached box filter. |
| <img src="../images/image_prop_scale_native.webp" width="64" alt="scale 1.0"> | `scale: 1.0`, `align: CENTER` | Exact `1:1` native pixel blit centered in bounds (default). |
| <img src="../images/image_prop_scale_up.webp" width="64" alt="scale 1.5"> | `scale: 1.5` | Upscales (`16×16 → 24×24`) with bilinear interpolation. |
| <img src="../images/image_prop_align_tl.webp" width="64" alt="top left"> | `anchor` + `align: TOP_LEFT` | Places top-left corner of image onto `{ fraction: {0, 0}, offset: {1, 1} }`. |
| <img src="../images/image_prop_align_br.webp" width="64" alt="bottom right"> | `anchor` + `align: BOTTOM_RIGHT` | Places bottom-right corner of image onto `{ fraction: {1, 1}, offset: {-1, -1} }`. |

---

## Examples

### Half-Scale Centered Badge

<img src="../images/image_ex_centered_badge.webp" width="64" alt="centered badge image example">

```yaml
# Downscale a 32x32 image cleanly to 50% with box filtering and center it inside bounds.
type: image
image: badge_img
scale: 0.5
anchor:
  fraction: { x: 0.5, y: 0.5 }
align: CENTER
```
