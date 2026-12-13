[← Docs](../README.md) · **Delegate** · Inherits: [`DelegateElement`](delegate.md)

# Timeout (`type: timeout`)

Constrains how long its wrapped `element:` stays visible before emitting `on_complete` (typically consumed by [`sequence`](sequence.md) or [`random`](random.md)). Elapsed timers reset automatically on `on_show` and upon completion.

At least one of `duration`, `min_duration`, or `max_duration` is required (`duration` cannot be combined with `min_duration`/`max_duration`).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`DelegateElement`](delegate.md)
- **YAML `type:`:** `timeout`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `duration` | time (`>= 1ms`) | — | Exact display time after which `on_complete` fires (ignores child completions; mutually exclusive with `min_duration`/`max_duration`). |
| `min_duration` | time (`>= 1ms`) | — | Minimum elapsed time before a child `on_complete` propagates upward (must be `<= max_duration`). |
| `max_duration` | time (`>= 1ms`) | — | Maximum elapsed time after which `on_complete` fires even if the child has not completed. |
<!-- END:GENERATED_PROPS -->

### Timing Behavior

```mermaid
flowchart LR
    Show["on_show (t = 0)"] --> Fixed{"duration set?"}
    Fixed -->|Yes| EmitAtD["Ignore child on_complete; emit at t == duration"]
    Fixed -->|No| MinMax{"child completes?"}
    MinMax -->|"t >= min_duration"| EmitNow["Propagate on_complete immediately"]
    MinMax -->|"t < min_duration"| WaitMin["Hold until t == min_duration, then emit"]
    MinMax -->|"t == max_duration"| Force["Force emit on_complete"]
```

---

## Examples

### Fixed 10-Second Clock Screen

<img src="../images/timeout_ex_clock.webp" width="64" alt="fixed timeout clock example">

```yaml
# Hold the continuous clock screen for exactly 10s before emitting on_complete to advance the selector.
type: timeout
duration: 10s
element:
  type: clock
  time: current_time
```

### Bounded Marquee Ticker (At Least 6s, At Most 25s)

<img src="../images/timeout_ex_bounded_ticker.webp" width="64" alt="bounded timeout ticker example">

```yaml
# Keep the scrolling notification visible at least 6s (even for short text) and advance no later than 25s.
type: timeout
min_duration: 6s
max_duration: 25s
element:
  type: text
  font: font_roboto_sdf
  font_size: 9
  scroll_mode: LEFT_TO_RIGHT
  text:
    text_sensor: notification_message
```
