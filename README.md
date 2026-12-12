# ESPHome Elements

[![Build Status](https://github.com/renggli/esphome-elements/actions/workflows/ci.yml/badge.svg)](https://github.com/renggli/esphome-elements/actions/workflows/ci.yml)
[![GitHub Issues](https://img.shields.io/github/issues/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/issues)
[![GitHub Forks](https://img.shields.io/github/forks/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/network)
[![GitHub Stars](https://img.shields.io/github/stars/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/stargazers)
[![GitHub License](https://img.shields.io/badge/license-MIT-blue.svg)](https://raw.githubusercontent.com/renggli/esphome-elements/main/LICENSE)

Personalize your LED matrix with [ESPHome](https://esphome.io) Elements, a custom component to easily combine text, images, and custom visualizations.

![ESPHome Elements Example](assets/frame.gif)

## Basic Setup

To integrate _ESPHome Elements_ into your project, simply add the following to your ESPHome configuration file:

```yaml
external_components:
  - source: github://renggli/esphome-elements
```

Next, define an [Addressable Light Component](https://esphome.io/components/light/index.html) that is connected to an [Addressable Light Display](https://esphome.io/components/display/addressable_light.html). Configure both parts according to your display hardware. You do not need to define a `lambda` for rendering, as _ESPHome Elements_ will manage the display updates.

```yaml
light:
  # configuration of addressable light component (raw linear pass handled by elements)
  - id: led_light
    gamma_correct: 1.0
    default_transition_length: 0s
    ...
```

Finally, define the `elements` configuration block. Direct `light:` output renders in a single linear-light pass with temporal dithering directly to the LEDs (avoiding double gamma mapping and ESPHome's fade/dark-pixel-clamp interference); `display:` remains supported for LCD panels and display buffers. Here's an example showing a default animation of the [custom element](#custom-element):

```yaml
elements:
  id: elements_display
  light:
    id: led_light
    width: 32
    height: 32
    update_interval: 20ms
    dither: temporal
    brightness: 0.5
  element:
    type: custom
```

The `elements` component also supports:

- **display** (Optional, ID): Target `display::Display` component (mutually exclusive with `light`). If an `addressable_light` display is used, set `gamma_correct: 2.2` on the underlying `light` so linear blending matches display gamma.
- **light** (Optional, block): Direct `AddressableLightState` output (mutually exclusive with `display`). Enforces `gamma_correct: 1.0`, `default_transition_length: 0s`, no `color_correct`, and no `power_estimation` on the referenced light via final validation:
  - **id** (Required, ID): `AddressableLightState` ID.
  - **width** / **height** (Required, int): Grid dimensions in pixels.
  - **update_interval** (Optional, time): Target refresh cadence (default `20ms`).
  - **pixel_mapper** (Optional, lambda): Maps `(int x, int y)` to linear LED strip index.
  - **dither** (Optional, enum): `temporal` (default, 4-frame spatial/temporal Bayer dithering) or `none`.
  - **color_balance** (Optional, list of 3 percentages): Per-channel `[R, G, B]` white balance applied once in linear light (default `[100%, 100%, 100%]`).
  - **brightness** (Optional, float / percentage / FloatBinding): Master brightness (`0.0..1.0`, default `0.5`) or dynamic `sensor`/`lambda` binding with optional `curve` and `smoothing`. Combined with runtime `id(comp).set_brightness_scale(scale)`.
  - **gamma** (Optional, float `0.5..4.0`): Shared Flash `LinearLut` gamma used for both `Canvas` anti-aliasing and LED output (default `2.2`).
- **enabled** (Optional, boolean): Whether the element tree updates and draws on startup (default `true`).
- **enable_transition** (Optional, TransitionType): Visual transition played when enabling the component (from black to the active root element; default `NONE`). See [Select transitions](#select-transitions) for all supported effects.
- **disable_transition** (Optional, TransitionType): Visual transition played when disabling the component (from the active root element to black). Defaults to the spatial/directional inverse of `enable_transition` (for example `iris_out` → `iris_in`, `slide_left` → `slide_right`).
- **transition_duration** (Optional, time): Duration of enable/disable transitions (default `300ms`).
- **transition_easing** (Optional, TransitionEasing): Easing curve for enable/disable transitions (default `EASE_IN_OUT`).
- **elements.enable** / **elements.disable** (Action): Enable or disable an `elements` component by `id`, with an optional templatable `transition:` override (`TransitionType`). When a disable transition finishes, `ElementComponent` flushes an all-black frame, hides the root element (`on_hide` releases transient buffers), and pauses the loop until re-enabled.

### Web Preview & Home Assistant

When ESPHome's `web_server:` component is enabled, `elements` exposes a live, single-pass web preview with zero idle overhead when no viewer is connected:

- **`/preview`**: Serves a dark, frameless live HTML `<canvas>` preview that connects to `/stream`, automatically scaling at full display resolution (`devicePixelRatio`) to fit the browser window or Home Assistant **Webpage** card (`http://<device-ip>/preview`) and disconnecting when hidden or off-screen. Supports query parameters:
  - `fps`: Stream frame rate (`1..50`, default `25`).
  - `pad`: Gap ratio between LEDs (`0..0.5`, default `0.2`; set `0` for seamless pixels).
  - `shape`: `circle` (default) or `square`.
- **`/stream`**: Streams framed little-endian RGB565 frames (`application/octet-stream`, `Cache-Control: no-store`) captured directly from the rendered `Surface` in a single pass, using PackBits RLE compression when smaller than raw RGB565 and deduplicating identical frames. Supports optional `?fps=1..50` (default `25`).

#### Home Assistant over HTTPS

When Home Assistant is served over `https://`, browsers block `http://<device-ip>/preview` iframes as mixed content and remote sessions cannot reach the device directly on the LAN. Use the bundled [homeassistant/custom_components/elements_preview](homeassistant/custom_components/elements_preview) integration to proxy `/stream` through Home Assistant with authentication and render it natively in a Lovelace card:

1. Copy `homeassistant/custom_components/elements_preview` into your Home Assistant `/config/custom_components/elements_preview` directory and restart Home Assistant.
2. In Home Assistant, go to **Settings → Devices & Services → Add Integration** and add **ESPHome Elements Preview** (one-time setup; no `configuration.yaml` required). Device hosts are discovered dynamically from Home Assistant's ESPHome integration.
3. Add the `custom:elements-preview-card` card to any dashboard (no manual Lovelace resource registration needed), setting `device` to your ESPHome node name (for multiple displays, add one card per `device`):

```yaml
type: custom:elements-preview-card
device: elements
fps: 25
pad: 0.2
shape: circle
```

Optional card fields: `aspect_ratio`, `background`, and `off_color`. If only one device (or a device named `elements`) is present, `device` can be omitted. Optional `elements_preview:` entries in `configuration.yaml` (`devices: { <name>: http://<host>:<port> }`) are only needed to override a non-80 `web_server` port or add a display not registered in Home Assistant's ESPHome integration.

[![ESPHome Elements Lissajous Animation](assets/lissajous.png)](https://www.youtube.com/shorts/Ih7tS33tRmk)

For a complete configuration example demonstrating various features, refer to [elements.yaml](elements.yaml), [example_text.yaml](example_text.yaml), [example_composition.yaml](example_composition.yaml), [example_animations.yaml](example_animations.yaml), [example_transitions.yaml](example_transitions.yaml), [example_blends.yaml](example_blends.yaml), and [example_weather.yaml](example_weather.yaml).

## Elements

_ESPHome Elements_ provides a variety of configurable elements to dynamically compose and sequence content on your LED matrix, allowing for sophisticated displays with text, images, and advanced visualizations.

### Common Element Options & Triggers

All elements support the following condition and trigger options out-of-the-box:

- **when** (Optional, Condition): Declaratively gates element activeness (`is_active()`). Accepts a `binary_sensor` ID, a lambda returning `bool`, or a structured condition object (`binary_sensor`, `sensor` with `above`/`below`, `text_sensor` with `state`/`non_empty`, `all`, `any`, `not`).
- **on_show** (Optional, Action): An automation to perform when the element becomes visible on the display. This is useful for performing setup tasks or starting other actions.
- **on_hide** (Optional, Action): An automation to perform when the element is no longer visible on the display. This can be used to clean up resources or stop actions.
- **on_complete** (Optional, Action): An automation to perform when the element finishes displaying (supported on elements that can complete, such as scrolling text, composition containers, `timeout`, and `repeat`). Completions also bubble up to parent elements (for example, `sequence` and `random` auto-advance by default when their active child completes).

### Reusable Bindings, Color Maps & Smoothing

Top-level `color_maps:` on `elements:` define reusable Flash-backed palettes for dynamic severity coloring across `text`, `rectangle`, and `bar` elements:

```yaml
elements:
  display: led_display
  color_maps:
    - id: temp_colors
      mode: stepped
      stops:
        - { value: 5, color: "#40c4ff" }
        - { value: 23, color: "#69f0ae" }
        - { value: 35, color: "#ff7043" }
    - id: aq_colors
      cases:
        AIR: "#26c6da"
        CO2: "#ff9800"
      default: "#ff5252"
```

Numeric bindings (`bar` `sensor:` / `lambda:`) also accept `curve:` (piecewise-linear `[x, y]` knots) and `smoothing:` (`mode: none | exponential | linear | spring`, `duration`, `snap_on_show`).

### Text Element

_Displays static or dynamically computed textual information, labels, or messages._

![Text Element Overview](assets/text.webp)

The `text` element supports one of a fixed string, a `sensor` + `format`, a `text_sensor`, or a dynamic `lambda` (mutually exclusive):

- **text** (Optional, string): Fixed string to be displayed (can be omitted when updated at runtime via `id(...).set_text(...)`).
- **sensor** (Optional, ID): ESPHome numeric `sensor` formatted via `format` (returns inactive when unavailable/`NaN`).
- **format** (Optional, string): `printf` format string used with `sensor` (defaults to `"%.1f"`).
- **text_sensor** (Optional, ID): ESPHome `text_sensor` bound directly without helper lambdas.
- **lambda** (Optional, lambda): Lambda function returning `std::string` (`TextElement& element`). Return an empty string when no content should be displayed (the element reports inactive and is skipped by selection elements).

The `text` element supports ESPHome bitmap fonts, bundled `sdf_fonts:` FreeType atlases, or the built-in analytic vector `stroke` font (`font: stroke`), with the following configuration variables:

- **font** (Required, ID or `stroke`): The font ID (an ESPHome `font` component ID, an `sdf_fonts` ID declared on `elements`, or `"stroke"` for the built-in zero-atlas vector SDF font).
- **font_size** (Optional, float): Target em height in pixels (`>= 1.0`, scaling SDF/stroke fonts cleanly across display resolutions).
- **weight** (Optional, float): Stroke/contour weight adjustment in pixels (`-4.0..4.0`).
- **letter_spacing** (Optional, float): Extra horizontal tracking between glyphs in pixels (`-8.0..16.0`).
- **color** (Optional, Color, ColorScheme, or ColorMap binding): Solid color, `ColorScheme` gradient/palette, or `{ color_map: <id>, source?: <sensor_id> }` mapping. Defaults to white.
- **color_direction** (Optional, enum): Gradient direction (`HORIZONTAL` default, `VERTICAL`, `DIAGONAL`, `RADIAL`, `CONIC`).
- **background_color** (Optional, ID or #rrggbb): Optional rectangular background fill behind the text box.
- **outline_color** (Optional, ID or #rrggbb): Outline color for SDF and stroke fonts (defaults to black).
- **outline_width** (Optional, float): Outline thickness in pixels (`0.0..8.0`).
- **glow_color** (Optional, ID or #rrggbb): Outer glow tint for SDF and stroke fonts.
- **glow_radius** (Optional, float): Glow falloff radius in pixels (`0.0..16.0`).
- **glow_alpha** (Optional, float): Glow peak alpha in `0.0..1.0`.
- **anchor** (Optional, Anchor): Specifies the reference point of the text box with an absolute `offset` and/or a relative `fraction`. This is used in conjunction with align to position the text.
- **align** (Optional, enum): Specifies how the text is aligned at the point defined by the anchor (and how individual lines in multi-line blocks align within the block). Possible values are
  `TOP`, `CENTER_VERTICAL`, `BASELINE`, `BOTTOM`, `LEFT`, `CENTER_HORIZONTAL`, `RIGHT`, `TOP_LEFT`, `TOP_CENTER`, `TOP_RIGHT`, `CENTER_LEFT`, `CENTER` (default), `CENTER_RIGHT`, `BASELINE_LEFT`, `BASELINE_CENTER`, `BASELINE_RIGHT`, `BOTTOM_LEFT`, `BOTTOM_CENTER`, and `BOTTOM_RIGHT`.
- **wrap** (Optional, enum): Multi-line wrapping mode: `NONE` (default, still honors explicit `\n` newlines), `WORD` (wraps on whitespace with char fallback for long words), or `CHAR`.
- **line_spacing** (Optional, float): Extra vertical spacing in pixels added between wrapped lines (defaults to `0.0`).
- **max_lines** (Optional, int): Maximum number of rendered lines (`>= 1`).
- **ellipsis** (Optional, boolean): Appends `"..."` to the final kept line when `max_lines` truncates overflowing text. Defaults to `false`.
- **scroll_mode** (Optional, enum): Specifies the scrolling behavior of the text, if any. Useful for long texts that exceed the display area. Possible values are `NONE` (default), `LEFT_TO_RIGHT`, `RIGHT_TO_LEFT`, `BOTTOM_TO_TOP`, and `TOP_TO_BOTTOM`. If scrolling is enabled, an `on_complete` trigger is fired each time the animation completes a full pass. Empty text is treated as inactive (`is_active()` returns `false`) and automatically skipped by selection elements.
- **scroll_style** (Optional, enum): Controls how scrolling loops: `RESET` (default, exits viewport and restarts from opposite edge), `MARQUEE` (continuous seamless wrap separated by `scroll_gap`), or `BOUNCE` (ping-pongs between start and end overflow edges).
- **scroll_speed** (Optional, float): Specifies the speed of the scrolling animation in pixels per second.
- **scroll_gap** (Optional, float): Gap in pixels between repeated copies in `MARQUEE` mode (defaults to `8.0`).
- **scroll_pause** (Optional, time): Dwell time at each endpoint of a `BOUNCE` cycle before reversing direction.
- **scroll_edge_fade** (Optional, float): Smooth linear-light alpha fade width in pixels along the active scrolling edges (`>= 0.0`, defaults to `0.0`). Isolated via a layer so underlying backdrops are preserved cleanly.
- **scroll_overflow_only** (Optional, boolean): When `true`, renders the text statically at its configured `anchor` and `align` if it fits within the element bounds along the scroll axis, and scrolls only when it overflows. Defaults to `false`.
- **scroll_overflow_pause** (Optional, time): Duration after which static text rendered via `scroll_overflow_only` fires `on_complete`. When omitted or `0s`, fitting text stays static and does not trigger `on_complete`.

The following example scrolls the string "Hello World" over the display:

```yaml
type: text
font: font_roboto_sdf
font_size: 10
scroll_mode: LEFT_TO_RIGHT
text: "Hello World"
```

### SDF Fonts (`sdf_fonts`)

Configure scalable FreeType signed-distance-field fonts directly on the `elements:` component using any TTF/OTF file, web URL, or Google Fonts shorthand (such as `"gfonts://Roboto"`):

```yaml
elements:
  display: led_display
  sdf_fonts:
    - id: font_roboto_sdf
      file: "gfonts://Roboto"
      atlas_size: 24
      spread: 4
  element:
    type: text
    font: font_roboto_sdf
    font_size: 11
    color:
      type: gradient
      from: "#ffe066"
      to: "#ff6b6b"
    outline_color: "#050a19"
    outline_width: 0.55
    text: "21.4°C"
```

- **id** (Required, ID): ID of the generated `SdfFont`.
- **file** (Required, FontFile): Local `.ttf`/`.otf` path, `gfonts://Family`, or `http(s)://` URL.
- **atlas_size** (Optional, int): Rasterized SDF atlas em size in pixels (`8..64`, default `24`).
- **spread** (Optional, int): SDF distance field padding/range in atlas pixels (`2..16`, default `4`).
- **glyphs** (Optional, list of string): Explicit glyph characters (defaults to printable ASCII + `°`).
- **glyphsets** (Optional, list of glyphset names): Named glyph sets from `esphome_glyphsets`.

### Icon Element & SDF Icons (`sdf_icons`)

Render crisp monochrome, gradient, or sensor-colored vector icons at any resolution without per-size PNGs using top-level `sdf_icons:` and `type: icon`:

![Icon Element Overview](assets/icons.png)

```yaml
elements:
  sdf_icons:
    - id: home_icon
      source: mdi:home          # Pictogrammers MDI (`mdi:<name>`) or local `.svg`
      atlas_size: 32            # 16..64 (default 32)
      spread: 4                 # 1..16 (default 4)
  element:
    type: icon
    icon: home_icon
    size: 16                    # 0 (default) fits min(bounds.w, bounds.h)
    color: "#4fc3f7"            # Color, ColorScheme, ColorMap, or dynamic binding
    glow_color: "#0288d1"
    glow_radius: 2.0
    glow_alpha: 0.4
```

- **icon** (Required, ID): References an `sdf_icons:` entry (`mdi:<name>` rendered via FreeType `FT_RENDER_MODE_SDF`, or a local `.svg` rasterized at build time via `resvg_py` + Euclidean Distance Transform).
- **color** / **direction** (Optional): Solid color, `ColorScheme` gradient, `ColorMap` palette, or dynamic binding (`ColorBinding`); `direction` controls gradient sweep (`VERTICAL` default).
- **size** (Optional, float): Icon edge length in pixels (`0` fits inside container bounds).
- **anchor** / **align** (Optional): Anchor point and alignment (`CENTER` default).
- **weight** / **outline_color** / **outline_width** / **glow_color** / **glow_radius** / **glow_alpha**: Shared SDF morphological styling.

The following example displays a dynamic sensor value:

```yaml
type: text
font: font_roboto_sdf
font_size: 10
lambda: |-
  if (id(outside_temperature).has_state()) {
    float temp = id(outside_temperature).state;
    return str_snprintf("%.1f °C", 12, temp);
  }
  return "";
```

The following example displays the current time (returning empty until time is synced):

```yaml
type: text
font: font_roboto_sdf
font_size: 10
lambda: |-
  auto t = id(current_time).now();
  return t.is_valid() ? t.strftime("%H:%M:%S") : "";
```

### Image Element

Shows static or animated images on the display.

![Image Element Overview](assets/image.png)

The following configuration variables are supported:

- **image** (Required, ID): The ID of the image to display. This references an image definition in your configuration.
- **anchor** (Optional, Anchor): Specifies the reference point of the image with an absolute `offset` and/or a relative `fraction`. This is used in conjunction with align to position the image.
- **align** (Optional, enum): Specifies how the image is aligned relative to its anchor point. This determines where the rest of the image is positioned, given the anchor's location. Possible values are `TOP`, `CENTER_VERTICAL`, `BOTTOM`, `LEFT`, `CENTER_HORIZONTAL`, `RIGHT`, `TOP_LEFT`, `TOP_CENTER`, `TOP_RIGHT`, `CENTER_LEFT`, `CENTER` (default), `CENTER_RIGHT`, `BOTTOM_LEFT`, `BOTTOM_CENTER`, `BOTTOM_RIGHT`, `HORIZONTAL_ALIGNMENT`, and `VERTICAL_ALIGNMENT`.

The following example displays the image of a cat:

```yaml
type: image
image: cat
```

### Weather Element

Displays procedural, subtly animated weather icons supporting all 15 official [Home Assistant weather conditions](https://contributors.home-assistant.io/core/entities/weather/#conditions) (`clear-night`, `cloudy`, `exceptional`, `fog`, `hail`, `lightning`, `lightning-rainy`, `partlycloudy`, `pouring`, `rainy`, `snowy`, `snowy-rainy`, `sunny`, `windy`, `windy-variant`), with both day and night variants and resolution-independent anti-aliased rendering (automatically reports inactive when unset or `NONE`).

![Weather Element Overview](assets/weather.webp)

The following configuration variables are supported:

- **condition** (Optional, enum): Initial weather condition matching Home Assistant weather state names (case-insensitive, `-` or `_`). Omit to leave inactive until updated dynamically via `set_condition(...)`.
- **night** (Optional, boolean): Renders the night variant when `true` (default `false`; `clear-night` always renders in night mode).
- **speed** (Optional, float): Animation speed multiplier (`>= 0.0`, default `1.0`). Set to `0.0` for a static icon.

The following example binds a Home Assistant weather sensor to a `weather` element:

```yaml
text_sensor:
  - platform: homeassistant
    entity_id: sensor.weather_condition_0h
    on_value:
      - lambda: id(weather_now).set_condition(x);

elements:
  ...
  element:
    type: weather
    id: weather_now
```

### Clock Element

Shows a configurable anti-aliased analog clock on the display (automatically reports inactive until time is synced).

![Clock Element Overview](assets/clock.png)

The following configuration variables are supported:

- **time** (Required, ID): The ID of a [time component](https://esphome.io/components/time/index.html). This specifies the source of the time for the clock.
- **background_color** (Optional, ID or #rrggbb): Optional circular dial fill color. Transparent when omitted.
- **border_color** (Optional, ID or #rrggbb): Optional outer ring bezel color. Hidden when omitted.
- **border_width** (Optional, float): Outer bezel thickness as a fraction of the dial radius (`0.0..1.0`, default `0.04`).
- **center_color** (Optional, ID or #rrggbb): Color of the center pivot cap. Defaults to the topmost visible hand color.
- **center_radius** (Optional, float): Radius of the center pivot cap as a fraction of the dial radius (`0.0..1.0`, default `0.055`).
- **minute_markers** (Optional, AnalogClockOptions): Configuration options for the minute markers.
- **hour_markers** (Optional, AnalogClockOptions): Configuration options for the hour markers.
- **quarter_markers** (Optional, AnalogClockOptions): Configuration options for the quarter-hour markers.
- **second_hand** (Optional, AnalogClockOptions): Configuration options for the second hand.
- **minute_hand** (Optional, AnalogClockOptions): Configuration options for the minute hand.
- **hour_hand** (Optional, AnalogClockOptions): Configuration options for the hour hand.

For each of the `AnalogClockOptions` the following fields can be defined:

- **start** (Optional, float): Starting position of the marker or hand as a fraction of the clock radius (`-1.0..1.0`). Negative values extend past the center as a counterweight tail.
- **end** (Optional, float): Ending position of the marker or hand as a fraction of the clock radius (`-1.0..1.0`).
- **width** (Optional, float): Full width at `start` as a fraction of the clock radius (`0.0..1.0`).
- **tip_width** (Optional, float): Full width at `end` as a fraction of the clock radius (`0.0..1.0`). Defaults to `width` when `width` is specified without `tip_width`.
- **tip_radius** (Optional, float): Optional circular disc radius centered at `end` as a fraction of the clock radius (`0.0..1.0`, only on `second_hand` by default).
- **color** (Optional, ID or #rrggbb): The color of the marker or hand.
- **visible** (Optional, boolean): Whether the marker or hand is visible.
- **smooth** (Optional, boolean, hands only): Whether the hand sweeps smoothly or steps cleanly.
- **pause** (Optional, time, `second_hand` only): Optional pause duration at the top of each minute (`0ms..30000ms`, default `1500ms`), completing the sweep in `60s - pause`.

The following example shows the default clock settings:

```yaml
type: clock
time: current_time
center_radius: 0.055
minute_markers:
  start: 0.88
  end: 0.96
  width: 0.025
  color: "#cccccc"
  visible: false
hour_markers:
  start: 0.72
  end: 0.96
  width: 0.070
  color: "#ffffff"
  visible: true
quarter_markers:
  start: 0.72
  end: 0.96
  width: 0.070
  color: "#ffffff"
  visible: true
second_hand:
  start: -0.30
  end: 0.65
  width: 0.032
  tip_width: 0.028
  tip_radius: 0.105
  color: "#e51919"
  visible: true
  smooth: true
  pause: 1500ms
minute_hand:
  start: -0.24
  end: 0.90
  width: 0.095
  tip_width: 0.062
  color: "#ffffff"
  visible: true
  smooth: false
hour_hand:
  start: -0.22
  end: 0.62
  width: 0.115
  tip_width: 0.085
  color: "#ffffff"
  visible: true
  smooth: true
```

### Animation Elements

Provides complex procedural animations to serve as backgrounds or standalone visualizations. The following animations are available:

`blackhole_animation`, `caustics_animation`, `clockwork_animation`, `fire_animation`, `frizzle_animation`, `interference_animation`, `julia_animation`, `kaleidoscope_animation`, `lavalamp_animation`, `lorenz_animation`, `matrix_animation`, `meatballs_animation`, `morph_animation`, `plasma_animation`, `ripples_animation`, `shadows_animation`, `solid_animation`, `spectral_animation`, `spiral_animation`, `splatter_animation`, `stars_animation`, `topo_animation`, `truchet_animation`, `tunnel_animation`, `voronoi_animation`, and `wave_animation`.

![Animations Overview](assets/animations.webp)

All animations support the following configuration variables:

- **color_scheme** (Optional, ColorScheme): Configures the color palette and gradients of the animation. Depending on the `type`, it can be `static`, `gradient`, `sequence`, `mirror`, `inverse`, `rainbow` (full 360° HSV hue rotation with optional `hue_offset`, `saturation`, and `value`), `monochromatic`, `analogous`, `complementary`, `split_complementary`, `triadic`, or `square`. Scheme colors support hex literals, RGB/HSV objects, and named ESPHome `color:` IDs; a plain color is also accepted directly as a shorthand for a 1-step `static` scheme.
- **speed** (Optional, float): A multiplier to speed up or slow down the animation. Defaults to `1.0`.

Depending on the animation type, extra options like `strength`, `cooling`, `length`, `density`, `count`, `shape`, `mode`, or `layers` might also be available.

The `solid_animation` renders 3D polyhedra with depth testing and supports:

- **mode** (Optional, string): 3D rendering mode: `wire` (default, transparent wireframe showing all edges), `hidden` (wireframe with back edges hidden behind front faces), or `solid` (solid filled faces with directional lighting mapped to the color palette).
- **shape** (Optional, string): The 3D polyhedral mesh to display:
  - **Platonic solids:** `tetrahedron`, `cube`, `octahedron`, `icosahedron`, `dodecahedron`
  - **Star polyhedra:** `stella_octangula`, `star`, `triakis_tetrahedron`, `small_stellated_dodecahedron`, `great_stellated_dodecahedron`
  - **Archimedean solids:** `truncated_tetrahedron`, `cuboctahedron`, `truncated_cube`, `truncated_octahedron`, `rhombicuboctahedron`, `truncated_cuboctahedron`, `snub_cube`, `icosidodecahedron`, `truncated_dodecahedron`, `truncated_icosahedron`, `rhombicosidodecahedron`, `truncated_icosidodecahedron`, `snub_dodecahedron`
  - **Primitives & Others:** `pyramid`, `cylinder`, `cone`, `torus`, `diamond`, `rhombic_dodecahedron`, `triangular_prism`, `pentagonal_prism`, `square_antiprism`, `pentagonal_antiprism`, `triangular_bipyramid`, `square_bipyramid`, `pentagonal_bipyramid`, `sphere`

![3D Shapes Overview](assets/shapes.png)

### Rectangle Element

Draws a rectangle with an optional `fill`, an optional inset `border`, and optional rounded corners within its bounding rectangle. Each of `fill` and `border` accepts either a single color (hex, RGB/HSV object, or ESPHome `color:` ID) or any `ColorScheme` gradient; omitting either leaves it transparent.

![Rectangle Element Overview](assets/rectangles.png)

- **fill** (Optional, Color, ColorScheme, or ColorMap binding): Interior fill color, gradient palette, or `{ color_map, source? }`.
- **border** (Optional, Color, ColorScheme, or ColorMap binding): Inset border color, gradient palette, or `{ color_map, source? }`.
- **fill_direction** (Optional, enum): Gradient axis for `fill` gradients: `horizontal` (default), `vertical`, `diagonal`, `radial`, or `conic`.
- **border_direction** (Optional, enum): Gradient axis for `border` gradients: `horizontal` (default), `vertical`, `diagonal`, `radial`, or `conic`.
- **border_width** (Optional, int): Border thickness in pixels (`>= 0`, default `1`).
- **border_radius** (Optional, int): Outer corner radius in pixels (`>= 0`, default `0`, clamped to half the shorter side).

At runtime, rectangles also expose `set_fill_color(Color)`, `clear_fill()`, `set_border_color(Color)`, and `clear_border()` for dynamic recoloring without duplicating schemes.

```yaml
type: rectangle
fill_direction: diagonal
border_direction: conic
border:
  type: rainbow
border_width: 2
border_radius: 4
fill:
  type: gradient
  from: "#001030"
  to: "#00e5ff"
```

### Bar Element

Draws a continuous progress bar or discrete segmented meter along a horizontal or vertical axis. Values outside `[min, max]` are clamped; `NaN` or non-finite values mark the element inactive (`is_active()` returns `false`).

![Bar Element Overview](assets/bars.png)

- **value** (Optional, float): Static value (mutually exclusive with `sensor` and `lambda`).
- **sensor** (Optional, ID): ESPHome numeric `sensor` bound directly to the bar.
- **lambda** (Optional, lambda): Lambda returning the current `float` value (receives `BarElement& element`).
- **curve** (Optional, list of `[x, y]`): Piecewise-linear mapping applied to the evaluated value.
- **smoothing** (Optional, Smoothing): Temporal value smoothing (`mode: none | exponential | linear | spring`, `duration`, `snap_on_show`).
- **min** / **max** (Optional, float): Value range (`max > min`, defaults `0.0` and `1.0`).
- **direction** (Optional, enum): Fill axis, either `horizontal` (default, left-to-right) or `vertical` (bottom-to-top).
- **reverse** (Optional, boolean): Reverse fill direction (`right-to-left` / `top-to-bottom`, default `false`).
- **fill** (Optional, Color, ColorScheme, or ColorMap binding): Filled bar color, gradient, or `{ color_map, source? }` (defaults to white).
- **fill_direction** (Optional, enum): Gradient axis (`horizontal`, `vertical`, `diagonal`, `radial`, `conic`; defaults to match `direction`).
- **background** (Optional, Color, ColorScheme, or ColorMap binding): Unfilled track or inactive segment color, gradient, or `{ color_map, source? }` (transparent when omitted).
- **segments** (Optional, int): Number of discrete meter segments (`0..64`; `0` = continuous bar, default `0`).
- **gap** (Optional, int): Pixel gap between segments when `segments > 0` (`>= 0`, default `1`).
- **tip_color** (Optional, Color): Optional leading-edge highlight color in continuous mode.
- **tip_width** (Optional, float): Leading-edge highlight width in pixels (`>= 0`, default `2.0`).
- **border_radius** (Optional, int): Outer corner radius in pixels (`>= 0`, default `0`).

```yaml
type: bar
min: 0
max: 5
value: 3
segments: 5
gap: 1
fill: "#ff9800"
background: "#202024"
```

### Gauge Element

Draws a radial arc meter inside its bounding square with optional background track, end caps, tick marks, indicator needle, `FloatBinding` smoothing, and `ColorScheme` / `ColorMap` coloring:

![Gauge Element Overview](assets/gauges.webp)

- **value** / **sensor** / **lambda** (Optional, FloatBinding): Static value, bound `sensor`, or lambda (`GaugeElement& element`) with optional `curve` and `smoothing`.
- **min** / **max** (Optional, float): Scale endpoints (`max > min`, defaults `0.0` and `100.0`).
- **start_angle** / **sweep_angle** (Optional, float): Starting angle in degrees clockwise from 3 o'clock (default `135.0`) and arc sweep (`1.0..360.0`, default `270.0`).
- **thickness** (Optional, float): Arc stroke width in pixels (`> 0`, default `3.0`).
- **color** / **color_direction** (Optional): Color, `ColorScheme`, `ColorMap` binding, and gradient direction (`HORIZONTAL` default).
- **track_color** (Optional, Color or `null`): Unfilled track arc color (default `#1a1d24`, `null` hides).
- **cap** (Optional, `ROUND` | `BUTT`): Arc end-cap style (default `ROUND`).
- **needle** / **needle_color** (Optional): Render tapered pointer from center (`false` default, `#ffffff`).
- **ticks** / **tick_color** (Optional): Number of inner rim tick marks (`0..24`, default `0`, `#666677`).

```yaml
type: gauge
sensor: wind_speed
min: 0
max: 60
thickness: 3
ticks: 7
needle: true
color:
  type: gradient
  from: "#00e5ff"
  to: "#ff5252"
```

### Graph Element

Maintains a PSRAM-aware history ring buffer sampled continuously in the background via `ElementComponent::add_background_updater` (even while off-screen or while display output is disabled) and plots `line`, `area`, or `bars` charts:

![Graph Element Overview](assets/graphs.webp)

- **value** / **sensor** / **lambda** (Optional, FloatBinding): Numeric data source with optional `curve`.
- **sample_interval** (Optional, time): Sampling period (default `60s`).
- **max_samples** / **duration** (Optional, mutually exclusive): Ring buffer length (`2..256`, default `32`; `duration` computes `duration / sample_interval`).
- **min** / **max** (Optional, float): Fixed vertical bounds (specify both together; omitted auto-scales over buffered history).
- **min_span** (Optional, float): Minimum auto-scaled vertical range centered around data (default `1.0`).
- **style** (Optional, `LINE` | `AREA` | `BARS`): Plot style (default `LINE`).
- **line_width** (Optional, float): Stroke width in `LINE`/`AREA` modes (default `1.25`).
- **fill_alpha** (Optional, float): Shaded area alpha in `AREA` mode (`0.0..1.0`, default `0.35`).
- **color** / **color_direction** (Optional): Solid color, `ColorScheme`, or `ColorMap` binding (`VERTICAL` default).
- **background** / **grid_color** / **show_current_dot**: Optional fill backdrop, midline/baseline grid, and latest-point dot (`true` default).

```yaml
type: graph
sensor: outside_temperature
style: area
sample_interval: 10min
duration: 4h
fill_alpha: 0.35
color: "#00e5ff"
```

### Custom Element

Allows for user-defined, highly specific visual elements or behaviors beyond the built-in options. Both `type: custom` and `type: custom_animation` are supported.

![Custom Element Overview](assets/custom.png)

The following configuration variables are supported:

- **draw** (Optional, lambda): A lambda function that defines how the element is rendered onto the canvas. This is the core of a custom element, allowing you to draw anything you want using `Canvas` SDF and pixel drawing primitives. The variable `element` refers to the custom element, `canvas` to the `elements::Canvas`, `bounds` to the element's `elements::Rect<float>` drawing rectangle (`bounds.x`, `bounds.y`, `bounds.w`, `bounds.h`), and `time` to the pre-scaled drift-free relative elapsed time in seconds (float). If the lambda is not set, the default lissajous animation is displayed.
- **when** (Optional, Condition): Universal element condition gating activeness (available on all elements).

The following example displays a yellow circle in the center of the element's bounds when the weather is sunny, and otherwise a blue rectangle, automatically adapting to the available region:

```yaml
type: custom
when: !lambda 'return id(outside_weather).has_state();'
draw: |-
  auto state = id(outside_weather).state;
  float cx = bounds.x + bounds.w * 0.5f;
  float cy = bounds.y + bounds.h * 0.5f;
  if (state == "sunny") {
    canvas.fill_circle({cx, cy}, 8.0f, Color(0xffff00));
  } else {
    canvas.fill_rect({cx - 8.0f, cy - 8.0f, 16.0f, 16.0f}, Color(0x0000ff));
  }
```

### Composition Elements

Arranges multiple elements within the display area to create a cohesive visual layout.

![Composition Elements Overview](assets/composition.png)

1. `flex` arranges its children along a `row` (default) or `column` axis with configurable spacing, alignment, collapsing, and per-child flex sizing.
2. `horizontal` is a shorthand for `flex` with `direction: row`.
3. `vertical` is a shorthand for `flex` with `direction: column`.
4. `overlay` displays its children stacked on top of each other, with optional per-layer `blend_mode` (`normal`, `add`, `screen`, `multiply`, `lighten`, `darken`), `alpha` (`0.0..1.0`, default `1.0`), and optional sub-box placement (`width`, `height`, `anchor`, `align`, `offset`) for corner pips, floating badges, or edge status strips. When all layers use `normal`, `1.0` alpha, and full-bounds placement, children draw directly onto the canvas with zero off-screen buffering.

The following configuration variables are supported on all composition elements:

- **active_mode** (Optional, enum): Specifies how the activity state of the children should propagate to the container. Possible values are:
  - `ALWAYS`: the container is always active;
  - `ANY`: the container is active, if any of its children are (default for `overlay`);
  - `ALL`: the container is active, if all of its children are (default for `flex`, `horizontal`, and `vertical`); and
  - `NEVER`: the container is never active.
- **complete_mode** (Optional, enum): Specifies how child `on_complete` events propagate to the container. Possible values are:
  - `ALL` (default): completes once every active child capable of completing has completed at least once;
  - `ANY`: completes whenever any active child completes; and
  - `NEVER`: ignores child completions.
- **elements** (Required, Array&lt;Element&gt;): A list of child elements in the desired drawing order.

Additionally, `flex`, `horizontal`, and `vertical` support:

- **direction** (Optional, enum, only on `flex`): Main layout axis, either `row` (default) or `column`.
- **gap** (Optional, int): Spacing in pixels between adjacent participating children (default `0`).
- **justify_content** (Optional, enum): Distributes leftover main-axis space when children do not grow to fill the container. Possible values are `START` (default), `CENTER`, `END`, `SPACE_BETWEEN`, `SPACE_AROUND`, and `SPACE_EVENLY`.
- **collapse_inactive** (Optional, boolean): When `true` (default), inactive children take zero space and omit gaps so active siblings expand into the available space. When `false`, inactive children keep their allocated slot.

Direct children of `flex`, `horizontal`, and `vertical` also support CSS-style sizing fields:

- **flex_basis** (Optional, int): Base main-axis size in pixels (default `0`).
- **flex_grow** (Optional, float): Share of remaining positive space. Defaults to `1.0` when `flex_basis` is omitted and `0.0` when `flex_basis` is set.
- **flex_shrink** (Optional, float): Shrink factor when total `flex_basis` exceeds the container size (default `1.0`).
- **flex** (Optional, float): Shorthand for `flex_grow` with `flex_basis: 0` (cannot be combined with `flex_grow`).

The following example displays a fixed 10px header above a growing time body with a 1px gap:

```yaml
type: flex
direction: column
gap: 1
elements:
  - type: text
    flex_basis: 10
    font: font_roboto_sdf
    font_size: 9
    text: "Time"
  - type: text
    flex: 2
    font: font_roboto_sdf
    font_size: 12
    lambda: |-
      auto t = id(current_time).now();
      return t.is_valid() ? t.strftime("%H:%M") : "";
```

### Selection Elements

This category of elements displays exactly one child at a time, with different strategies for choosing which one.

![Selection Transitions Overview](assets/transitions.webp)

- `priority`: Displays the first active child element in its list, re-evaluated each frame based on each child's `is_active` state.
- `sequence`: Presents its active children in a defined order, automatically advancing when the current child completes (configurable via `auto_advance`) and skipping inactive children. Use the `elements.next` and `elements.prev` actions to advance manually.
- `random`: Shows its active children in a random order, avoiding recently shown items, automatically advancing when the current child completes (configurable via `auto_advance`) and skipping inactive children. Use the `elements.next` and `elements.prev` actions to advance manually.

**Navigation Actions:**

To control `sequence` and `random` elements from automations, use the following actions:

- `elements.next` / `elements.prev`: Advance to the next or previous active child (`id` required; optional `transition` overrides the element's configured transition for this step, e.g. `none` to switch immediately without animating).
- `elements.go_to`: Switch directly to a child specified by `index` or `element` (`id` required; optional `transition` overrides the element's configured transition for this jump).
- `elements.push`: Enqueue one `element` or a list of `elements` on a `random` element, with optional `clear` (clear existing queue), `advance` (immediately advance to the next item), and `transition` (override the transition when `advance: true`).
- `elements.clear_queue`: Clear any queued items on a `random` element (`id` required).

The following configuration variables are supported:

- **elements** (Required, Array&lt;Element&gt;): A list of child elements.
- **auto_advance** (Optional, boolean, only on `sequence` and `random`): Whether to automatically advance to the next active child when the current child completes. Defaults to `true`.
- **transition** (Optional, enum): Animated transition when switching between screens (`none` default):
  - *Fade, dissolve & mosaic*: `fade`, `fade_black` (dip through black), `dissolve`, `checkerboard`, `pixelate`
  - *Slide, cover & reveal*: `slide_left`, `slide_right`, `slide_up`, `slide_down`, `cover_left`, `cover_right`, `cover_up`, `cover_down`, `reveal_left`, `reveal_right`, `reveal_up`, `reveal_down`
  - *Wipes, splits & blinds*: `wipe_left`, `wipe_right`, `wipe_up`, `wipe_down`, `wipe_up_left`, `wipe_up_right`, `wipe_down_left`, `wipe_down_right`, `split_horizontal_out`, `split_horizontal_in`, `split_vertical_out`, `split_vertical_in`, `blinds_horizontal`, `blinds_vertical`
  - *Geometric, clock, zoom & flip*: `iris_out`, `iris_in`, `diamond_out`, `diamond_in`, `box_out`, `box_in`, `clock_cw`, `clock_ccw`, `zoom_in`, `zoom_out`, `flip_horizontal`, `flip_vertical`
  Both outgoing and incoming screens keep animating during the transition.
- **transition_duration** (Optional, time): Duration of the transition animation (default `300ms`).
- **transition_easing** (Optional, enum): Easing curve (`linear`, `ease_in`, `ease_out`, `ease_in_out` default, `ease_in_out_cubic`, or `ease_out_back`).
- **reverse_on_prev** (Optional, boolean): Automatically reverse directional/in-out transitions (slides, covers, reveals, wipes, splits, iris/diamond/box, clock sweeps, and zoom) on `prev()` calls (default `true`).
- **on_change** (Optional, Action): An automation to perform when the active child changes. The variables `from_index` and `to_index` provide the indices of the transition.

### Delegate Elements

Changes the default behavior of elements by wrapping them.

![Delegate Elements Overview](assets/delegates.webp)

- `timeout`: Wraps a single child element and fires `on_complete` based on configurable time bounds and child completion. The timer resets each time the element becomes visible or completes.
  - **duration** (Optional, time): Exact duration after which `on_complete` fires (cannot be combined with `min_duration` or `max_duration`).
  - **min_duration** (Optional, time): Minimum visible time before a child's `on_complete` can trigger `timeout`'s `on_complete` (or before completing a non-completing child when `max_duration` is unset).
  - **max_duration** (Optional, time): Maximum visible time after which `on_complete` fires even if the child has not completed.
- `repeat`: Wraps a single child element and fires `on_complete` after the child completes a configured number of times.
  - **count** (Optional, int): Number of child completions required before `on_complete` fires (default `1`).
- `padding`: Insets the drawing area of a single child element (at least one inset option must be set).
  - **all** (Optional, int): Default pixel inset for all four sides.
  - **horizontal** (Optional, int): Pixel inset for `left` and `right` (overrides `all`).
  - **vertical** (Optional, int): Pixel inset for `top` and `bottom` (overrides `all`).
  - **top** / **right** / **bottom** / **left** (Optional, int): Per-side pixel insets (override `horizontal`/`vertical`/`all`).
- `effect`: Modulates a single child element's opacity over time using pooled layer compositing.
  - **effect** (Optional, enum): `PULSE` (default, smooth cosine oscillation), `BLINK` (square wave), `FADE_IN` (eased transition on show, fires `on_complete`), or `FADE_OUT` (eased transition on show, fires `on_complete`).
  - **period** (Optional, time): Oscillation period for `PULSE` and `BLINK` (default `2000ms`).
  - **min_alpha** / **max_alpha** (Optional, float): Opacity range in `0.0..1.0` (defaults `0.0` / `1.0`).
  - **duty_cycle** (Optional, float): Active fraction in `0.0..1.0` for `BLINK` (default `0.5`).
  - **duration** / **easing** (Optional): Transition duration (default `500ms`) and curve (`TransitionEasing`, default `ease_in_out`) for `FADE_IN` / `FADE_OUT`.
- `transform`: Applies 2D affine transforms around a pivot anchor to a single child element (uses a zero-allocation `push_translate` fast path when unscaled and unrotated).
  - **pivot** (Optional, Anchor): Transform origin in bounds coordinates (default `CENTER`).
  - **offset_x** / **offset_y** (Optional, float or `FloatBinding`): Translation in pixels.
  - **scale** / **scale_x** / **scale_y** (Optional, float or `FloatBinding`): Uniform or anisotropic scale multiplier (`scale` cannot be combined with `scale_x`/`scale_y`).
  - **angle** (Optional, float or `FloatBinding`): Clockwise rotation in degrees.
  - **filter** (Optional, enum): Resampling filter (`BILINEAR` default or `NEAREST`).

The following configuration variable is supported:

- **element** (Required, Element): A single child element.
