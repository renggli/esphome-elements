[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Positioning & Screen Transitions

> **Concept Guide** — Explains `anchor` / `align` geometry used by [`text`](text_and_icons.md#text-element-type-text), [`icon`](text_and_icons.md#icon-element-type-icon), [`image`](media_and_widgets.md#image-element-type-image), [`overlay`](layout_and_selection.md#overlay-container-type-overlay), and [`transform`](delegates.md#transform-delegate-type-transform), plus all 43 animated `TransitionType` effects (and `none`) and `TransitionEasing` curves used by [`elements:`](setup.md#top-level-elements-options) and [`priority` / `sequence` / `random`](layout_and_selection.md#selection-containers-type-priority-sequence-random).

---

## Positioning (`anchor` & `align`)

Free-positioned elements resolve placement in two steps: `anchor:` selects a point inside the parent `bounds`, and `align:` selects which point of the child box lands on that `anchor`:

$$\text{anchor\_pos} = \text{bounds.origin} + \text{bounds.size} \times \text{anchor.fraction} + \text{anchor.offset}$$

| Preview | Option | Accepted Syntax & Values | Description |
| :---: | :--- | :--- | :--- |
| <img src="images/anchor_align.webp" width="64" alt="anchor and align"> | `anchor` | `{ fraction: { x, y }, offset: { x, y } }` (or preset string on [`overlay`](layout_and_selection.md#overlay-container-type-overlay) children) | Point inside parent bounds (default `{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }` on standalone elements; `{0.0, 0.0}` on placed `overlay` children). String shorthands (`TOP_LEFT`..`BOTTOM_RIGHT`, `TOP`, `BOTTOM`, `LEFT`, `RIGHT`) apply to `overlay` children only |
| — | `align` | Enum | Point on the child aligned onto `anchor` (default `CENTER`): `TOP`, `CENTER_VERTICAL`, `BOTTOM`, `LEFT`, `CENTER_HORIZONTAL`, `RIGHT`, `TOP_LEFT`, `TOP_CENTER`, `TOP_RIGHT`, `CENTER_LEFT`, `CENTER`, `CENTER_RIGHT`, `BOTTOM_LEFT`, `BOTTOM_CENTER`, `BOTTOM_RIGHT`, plus `BASELINE`, `BASELINE_LEFT`, `BASELINE_CENTER`, `BASELINE_RIGHT` (`text` only) |

The five colored pips in the preview above are placed directly with `overlay`:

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
```

---

## Screen Transitions (`TransitionType`)

Both outgoing (`A`) and incoming (`B`) elements stay live while transitioning across screens in [`priority` / `sequence` / `random`](layout_and_selection.md#selection-containers-type-priority-sequence-random) or on [`elements.enable` / `elements.disable`](setup.md#power-lifecycle-actions--conditions). Each preview cycles `1s` on `A` → `2s` transition to `B` → `1s` on `B` → `2s` reversed return to `A` (`none` cuts immediately at the same switch points over the same `6s` loop).

```yaml
type: sequence
transition: iris_out
transition_duration: 600ms
transition_easing: ease_in_out_cubic
reverse_on_prev: true # plays iris_in when stepping backward with elements.prev
elements:
  - type: meatballs_animation
  - type: wave_animation
```

### Fade, Dissolve & Retro Effects

| <img src="images/trans_none.webp" width="64" alt="none"> | <img src="images/trans_fade.webp" width="64" alt="fade"> | <img src="images/trans_fade_black.webp" width="64" alt="fade black"> | <img src="images/trans_dissolve.webp" width="64" alt="dissolve"> | <img src="images/trans_checkerboard.webp" width="64" alt="checkerboard"> | <img src="images/trans_pixelate.webp" width="64" alt="pixelate"> |
| :---: | :---: | :---: | :---: | :---: | :---: |
| `none` (default) | `fade` | `fade_black` | `dissolve` | `checkerboard` | `pixelate` |

### Slide, Cover & Reveal

| Directional Family | `left` | `right` | `up` | `down` |
| :--- | :---: | :---: | :---: | :---: |
| **`slide_*`** | <img src="images/trans_slide_left.webp" width="64" alt="slide left"><br>`slide_left` | <img src="images/trans_slide_right.webp" width="64" alt="slide right"><br>`slide_right` | <img src="images/trans_slide_up.webp" width="64" alt="slide up"><br>`slide_up` | <img src="images/trans_slide_down.webp" width="64" alt="slide down"><br>`slide_down` |
| **`cover_*`** | <img src="images/trans_cover_left.webp" width="64" alt="cover left"><br>`cover_left` | <img src="images/trans_cover_right.webp" width="64" alt="cover right"><br>`cover_right` | <img src="images/trans_cover_up.webp" width="64" alt="cover up"><br>`cover_up` | <img src="images/trans_cover_down.webp" width="64" alt="cover down"><br>`cover_down` |
| **`reveal_*`** | <img src="images/trans_reveal_left.webp" width="64" alt="reveal left"><br>`reveal_left` | <img src="images/trans_reveal_right.webp" width="64" alt="reveal right"><br>`reveal_right` | <img src="images/trans_reveal_up.webp" width="64" alt="reveal up"><br>`reveal_up` | <img src="images/trans_reveal_down.webp" width="64" alt="reveal down"><br>`reveal_down` |

### Wipes, Splits & Blinds

| Wipe Effect | Axis 1 | Axis 2 | Axis 3 | Axis 4 |
| :--- | :---: | :---: | :---: | :---: |
| **Cardinal Wipes** | <img src="images/trans_wipe_left.webp" width="64" alt="wipe left"><br>`wipe_left` | <img src="images/trans_wipe_right.webp" width="64" alt="wipe right"><br>`wipe_right` | <img src="images/trans_wipe_up.webp" width="64" alt="wipe up"><br>`wipe_up` | <img src="images/trans_wipe_down.webp" width="64" alt="wipe down"><br>`wipe_down` |
| **Diagonal Wipes** | <img src="images/trans_wipe_up_left.webp" width="64" alt="wipe up left"><br>`wipe_up_left` | <img src="images/trans_wipe_up_right.webp" width="64" alt="wipe up right"><br>`wipe_up_right` | <img src="images/trans_wipe_down_left.webp" width="64" alt="wipe down left"><br>`wipe_down_left` | <img src="images/trans_wipe_down_right.webp" width="64" alt="wipe down right"><br>`wipe_down_right` |
| **Splits** | <img src="images/trans_split_horizontal_out.webp" width="64" alt="split horizontal out"><br>`split_horizontal_out` | <img src="images/trans_split_horizontal_in.webp" width="64" alt="split horizontal in"><br>`split_horizontal_in` | <img src="images/trans_split_vertical_out.webp" width="64" alt="split vertical out"><br>`split_vertical_out` | <img src="images/trans_split_vertical_in.webp" width="64" alt="split vertical in"><br>`split_vertical_in` |
| **Blinds** | <img src="images/trans_blinds_horizontal.webp" width="64" alt="blinds horizontal"><br>`blinds_horizontal` | <img src="images/trans_blinds_vertical.webp" width="64" alt="blinds vertical"><br>`blinds_vertical` | — | — |

### Geometric, Clock, Zoom & Flip

| Pattern | Out / CW / In | In / CCW / Out |
| :--- | :---: | :---: |
| **Iris** | <img src="images/trans_iris_out.webp" width="64" alt="iris out"><br>`iris_out` | <img src="images/trans_iris_in.webp" width="64" alt="iris in"><br>`iris_in` |
| **Diamond** | <img src="images/trans_diamond_out.webp" width="64" alt="diamond out"><br>`diamond_out` | <img src="images/trans_diamond_in.webp" width="64" alt="diamond in"><br>`diamond_in` |
| **Box** | <img src="images/trans_box_out.webp" width="64" alt="box out"><br>`box_out` | <img src="images/trans_box_in.webp" width="64" alt="box in"><br>`box_in` |
| **Clock** | <img src="images/trans_clock_cw.webp" width="64" alt="clock cw"><br>`clock_cw` | <img src="images/trans_clock_ccw.webp" width="64" alt="clock ccw"><br>`clock_ccw` |
| **Zoom** | <img src="images/trans_zoom_in.webp" width="64" alt="zoom in"><br>`zoom_in` | <img src="images/trans_zoom_out.webp" width="64" alt="zoom out"><br>`zoom_out` |
| **Flip** | <img src="images/trans_flip_horizontal.webp" width="64" alt="flip horizontal"><br>`flip_horizontal` | <img src="images/trans_flip_vertical.webp" width="64" alt="flip vertical"><br>`flip_vertical` |

---

## Easing Curves (`TransitionEasing`)

Used by [`transition_easing`](layout_and_selection.md#selection-containers-type-priority-sequence-random) and [`effect`](delegates.md#effect-delegate-type-effect) (`easing:`):

| Value | Motion Curve |
| :--- | :--- |
| `LINEAR` | Constant velocity from `0` to `1` |
| `EASE_IN` | Quadratic acceleration from rest |
| `EASE_OUT` | Quadratic deceleration into rest |
| `EASE_IN_OUT` | Symmetric quadratic ease in and out (default) |
| `EASE_IN_OUT_CUBIC` | Deeper S-curve acceleration and deceleration |
| `EASE_OUT_BACK` | Subtle overshoot settle at destination |
