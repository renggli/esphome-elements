[← Docs](../README.md) · **Abstract Container** · Inherits: [`Element`](element.md)

# ContainerElement (Abstract)

Abstract base class for multi-child layout and stacking containers ([`flex`](flex.md), [`horizontal`](flex.md), [`vertical`](flex.md), [`overlay`](overlay.md)). `ContainerElement` draws active children simultaneously and aggregates child activeness (`active_mode`) and child completions (`complete_mode`).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **Subclasses:** [`flex`](flex.md), [`overlay`](overlay.md)
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `elements` | list[[`Element`](element.md)] | **Required** | Non-empty ordered list of child elements. |
| `active_mode` | `ALWAYS` \| `ANY` \| `ALL` \| `NEVER` | per container | How child activeness rolls up (`ANY` default on `overlay`, `ALL` default on `flex`/`horizontal`/`vertical`). |
| `complete_mode` | `ALL` \| `ANY` \| `NEVER` | `ALL` | How child `on_complete` notifications combine into container completion. |
<!-- END:GENERATED_PROPS -->

### `active_mode` & `complete_mode` Semantics

| `active_mode` | Container Reports Active When | Default On |
| :--- | :--- | :--- |
| `ALWAYS` | Always active (unless gated by `when:`) | — |
| `ANY` | At least one child has `is_active() == true` | [`overlay`](overlay.md) |
| `ALL` | Every child has `is_active() == true` | [`flex`](flex.md), [`horizontal`](flex.md), [`vertical`](flex.md) |
| `NEVER` | Never active | — |

| `complete_mode` | Container Fires `on_complete` When |
| :--- | :--- |
| `ALL` | Every currently active child capable of completing has emitted `on_complete` at least once since `on_show` |
| `ANY` | Any active child emits `on_complete` |
| `NEVER` | Never emits `on_complete` from children |

## Examples

### Scroll-Synchronized Dual Status Lines

<img src="../images/container_ex_scroll_lines.webp" width="64" alt="scroll synchronized lines example">

```yaml
# Stay active while at least one child sensor line has text (active_mode: ANY),
# and emit on_complete only after every active line finishes scrolling (complete_mode: ALL).
type: vertical
active_mode: ANY
complete_mode: ALL
elements:
  - type: text
    font: stroke
    font_size: 8
    scroll_mode: LEFT_TO_RIGHT
    text:
      text_sensor: message_line_1
  - type: text
    font: stroke
    font_size: 8
    scroll_mode: LEFT_TO_RIGHT
    text:
      text_sensor: message_line_2
```
