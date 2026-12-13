[← Docs](../README.md) · **Screen Selection** · Inherits: [`SelectElement`](select.md)

# Random (`type: random`)

Displays one active child at a time, choosing uniformly among active children using a non-repeating shuffle bag so every active screen plays once before any screen repeats. Supports backward navigation (`elements.prev`) through a recorded history stack, and priority override queuing via `elements.push` / `elements.clear_queue`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`SelectElement`](select.md)
- **YAML `type:`:** `random`
<!-- END:GENERATED_INHERITANCE -->

## Properties

All properties — `elements`, `transition`, `transition_duration`, `transition_easing`, `on_change`, `auto_advance`, `reset_on_hide`, and `reverse_on_prev` — as well as `elements.next`, `elements.prev`, and `elements.go_to` actions are inherited from [`SelectElement`](select.md).

<!-- BEGIN:GENERATED_PROPS -->
_This element adds no properties beyond those inherited from its parent class._
<!-- END:GENERATED_PROPS -->

### Queue Actions

In addition to [`SelectElement` navigation actions](select.md#navigation-actions), `random` provides queue actions for temporarily driving an ordered sequence of screens (such as a wake-up briefing):

| Action | Fields | Behavior |
| :--- | :--- | :--- |
| `elements.push` | `id` (**Required**), `element` or `elements` (IDs), `clear` (`false`), `advance` (`false`), `transition` (Optional) | Appends screen(s) to the priority queue consumed before random selection resumes; `clear: true` clears prior queued items; `advance: true` switches immediately |
| `elements.clear_queue` | `id` (**Required**) | Discards any remaining queued items and resumes normal non-repeating random picks |

---

## Examples

### Shuffled Ambient Screens & Priority Queue Push

<img src="../images/random_ex_ambient.webp" width="64" alt="random ambient screens example">

```yaml
# Shuffle non-repeating ambient screens (clock, weather, plasma) with fade transitions.
type: random
id: ambient_screens
transition: fade
transition_duration: 500ms
reset_on_hide: true
elements:
  - id: screen_clock
    type: timeout
    duration: 12s
    element:
      type: clock
      time: current_time
  - id: screen_weather
    type: timeout
    duration: 10s
    element:
      type: weather
      condition:
        text_sensor: ha_weather_condition
  - id: screen_plasma
    type: timeout
    duration: 15s
    element:
      type: plasma_animation
```

```yaml no-validate
# Trigger an ordered wake-up sequence on button press using elements.push.
on_press:
  - elements.push:
      id: ambient_screens
      clear: true
      advance: true
      transition: iris_out
      elements:
        - screen_clock
        - screen_weather
```
