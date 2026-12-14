[← Docs](../README.md) · **Screen Selection** · Inherits: [`SelectElement`](select.md)

# Sequence (`type: sequence`)

Cycles deterministically forward and backward through active children in `elements:` order, skipping any inactive child (`is_active() == false`). When `auto_advance: true` (default), `sequence` automatically advances whenever the currently visible child emits `on_complete`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`SelectElement`](select.md)
- **YAML `type:`:** `sequence`
<!-- END:GENERATED_INHERITANCE -->

## Properties

All properties — `elements`, `transition`, `transition_duration`, `transition_easing`, `on_change`, `auto_advance`, `reset_on_hide`, and `reverse_on_prev` — as well as `elements.next`, `elements.prev`, and `elements.go_to` actions are inherited from [`SelectElement`](select.md).

<!-- BEGIN:GENERATED_PROPS -->
_This element adds no properties beyond those inherited from its parent class._
<!-- END:GENERATED_PROPS -->

### Behavior

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Sequence Behavior |
| :---: | :--- |
| <img src="../images/select_prop_sequence.webp" width="64" alt="sequence rotation"> | Advances index `0 → 1 → 2 → 0` across active children (skipping inactive ones). `elements.prev` plays the inverse transition when `reverse_on_prev: true`, and `reset_on_hide: true` resets back to the first active child on the next show. |

---

## Examples

### Three-Screen Weather Carousel

<img src="../images/sequence_ex_weather_carousel.webp" width="64" alt="sequence weather carousel example">

```yaml
# Rotate in order through clock -> weather -> temperature graph every 8 seconds using cubic easing.
type: sequence
id: weather_carousel
transition: slide_left
transition_duration: 400ms
transition_easing: ease_in_out_cubic
reverse_on_prev: true
elements:
  - type: timeout
    duration: 8s
    element:
      type: clock
      time: current_time
  - type: timeout
    duration: 8s
    element:
      type: weather
      condition:
        text_sensor: ha_weather_condition
  - type: timeout
    duration: 8s
    element:
      type: graph
      sensor: outside_temperature
      style: area
```
