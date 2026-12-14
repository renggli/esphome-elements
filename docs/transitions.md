[← Docs](README.md) · **Concepts:** [Setup](setup.md) · [Layout](layout.md) · [Events](events.md) · [Bindings](bindings.md) · [Colors](colors.md) · **Transitions** · [Fonts & Icons](typography_and_icons.md) · [Canvas](canvas.md) · [Architecture](architecture.md)

# Transitions & Easing

All 43 animated `TransitionType` effects (plus `none`) and 6 `TransitionEasing` curves used by [`SelectElement`](elements/select.md) (`priority`, `sequence`, `random`), [`Effect`](elements/effect.md), and [`elements:`](setup.md#top-level-elements-options) power-on/power-off lifecycle transitions.

---

## Transition Types (`TransitionType`)

Both outgoing (`A`) and incoming (`B`) elements stay live while transitioning. Each preview cycles `1s` on `A` → `2s` transition to `B` → `1s` on `B` → `2s` reversed return to `A` (`none` cuts immediately at the same switch points):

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

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Transition | Description |
| :---: | :--- | :--- |
| <img src="images/concept_trans_none.webp" width="64" alt="none"> | `none` | Instant cut with no animation (default) |
| <img src="images/concept_trans_fade.webp" width="64" alt="fade"> | `fade` | Linear-light cross-fade between outgoing and incoming screens |
| <img src="images/concept_trans_fade_black.webp" width="64" alt="fade black"> | `fade_black` | Fades outgoing screen to black, then fades incoming screen in |
| <img src="images/concept_trans_dissolve.webp" width="64" alt="dissolve"> | `dissolve` | Pseudo-random pixel-by-pixel dissolve across the display |
| <img src="images/concept_trans_checkerboard.webp" width="64" alt="checkerboard"> | `checkerboard` | Alternating 2-phase checkerboard pixel reveal |
| <img src="images/concept_trans_pixelate.webp" width="64" alt="pixelate"> | `pixelate` | Coarsens pixels toward blocks mid-transition and resolves into incoming |

### Slide, Cover & Reveal

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Transition | Description |
| :---: | :--- | :--- |
| <img src="images/concept_trans_slide_left.webp" width="64" alt="slide left"> | `slide_left` | Pushes outgoing out left as incoming enters from right |
| <img src="images/concept_trans_slide_right.webp" width="64" alt="slide right"> | `slide_right` | Pushes outgoing out right as incoming enters from left |
| <img src="images/concept_trans_slide_up.webp" width="64" alt="slide up"> | `slide_up` | Pushes outgoing out top as incoming enters from bottom |
| <img src="images/concept_trans_slide_down.webp" width="64" alt="slide down"> | `slide_down` | Pushes outgoing out bottom as incoming enters from top |
| <img src="images/concept_trans_cover_left.webp" width="64" alt="cover left"> | `cover_left` | Incoming slides in from right over stationary outgoing |
| <img src="images/concept_trans_cover_right.webp" width="64" alt="cover right"> | `cover_right` | Incoming slides in from left over stationary outgoing |
| <img src="images/concept_trans_cover_up.webp" width="64" alt="cover up"> | `cover_up` | Incoming slides in from bottom over stationary outgoing |
| <img src="images/concept_trans_cover_down.webp" width="64" alt="cover down"> | `cover_down` | Incoming slides in from top over stationary outgoing |
| <img src="images/concept_trans_reveal_left.webp" width="64" alt="reveal left"> | `reveal_left` | Outgoing slides out left to uncover stationary incoming |
| <img src="images/concept_trans_reveal_right.webp" width="64" alt="reveal right"> | `reveal_right` | Outgoing slides out right to uncover stationary incoming |
| <img src="images/concept_trans_reveal_up.webp" width="64" alt="reveal up"> | `reveal_up` | Outgoing slides out top to uncover stationary incoming |
| <img src="images/concept_trans_reveal_down.webp" width="64" alt="reveal down"> | `reveal_down` | Outgoing slides out bottom to uncover stationary incoming |

### Wipes, Splits & Blinds

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Transition | Description |
| :---: | :--- | :--- |
| <img src="images/concept_trans_wipe_left.webp" width="64" alt="wipe left"> | `wipe_left` | Reveals incoming from right to left across a moving boundary |
| <img src="images/concept_trans_wipe_right.webp" width="64" alt="wipe right"> | `wipe_right` | Reveals incoming from left to right across a moving boundary |
| <img src="images/concept_trans_wipe_up.webp" width="64" alt="wipe up"> | `wipe_up` | Reveals incoming from bottom to top across a moving boundary |
| <img src="images/concept_trans_wipe_down.webp" width="64" alt="wipe down"> | `wipe_down` | Reveals incoming from top to bottom across a moving boundary |
| <img src="images/concept_trans_wipe_up_left.webp" width="64" alt="wipe up left"> | `wipe_up_left` | Diagonal wipe moving toward top-left |
| <img src="images/concept_trans_wipe_up_right.webp" width="64" alt="wipe up right"> | `wipe_up_right` | Diagonal wipe moving toward top-right |
| <img src="images/concept_trans_wipe_down_left.webp" width="64" alt="wipe down left"> | `wipe_down_left` | Diagonal wipe moving toward bottom-left |
| <img src="images/concept_trans_wipe_down_right.webp" width="64" alt="wipe down right"> | `wipe_down_right` | Diagonal wipe moving toward bottom-right |
| <img src="images/concept_trans_split_horizontal_out.webp" width="64" alt="split horizontal out"> | `split_horizontal_out` | Opens horizontally outward from center vertical axis |
| <img src="images/concept_trans_split_horizontal_in.webp" width="64" alt="split horizontal in"> | `split_horizontal_in` | Closes horizontally inward from left and right edges |
| <img src="images/concept_trans_split_vertical_out.webp" width="64" alt="split vertical out"> | `split_vertical_out` | Opens vertically outward from center horizontal axis |
| <img src="images/concept_trans_split_vertical_in.webp" width="64" alt="split vertical in"> | `split_vertical_in` | Closes vertically inward from top and bottom edges |
| <img src="images/concept_trans_blinds_horizontal.webp" width="64" alt="blinds horizontal"> | `blinds_horizontal` | Multi-slat horizontal Venetian blinds sweep |
| <img src="images/concept_trans_blinds_vertical.webp" width="64" alt="blinds vertical"> | `blinds_vertical` | Multi-slat vertical Venetian blinds sweep |

### Geometric, Clock, Zoom & Flip

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Transition | Description |
| :---: | :--- | :--- |
| <img src="images/concept_trans_iris_out.webp" width="64" alt="iris out"> | `iris_out` | Expanding circular aperture from center |
| <img src="images/concept_trans_iris_in.webp" width="64" alt="iris in"> | `iris_in` | Shrinking circular aperture toward center |
| <img src="images/concept_trans_diamond_out.webp" width="64" alt="diamond out"> | `diamond_out` | Expanding diamond aperture from center |
| <img src="images/concept_trans_diamond_in.webp" width="64" alt="diamond in"> | `diamond_in` | Shrinking diamond aperture toward center |
| <img src="images/concept_trans_box_out.webp" width="64" alt="box out"> | `box_out` | Expanding axis-aligned rectangle from center |
| <img src="images/concept_trans_box_in.webp" width="64" alt="box in"> | `box_in` | Shrinking axis-aligned rectangle toward center |
| <img src="images/concept_trans_clock_cw.webp" width="64" alt="clock cw"> | `clock_cw` | Clockwise radial sweep from 12 o'clock |
| <img src="images/concept_trans_clock_ccw.webp" width="64" alt="clock ccw"> | `clock_ccw` | Counter-clockwise radial sweep from 12 o'clock |
| <img src="images/concept_trans_zoom_in.webp" width="64" alt="zoom in"> | `zoom_in` | Zooms incoming inward from center while cross-fading |
| <img src="images/concept_trans_zoom_out.webp" width="64" alt="zoom out"> | `zoom_out` | Zooms outgoing outward while revealing incoming |
| <img src="images/concept_trans_flip_horizontal.webp" width="64" alt="flip horizontal"> | `flip_horizontal` | 3D-perspective horizontal card flip around vertical axis |
| <img src="images/concept_trans_flip_vertical.webp" width="64" alt="flip vertical"> | `flip_vertical` | 3D-perspective vertical card flip around horizontal axis |

---

## Easing Curves (`TransitionEasing`)

Used by [`transition_easing`](elements/select.md), [`elements:` `transition_easing`](setup.md#top-level-elements-options), and [`effect`](elements/effect.md) (`easing:`). Each preview animates a `SLIDE_LEFT` transition over `1400ms`:

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Value | Motion Curve |
| :---: | :--- | :--- |
| <img src="images/concept_easing_linear.webp" width="64" alt="linear"> | `LINEAR` | Constant velocity from `0` to `1` |
| <img src="images/concept_easing_ease_in.webp" width="64" alt="ease in"> | `EASE_IN` | Quadratic acceleration from rest |
| <img src="images/concept_easing_ease_out.webp" width="64" alt="ease out"> | `EASE_OUT` | Quadratic deceleration into rest |
| <img src="images/concept_easing_ease_in_out.webp" width="64" alt="ease in out"> | `EASE_IN_OUT` | Symmetric quadratic ease in and out (default) |
| <img src="images/concept_easing_ease_in_out_cubic.webp" width="64" alt="ease in out cubic"> | `EASE_IN_OUT_CUBIC` | Deeper S-curve acceleration and deceleration |
| <img src="images/concept_easing_ease_out_back.webp" width="64" alt="ease out back"> | `EASE_OUT_BACK` | Subtle overshoot settle at destination |
