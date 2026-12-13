[← Docs](README.md) · **Concepts:** [Setup](setup.md) · **Layout** · [Events](events.md) · [Bindings](bindings.md) · [Colors](colors.md) · [Transitions](transitions.md) · [Fonts & Icons](typography_and_icons.md) · [Canvas](canvas.md) · [Architecture](architecture.md)

# Layout & Positioning

How bounds flow down the element tree, how `anchor` and `align` place standalone elements and overlay layers, and how [`flex`](elements/flex.md), [`overlay`](elements/overlay.md), and [`padding`](elements/padding.md) compose screens.

---

## How Bounds Flow Top-Down

Every element receives a continuous `Rect<float> bounds` rectangle from its parent rather than knowing the physical display dimensions:

1. Root starts with `(0, 0, display_width, display_height)`.
2. [`padding`](elements/padding.md) shrinks `bounds` inward by `top`, `right`, `bottom`, `left` pixel insets.
3. [`flex`](elements/flex.md) (`horizontal`, `vertical`) partitions its main axis among active children and gives each child a slice rectangle.
4. [`overlay`](elements/overlay.md) passes full parent `bounds` to unplaced layers, or computes a tight `width × height` sub-box via `anchor`/`align`/`offset`.
5. [`priority`](elements/priority.md), [`sequence`](elements/sequence.md), and [`random`](elements/random.md) pass full `bounds` to whichever child is currently active (and animate `bounds` during transitions).

Because every widget adapts to arbitrary `bounds`, the exact same [`clock`](elements/clock.md), [`gauge`](elements/gauge.md), or [`weather`](elements/weather.md) block works identically full-screen or inside a split column.

---

## `Anchor` & `Align`

Free-positioned elements ([`text`](elements/text.md), [`icon`](elements/icon.md), [`image`](elements/image.md), placed [`overlay`](elements/overlay.md) children, and [`transform`](elements/transform.md) `pivot`) resolve placement in two steps:

1. **`anchor`** selects a reference point inside parent `bounds`:
   $$\text{anchor\_pos} = \text{bounds.origin} + \text{bounds.size} \times \text{anchor.fraction} + \text{anchor.offset}$$
2. **`align`** selects which point of the child's own bounding box lands on `anchor_pos`.

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Type | Accepted Syntax & Values | Description |
| :---: | :--- | :--- | :--- |
| <img src="images/concept_anchor_align.webp" width="64" alt="anchor and align"> | `Anchor` | `{ fraction: { x, y }, offset: { x, y } }` (plus preset strings on `overlay` children) | `fraction` (`0.0..1.0`, default `{0.5, 0.5}` on standalone elements, `{0.0, 0.0}` on placed `overlay` children) + pixel `offset` (`{0, 0}` default). String presets (`TOP_LEFT`..`BOTTOM_RIGHT`, `TOP`, `BOTTOM`, `LEFT`, `RIGHT`) work on `overlay` children |
| — | `Align` | Enum | `TOP`, `CENTER_VERTICAL`, `BOTTOM`, `LEFT`, `CENTER_HORIZONTAL`, `RIGHT`, `TOP_LEFT`, `TOP_CENTER`, `TOP_RIGHT`, `CENTER_LEFT`, `CENTER`, `CENTER_RIGHT`, `BOTTOM_LEFT`, `BOTTOM_CENTER`, `BOTTOM_RIGHT`, plus `BASELINE`, `BASELINE_LEFT`, `BASELINE_CENTER`, `BASELINE_RIGHT` (`text` only) |

The five reference pips in the preview above are placed directly inside an [`overlay`](elements/overlay.md):

```yaml
type: overlay
elements:
  - type: rectangle
    fill: "#051633"
    border: "#455a64"
  - type: rectangle
    width: 5
    height: 5
    anchor: { fraction: { x: 0.0, y: 0.0 }, offset: { x: 2, y: 2 } }
    align: TOP_LEFT
    fill: "#00e5ff"
    border_radius: 1
  - type: rectangle
    width: 5
    height: 5
    anchor: { fraction: { x: 1.0, y: 0.0 }, offset: { x: -2, y: 2 } }
    align: TOP_RIGHT
    fill: "#69f0ae"
    border_radius: 1
  - type: rectangle
    width: 5
    height: 5
    anchor: CENTER
    align: CENTER
    fill: "#ffffff"
    border_radius: 1
  - type: rectangle
    width: 5
    height: 5
    anchor: { fraction: { x: 0.0, y: 1.0 }, offset: { x: 2, y: -2 } }
    align: BOTTOM_LEFT
    fill: "#ffd54f"
    border_radius: 1
  - type: rectangle
    width: 5
    height: 5
    anchor: { fraction: { x: 1.0, y: 1.0 }, offset: { x: -2, y: -2 } }
    align: BOTTOM_RIGHT
    fill: "#ff7043"
    border_radius: 1
```

---

## Flex Distribution

[`flex`](elements/flex.md) (and its [`horizontal`](elements/flex.md) / [`vertical`](elements/flex.md) shorthands) allocates main-axis space across active children (skipping inactive children when `collapse_inactive: true`):

1. Reserve `gap` pixels between adjacent laid-out items and assign each child its initial `flex_basis` (defaults to `0`).
2. Compute remaining main-axis space:
   - **Positive leftover space**: Distribute proportionally to `flex_grow` (default `1.0`, or `0.0` when `flex_basis` is set). If total `flex_grow == 0`, apply `justify_content` (`START`, `CENTER`, `END`, `SPACE_BETWEEN`, `SPACE_AROUND`, `SPACE_EVENLY`).
   - **Negative overflow**: Shrink children proportionally to `flex_shrink` (default `1.0`), clamped at `0`.

See [`flex`](elements/flex.md) for visual demonstrations of every sizing and justification option.

---

## Overlay Stacking vs. Sub-Box Placement

In [`overlay`](elements/overlay.md):
- Unplaced children (`NORMAL` blend, `alpha: 1.0`, no `width`/`height`/`anchor`/`align`/`offset`) draw straight onto the parent `Canvas` with **zero** offscreen buffer allocation.
- Placed sub-boxes compute a clipped child rectangle inside parent bounds (`width`/`height` defaulting to parent dimensions) and support `alpha` and [`BlendMode`](colors.md#blend-modes-blendmode) compositing through a pooled layer.

---

## Margins (`padding`)

Use [`padding`](elements/padding.md) whenever a child needs breathing room inside a border, progress bar track, or screen edge (`all`, `horizontal`, `vertical`, `top`, `right`, `bottom`, `left`).
