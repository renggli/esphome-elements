[← Docs](../README.md) · **Layout** · Inherits: [`ContainerElement`](container.md)

# Overlay (`type: overlay`)

Stacks children in declaration order (back to front). Full-bounds `NORMAL` layers at `alpha: 1.0` draw straight onto the parent `Canvas` with zero offscreen allocation; placed sub-boxes (`width`/`height` + `anchor`/`align`/`offset`), custom `alpha`, and [`BlendMode`](../colors.md#blend-modes-blendmode) layers composite cleanly through pooled `RGBA8888_PREMUL` layers.

Reports active according to [`active_mode`](container.md) (`ANY` by default).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`ContainerElement`](container.md)
- **YAML `type:`:** `overlay`
<!-- END:GENERATED_INHERITANCE -->

## Properties

Overlay adds no container-level properties beyond [`ContainerElement`](container.md).

<!-- BEGIN:GENERATED_PROPS -->
_This element adds no properties beyond those inherited from its parent class._
<!-- END:GENERATED_PROPS -->

### Per-Child Layer Fields

Attach these optional compositing or sub-box placement fields directly onto any child entry inside `elements:`:

<!-- BEGIN:GENERATED_SUBPROPS:overlay_item -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `blend_mode` | [`BlendMode`](../colors.md#blend-modes-blendmode) | `NORMAL` | Porter-Duff / photographic compositing mode used for this layer. |
| `alpha` | [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) (`0.0..1.0`) | `1.0` | Static or dynamic layer opacity (clamped `0.0..1.0`). |
| `width` | int (`>= 1`) | parent width | Placed sub-box width in pixels (triggers offscreen clip/placement). |
| `height` | int (`>= 1`) | parent height | Placed sub-box height in pixels (triggers offscreen clip/placement). |
| `anchor` | [`Anchor`](../layout.md#anchor--align) / preset string | `{0.0, 0.0}` | Reference point inside parent bounds (`TOP_LEFT`..`BOTTOM_RIGHT`, `TOP`, `BOTTOM`, `LEFT`, `RIGHT`, or `{ fraction, offset }`). |
| `align` | [`Align`](../layout.md#anchor--align) | `TOP_LEFT` (or preset) | Sub-box point aligned onto `anchor`. |
| `offset` | `{ x: int, y: int }` | `{0, 0}` | Pixel offset convenience shorthand added to `anchor.offset`. |
<!-- END:GENERATED_SUBPROPS:overlay_item -->

### Property Visuals

See [`BlendMode`](../colors.md#blend-modes-blendmode) for animated previews of `NORMAL`, `ADD`, `SCREEN`, `MULTIPLY`, `LIGHTEN`, and `DARKEN`.

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/overlay_prop_stack.webp" width="64" alt="overlay stack"> | Layer stacking order | Paints `elements` back-to-front cleanly within the shared parent bounds. |
| <img src="../images/overlay_prop_placement.webp" width="64" alt="overlay placement"> | Sub-box placement (`width`, `height`, `anchor`, `align`, `offset`) | Positions corner pips and pinned status bars inside the overlay without extra `padding` wrappers. |
| <img src="../images/overlay_prop_alpha_full.webp" width="64" alt="alpha 1.0"> | `alpha: 1.0` | Fully opaque top layer (default). |
| <img src="../images/overlay_prop_alpha_half.webp" width="64" alt="alpha 0.45"> | `alpha: 0.45` | Half-transparent offscreen layer revealing layers underneath. |
| <img src="../images/overlay_prop_alpha_wave.webp" width="64" alt="alpha wave"> | `alpha:` (`wave:` sine) | Smoothly pulses the overlaid layer opacity over time. |

---

## Examples

### Wave Backdrop + Padded Card

<img src="../images/overlay_ex_card.webp" width="64" alt="overlay card example">

```yaml
# Stack a full-screen wave_animation beneath a padded rounded card and crisp white centered text.
type: overlay
elements:
  - type: wave_animation
    color_scheme:
      type: gradient
      from: "#241800"
      to: "#ff8f00"
  - type: padding
    vertical: 6
    horizontal: 3
    element:
      type: rectangle
      fill: "#0d1b2a"
      border: "#4fc3f7"
      border_width: 1
      border_radius: 5
  - type: text
    font: font_roboto_sdf
    font_size: 7
    color: "#ffffff"
    text: "OVRL"
```

### Screen-Blended Badge & Status Strip

<img src="../images/overlay_ex_badge.webp" width="64" alt="overlay badge example">

```yaml
# Use width, height, anchor, align, and blend_mode: SCREEN to pin a notification pip and bottom strip.
type: overlay
elements:
  - type: rectangle
    fill: "#051633"
  - type: text
    font: stroke
    font_size: 9
    color: "#ffffff"
    text: "PIP"
  - type: rectangle
    width: 4
    height: 4
    anchor: { fraction: { x: 1.0, y: 0.0 }, offset: { x: -2, y: 2 } }
    align: TOP_RIGHT
    fill: "#ff5252"
    border_radius: 1
    blend_mode: screen
    alpha: 0.9
  - type: rectangle
    height: 2
    anchor: BOTTOM
    fill: "#00e5ff"
```
