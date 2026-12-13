[← Docs](../README.md) · **Abstract Base Element**

# Element (`Element`, Abstract)

Universal abstract base class for every node in the _ESPHome Elements_ tree. `Element` provides optional identifiers (`id`), declarative activeness gating (`when`), and visibility/completion lifecycle hooks (`on_show`, `on_hide`, `on_complete`).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Base Class:** Root abstract class of all elements
- **Subclasses:** [`ContainerElement`](container.md), [`SelectElement`](select.md), [`DelegateElement`](delegate.md), [`blackhole_animation`](animation.md), [`text`](text.md), [`icon`](icon.md), [`image`](image.md), [`weather`](weather.md), [`clock`](clock.md), [`rectangle`](rectangle.md), [`bar`](bar.md), [`gauge`](gauge.md), [`graph`](graph.md)
<!-- END:GENERATED_INHERITANCE -->

## Properties

All concrete and abstract elements inherit these universal attributes:

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | — | Optional C++ / YAML identifier used by `elements.go_to`, `elements.push`, conditions, or lambdas. |
| `when` | [`Condition`](../bindings.md#conditions-when) | always active | Declarative activeness gate (`is_active()` returns `false` when unsatisfied). |
| `on_show` | [`Automation`](../events.md#lifecycle-hooks) | — | Runs when the element transitions from hidden to visible (receives `Element& element`). |
| `on_hide` | [`Automation`](../events.md#lifecycle-hooks) | — | Runs when the element transitions from visible to hidden and transient caches are released. |
| `on_complete` | [`Automation`](../events.md#lifecycle-hooks) | — | Runs when finite element behavior completes and notifies the parent via `on_child_complete()`. |
<!-- END:GENERATED_PROPS -->

### Behavior & Lifecycle

```mermaid
stateDiagram-v2
    [*] --> Hidden
    Hidden --> Visible: parent draws when is_active() == true (on_show)
    Visible --> Hidden: parent switches away or is_active() == false (on_hide)
    Visible --> Visible: finite behavior finishes (on_complete)
```

- **`is_active()`**: Evaluates [`when:`](../bindings.md#conditions-when) first; if satisfied, delegates to the subclass's `is_active_self()` (for example, empty [`text`](text.md) or unsynced [`clock`](clock.md) report inactive).
- **`on_show` / `on_hide`**: Fire cleanly when visibility changes between frames; transient scratch buffers and caches are freed on `on_hide()`.
- **`on_complete`**: Fires when finite behavior completes (for example [`timeout`](timeout.md), [`repeat`](repeat.md), scrolling [`text`](text.md), or one-shot [`effect`](effect.md) fades) and notifies the parent element.

See [Lifecycle & Events](../events.md) for full details on activeness roll-up and completion bubbling.

## Examples

### Conditional Visibility & Lifecycle Logging

<img src="../images/element_ex_when.webp" width="64" alt="conditional element example">

```yaml
# Show an ONLINE status banner only while system_ready is true, logging show and hide events.
type: text
id: status_banner
font: stroke
font_size: 9
color: "#69f0ae"
text: "ONLINE"
when:
  binary_sensor: system_ready
on_show:
  - logger.log: "Status banner became visible"
on_hide:
  - logger.log: "Status banner hidden"
```
