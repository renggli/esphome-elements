[← Docs](../README.md) · **Abstract Selector** · Inherits: [`Element`](element.md)

# SelectElement (Abstract)

Abstract base class for screen-switching containers ([`priority`](priority.md), [`sequence`](sequence.md), [`random`](random.md)) that display **one active child at a time**, skip inactive children (`is_active() == false`), and animate transitions across all [43 animated `TransitionType` effects](../transitions.md).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **Subclasses:** [`priority`](priority.md), [`sequence`](sequence.md), [`random`](random.md)
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Supported On | Description |
| :--- | :--- | :--- | :--- | :--- |
| `elements` | list[[`Element`](element.md)] | **Required** | all | Non-empty ordered list of candidate screen elements. |
| `transition` | [`TransitionType`](../transitions.md#transition-types-transitiontype) | `NONE` | all | Visual animation played when switching between active children. |
| `transition_duration` | time | `300ms` | all | Duration of screen change transitions. |
| `transition_easing` | [`TransitionEasing`](../transitions.md#easing-curves-transitioneasing) | `EASE_IN_OUT` | all | Easing curve applied to transition progress. |
| `on_change` | [`Automation`](../events.md#lifecycle-hooks) | — | all | Runs when the active child changes (`SelectElement& element`, `int from_index`, `int to_index`). |
| `auto_advance` | boolean | `true` | `sequence`, `random` | Automatically advance when the currently visible child emits `on_complete`. |
| `reset_on_hide` | boolean | `false` | `sequence`, `random` | Reset selection state when the selector becomes hidden (`sequence` restarts at first active child; `random` records history and re-rolls). |
| `reverse_on_prev` | boolean | `true` | `sequence`, `random` | Automatically invert directional/in-out transitions when stepping backward via `elements.prev`. |
<!-- END:GENERATED_PROPS -->

### Behavioral Visuals

| [`sequence`](sequence.md) (`slide_left`) | [`priority`](priority.md) (Alert Preemption) |
| :---: | :---: |
| <img src="../images/select_prop_sequence.webp" width="64" alt="sequence transition"> | <img src="../images/select_prop_priority.webp" width="64" alt="priority preemption"> |

## Navigation Actions

All `SelectElement` subclasses support direct navigation from ESPHome automations and scripts:

| Action | Fields | Behavior |
| :--- | :--- | :--- |
| `elements.next` | `id` (**Required**), `transition` (Optional [`TransitionType`](../transitions.md#transition-types-transitiontype)) | Advances [`sequence`](sequence.md) or [`random`](random.md) to the next active child (no-op on `priority`) |
| `elements.prev` | `id` (**Required**), `transition` (Optional [`TransitionType`](../transitions.md#transition-types-transitiontype)) | Steps backward (`sequence` index or `random` history stack; inverts directional transitions when `reverse_on_prev: true`) |
| `elements.go_to` | `id` (**Required**), `index` (templatable int) or `element` (child ID), `transition` (Optional) | Jumps directly to the target child index or ID (`priority` re-evaluates highest-priority active child on next frame) |

See [`random`](random.md#queue-actions) for `elements.push` and `elements.clear_queue`.

## Examples

```yaml
type: sequence
id: main_carousel
transition: slide_left
transition_duration: 400ms
transition_easing: ease_in_out
auto_advance: true
reverse_on_prev: true
on_change:
  - logger.log:
      format: "Screen changed %d -> %d"
      args: ["from_index", "to_index"]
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
