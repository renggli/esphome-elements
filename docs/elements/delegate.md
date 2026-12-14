[← Docs](../README.md) · **Abstract Delegate** · Inherits: [`Element`](element.md)

# DelegateElement (Abstract)

Abstract base class for single-child wrapper elements ([`timeout`](timeout.md), [`repeat`](repeat.md), [`padding`](padding.md), [`effect`](effect.md), [`transform`](transform.md)). A delegate forwards visibility, state updates, and draws to its wrapped `element:`, and reports active whenever both its own `when:` predicate and its wrapped `element:` are active.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **Subclasses:** [`timeout`](timeout.md), [`repeat`](repeat.md), [`padding`](padding.md), [`effect`](effect.md), [`transform`](transform.md)
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `element` | [`Element`](element.md) | **Required** | Single wrapped child element receiving forwarded visibility, state updates, and draws. |
<!-- END:GENERATED_PROPS -->

## Examples

### Composed Timeout, Padding & Pulse Wrapper

<img src="../images/delegate_ex_composed.webp" width="64" alt="composed delegates example">

```yaml
# Chain delegates (timeout -> padding -> effect) around a child element cleanly without altering it.
type: timeout
duration: 15s
element:
  type: padding
  all: 2
  element:
    type: effect
    effect: pulse
    min_alpha: 0.4
    element:
      type: text
      font: stroke
      font_size: 9
      color: "#00e5ff"
      text: "PULSE"
```
