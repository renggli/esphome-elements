[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Layouts & Screen Selection

> **Element Reference** — All containers accept universal attributes (`id`, [`when`](events_and_bindings.md#conditions-when), `on_show`, `on_hide`, `on_complete`). For `anchor`/`align` geometry and all 43 animated `TransitionType` previews, see [Positioning & Screen Transitions](positioning_and_transitions.md).

---

## Shared Container Attributes

All multi-child containers (`flex`, `horizontal`, `vertical`, `overlay`, `priority`, `sequence`, `random`) take an ordered `elements:` list. Composition containers (`flex`, `horizontal`, `vertical`, `overlay`) also roll up child activeness and completions using:

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `elements` | list[Element] | **Required** | Child elements rendered or selected in declared order |
| `active_mode` | enum | container default | `ALWAYS`, `ANY` (default `overlay`), `ALL` (default `flex`/`horizontal`/`vertical`), or `NEVER` |
| `complete_mode` | enum | `ALL` | Child `on_complete` aggregation: `ALL` (every completing active child), `ANY` (first completing child), or `NEVER` |

---

## Flex Containers (`type: flex`, `horizontal`, `vertical`)

Distribute bounds along a primary axis across active children with optional gaps, weights (`flex`), fixed slots (`flex_basis`), and justification. `horizontal` is shorthand for `flex` with `direction: ROW`; `vertical` is shorthand for `flex` with `direction: COLUMN`. Reports active according to `active_mode` (`ALL` by default).

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/comp_horizontal.webp" width="64" alt="horizontal"> | **Equal horizontal (`ROW`)** | `type: horizontal`, `gap: 1`, 3 children with default `flex: 1` |
| <img src="images/comp_vertical.webp" width="64" alt="vertical"> | **Equal vertical (`COLUMN`)** | `type: vertical`, `gap: 1`, 3 children with default `flex: 1` |
| <img src="images/comp_weights.webp" width="64" alt="flex weights"> | **Proportional weights** | `type: horizontal`, `gap: 1`, children with `flex: 1`, `flex: 2`, `flex: 1` |
| <img src="images/comp_fixed_grow.webp" width="64" alt="fixed plus grow"> | **Fixed header + body** | `type: vertical`, `gap: 1`, header `flex_basis: 10` (`flex_grow: 0`), body `flex: 1` |
| <img src="images/comp_justify_center.webp" width="64" alt="justify center"> | **Centered items** | `type: horizontal`, `gap: 2`, `justify_content: center`, children `flex_basis: 6` |
| <img src="images/comp_space_between.webp" width="64" alt="space between"> | **Edge-aligned spacing** | `type: horizontal`, `justify_content: space_between`, children `flex_basis: 6` |

### Example

```yaml
type: vertical
gap: 1
elements:
  - type: overlay
    flex_basis: 10
    elements:
      - type: rectangle
        fill: "#1565c0"
      - type: text
        font: font_roboto_sdf
        font_size: 9
        color: "#ffffff"
        text: "TIME"
  - type: overlay
    flex: 1
    elements:
      - type: rectangle
        fill: "#051633"
      - type: text
        font: font_roboto_sdf
        font_size: 12
        color: "#00e5ff"
        text:
          time: current_time
          format: "%H:%M"
```

### Attributes

#### Container Fields

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `elements` | list[Element] | **Required** | Child elements (also supports `active_mode` and `complete_mode`) |
| `direction` | enum | `ROW` | `ROW` or `COLUMN` (`flex` only; fixed by `horizontal`/`vertical`) |
| `gap` | int (`>= 0`) | `0` | Pixel spacing between adjacent active children |
| `justify_content` | enum | `START` | Leftover axis distribution: `START`, `CENTER`, `END`, `SPACE_BETWEEN`, `SPACE_AROUND`, `SPACE_EVENLY` |
| `collapse_inactive` | boolean | `true` | Omit inactive children (`false` preserves their blank slot) |

#### Per-Child Sizing Fields

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `flex_basis` | int (`>= 0`) | `0` | Base main-axis size in pixels |
| `flex_grow` | float (`>= 0`) | `1.0` (or `0.0` if `flex_basis` set) | Weight sharing leftover positive space |
| `flex_shrink` | float (`>= 0`) | `1.0` | Proportional shrink factor when children overflow container size |
| `flex` | float (`>= 0`) | — | Shorthand setting `flex_grow` with `flex_basis: 0` (mutually exclusive with `flex_grow`) |

---

## Overlay Container (`type: overlay`)

Stacks children in declaration order (back to front). Full-bounds `NORMAL` layers at `alpha: 1.0` render directly with zero offscreen allocation; placed sub-boxes (`width`/`height` + `anchor`/`align`), custom `alpha`, and Porter-Duff/photographic `blend_mode` layers composite via temporary offscreen buffers. Reports active when `active_mode` holds (`ANY` by default).

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/comp_overlay.webp" width="64" alt="overlay stack"> | **Stacked layers** | Full-bounds stack: `wave_animation` + `padding` + translucent/bordered `rectangle` + `text` |
| <img src="images/comp_overlay_placement.webp" width="64" alt="overlay placement"> | **Sub-box placement** | Corner badge (`width: 4`, `height: 4`, `anchor: { fraction: { x: 1, y: 0 }, offset: { x: -2, y: 2 } }`, `align: TOP_RIGHT`) + bottom status bar (`height: 2`, `anchor: BOTTOM_CENTER`) |

#### Blend Modes (`blend_mode:`)

Each blend preview sweeps **Source** `alpha` from `0.0` to `1.0` over `2s` and holds `1s` over **Target**:

| Target | Source | `NORMAL` | `ADD` | `SCREEN` | `MULTIPLY` | `LIGHTEN` | `DARKEN` |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| <img src="images/blend_target.webp" width="64" alt="target"> | <img src="images/blend_source.webp" width="64" alt="source"> | <img src="images/blend_normal.webp" width="64" alt="normal"> | <img src="images/blend_add.webp" width="64" alt="add"> | <img src="images/blend_screen.webp" width="64" alt="screen"> | <img src="images/blend_multiply.webp" width="64" alt="multiply"> | <img src="images/blend_lighten.webp" width="64" alt="lighten"> | <img src="images/blend_darken.webp" width="64" alt="darken"> |

### Example

```yaml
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
    alpha: 0.85
```

### Attributes

#### Per-Child Layer Fields

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `blend_mode` | enum | `NORMAL` | `NORMAL`, `ADD`, `SCREEN`, `MULTIPLY`, `LIGHTEN`, or `DARKEN` |
| `alpha` | [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) (`0.0..1.0`) | `1.0` | Static or dynamic layer opacity (clamped `0.0..1.0`) applied via pooled `RGBA8888_PREMUL` buffer |
| `width` / `height` | int (`>= 1`) | parent size | Placed sub-box dimensions inside parent bounds |
| `anchor` | [`Anchor`](positioning_and_transitions.md#positioning-anchor--align) or preset string | `{0.0, 0.0}` (unless named preset) | Reference point for placed sub-box (`TOP_LEFT`..`BOTTOM_RIGHT`, `TOP`, `BOTTOM`, `LEFT`, `RIGHT`, or `{ fraction, offset }`) |
| `align` | [`Align`](positioning_and_transitions.md#positioning-anchor--align) | `TOP_LEFT` (or matching preset) | Sub-box alignment point placed onto `anchor` (cardinal presets `TOP`/`BOTTOM`/`LEFT`/`RIGHT` center the perpendicular axis) |
| `offset` | `{ x: int, y: int }` | `{0, 0}` | Convenience pixel offset added to `anchor` |

---

## Selection Containers (`type: priority`, `sequence`, `random`)

Show one active child at a time, automatically skipping inactive elements (`is_active() == false`) and animating screen changes across all [43 animated transition effects](positioning_and_transitions.md#screen-transitions-transitiontype) (plus `none`):

- **`priority`**: Always shows the first active child in declaration order (ideal root container so urgent alerts preempt a carousel).
- **`sequence`**: Cycles deterministically forward/backward through active children.
- **`random`**: Picks uniformly among active children without repeating recently shown entries until exhausted.

Reports active whenever at least one child is active (unless gated by `when:`). `sequence` and `random` advance automatically on child `on_complete` when `auto_advance: true` (default).

### Example

```yaml
type: priority
transition: fade
transition_duration: 400ms
elements:
  - type: effect
    when: smoke_alarm
    effect: blink
    period: 700ms
    element:
      type: text
      font: stroke
      font_size: 9
      color: "#ff5252"
      text: "SMOKE"
  - id: carousel
    type: sequence
    transition: slide_left
    transition_duration: 450ms
    elements:
      - type: timeout
        duration: 10s
        element:
          type: clock
          time: current_time
      - type: timeout
        duration: 10s
        element:
          type: weather
          condition:
            text_sensor: ha_weather_condition
```

### Attributes

| Attribute | Type | Default | Supported On | Description |
| :--- | :--- | :--- | :--- | :--- |
| `elements` | list[Element] | **Required** | `priority`, `sequence`, `random` | Candidate screens |
| `auto_advance` | boolean | `true` | `sequence`, `random` | Advance automatically when visible child emits `on_complete` |
| `reset_on_hide` | boolean | `false` | `sequence`, `random` | Reset selection when hidden (`sequence` restarts at the first active child; `random` records history and re-rolls on next show) |
| `transition` | [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype) | `NONE` | `priority`, `sequence`, `random` | Screen change visual effect |
| `transition_duration` | time | `300ms` | `priority`, `sequence`, `random` | Transition duration |
| `transition_easing` | [`TransitionEasing`](positioning_and_transitions.md#easing-curves-transitioneasing) | `EASE_IN_OUT` | `priority`, `sequence`, `random` | Easing curve during transition |
| `reverse_on_prev` | boolean | `true` | `sequence`, `random` | Invert directional/in-out transition on `elements.prev` |
| `on_change` | [`Automation`](events_and_bindings.md#element-events--triggers) | — | `priority`, `sequence`, `random` | Runs when active child changes (`SelectElement& element`, `int from_index`, `int to_index`) |

### Navigation Actions

| Action | Fields | Behavior |
| :--- | :--- | :--- |
| `elements.next` | `id` (Required), `transition` (Optional [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype)) | Advances `sequence` / `random` to next active element |
| `elements.prev` | `id` (Required), `transition` (Optional [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype)) | Steps backward (`sequence` index or `random` history stack) |
| `elements.go_to` | `id` (Required), `index` (templatable) or `element`, `transition` (Optional [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype)) | Jumps directly to a child index or element ID (supports `sequence`, `random`; `priority` re-selects the highest-priority active child on the next update) |
| `elements.push` | `id` (Required), `element` / `elements`, `clear` (`false`), `advance` (`false`), `transition` | Pushes prioritized screen(s) onto a `random` selector queue |
| `elements.clear_queue` | `id` (Required) | Clears the queued override list on a `random` selector |
