[← Docs](README.md) · **Concepts:** **Setup** · [Layout](layout.md) · [Events](events.md) · [Bindings](bindings.md) · [Colors](colors.md) · [Transitions](transitions.md) · [Fonts & Icons](typography_and_icons.md) · [Canvas](canvas.md) · [Architecture](architecture.md)

# Setup, Output & Web Preview

Top-level `elements:` configuration, direct linear-light `light:` output, `display:` output for LCDs, power lifecycle actions, and `/preview` + Home Assistant preview card integration.

---

## Top-Level `elements:` Options

<!-- BEGIN:GENERATED_SUBPROPS:component -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | `None` | Optional `ElementComponent` ID required for power actions, conditions, or C++ calls. |
| `display` | ID | — | Target `display::Display` ID for LCDs or buffered displays (mutually exclusive with `light`). |
| `light` | [`LightOutput`](#direct-addressable-light-output-light) | — | Direct `AddressableLightState` output (mutually exclusive with `display`). |
| `enabled` | boolean | `true` | Initial power state on boot (`false` skips drawing until `elements.enable`). |
| `enable_transition` | [`TransitionType`](transitions.md#transition-types-transitiontype) | `NONE` | Transition played from black to the active root on `elements.enable`. |
| `disable_transition` | [`TransitionType`](transitions.md#transition-types-transitiontype) | inverse of `enable_transition` | Transition played to black on `elements.disable`. |
| `transition_duration` | time | `300ms` | Duration of enable/disable power transitions. |
| `transition_easing` | [`TransitionEasing`](transitions.md#easing-curves-transitioneasing) | `EASE_IN_OUT` | Easing curve for power transitions. |
| `sdf_fonts` | list[[`SdfFont`](typography_and_icons.md#sdf-fonts-sdf_fonts)] | `[]` | Pre-rendered FreeType SDF glyph atlas definitions. |
| `sdf_icons` | list[[`SdfIcon`](typography_and_icons.md#sdf-icons-sdf_icons)] | `[]` | Pre-rendered MDI or `.svg` vector icon definitions. |
| `color_maps` | list[[`ColorMap`](colors.md#color-maps-color_maps)] | `[]` | Reusable numeric/categorical value-to-color lookup tables. |
| `element` | [`Element`](elements/element.md) | **Required** | Root element of the display tree. |
<!-- END:GENERATED_SUBPROPS:component -->

> [!IMPORTANT]
> Configure **at most one** of `light:` or `display:` on `elements:`. Omitting both is also valid when driving rendering manually from C++ `draw()` calls.

---

## Direct Addressable Light Output (`light:`)

Direct `light:` mode renders into an internal [`Surface`](architecture.md#adaptive-surface-rambuffert-and-surfacepool) and flushes once per frame in linear light directly via `set_raw()`, avoiding double gamma mapping, ESPHome default fades, and dark-pixel clamping.

<!-- BEGIN:GENERATED_SUBPROPS:light -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Target `light::AddressableLightState` ID (must use `gamma_correct: 1.0`, `default_transition_length: 0s`). |
| `width` | int (`>= 1`) | **Required** | Matrix width in pixels. |
| `height` | int (`>= 1`) | **Required** | Matrix height in pixels. |
| `update_interval` | time | `20ms` | Target frame refresh interval. |
| `pixel_mapper` | lambda | — | Custom C++ `(int x, int y) -> int` LED index function (mutually exclusive with `pixel_map`). |
| `pixel_map` | [`PixelMap`](#declarative-pixel-mapping-pixel_map) | — | Declarative single- or multi-panel wiring layout compiled into a `PROGMEM` LUT (mutually exclusive with `pixel_mapper`). |
| `dither` | `NONE` \| `SPATIAL` \| `TEMPORAL` | `NONE` | 4×4 Bayer dithering mode (`TEMPORAL` rotates across 4 frames with dark-pixel strobe suppression). |
| `color_balance` | list[3 pct/float] | `[100%, 100%, 100%]` | Per-channel `[R, G, B]` linear gain applied alongside brightness. |
| `brightness` | [`FloatBinding`](bindings.md#numeric-bindings-floatbinding) / pct | `0.5` | Perceptual `0.0..1.0` (`0%..100%`) brightness mapped via `gamma`. |
| `brightness_scale` | [`FloatBinding`](bindings.md#numeric-bindings-floatbinding) / pct | `1.0` | Dynamic multiplier (`0.0..1.0`) applied on top of `brightness`. |
| `gamma` | float (`0.5..4.0`) | `2.8` | Shared Flash `LinearLut` exponent used for anti-aliasing and LED output. |
<!-- END:GENERATED_SUBPROPS:light -->

### Declarative Pixel Mapping (`pixel_map:`)

<!-- BEGIN:GENERATED_SUBPROPS:pixel_map -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `order` | `ROW_PROGRESSIVE` \| `ROW_SERPENTINE` \| `COLUMN_PROGRESSIVE` \| `COLUMN_SERPENTINE` | `ROW_PROGRESSIVE` | LED scan order within each panel. |
| `origin` | `TOP_LEFT` \| `TOP_RIGHT` \| `BOTTOM_LEFT` \| `BOTTOM_RIGHT` | `TOP_LEFT` | Corner containing LED `0` of each panel. |
| `panels` | list[Panel] | single full-grid panel | Tiled sub-panels in strip wiring order. |
<!-- END:GENERATED_SUBPROPS:pixel_map -->

#### Panel Entries (`pixel_map.panels:`)

<!-- BEGIN:GENERATED_SUBPROPS:pixel_map_panel -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `x` | int (`>= 0`) | **Required** | Panel left pixel origin in display coordinates. |
| `y` | int (`>= 0`) | **Required** | Panel top pixel origin in display coordinates. |
| `width` | int (`>= 1`) | **Required** | Panel width in pixels. |
| `height` | int (`>= 1`) | **Required** | Panel height in pixels. |
| `order` | Scan order enum | inherited | Overrides top-level `pixel_map.order` for this panel. |
| `origin` | Origin enum | inherited | Overrides top-level `pixel_map.origin` for this panel. |
| `offset` | int (`>= 0`) | running pixel sum | Starting LED strip index for this panel. |
<!-- END:GENERATED_SUBPROPS:pixel_map_panel -->

Compile-time validation requires the referenced `light:` to use raw linear passthrough:
- `gamma_correct: 1.0`
- `default_transition_length: 0s`
- No `color_correct` or `power_estimation`

```yaml no-validate
light:
  - platform: esp32_rmt_led_strip
    id: led_light
    channel_colors: GRB
    pin: GPIO12
    num_leds: 1024
    chipset: WS2812B
    gamma_correct: 1.0
    default_transition_length: 0s
```

```yaml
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
    brightness_scale:
      number: elements_brightness
    pixel_map:
      order: row_serpentine
      origin: bottom_left
  element:
    type: clock
    time: current_time
```

For multi-panel matrices (e.g. four tiled 16×16 panels forming a 32×32 display), list each panel under `pixel_map.panels:` in strip wiring order:

```yaml
pixel_map:
  order: column_serpentine
  panels:
    - { x: 0, y: 16, width: 16, height: 16, origin: top_left }
    - { x: 0, y: 0, width: 16, height: 16, origin: bottom_right }
    - { x: 16, y: 16, width: 16, height: 16, origin: top_left }
    - { x: 16, y: 0, width: 16, height: 16, origin: bottom_right }
```

Scripts and automations can also adjust `brightness_scale` imperatively with `elements.set_brightness_scale`.

### Using `display:` Mode (LCDs & Buffered Displays)

For SPI/I2C LCD panels or custom display components, omit `light:` and pass `display: <display_id>`. Do not add an ESPHome `lambda:` on that `display:` component — `elements` flushes each completed frame automatically.

---

## Power Lifecycle Actions & Conditions

Control and inspect display power state and brightness cleanly without toggling power rails or triggering stale partial frames:

| Action | Fields | Behavior |
| :--- | :--- | :--- |
| `elements.enable` | `id` (Required), `transition` (Optional, templatable [`TransitionType`](transitions.md#transition-types-transitiontype)) | Marks component enabled and plays `enable_transition` from black to the active tree |
| `elements.disable` | `id` (Required), `transition` (Optional, templatable [`TransitionType`](transitions.md#transition-types-transitiontype)) | Plays `disable_transition` to black, flushes an all-black frame, hides children (`on_hide`), and pauses frame ticks |
| `elements.set_brightness_scale` | `id` (Required), `scale` (Required, templatable `0.0..1.0` or `0%..100%`) | Sets a static `brightness_scale` multiplier at runtime |

| Condition | Fields | True When |
| :--- | :--- | :--- |
| `elements.is_enabled` | `id` (Required; supports simple ID shorthand) | Component is enabled (`is_enabled() == true`) |
| `elements.power_state` | `id` (Required), `state` (`DISABLED`, `ENABLING`, `ENABLED`, or `DISABLING`) | Component's current `power_state()` equals `state` |

```yaml no-validate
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

interval:
  - interval: 60s
    then:
      - if:
          condition:
            elements.power_state:
              id: elements_display
              state: DISABLED
          then:
            - component.update: temperature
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

```yaml no-validate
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
| `background` | string | `#0a0a0d` | Card background CSS color |
| `off_color` | string | `#17171c` | Pixel color when display is disabled or LED is dark |
