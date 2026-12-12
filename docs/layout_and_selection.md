[← Back to README](../README.md)

# Layouts, Selection & Transitions

Compose arbitrary multi-region dashboards (`flex`, `horizontal`, `vertical`, `overlay`), rotate or preempt screens (`priority`, `sequence`, `random`), and apply 44 smooth transitions cleanly across children or component power toggles.

---

## Composition Containers

All composition elements arrange a required `elements:` list and roll up activeness and completion states across their children:

### Shared Composition Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `elements` | list[Element] | **Required** | Child elements rendered in declared order |
| `active_mode` | enum | container default | `ALWAYS`, `ANY` (default `overlay`), `ALL` (default `flex`/`horizontal`/`vertical`), or `NEVER` |
| `complete_mode` | enum | `ALL` | Child `on_complete` aggregation: `ALL` (every completing active child), `ANY` (first completing child), or `NEVER` |

### Flex Containers (`flex`, `horizontal`, `vertical`)

`horizontal` is shorthand for `flex` with `direction: ROW`; `vertical` is shorthand for `direction: COLUMN`.

| Preview | Mode | Description |
| :---: | :--- | :--- |
| <img src="../assets/previews/comp_horizontal.png" width="64" alt="horizontal"> | **Horizontal (`ROW`)** | Equal columns separated by `gap` |
| <img src="../assets/previews/comp_vertical.png" width="64" alt="vertical"> | **Vertical (`COLUMN`)** | Equal stacked rows |
| <img src="../assets/previews/comp_weights.png" width="64" alt="flex weights"> | **Flex weights** | Proportional `flex: 1 : 2 : 1` distribution |
| <img src="../assets/previews/comp_fixed_grow.png" width="64" alt="fixed plus grow"> | **Header + body** | Fixed `flex_basis: 10` header + growing `flex: 1` body |
| <img src="../assets/previews/comp_justify_center.png" width="64" alt="justify center"> | **Centered items** | `justify_content: CENTER` over leftover axis space |
| <img src="../assets/previews/comp_space_between.png" width="64" alt="space between"> | **Space between** | `justify_content: SPACE_BETWEEN` edge alignment |

| Container Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `direction` | enum | `ROW` | `ROW` or `COLUMN` (`flex` only) |
| `gap` | int (`>= 0`) | `0` | Spacing in pixels between adjacent active children |
| `justify_content` | enum | `START` | Main-axis leftover space distribution: `START`, `CENTER`, `END`, `SPACE_BETWEEN`, `SPACE_AROUND`, `SPACE_EVENLY` |
| `collapse_inactive` | boolean | `true` | Omitting inactive children (`false` preserves their allocated slot blank) |

Direct children of `flex`, `horizontal`, and `vertical` accept optional CSS-like sizing fields:

| Child Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `flex_basis` | int (`>= 0`) | `0` | Base main-axis size in pixels |
| `flex_grow` | float (`>= 0`) | `1.0` (or `0.0` if `flex_basis` set) | Weight sharing remaining positive space |
| `flex_shrink` | float (`>= 0`) | `1.0` | Proportional shrink factor when children overflow container size |
| `flex` | float (`>= 0`) | — | Shorthand setting `flex_grow` with `flex_basis: 0` (mutually exclusive with `flex_grow`) |

### Overlay Container (`type: overlay`)

Stacks children in paint order. When all layers use `blend_mode: NORMAL`, `alpha: 1.0`, and full bounds, children draw directly with zero off-screen buffer allocation.

| Preview | Feature | Description |
| :---: | :--- | :--- |
| <img src="../assets/previews/comp_overlay.png" width="64" alt="overlay stack"> | **Stacked layers** | Full-bounds stack (`wave_animation` + `padding` + `rectangle` + `text`) |
| <img src="../assets/previews/comp_overlay_placement.png" width="64" alt="overlay placement"> | **Sub-box placement** | Corner pip (`width: 4, height: 4, anchor: TOP_RIGHT`) + bottom status strip |

Per-child `overlay` layer options:

| Child Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `blend_mode` | enum | `NORMAL` | `NORMAL`, `ADD`, `SCREEN`, `MULTIPLY`, `LIGHTEN`, `DARKEN` |
| `alpha` | float (`0.0..1.0`) | `1.0` | Layer opacity applied via pooled `RGBA8888_PREMUL` surface |
| `width` / `height` | int (`>= 1`) | parent size | Optional placed sub-box width / height inside container bounds |
| `anchor` | Anchor | `{0.5, 0.5}` | Reference anchor for placed sub-box |
| `align` | Align | `CENTER` | Sub-box alignment relative to `anchor` |
| `offset` | `{x: int, y: int}` | `{0, 0}` | Convenience pixel offset added to `anchor` |

