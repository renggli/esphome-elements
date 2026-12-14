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
- **Built for Home Assistant**: Show live sensor values, trigger priority alerts with `when:`, color-code readings, and rotate screens with 43 smooth transitions.
- **Live preview anywhere**: Watch your matrix live in a browser or on a Home Assistant dashboard with the bundled preview card.

## Quick Start

1. Add the external component to your ESPHome configuration:

```yaml no-validate
external_components:
  - source: github://renggli/esphome-elements
```

2. Configure your LED matrix:

```yaml no-validate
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

See the **[Complete Documentation Index](docs/README.md)** for navigation across setup, core concepts, and per-element references, or read **[Engine Architecture](docs/architecture.md)** for contributor internals.

<!-- BEGIN:GENERATED_README_INDEX -->
### Concepts & Architecture

| Guide | Topics Covered |
| :--- | :--- |
| [Setup, Output & Web Preview](docs/setup.md) | Top-level `elements:`, direct `light:` output (`pixel_map:`, dithering, gamma), `display:` mode, power actions, and `/preview` + Home Assistant card |
| [Layout & Positioning](docs/layout.md) | Bounds flow, `anchor` & `align` geometry, flex sizing (`flex`, `flex_basis`, `justify_content`), overlay placement, and `padding` |
| [Lifecycle & Events](docs/events.md) | `is_active()`, `when:`, `on_show`, `on_hide`, `on_complete`, `on_change`, `ActiveMode`, `CompleteMode`, and completion bubbling |
| [Bindings, Conditions & Smoothing](docs/bindings.md) | `FloatBinding` (`sensor`, `number`, `time`, `wave`, `lambda`, `curve`), `Smoothing`, `TextBinding`, and `Condition` predicates |
| [Colors, Gradients & Blend Modes](docs/colors.md) | Linear-light rendering, `Color` formats, 12 `ColorScheme` generators, `GradientDirection`, `color_maps:`, `ColorBinding`, and 6 `BlendMode`s |
| [Transitions & Easing](docs/transitions.md) | All 43 animated `TransitionType` effects (plus `none`), `reverse_on_prev`, and 6 `TransitionEasing` curves |
| [Fonts & Vector Icons](docs/typography_and_icons.md) | `sdf_fonts:`, built-in zero-atlas `font: stroke`, ESPHome bitmap `font:`, and `sdf_icons:` (`mdi:*` and `.svg`) |
| [Custom Drawing & Canvas API](docs/canvas.md) | C++ `Canvas` coordinate model, RAII guards (`push_clip`, `push_translate`, `push_layer`), vector shapes, and `sdf.h` primitives |
| [Engine Architecture](docs/architecture.md) | Header layering, adaptive `RGB888`/`RGB565` `Surface`, `SurfacePool`, Flash tables, concurrency, and binary HTTP streaming |

### Elements Reference (Abstract & Concrete)

| Guide | YAML `type:` / Role | Summary |
| :--- | :--- | :--- |
| [Element (Abstract)](docs/elements/element.md) | Abstract base | Universal base class of every element in the display tree; owns identifiers, `when:` activeness gating, and lifecycle hooks. |
| [ContainerElement (Abstract)](docs/elements/container.md) | Abstract base | Base class for multi-child layout and stacking containers that roll up child activeness (`active_mode`) and completions (`complete_mode`). |
| [SelectElement (Abstract)](docs/elements/select.md) | Abstract base | Base class for screen-switching containers that display one active child at a time, skip inactive children, and animate transitions. |
| [DelegateElement (Abstract)](docs/elements/delegate.md) | Abstract base | Base class for single-child wrapper elements that modify timing, repeat counts, bounds, opacity, or transforms without altering the wrapped widget. |
| [AnimationElement & Procedural Animations](docs/elements/animation.md) | Abstract base + 26 `*_animation` types | Base class for time-based procedural animations (`color_scheme`, `speed`) and reference for all 26 built-in shader, SDF, simulation, and 3D animations. |
| [Text](docs/elements/text.md) | `text` | Renders single-line, wrapped multi-line, or scrolling text using `sdf_fonts:`, built-in `font: stroke`, or ESPHome bitmap fonts. |
| [Icon](docs/elements/icon.md) | `icon` | Renders scalable anti-aliased vector glyphs from `sdf_icons:` (`mdi:<name>` or `.svg`) with gradients, `color_maps:`, outlines, and glow. |
| [Image](docs/elements/image.md) | `image` | Draws static or animated ESPHome `image:` assets with exact 1:1 integer blits, linear-light bilinear upscaling, or cached box-filtered downscaling. |
| [Weather](docs/elements/weather.md) | `weather` | Animated procedural day and night scenes covering all 15 official Home Assistant weather conditions. |
| [Clock](docs/elements/clock.md) | `clock` | Anti-aliased analog clock with cached dial, configurable tick rings, tapered hands with counterweight tails, and smooth second-hand pause. |
| [Rectangle](docs/elements/rectangle.md) | `rectangle` | Draws filled and/or inset-bordered rectangles with rounded corners and independent fill and border `ColorBinding` gradients. |
| [Bar](docs/elements/bar.md) | `bar` | Continuous progress bar or segmented level meter driven by any flat `FloatBinding` with smoothing and leading-tip highlights. |
| [Gauge](docs/elements/gauge.md) | `gauge` | Anti-aliased radial arc meter with configurable span, ticks, tapered needle, smoothing, and dynamic color gradients. |
| [Graph](docs/elements/graph.md) | `graph` | Continuously samples a numeric source into a background ring buffer and plots `LINE`, `AREA`, or `BARS` sparkline charts. |
| [Custom](docs/elements/custom.md) | `custom` | Executes a custom C++ `draw:` lambda directly against `Canvas` (defaults to a built-in multicolor Lissajous curve when `draw:` is omitted). |
| [Flex, Horizontal & Vertical](docs/elements/flex.md) | `flex`, `horizontal`, `vertical` | Distributes bounds along a row or column axis across active children (`horizontal` fixes `direction: ROW`; `vertical` fixes `direction: COLUMN`). |
| [Overlay](docs/elements/overlay.md) | `overlay` | Stacks children back-to-front with optional sub-box placement, opacity `alpha`, and linear-light `blend_mode` compositing. |
| [Priority](docs/elements/priority.md) | `priority` | Always displays the first active child in declaration order so alerts and high-priority screens immediately preempt background carousels. |
| [Sequence](docs/elements/sequence.md) | `sequence` | Cycles deterministically forward and backward through active children, advancing automatically on `on_complete` or navigation actions. |
| [Random](docs/elements/random.md) | `random` | Selects uniformly among active children using a non-repeating shuffle bag with history navigation and priority override queuing (`elements.push`). |
| [Timeout](docs/elements/timeout.md) | `timeout` | Enforces exact (`duration`) or bounded (`min_duration` / `max_duration`) display times before emitting `on_complete`. |
| [Repeat](docs/elements/repeat.md) | `repeat` | Counts child `on_complete` emissions (such as scrolling text or timeouts) and emits its own `on_complete` after `count` cycles. |
| [Padding](docs/elements/padding.md) | `padding` | Insets the drawing bounds passed to its wrapped child by pixel margins on each edge. |
| [Effect](docs/elements/effect.md) | `effect` | Animates child layer opacity with continuous `PULSE`/`BLINK` modulation or one-shot completing `FADE_IN`/`FADE_OUT` transitions. |
| [Transform](docs/elements/transform.md) | `transform` | Applies static or live `FloatBinding` 2D translation, scaling, and clockwise rotation around a configurable `pivot`. |
<!-- END:GENERATED_README_INDEX -->
