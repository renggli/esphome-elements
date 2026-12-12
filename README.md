# ESPHome Elements

[![Build Status](https://github.com/renggli/esphome-elements/actions/workflows/ci.yml/badge.svg)](https://github.com/renggli/esphome-elements/actions/workflows/ci.yml)
[![GitHub Issues](https://img.shields.io/github/issues/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/issues)
[![GitHub Forks](https://img.shields.io/github/forks/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/network)
[![GitHub Stars](https://img.shields.io/github/stars/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/stargazers)
[![GitHub License](https://img.shields.io/badge/license-MIT-blue.svg)](https://raw.githubusercontent.com/renggli/esphome-elements/main/LICENSE)

Build expressive LED matrix displays in [ESPHome](https://esphome.io) by composing crisp text, vector icons, weather animations, analog clocks, gauges, graphs, layouts, and transitions right in YAML.

![ESPHome Elements Example](assets/frame.gif)

## Highlights

- **Vibrant, smooth LED colors**: Drives addressable LED matrices directly for smooth low-brightness fades and crisp visuals (`display:` panels are also supported for LCDs).
- **Rich widgets & animations**: Glowing or outlined text, Material Design & SVG icons, animated day/night weather, analog clocks, gauges, bars, sparkline graphs, and 26 live animations.
- **Built for Home Assistant**: Show live sensor values, trigger priority alerts with `when:`, color-code readings, and rotate screens with 44 smooth transitions.
- **Live preview anywhere**: Watch your matrix live in a browser or on a Home Assistant dashboard with the bundled preview card.

## Quick Start

1. Add the external component to your ESPHome configuration:

```yaml
external_components:
  - source: github://renggli/esphome-elements
```

2. Configure your LED matrix:

```yaml
light:
  - platform: esp32_rmt_led_strip # or your LED platform
    id: led_light
    gamma_correct: 1.0
    default_transition_length: 0s
    ...
```

3. Connect it to `elements:` and build your first screen:

```yaml
elements:
  id: elements_display
  light:
    id: led_light
    width: 32
    height: 32
    dither: temporal
    brightness: 0.5
  element:
    type: overlay
    elements:
      - type: wave_animation
        color_scheme:
          type: gradient
          from: "#06142e"
          to: "#114b7a"
      - type: text
        font: stroke
        font_size: 10
        color: "#ffffff"
        text: "HELLO"
```

See the runnable configs for complete setups:
[elements.yaml](elements.yaml),
[example_text.yaml](example_text.yaml),
[example_composition.yaml](example_composition.yaml),
[example_charts.yaml](example_charts.yaml),
[example_animations.yaml](example_animations.yaml),
[example_transitions.yaml](example_transitions.yaml),
[example_blends.yaml](example_blends.yaml), and
[example_weather.yaml](example_weather.yaml).

## Building Your Display

Every display is a tree of visual building blocks arranged and switched declaratively in YAML:

| Role | Element Types | Purpose |
| :--- | :--- | :--- |
| **Content** | `text`, `icon`, `image`, `weather`, `clock`, `rectangle`, `bar`, `gauge`, `graph`, `custom`, 26 animations | Draw text, icons, widgets, charts, or live animations |
| **Layouts** | `flex`, `horizontal`, `vertical`, `overlay` | Split the screen into rows/columns or stack layers cleanly |
| **Screen Selection** | `priority`, `sequence`, `random` | Switch or rotate screens one at a time with smooth transitions |
| **Timing & Effects** | `timeout`, `repeat`, `padding`, `effect`, `transform` | Control screen durations, margins, pulsing/blinking, or motion |

A typical multi-screen display uses a `priority` root (so urgent alerts immediately take over) above a `sequence` or `random` carousel:

```mermaid
flowchart TD
    Root["LED Matrix (32x32)"] --> Priority["priority (Alerts take over first)"]
    Priority -->|"when: smoke_alarm"| Alert["overlay: blinking badge + alert text"]
    Priority -->|"default"| Carousel["random (fade transition)"]
    Carousel --> Screen1["10s timeout -> analog clock"]
    Carousel --> Screen2["10s timeout -> column: icon + temp + graph"]
    Carousel --> Screen3["10s timeout -> live weather"]
```

- **Smart hiding (`when:` & empty data)**: Gate any screen with `when:` (`binary_sensor`, sensor thresholds, or text state). Widgets with unavailable data or empty text also hide automatically so carousels skip straight past them.
- **Hands-free rotation**: Use `timeout`, `repeat`, or scrolling `text` inside `sequence` or `random` to advance automatically to the next active screen.
- **Reusable styles (`color_maps`, `sdf_fonts`, `sdf_icons`)**: Define severity color palettes, fonts, and vector icons once and share them across every screen.

## Documentation

### Concepts & Configuration

| Guide | Topics Covered |
| :--- | :--- |
| [Setup, Output & Web Preview](docs/setup.md) | Configuring `elements:`, LED matrix `light:` setup, LCD `display:` mode, power on/off transitions, and live web / Home Assistant preview |
| [Events, Bindings & Conditions](docs/events_and_bindings.md) | Showing screens conditionally with `when:`, sensor value curves & smoothing, dynamic text, and lifecycle triggers |
| [Colors, Gradients & Color Maps](docs/colors.md) | Color formats, palettes & gradients (`color_scheme`), gradient directions, and dynamic value-based colors (`color_maps:`) |
| [Positioning & Screen Transitions](docs/positioning_and_transitions.md) | [`anchor` & `align`](docs/positioning_and_transitions.md#positioning-anchor--align), all 44 animated screen transitions, and easing curves |

### Elements Reference

| Guide | Elements Covered |
| :--- | :--- |
| [Text & Vector Icons](docs/text_and_icons.md) | `text`, fonts (`sdf_fonts:`, built-in `font: stroke`), `icon`, `sdf_icons:` |
| [Images, Weather & Clocks](docs/media_and_widgets.md) | `image`, animated day/night `weather`, analog `clock` |
| [Shapes, Bars, Gauges & Graphs](docs/shapes_and_charts.md) | `rectangle`, continuous/segmented `bar`, radial `gauge`, sparkline `graph` |
| [Procedural Animations](docs/animations.md) | All 26 live `*_animation` backgrounds/effects and 37 spinning `solid_animation` 3D shapes |
| [Layouts & Screen Selection](docs/layout_and_selection.md) | `flex`, `horizontal`, `vertical`, `overlay`, `priority`, `sequence`, `random`, and next/prev actions |
| [Delegates](docs/delegates.md) | `timeout`, `repeat`, `padding`, `effect`, `transform` |
| [Custom Elements & Canvas Drawing](docs/canvas.md) | `custom`, `custom_animation`, and writing custom C++ drawing lambdas |

### Element Index (A–Z)

| YAML `type:` | Category | Summary |
| :--- | :--- | :--- |
| [`bar`](docs/shapes_and_charts.md#bar-element-type-bar) | Shape / Chart | Continuous progress bar or segmented level meter |
| [`blackhole_animation`](docs/animations.md#3d-raymarching--polyhedra-blackhole_animation-solid_animation) | Animation (3D) | Swirling glowing accretion disc |
| [`clock`](docs/media_and_widgets.md#clock-element-type-clock) | Widget | Configurable analog clock with sweeping second hand and top-of-minute pause |
| [`custom`](docs/canvas.md#custom-element-type-custom-custom_animation) / [`custom_animation`](docs/canvas.md#custom-element-type-custom-custom_animation) | Custom | Custom C++ drawing lambda |
| [`effect`](docs/delegates.md#effect-delegate-type-effect) | Delegate | Smooth pulsing, blinking, fade-in, or fade-out effects |
| [`flex`](docs/layout_and_selection.md#flex-containers-type-flex-horizontal-vertical) / [`horizontal`](docs/layout_and_selection.md#flex-containers-type-flex-horizontal-vertical) / [`vertical`](docs/layout_and_selection.md#flex-containers-type-flex-horizontal-vertical) | Layout | Flexible rows and columns with gaps and proportional sizing |
| [`gauge`](docs/shapes_and_charts.md#gauge-element-type-gauge) | Shape / Chart | Circular arc dial with optional needle, ticks, and smoothing |
| [`graph`](docs/shapes_and_charts.md#graph-element-type-graph) | Shape / Chart | Line, shaded area, or bar history sparkline chart |
| [`icon`](docs/text_and_icons.md#icon-element-type-icon) | Vector Icon | Crisp scalable `mdi:*` or `.svg` icon (`sdf_icons:`) |
| [`image`](docs/media_and_widgets.md#image-element-type-image) | Media | Static or animated `image:` graphic with clean scaling |
| [`overlay`](docs/layout_and_selection.md#overlay-container-type-overlay) | Layout | Layered stack with corner/badge placement, opacity, and blend modes |
| [`padding`](docs/delegates.md#padding-delegate-type-padding) | Delegate | Pixel margins around any element |
| [`priority`](docs/layout_and_selection.md#selection-containers-type-priority-sequence-random) | Selection | Shows the highest-priority active screen (alerts override carousels) |
| [`random`](docs/layout_and_selection.md#selection-containers-type-priority-sequence-random) | Selection | Rotates through active screens in shuffled non-repeating order |
| [`rectangle`](docs/shapes_and_charts.md#rectangle-element-type-rectangle) | Shape / Chart | Filled or bordered rectangle with rounded corners and gradients |
| [`repeat`](docs/delegates.md#repeat-delegate-type-repeat) | Delegate | Plays a completing element N times before advancing |
| [`sequence`](docs/layout_and_selection.md#selection-containers-type-priority-sequence-random) | Selection | Cycles through active screens in order |
| [`solid_animation`](docs/animations.md#3d-raymarching--polyhedra-blackhole_animation-solid_animation) | Animation (3D) | Spinning 3D shapes across 37 polyhedra (`wire`, `hidden`, `solid`) |
| [`text`](docs/text_and_icons.md#text-element-type-text) | Typography | Multi-line, wrapped, or smoothly scrolling text |
| [`timeout`](docs/delegates.md#timeout-delegate-type-timeout) | Delegate | Caps or guarantees how long a screen stays visible |
| [`transform`](docs/delegates.md#transform-delegate-type-transform) | Delegate | Static or live movement, scaling, and rotation around a pivot |
| [`weather`](docs/media_and_widgets.md#weather-element-type-weather) | Widget | Animated day and night scenes for all 15 weather states |
| [**2D Shaders (12)**](docs/animations.md#2d-shader-animations) | Animation (2D) | `caustics`, `clockwork`, `interference`, `julia`, `meatballs`, `plasma`, `ripples`, `spectral`, `spiral`, `tunnel`, `voronoi`, `wave` (`*_animation`) |
| [**2D SDF (6)**](docs/animations.md#2d-sdf-animations) | Animation (2D) | `kaleidoscope`, `lavalamp`, `morph`, `shadows`, `topo`, `truchet` (`*_animation`) |
| [**Simulations (6)**](docs/animations.md#simulations) | Animation (Sim) | `fire`, `frizzle`, `lorenz`, `matrix`, `splatter`, `stars` (`*_animation`) |

> For contributors interested in the rendering engine internals, see [ARCHITECTURE.md](ARCHITECTURE.md).