#### Overlay Blend Modes

| `NORMAL` | `ADD` | `SCREEN` | `MULTIPLY` | `LIGHTEN` | `DARKEN` |
| :---: | :---: | :---: | :---: | :---: | :---: |
| <img src="../assets/previews/blend_normal.png" width="64" alt="normal"> | <img src="../assets/previews/blend_add.png" width="64" alt="add"> | <img src="../assets/previews/blend_screen.png" width="64" alt="screen"> | <img src="../assets/previews/blend_multiply.png" width="64" alt="multiply"> | <img src="../assets/previews/blend_lighten.png" width="64" alt="lighten"> | <img src="../assets/previews/blend_darken.png" width="64" alt="darken"> |

---

## Selection Containers (`priority`, `sequence`, `random`)

Show one active child at a time, automatically skipping inactive children (`is_active() == false`):

- **`priority`**: Always shows the first active child in declaration order (ideal top-level container so alarms override a carousel).
- **`sequence`**: Advances cyclically through active children.
- **`random`**: Picks uniformly among active children without repeating recently shown entries until exhausted.

| Attribute | Type | Default | Supported On | Description |
| :--- | :--- | :--- | :--- | :--- |
| `elements` | list[Element] | **Required** | `priority`, `sequence`, `random` | Candidate screens |
| `auto_advance` | boolean | `true` | `sequence`, `random` | Advance automatically on child `on_complete` |
| `transition` | TransitionType | `NONE` | `priority`, `sequence`, `random` | Screen change visual effect |
| `transition_duration` | time | `300ms` | `priority`, `sequence`, `random` | Transition duration |
| `transition_easing` | TransitionEasing | `EASE_IN_OUT` | `priority`, `sequence`, `random` | `LINEAR`, `EASE_IN`, `EASE_OUT`, `EASE_IN_OUT`, `EASE_IN_OUT_CUBIC`, `EASE_OUT_BACK` |
| `reverse_on_prev` | boolean | `true` | `sequence`, `random` | Play inverse directional/in-out transition on `elements.prev` |
| `on_change` | Automation | — | `priority`, `sequence`, `random` | Runs when active child index changes (`int from_index`, `int to_index`) |

### Navigation Actions

| Action | Fields | Behavior |
| :--- | :--- | :--- |
| `elements.next` | `id` (Required), `transition` (Optional) | Advances `sequence` / `random` to next active element |
| `elements.prev` | `id` (Required), `transition` (Optional) | Steps backward (`sequence` index or `random` history stack) |
| `elements.select` | `id` (Required), `index` or `element`, `transition` (Optional) | Jumps directly to an element (supports `priority`, `sequence`, `random`) |
| `elements.randomize` | `id` (Required), `clear`, `advance`, `element`/`elements`, `transition` | Resets random history and optional pinned-priority queue on `random` |

---

## Screen Transitions (44 Effects)

Both outgoing and incoming screens stay live during transitions (`select` containers as well as `enable_transition`/`disable_transition`):

### Fade, Dissolve & Retro Effects

| <img src="../assets/previews/trans_fade.webp" width="64" alt="fade"> | <img src="../assets/previews/trans_fade_black.webp" width="64" alt="fade black"> | <img src="../assets/previews/trans_dissolve.webp" width="64" alt="dissolve"> | <img src="../assets/previews/trans_checkerboard.webp" width="64" alt="checkerboard"> | <img src="../assets/previews/trans_pixelate.webp" width="64" alt="pixelate"> |
| :---: | :---: | :---: | :---: | :---: |
| `fade` | `fade_black` | `dissolve` | `checkerboard` | `pixelate` |

### Slide, Cover & Reveal

