[← Docs](../README.md) · **Delegate** · Inherits: [`DelegateElement`](delegate.md)

# Effect (`type: effect`)

Modulates child opacity cleanly using pooled offscreen layer compositing (`alpha <= 0` skips drawing the child completely; `alpha >= 1` draws directly with zero offscreen allocation).

`FADE_IN` and `FADE_OUT` emit `on_complete` once `duration` elapses; `PULSE` and `BLINK` repeat indefinitely.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`DelegateElement`](delegate.md)
- **YAML `type:`:** `effect`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `effect` | `PULSE` \| `BLINK` \| `FADE_IN` \| `FADE_OUT` | `PULSE` | Opacity animation curve (`PULSE`/`BLINK` loop indefinitely; `FADE_IN`/`FADE_OUT` complete once). |
| `period` | time (`>= 1ms`) | `2000ms` | Full oscillation cycle duration for `PULSE` and `BLINK`. |
| `min_alpha` | float (`0.0..1.0`) | `0.0` | Minimum opacity endpoint (`<= max_alpha`). |
| `max_alpha` | float (`0.0..1.0`) | `1.0` | Maximum opacity endpoint (`>= min_alpha`). |
| `duty_cycle` | float (`0.0..1.0`) | `0.5` | Fraction of `period` spent at `max_alpha` in `BLINK` mode. |
| `duration` | time (`>= 1ms`) | `500ms` | One-shot transition length for `FADE_IN` and `FADE_OUT`. |
| `easing` | [`TransitionEasing`](../transitions.md#easing-curves-transitioneasing) | `EASE_IN_OUT` | Easing curve applied to `FADE_IN` and `FADE_OUT`. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

See [Transitions & Easing](../transitions.md#easing-curves-transitioneasing) for animated previews of all 6 `easing:` curves (`LINEAR`, `EASE_IN`, `EASE_OUT`, `EASE_IN_OUT`, `EASE_IN_OUT_CUBIC`, `EASE_OUT_BACK`).

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/effect_prop_pulse.webp" width="64" alt="pulse"> | `effect: PULSE` | Smooth continuous sine fade between `min_alpha` and `max_alpha` (default). |
| <img src="../images/effect_prop_blink.webp" width="64" alt="blink"> | `effect: BLINK` | Crisp square-wave toggle between `max_alpha` and `min_alpha`. |
| <img src="../images/effect_prop_fade_in.webp" width="64" alt="fade in"> | `effect: FADE_IN` | One-shot fade from `min_alpha` to `max_alpha` over `duration`, emitting `on_complete`. |
| <img src="../images/effect_prop_fade_out.webp" width="64" alt="fade out"> | `effect: FADE_OUT` | One-shot fade from `max_alpha` to `min_alpha` over `duration`, emitting `on_complete`. |
| <img src="../images/effect_prop_alpha_range.webp" width="64" alt="alpha range"> | `min_alpha: 0.40`, `max_alpha: 1.0` | Prevents the element from fading all the way to dark at the trough. |
| <img src="../images/effect_prop_duty_low.webp" width="64" alt="duty cycle 0.2"> | `effect: BLINK`, `duty_cycle: 0.2` | Brief flash on (`20%`) followed by longer off dwell (`80%`). |
| <img src="../images/effect_prop_duty_high.webp" width="64" alt="duty cycle 0.8"> | `effect: BLINK`, `duty_cycle: 0.8` | Mostly lit (`80%`) with brief dark off blips (`20%`). |

---

## Examples

### Blinking Smoke Alert Banner

<img src="../images/effect_ex_alert.webp" width="64" alt="blinking alert badge">

```yaml
# High-visibility dark crimson alert card that blinks cleanly while smoke_alarm is active.
type: effect
effect: blink
period: 780ms
duty_cycle: 0.6
min_alpha: 0.15
when: smoke_alarm
element:
  type: overlay
  elements:
    - type: rectangle
      fill: "#360a0f"
    - type: text
      font: stroke
      font_size: 8.5
      color: "#ff5252"
      text: "ALERT"
```
