[← Docs](../README.md) · **Screen Selection** · Inherits: [`SelectElement`](select.md)

# Priority (`type: priority`)

Always displays the **first active child** in `elements:` declaration order. Whenever a higher-priority child becomes active (for instance via [`when:`](element.md)), `priority` immediately switches to it; once that child becomes inactive again, `priority` falls back cleanly to the next active child (typically a [`sequence`](sequence.md) or [`random`](random.md) carousel).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`SelectElement`](select.md)
- **YAML `type:`:** `priority`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
_This element adds no properties beyond those inherited from its parent class._
<!-- END:GENERATED_PROPS -->

> [!NOTE]
> `priority` is driven purely by child activeness (`is_active()`). Stepping-only options (`auto_advance`, `reset_on_hide`, `reverse_on_prev`) and `elements.next` / `elements.prev` do not apply to `priority`.

### Behavior

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Priority Rule |
| :---: | :--- |
| <img src="../images/select_prop_priority.webp" width="64" alt="priority preemption"> | Evaluates children strictly top-to-bottom on every frame and displays the first active child; whenever a higher-priority screen activates or clears, it preempts or falls back using `transition`. |

```mermaid
flowchart TD
    Root["type: priority"] -->|"1st active: smoke_alarm == ON"| Alert["Blinking ALERT Banner"]
    Root -->|"2nd active: doorbell == ON"| Door["Doorbell Icon"]
    Root -->|"default fallback"| Carousel["type: sequence / random"]
```

---

## Examples

### Smoke Alert Preempting Ambient Carousel

<img src="../images/priority_ex_smoke_preempt.webp" width="64" alt="priority smoke alert example">

```yaml
# Preempt the rotating clock/weather carousel immediately when smoke_alarm turns ON.
type: priority
transition: fade
transition_duration: 400ms
elements:
  - type: effect
    when: smoke_alarm
    effect: blink
    period: 700ms
    element:
      type: overlay
      elements:
        - type: rectangle
          fill: "#360a0f"
        - type: text
          font: stroke
          font_size: 9
          color: "#ff5252"
          text: "SMOKE"
  - type: sequence
    transition: slide_left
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