| Directional Base | `left` | `right` | `up` | `down` |
| :--- | :---: | :---: | :---: | :---: |
| **`slide_*`** | <img src="../assets/previews/trans_slide_left.webp" width="64" alt="slide left"><br>`slide_left` | <img src="../assets/previews/trans_slide_right.webp" width="64" alt="slide right"><br>`slide_right` | <img src="../assets/previews/trans_slide_up.webp" width="64" alt="slide up"><br>`slide_up` | <img src="../assets/previews/trans_slide_down.webp" width="64" alt="slide down"><br>`slide_down` |
| **`cover_*`** | <img src="../assets/previews/trans_cover_left.webp" width="64" alt="cover left"><br>`cover_left` | <img src="../assets/previews/trans_cover_right.webp" width="64" alt="cover right"><br>`cover_right` | <img src="../assets/previews/trans_cover_up.webp" width="64" alt="cover up"><br>`cover_up` | <img src="../assets/previews/trans_cover_down.webp" width="64" alt="cover down"><br>`cover_down` |
| **`reveal_*`** | <img src="../assets/previews/trans_reveal_left.webp" width="64" alt="reveal left"><br>`reveal_left` | <img src="../assets/previews/trans_reveal_right.webp" width="64" alt="reveal right"><br>`reveal_right` | <img src="../assets/previews/trans_reveal_up.webp" width="64" alt="reveal up"><br>`reveal_up` | <img src="../assets/previews/trans_reveal_down.webp" width="64" alt="reveal down"><br>`reveal_down` |

### Wipes, Splits & Blinds

| Wipe Effect | Axis 1 | Axis 2 | Axis 3 | Axis 4 |
| :--- | :---: | :---: | :---: | :---: |
| **Cardinal Wipes** | <img src="../assets/previews/trans_wipe_left.webp" width="64" alt="wipe left"><br>`wipe_left` | <img src="../assets/previews/trans_wipe_right.webp" width="64" alt="wipe right"><br>`wipe_right` | <img src="../assets/previews/trans_wipe_up.webp" width="64" alt="wipe up"><br>`wipe_up` | <img src="../assets/previews/trans_wipe_down.webp" width="64" alt="wipe down"><br>`wipe_down` |
| **Diagonal Wipes** | <img src="../assets/previews/trans_wipe_up_left.webp" width="64" alt="wipe up left"><br>`wipe_up_left` | <img src="../assets/previews/trans_wipe_up_right.webp" width="64" alt="wipe up right"><br>`wipe_up_right` | <img src="../assets/previews/trans_wipe_down_left.webp" width="64" alt="wipe down left"><br>`wipe_down_left` | <img src="../assets/previews/trans_wipe_down_right.webp" width="64" alt="wipe down right"><br>`wipe_down_right` |
| **Splits** | <img src="../assets/previews/trans_split_horizontal_out.webp" width="64" alt="split horizontal out"><br>`split_horizontal_out` | <img src="../assets/previews/trans_split_horizontal_in.webp" width="64" alt="split horizontal in"><br>`split_horizontal_in` | <img src="../assets/previews/trans_split_vertical_out.webp" width="64" alt="split vertical out"><br>`split_vertical_out` | <img src="../assets/previews/trans_split_vertical_in.webp" width="64" alt="split vertical in"><br>`split_vertical_in` |
| **Blinds** | <img src="../assets/previews/trans_blinds_horizontal.webp" width="64" alt="blinds horizontal"><br>`blinds_horizontal` | <img src="../assets/previews/trans_blinds_vertical.webp" width="64" alt="blinds vertical"><br>`blinds_vertical` | — | — |

### Geometric, Clock, Zoom & Flip

| Pattern | Out / CW / In | In / CCW / Out |
| :--- | :---: | :---: |
| **Iris** | <img src="../assets/previews/trans_iris_out.webp" width="64" alt="iris out"><br>`iris_out` | <img src="../assets/previews/trans_iris_in.webp" width="64" alt="iris_in"><br>`iris_in` |
| **Diamond** | <img src="../assets/previews/trans_diamond_out.webp" width="64" alt="diamond out"><br>`diamond_out` | <img src="../assets/previews/trans_diamond_in.webp" width="64" alt="diamond in"><br>`diamond_in` |
| **Box** | <img src="../assets/previews/trans_box_out.webp" width="64" alt="box out"><br>`box_out` | <img src="../assets/previews/trans_box_in.webp" width="64" alt="box in"><br>`box_in` |
| **Clock** | <img src="../assets/previews/trans_clock_cw.webp" width="64" alt="clock cw"><br>`clock_cw` | <img src="../assets/previews/trans_clock_ccw.webp" width="64" alt="clock ccw"><br>`clock_ccw` |
| **Zoom** | <img src="../assets/previews/trans_zoom_in.webp" width="64" alt="zoom in"><br>`zoom_in` | <img src="../assets/previews/trans_zoom_out.webp" width="64" alt="zoom out"><br>`zoom_out` |
| **Flip** | <img src="../assets/previews/trans_flip_horizontal.webp" width="64" alt="flip horizontal"><br>`flip_horizontal` | <img src="../assets/previews/trans_flip_vertical.webp" width="64" alt="flip vertical"><br>`flip_vertical` |
