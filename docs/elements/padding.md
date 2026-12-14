[← Docs](../README.md) · **Delegate** · Inherits: [`DelegateElement`](delegate.md)

# Padding (`type: padding`)

Insets the `Rect<float>` bounds passed down to its wrapped `element:` by non-negative pixel margins (at least one inset key is required). Forwards child activeness and `on_complete` unchanged.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`DelegateElement`](delegate.md)
- **YAML `type:`:** `padding`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `all` | int (`>= 0`) | `0` | Uniform fallback pixel inset applied to all four edges. |
| `horizontal` | int (`>= 0`) | `all` | Shared pixel inset for `left` and `right` (overrides `all`). |
| `vertical` | int (`>= 0`) | `all` | Shared pixel inset for `top` and `bottom` (overrides `all`). |
| `top` | int (`>= 0`) | `vertical` | Top edge inset in pixels. |
| `right` | int (`>= 0`) | `horizontal` | Right edge inset in pixels. |
| `bottom` | int (`>= 0`) | `vertical` | Bottom edge inset in pixels. |
| `left` | int (`>= 0`) | `horizontal` | Left edge inset in pixels. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

Each preview places a cyan rounded [`rectangle`](rectangle.md) inside `padding` over a 1px slate frame:

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Inset Result |
| :---: | :--- | :--- |
| <img src="../images/pad_prop_all.webp" width="64" alt="padding all"> | `all: 4` | Uniform 4-pixel margin around all four sides. |
| <img src="../images/pad_prop_horiz.webp" width="64" alt="padding horizontal"> | `horizontal: 6` | 6-pixel left/right margins with 0 top/bottom inset. |
| <img src="../images/pad_prop_vert.webp" width="64" alt="padding vertical"> | `vertical: 6` | 6-pixel top/bottom margins with 0 left/right inset. |
| <img src="../images/pad_prop_asym.webp" width="64" alt="padding asymmetric"> | `top: 2`, `right: 6`, `bottom: 8`, `left: 4` | Independent edge-by-edge pixel insets. |

---

## Examples

### Inset CPU Usage Bar

<img src="../images/pad_ex_cpu_bar.webp" width="64" alt="padded cpu bar example">

```yaml
# Add asymmetric 2px top, 4px left/right, and 4px bottom margins around a CPU usage bar.
type: padding
top: 2
horizontal: 4
bottom: 4
element:
  type: bar
  sensor: cpu_usage
  max: 100
```
