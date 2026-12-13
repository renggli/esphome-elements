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

<img src="../images/select_prop_sequence.webp" width="64" alt="sequence rotation">

- Advances index `0 → 1 → 2 → 0`, skipping inactive screens automatically.
- `elements.prev` steps backward and automatically plays the inverse transition (for example `slide_left` → `slide_right`) when `reverse_on_prev: true`.
- When hidden (for example preempted by a higher-priority screen), `reset_on_hide: true` resets back to the first active child on the next show.

---

## Examples

```yaml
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
