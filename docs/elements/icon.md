[← Docs](../README.md) · **Content** · Inherits: [`Element`](element.md)

# Icon (`type: icon`)

Renders resolution-independent vector glyphs declared under [`sdf_icons:`](../typography_and_icons.md#sdf-icons-sdf_icons) (`mdi:<name>` or local `.svg` paths) with solid fills, gradients, `color_maps:`, outlines, glow, and sub-pixel scaling.

Reports inactive when `icon:` is unset or `when:` evaluates `false`; never emits `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `icon`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `icon` | ID | **Required** | Reference to an [`sdf_icons:`](../typography_and_icons.md#sdf-icons-sdf_icons) entry. |
| `color` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | `#ffffff` | Solid color, `ColorScheme` gradient, or `{ color_map, source? }`. |
| `direction` | [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) | `VERTICAL` | Gradient sweep axis across icon bounds. |
| `size` | float (`>= 0`) | `0.0` | Rendered icon square size in pixels (`0.0` fits `min(bounds.w, bounds.h)`). |
| `anchor` | [`Anchor`](../layout.md#anchor--align) | `{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }` | Reference point inside parent bounds. |
| `align` | [`Align`](../layout.md#anchor--align) | `CENTER` | Icon alignment relative to `anchor`. |
| `weight` | float (`-4.0..4.0`) | `0.0` | Morphological SDF edge bias (`> 0` thickens strokes, `< 0` thins). |
| `outline_color` | [`Color`](../colors.md#color-formats) | `#000000` | Outer outline color. |
| `outline_width` | float (`0.0..8.0`) | `0.0` | Outer outline thickness in pixels. |
| `glow_color` | [`Color`](../colors.md#color-formats) | `#000000` | Outer glow color. |
| `glow_radius` | float (`0.0..16.0`) | `0.0` | Outer glow falloff radius in pixels. |
| `glow_alpha` | float (`0.0..1.0`) | `0.0` | Peak outer glow opacity multiplier. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

#### `size`
| `size: 14` | `size: 22` | `size: 30` |
| :---: | :---: | :---: |
| <img src="../images/icon_prop_size_sm.webp" width="64" alt="icon size 14"> | <img src="../images/icon_prop_size_md.webp" width="64" alt="icon size 22"> | <img src="../images/icon_prop_size_lg.webp" width="64" alt="icon size 30"> |

#### `weight`
| `weight: -0.8` | `weight: 0.0` (default) | `weight: 1.2` |
| :---: | :---: | :---: |
| <img src="../images/icon_prop_weight_thin.webp" width="64" alt="icon weight thin"> | <img src="../images/icon_prop_size_md.webp" width="64" alt="icon weight normal"> | <img src="../images/icon_prop_weight_bold.webp" width="64" alt="icon weight bold"> |

#### `color`/`direction`, `outline_*`, `glow_*` & `anchor`/`align`
| Gradient `color` + `direction` | `outline_color` + `outline_width` | `glow_color` + `glow_radius` | `anchor` + `align` |
| :---: | :---: | :---: | :---: |
| <img src="../images/icon_prop_gradient.webp" width="64" alt="icon gradient"> | <img src="../images/icon_prop_outline.webp" width="64" alt="icon outline"> | <img src="../images/icon_prop_glow.webp" width="64" alt="icon glow"> | <img src="../images/icon_prop_align.webp" width="64" alt="icon align"> |

---

## Examples

### Glowing Custom SVG Star Badge

<img src="../images/icon_ex_svg_star.webp" width="64" alt="glowing svg icon example">

```yaml
elements:
  light:
    id: led_light
    width: 32
    height: 32
  sdf_icons:
    - id: star_icon
      source: icons/star.svg
  element:
    type: icon
    icon: star_icon
    size: 24
    color: "#ffd54f"
    glow_color: "#ff8f00"
    glow_radius: 2.5
    glow_alpha: 0.55
```
