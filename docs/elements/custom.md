[← Docs](../README.md) · **Custom** · Inherits: [`AnimationElement`](animation.md)

# Custom (`type: custom`)

Executes a custom C++ `draw:` lambda directly against [`Canvas`](../canvas.md) inside element `bounds`; omitting `draw:` renders a built-in multicolor Lissajous curve.

Remains active whenever `when:` holds and never emits `on_complete` automatically.

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`AnimationElement & Procedural Animations`](animation.md)
- **Note:** Inherits `speed` from [`AnimationElement`](animation.md), does not accept `color_scheme`.
- **YAML `type:`:** `custom`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `draw` | [`Canvas`](../canvas.md) lambda | built-in Lissajous curve | C++ lambda `(CustomAnimationElement& element, Canvas& canvas, const Rect<float>& bounds, float time)`. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

| Default (no `draw:`, `speed: 1.0`) | Default (`speed: 2.5`) |
| :---: | :---: |
| <img src="../images/custom_prop_default.webp" width="64" alt="custom default"> | <img src="../images/custom_prop_speed_fast.webp" width="64" alt="custom speed 2.5"> |

---

## Examples

### Sensor-Driven Custom `Canvas` Drawing

| `sunny` Branch | `else` / `cloudy` Branch |
| :---: | :---: |
| <img src="../images/custom_ex_sunny.webp" width="64" alt="custom sunny"> | <img src="../images/custom_ex_cloudy.webp" width="64" alt="custom cloudy"> |

```yaml
type: custom
when:
  text_sensor: outside_weather
  has_state: true
draw: |-
  auto state = id(outside_weather).state;
  elements::Vec2 center = bounds.center();
  if (state == "sunny") {
    canvas.fill_circle(center, 8.0f, Color(255, 255, 0));
  } else {
    canvas.fill_rect({center.x - 8.0f, center.y - 8.0f, 16.0f, 16.0f}, Color(0, 0, 255));
  }
```

See [Custom Drawing & Canvas API](../canvas.md) for all vector primitives, RAII clip/layer guards, and `sdf.h` functions available inside `draw:`.
