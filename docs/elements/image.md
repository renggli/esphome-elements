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

#### `scale`
| `scale: 0.5` (32×32 → 16×16 box filter) | `scale: 1.0` (16×16 native) | `scale: 1.5` (16×16 → 24×24 bilinear) |
| :---: | :---: | :---: |
| <img src="../images/image_prop_scale_down.webp" width="64" alt="scale 0.5"> | <img src="../images/image_prop_scale_native.webp" width="64" alt="scale 1.0"> | <img src="../images/image_prop_scale_up.webp" width="64" alt="scale 1.5"> |

#### `anchor` & `align`
| `TOP_LEFT` (`offset: {1, 1}`) | `CENTER` (default) | `BOTTOM_RIGHT` (`offset: {-1, -1}`) |
| :---: | :---: | :---: |
| <img src="../images/image_prop_align_tl.webp" width="64" alt="top left"> | <img src="../images/image_prop_scale_native.webp" width="64" alt="center"> | <img src="../images/image_prop_align_br.webp" width="64" alt="bottom right"> |

---

## Examples

```yaml
type: image
image: badge_img
scale: 0.5
anchor:
  fraction: { x: 0.5, y: 0.5 }
align: CENTER
```
