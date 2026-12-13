[← Docs](README.md) · **Concepts:** [Setup](setup.md) · [Layout](layout.md) · **Events** · [Bindings](bindings.md) · [Colors](colors.md) · [Transitions](transitions.md) · [Fonts & Icons](typography_and_icons.md) · [Canvas](canvas.md) · [Architecture](architecture.md)

# Lifecycle & Events

How elements determine activeness (`is_active()`, `when:`), track visibility (`on_show` / `on_hide`), and bubble completions (`on_complete`) up through delegates, containers, and screen selectors.

---

## Per-Frame Execution Order

Each frame on [`ElementComponent`](architecture.md#runtime-loops-concurrency--live-web-preview) advances in three ordered phases:

1. **State update (`update_state`)**: Selectors (`priority`, `sequence`, `random`), timers (`timeout`), smoothers, and graph samplers advance state without firing callbacks mid-traversal.
2. **Visibility reconciliation (`update_visibility`)**: Newly displayed elements receive `on_show()` (and fire `on_show:` automations); hidden elements release transient scratch buffers via `on_hide()` (and fire `on_hide:` automations).
3. **Draw (`draw`)**: Visible elements render into `Canvas`, emitting `on_complete` when finite behavior ends.

---

## Activeness & Smart Hiding (`when:`)

Every [`Element`](elements/element.md) exposes `is_active()`:

1. If a [`when:`](bindings.md#conditions-when) predicate is attached and evaluates `false`, `is_active()` returns `false` immediately.
2. Otherwise, the element checks its own `is_active_self()`:
   - [`text`](elements/text.md): `false` when the resolved string is empty (`""`) and no `fallback` is active.
   - [`bar`](elements/bar.md): `false` when its numeric value is `NaN` (unavailable sensor).
   - [`clock`](elements/clock.md): `false` until its backing `RealTimeClock` is synchronized.
   - [`weather`](elements/weather.md): `false` when `condition` is unset, empty, or unknown.
   - [`image`](elements/image.md): `false` when `image:` is unset.
   - [`icon`](elements/icon.md): `false` when `icon:` is unset.
   - [`container`](elements/container.md): rolls up children via `active_mode` (`ALWAYS`, `ANY` default on `overlay`, `ALL` default on `flex`, `NEVER`).
   - [`select`](elements/select.md): active when at least one child is active.
   - [`delegate`](elements/delegate.md): forwards its wrapped `element:`'s activeness.

> [!TIP]
> Parents use `is_active()` automatically: [`priority`](elements/priority.md), [`sequence`](elements/sequence.md), and [`random`](elements/random.md) skip inactive screens, while [`flex`](elements/flex.md) collapses their space by default.

---

## Lifecycle Hooks

All elements share `on_show`, `on_hide`, and `on_complete` (defined on [`Element`](elements/element.md)), and selection containers add `on_change` (defined on [`SelectElement`](elements/select.md)).

```yaml
type: sequence
on_change:
  - logger.log:
      format: "Switched screen %d -> %d"
      args: ["from_index", "to_index"]
elements:
  - type: timeout
    duration: 8s
    on_show:
      - logger.log: "Showing clock"
    on_complete:
      - logger.log: "Clock finished"
    element:
      type: clock
      time: current_time
  - type: text
    font: stroke
    font_size: 9
    text: "READY"
```

---

## Completion Bubbling (`on_complete`)

Control flows top-down, while completion bubbles bottom-up from leaf widgets to parents:

```mermaid
sequenceDiagram
    participant Select as sequence / random
    participant Timeout as timeout (max 30s)
    participant Repeat as repeat (count: 2)
    participant Vert as vertical (complete_mode: ALL)
    participant Line1 as Short text (scroll)
    participant Line2 as Long text (scroll)

    Line1-->>Vert: Pass 1 complete (waits for Line2)
    Line2-->>Vert: Pass 1 complete
    Vert-->>Repeat: Cycle 1 complete
    Line1-->>Vert: Pass 2 complete
    Line2-->>Vert: Pass 2 complete
    Vert-->>Repeat: Cycle 2 complete (count=2 reached)
    Repeat-->>Timeout: Child complete
    Timeout-->>Select: Screen complete -> auto_advance to next active screen
```

| Element | Emits `on_complete` When |
| :--- | :--- |
| [`text`](elements/text.md) | One scroll cycle finishes (`scroll_mode != NONE`), or `scroll_overflow_pause` elapses when short text stays static via `scroll_overflow_only: true` |
| [`effect`](elements/effect.md) | One-shot `FADE_IN` or `FADE_OUT` finishes `duration` (`PULSE` and `BLINK` never complete) |
| [`timeout`](elements/timeout.md) | `duration` elapses, `max_duration` elapses, or child completes after `min_duration` |
| [`repeat`](elements/repeat.md) | Wrapped child emits `on_complete` `count` times |
| [`container`](elements/container.md) | Controlled by `complete_mode`: `ALL` (all completable active children finished), `ANY` (first child finished), or `NEVER` |
| [`priority`](elements/priority.md) | Visible child completes |
| [`sequence`](elements/sequence.md) / [`random`](elements/random.md) | Intercept child `on_complete` to advance when `auto_advance: true`; bubble `on_complete` when wrapping/completing a full cycle |
