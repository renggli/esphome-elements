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

| <img src="images/concept_trans_none.webp" width="64" alt="none"> | <img src="images/concept_trans_fade.webp" width="64" alt="fade"> | <img src="images/concept_trans_fade_black.webp" width="64" alt="fade black"> | <img src="images/concept_trans_dissolve.webp" width="64" alt="dissolve"> | <img src="images/concept_trans_checkerboard.webp" width="64" alt="checkerboard"> | <img src="images/concept_trans_pixelate.webp" width="64" alt="pixelate"> |
| :---: | :---: | :---: | :---: | :---: | :---: |
| `none` (default) | `fade` | `fade_black` | `dissolve` | `checkerboard` | `pixelate` |

### Slide, Cover & Reveal

| Family | `left` | `right` | `up` | `down` |
| :--- | :---: | :---: | :---: | :---: |
| **`slide_*`** | <img src="images/concept_trans_slide_left.webp" width="64" alt="slide left"><br>`slide_left` | <img src="images/concept_trans_slide_right.webp" width="64" alt="slide right"><br>`slide_right` | <img src="images/concept_trans_slide_up.webp" width="64" alt="slide up"><br>`slide_up` | <img src="images/concept_trans_slide_down.webp" width="64" alt="slide down"><br>`slide_down` |
| **`cover_*`** | <img src="images/concept_trans_cover_left.webp" width="64" alt="cover left"><br>`cover_left` | <img src="images/concept_trans_cover_right.webp" width="64" alt="cover right"><br>`cover_right` | <img src="images/concept_trans_cover_up.webp" width="64" alt="cover up"><br>`cover_up` | <img src="images/concept_trans_cover_down.webp" width="64" alt="cover down"><br>`cover_down` |
| **`reveal_*`** | <img src="images/concept_trans_reveal_left.webp" width="64" alt="reveal left"><br>`reveal_left` | <img src="images/concept_trans_reveal_right.webp" width="64" alt="reveal right"><br>`reveal_right` | <img src="images/concept_trans_reveal_up.webp" width="64" alt="reveal up"><br>`reveal_up` | <img src="images/concept_trans_reveal_down.webp" width="64" alt="reveal down"><br>`reveal_down` |

### Wipes, Splits & Blinds

| Family | Axis 1 | Axis 2 | Axis 3 | Axis 4 |
| :--- | :---: | :---: | :---: | :---: |
| **Cardinal Wipes** | <img src="images/concept_trans_wipe_left.webp" width="64" alt="wipe left"><br>`wipe_left` | <img src="images/concept_trans_wipe_right.webp" width="64" alt="wipe right"><br>`wipe_right` | <img src="images/concept_trans_wipe_up.webp" width="64" alt="wipe up"><br>`wipe_up` | <img src="images/concept_trans_wipe_down.webp" width="64" alt="wipe down"><br>`wipe_down` |
| **Diagonal Wipes** | <img src="images/concept_trans_wipe_up_left.webp" width="64" alt="wipe up left"><br>`wipe_up_left` | <img src="images/concept_trans_wipe_up_right.webp" width="64" alt="wipe up right"><br>`wipe_up_right` | <img src="images/concept_trans_wipe_down_left.webp" width="64" alt="wipe down left"><br>`wipe_down_left` | <img src="images/concept_trans_wipe_down_right.webp" width="64" alt="wipe down right"><br>`wipe_down_right` |
| **Splits** | <img src="images/concept_trans_split_horizontal_out.webp" width="64" alt="split horizontal out"><br>`split_horizontal_out` | <img src="images/concept_trans_split_horizontal_in.webp" width="64" alt="split horizontal in"><br>`split_horizontal_in` | <img src="images/concept_trans_split_vertical_out.webp" width="64" alt="split vertical out"><br>`split_vertical_out` | <img src="images/concept_trans_split_vertical_in.webp" width="64" alt="split vertical in"><br>`split_vertical_in` |
| **Blinds** | <img src="images/concept_trans_blinds_horizontal.webp" width="64" alt="blinds horizontal"><br>`blinds_horizontal` | <img src="images/concept_trans_blinds_vertical.webp" width="64" alt="blinds vertical"><br>`blinds_vertical` | — | — |

### Geometric, Clock, Zoom & Flip

| Pattern | Out / CW / In | In / CCW / Out |
| :--- | :---: | :---: |
| **Iris** | <img src="images/concept_trans_iris_out.webp" width="64" alt="iris out"><br>`iris_out` | <img src="images/concept_trans_iris_in.webp" width="64" alt="iris in"><br>`iris_in` |
| **Diamond** | <img src="images/concept_trans_diamond_out.webp" width="64" alt="diamond out"><br>`diamond_out` | <img src="images/concept_trans_diamond_in.webp" width="64" alt="diamond in"><br>`diamond_in` |
| **Box** | <img src="images/concept_trans_box_out.webp" width="64" alt="box out"><br>`box_out` | <img src="images/concept_trans_box_in.webp" width="64" alt="box in"><br>`box_in` |
| **Clock** | <img src="images/concept_trans_clock_cw.webp" width="64" alt="clock cw"><br>`clock_cw` | <img src="images/concept_trans_clock_ccw.webp" width="64" alt="clock ccw"><br>`clock_ccw` |
| **Zoom** | <img src="images/concept_trans_zoom_in.webp" width="64" alt="zoom in"><br>`zoom_in` | <img src="images/concept_trans_zoom_out.webp" width="64" alt="zoom out"><br>`zoom_out` |
| **Flip** | <img src="images/concept_trans_flip_horizontal.webp" width="64" alt="flip horizontal"><br>`flip_horizontal` | <img src="images/concept_trans_flip_vertical.webp" width="64" alt="flip vertical"><br>`flip_vertical` |

---

## Easing Curves (`TransitionEasing`)

Used by [`transition_easing`](elements/select.md), [`elements:` `transition_easing`](setup.md#top-level-elements-options), and [`effect`](elements/effect.md) (`easing:`). Each preview animates a `SLIDE_LEFT` transition over `1400ms`:

| Preview | Value | Motion Curve |
| :---: | :--- | :--- |
| <img src="images/concept_easing_linear.webp" width="64" alt="linear"> | `LINEAR` | Constant velocity from `0` to `1` |
| <img src="images/concept_easing_ease_in.webp" width="64" alt="ease in"> | `EASE_IN` | Quadratic acceleration from rest |
| <img src="images/concept_easing_ease_out.webp" width="64" alt="ease out"> | `EASE_OUT` | Quadratic deceleration into rest |
| <img src="images/concept_easing_ease_in_out.webp" width="64" alt="ease in out"> | `EASE_IN_OUT` | Symmetric quadratic ease in and out (default) |
| <img src="images/concept_easing_ease_in_out_cubic.webp" width="64" alt="ease in out cubic"> | `EASE_IN_OUT_CUBIC` | Deeper S-curve acceleration and deceleration |
| <img src="images/concept_easing_ease_out_back.webp" width="64" alt="ease out back"> | `EASE_OUT_BACK` | Subtle overshoot settle at destination |
