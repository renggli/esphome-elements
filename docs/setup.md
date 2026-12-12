[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Setup, Output & Web Preview

> **Concept Guide** — Top-level `elements:` configuration, direct linear-light `light:` output, `display:` output for LCDs, power lifecycle actions, and `/preview` + Home Assistant preview card integration.

---

## Top-Level `elements:` Options

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | — | Optional ID required for actions (`elements.enable`, `elements.disable`) or C++ calls (`set_brightness_scale`) |
| `light` | LightOutput | — | Direct `AddressableLightState` output (mutually exclusive with `display`) |
| `display` | ID | — | Target `display::Display` component for LCDs or buffered displays (mutually exclusive with `light`) |
| `element` | Element | **Required** | Root element of the display tree |
| `enabled` | boolean | `true` | Initial power state on boot (`false` skips drawing until `elements.enable`) |
| `enable_transition` | [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype) | `NONE` | Transition played from black to the active root element on `elements.enable` |
| `disable_transition` | [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype) | inverse | Transition played to black on `elements.disable`; defaults to the spatial/directional inverse of `enable_transition` (`iris_out` → `iris_in`) |
| `transition_duration` | time | `300ms` | Duration of enable/disable transitions |
| `transition_easing` | [`TransitionEasing`](positioning_and_transitions.md#easing-curves-transitioneasing) | `EASE_IN_OUT` | Easing curve for power transitions |
| `sdf_fonts` | list | `[]` | Pre-rendered FreeType SDF font definitions ([see `sdf_fonts:`](text_and_icons.md#sdf-fonts-sdf_fonts)) |
| `sdf_icons` | list | `[]` | Pre-rendered MDI / SVG vector icon definitions ([see `sdf_icons:`](text_and_icons.md#sdf-icons-sdf_icons)) |
| `color_maps` | list | `[]` | Reusable severity/value-to-color LUTs ([see `color_maps:`](colors.md#color-maps-color_maps)) |

> [!IMPORTANT]
> Configure exactly one of `light:` or `display:` on `elements:`.

---

## Direct Addressable Light Output (`light:`)

Direct `light:` mode renders into an internal `Surface` and flushes once per frame in linear light directly via `set_raw()`, avoiding double gamma mapping, ESPHome default fades, and dark-pixel clamping.

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | ID of the target `AddressableLightState` component |
| `width` | int (`>= 1`) | **Required** | Grid width in pixels |
| `height` | int (`>= 1`) | **Required** | Grid height in pixels |
| `update_interval` | time | `20ms` | Target refresh cadence |
| `pixel_mapper` | lambda | `(x, y) -> y * width + x` | Maps `(int x, int y)` display coordinates to linear LED strip index (`return int`) |
| `dither` | enum | `NONE` | `NONE` (rounded integer output), `TEMPORAL` (4-frame spatiotemporal Bayer dithering with dark-pixel strobe suppression), or `SPATIAL` (fixed 4×4 ordered Bayer dithering, zero flicker) |
| `color_balance` | list[3 floats/pct] | `[100%, 100%, 100%]` | Per-channel `[R, G, B]` linear gain applied in one pass alongside brightness |
| `brightness` | [`FloatBinding`](events_and_bindings.md#numeric-bindings-floatbinding) / pct | `0.5` | Perceptual `0.0..1.0` (`0%..100%`) brightness mapped via `gamma`, or dynamic `sensor`/`lambda` (`curve`, `smoothing`) |
| `gamma` | float (`0.5..4.0`) | `2.8` | Shared Flash `LinearLut` gamma used for both anti-aliasing and LED output (matches ESPHome's addressable LED default) |

Compile-time validation requires the referenced `light:` to use raw linear passthrough:
- `gamma_correct: 1.0`
- `default_transition_length: 0s`
- No `color_correct` or `power_estimation`

```yaml
light:
  - platform: esp32_rmt_led_strip
    id: led_light
    rgb_order: GRB
    pin: GPIO12
    num_leds: 1024
    chipset: WS2812B
    gamma_correct: 1.0
    default_transition_length: 0s

elements:
  id: elements_display
  light:
    id: led_light
    width: 32
    height: 32
    dither: temporal
    color_balance: [100%, 95%, 90%]
    brightness:
      sensor: illuminance
      curve:
        - [0, 0.08]
        - [600, 0.65]
      smoothing:
        mode: exponential
        duration: 800ms
    pixel_mapper: |-
      if (y % 2 == 0) return (31 - y) * 32 + x;
      return (31 - y) * 32 + (31 - x);
  element: ...
```

At runtime scripts and Home Assistant sliders can multiply configured `brightness` using `id(elements_display).set_brightness_scale(scale)`.

### Using `display:` Mode (LCDs & Buffered Displays)

For SPI/I2C LCD panels or custom display components, omit `light:` and pass `display: <display_id>`. Do not add an ESPHome `lambda:` on that `display:` component — `ElementComponent` flushes each frame via `Surface::flush_to()`.

---

## Power Lifecycle Actions

Control display power transitions cleanly without toggling power rails or triggering stale partial frames:

| Action | Fields | Behavior |
| :--- | :--- | :--- |
| `elements.enable` | `id` (Required), `transition` (Optional, templatable [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype)) | Marks component enabled and plays `enable_transition` from black to the active tree |
| `elements.disable` | `id` (Required), `transition` (Optional, templatable [`TransitionType`](positioning_and_transitions.md#screen-transitions-transitiontype)) | Plays `disable_transition` to black, flushes an all-black frame, hides children (`on_hide`), and pauses frame ticks |

```yaml
binary_sensor:
  - platform: gpio
    pin: GPIO0
    on_press:
      - elements.enable:
          id: elements_display
          transition: iris_out
    on_release:
      - elements.disable:
          id: elements_display
```

---

## Web Preview & Home Assistant

When ESPHome's `web_server:` component is enabled, `elements` exposes a single-pass live web preview with zero idle CPU or memory overhead until a viewer connects:

| Endpoint | Purpose | Query Parameters |
| :--- | :--- | :--- |
| `/preview` | Dark, frameless HTML `<canvas>` viewer scaled via `devicePixelRatio` | `fps` (`1..50`, default `25`), `pad` (`0..0.5`, default `0.2`), `shape` (`circle` default or `square`) |
| `/stream` | Binary little-endian RGB565 stream with PackBits RLE compression and identical-frame skipping | `fps` (`1..50`, default `25`) |

### Home Assistant Preview Card (`elements_preview`)

Display a live preview of your LED matrix on any Home Assistant dashboard using the bundled [ESPHome Elements Preview](../homeassistant/custom_components/elements_preview) Lovelace card:

1. Copy `homeassistant/custom_components/elements_preview` into Home Assistant's `/config/custom_components/elements_preview` folder and restart Home Assistant.
2. Add the **ESPHome Elements Preview** integration in **Settings → Devices & Services → Add Integration** (auto-discovers ESPHome devices).
3. Add the `custom:elements-preview-card` card to any Lovelace dashboard:

```yaml
type: custom:elements-preview-card
device: elements
```

| Card Field | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `device` | string | auto | ESPHome node name (optional if only one device or named `elements`) |
| `fps` | int (`1..50`) | `25` | Stream frame rate |
| `pad` | float (`0..0.5`) | `0.2` | Gap ratio between rendered pixels (`0` for flush squares) |
| `shape` | enum | `circle` | Pixel shape (`circle` or `square`) |
| `aspect_ratio` | string | auto | Optional CSS aspect ratio override |
| `background` | string | `#000000` | Card background CSS color |
| `off_color` | string | `#111111` | Pixel color when display is disabled or LED is dark |
