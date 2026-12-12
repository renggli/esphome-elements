# ESPHome Elements

[![Build Status](https://github.com/renggli/esphome-elements/actions/workflows/ci.yml/badge.svg)](https://github.com/renggli/esphome-elements/actions/workflows/ci.yml)
[![GitHub Issues](https://img.shields.io/github/issues/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/issues)
[![GitHub Forks](https://img.shields.io/github/forks/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/network)
[![GitHub Stars](https://img.shields.io/github/stars/renggli/esphome-elements.svg)](https://github.com/renggli/esphome-elements/stargazers)
[![GitHub License](https://img.shields.io/badge/license-MIT-blue.svg)](https://raw.githubusercontent.com/renggli/esphome-elements/main/LICENSE)

Personalize LED matrices and embedded displays in [ESPHome](https://esphome.io) by composing modular text, icons, gauges, graphs, weather widgets, clocks, procedural animations, layouts, and transitions in YAML.

![ESPHome Elements Example](assets/frame.gif)

## Highlights

- **Single-pass linear-light LED output (`light:`)**: Writes directly to `AddressableLight` with 16-bit Flash `LinearLut` gamma mapping, optional 4-frame temporal Bayer dithering, zero dark-pixel clamping, and zero double gamma grading (`display:` remains supported for LCDs).
- **Resolution-independent vector rendering**: Analytic signed-distance-field (`SDF`) primitives, outline/glow typography (`sdf_fonts:`, built-in `font: stroke`), and build-time SVG/MDI vector icons (`sdf_icons:`).
- **Declarative reactivity**: Built-in `when` conditions, Home Assistant / sensor bindings (`FloatBinding`, `ColorMap`, `curve`, `smoothing`), automatic screen rotation via `on_complete`, and 44 smooth transitions.
- **Live Web & Home Assistant preview**: Built-in `/preview` HTML canvas + `/stream` RLE RGB565 feed with zero idle cost, plus a bundled Home Assistant Lovelace integration for HTTPS setups.

## Quick Start

1. Add the external component to your ESPHome configuration:

```yaml
external_components:
  - source: github://renggli/esphome-elements
```

2. Configure an addressable light with raw linear passthrough (`elements` owns gamma correction and temporal dithering):

```yaml
light:
  - platform: esp32_rmt_led_strip # or your LED platform
    id: led_light
    gamma_correct: 1.0
    default_transition_length: 0s
    ...
```

3. Declare the `elements:` component pointing at `led_light`:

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

## Architecture & Building Your Own Display

Every screen in _ESPHome Elements_ is a tree of nodes sharing one lifecycle (`is_active`, `update_visibility`, `update_state`, `draw`) and rendering into continuous bounds (`Rect<float>`) on an offscreen `Canvas`:

| Role | Element Types | Purpose |
| :--- | :--- | :--- |
| **Content** | `text`, `icon`, `image`, `weather`, `clock`, `rectangle`, `bar`, `gauge`, `graph`, `custom`, 26 animations | Render content within parent bounds and report activeness / completion |
| **Composition** | `flex`, `horizontal`, `vertical`, `overlay` | Arrange or layer multiple children and roll up activeness and completions |
| **Selection** | `priority`, `sequence`, `random` | Display one active child at a time, skip inactive ones, and run transitions |
| **Delegates** | `timeout`, `repeat`, `padding`, `effect`, `transform` | Modify timing, insets, opacity effects, or 2D transforms around one child |

A typical multi-screen display nests a `priority` root (so urgent alerts preempt normal rotation) over a `sequence` or `random` carousel:

```mermaid
flowchart TD
    Root["elements.light (32x32, dither: temporal)"] --> Priority["priority (Alerts pre-empt Carousel)"]
    Priority -->|"when: smoke_alarm"| Alert["overlay: effect (blink) + text"]
    Priority -->|"default"| Carousel["random (transition: fade)"]
    Carousel --> Screen1["timeout (10s) -> clock"]
    Carousel --> Screen2["timeout (10s) -> vertical: icon + text + graph"]
    Carousel --> Screen3["timeout (10s) -> weather"]
```

### How Screens React & Rotate Automatically

- **Activeness (`when` & empty states)**: Any element can declare `when:` (`binary_sensor`, `sensor` thresholds, `text_sensor`, boolean logic, or lambda). Content elements with missing/empty data (empty text, `NaN` sensor, unknown weather, unsynced clock) also report inactive automatically so `priority`/`sequence`/`random` skip them without custom scripts.
- **Completion bubbling (`on_complete`)**: Finite elements (like `timeout`, `repeat`, scrolling `text`, or `fade_in`/`fade_out` `effect`) notify their parent on completion. `sequence` and `random` advance to the next active screen automatically by default (`auto_advance: true`).
- **Reusable resources (`color_maps`, `sdf_fonts`, `sdf_icons`, `curve`, `smoothing`)**: Declare severity color palettes, FreeType glyphs, vector icons, calibration curves, and exponential/spring smoothing once and bind them across elements.
- **Engine internals**: For the C++ `Canvas`/`Surface`/`LinearLut`/SDF pipeline and strict header layering, see [ARCHITECTURE.md](ARCHITECTURE.md).

## Documentation

| Guide | Topics Covered |
| :--- | :--- |
| [Setup, Output & Preview](docs/setup.md) | `elements:` component options, direct `light:` output, `display:` mode, enable/disable transitions, `/preview` & Home Assistant Lovelace integration |
| [Bindings, Conditions & Color Maps](docs/bindings.md) | Universal `when` conditions, triggers (`on_show`, `on_hide`, `on_complete`), `FloatBinding` (`curve`, `smoothing`), `color_maps`, `ColorScheme`, `Anchor`, and `Align` |
| [Text & Vector Icons](docs/text_and_icons.md) | `text` sources, styling, multi-line `wrap`/`ellipsis`, scrolling (`marquee`, `bounce`, `scroll_edge_fade`), `sdf_fonts`, `font: stroke`, `icon`, and `sdf_icons` (`mdi:*`, `.svg`) |
| [Images, Weather & Clocks](docs/media_and_widgets.md) | `image` alignment/scaling, `weather` (all 15 Home Assistant day/night conditions), and configurable analog `clock` |
| [Shapes, Bars, Gauges & Graphs](docs/shapes_and_charts.md) | `rectangle`, continuous/segmented `bar`, radial `gauge`, and PSRAM-buffered sparkline `graph` |
| [Animations & Custom Drawing](docs/animations.md) | All 26 procedural animations (`2D Shaders`, `2D SDF`, `Simulations`, `3D`), all 37 `solid_animation` shapes, and `custom` / `custom_animation` `Canvas` drawing |
| [Layouts, Selection & Transitions](docs/layout_and_selection.md) | `flex` (`horizontal`, `vertical`), `overlay` (placement & blend modes), `priority`/`sequence`/`random`, navigation actions, and all 44 transitions |
| [Delegates (Timing, Effects & Transforms)](docs/delegates.md) | `timeout`, `repeat`, `padding`, `effect` (`pulse`, `blink`, `fade_in`, `fade_out`), and `transform` (`offset`, `scale`, `angle`, `pivot`) |

[![ESPHome Elements Lissajous Animation](assets/lissajous.png)](https://www.youtube.com/shorts/Ih7tS33tRmk)
