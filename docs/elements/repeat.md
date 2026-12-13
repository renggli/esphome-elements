[← Docs](../README.md) · **Delegate** · Inherits: [`DelegateElement`](delegate.md)

# Repeat (`type: repeat`)

Counts child `on_complete` emissions (such as marquee/scroll cycles on [`text`](text.md) or timed intervals on [`timeout`](timeout.md)) and emits its own `on_complete` after `count` completions. Counter resets on `on_show`.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`DelegateElement`](delegate.md)
- **YAML `type:`:** `repeat`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `count` | int (`>= 1`) | `1` | Number of child `on_complete` events required before `repeat` emits `on_complete`. |
<!-- END:GENERATED_PROPS -->

---

## Examples

### Play a Scrolling Message Twice (Capped at 30s)

<img src="../images/repeat_ex_double_scroll.webp" width="64" alt="repeat double scroll example">

```yaml
# Repeat the scrolling text twice (two on_complete pulses) and advance cleanly, capped at 30s max.
type: timeout
max_duration: 30s
element:
  type: repeat
  count: 2
  element:
    type: text
    font: font_roboto_sdf
    font_size: 9
    scroll_mode: LEFT_TO_RIGHT
    text: "Two passes or 30 seconds"
```
