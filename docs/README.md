[← Repository README](../README.md)

# ESPHome Elements Documentation

Build expressive LED matrix and LCD interfaces declaratively in ESPHome YAML by composing content widgets, procedural animations, layout containers, screen selectors, and delegates.

## Element Architecture Overview

```mermaid
classDiagram
    class Element {
        <<abstract>>
        id, when
        on_show, on_hide, on_complete
    }
    class ContainerElement {
        <<abstract>>
        elements, active_mode, complete_mode
    }
    class SelectElement {
        <<abstract>>
        elements, transition*, on_change
        auto_advance*, reset_on_hide*, reverse_on_prev*
    }
    class DelegateElement {
        <<abstract>>
        element
    }
    class AnimationElement {
        <<abstract>>
        color_scheme, speed
    }

    Element <|-- ContainerElement
    Element <|-- SelectElement
    Element <|-- DelegateElement
    Element <|-- AnimationElement
    Element <|-- text
    Element <|-- icon
    Element <|-- image
    Element <|-- weather
    Element <|-- clock
    Element <|-- rectangle
    Element <|-- bar
    Element <|-- gauge
    Element <|-- graph

    ContainerElement <|-- flex
    ContainerElement <|-- overlay
    SelectElement <|-- priority
    SelectElement <|-- sequence
    SelectElement <|-- random
    DelegateElement <|-- timeout
    DelegateElement <|-- repeat
    DelegateElement <|-- padding
    DelegateElement <|-- effect
    DelegateElement <|-- transform
    AnimationElement <|-- custom
    AnimationElement <|-- 26_Procedural_Animations
```

<!-- BEGIN:GENERATED_INDEX -->
### General Guides

| Guide | Topics Covered |
| :--- | :--- |
| [Setup, Output & Web Preview](setup.md) | Top-level `elements:`, direct `light:` output (`pixel_map:`, dithering, gamma), `display:` mode, power actions, and `/preview` + Home Assistant card |
| [Layout & Positioning](layout.md) | Bounds flow, `anchor` & `align` geometry, flex sizing (`flex`, `flex_basis`, `justify_content`), overlay placement, and `padding` |
| [Lifecycle & Events](events.md) | `is_active()`, `when:`, `on_show`, `on_hide`, `on_complete`, `on_change`, `ActiveMode`, `CompleteMode`, and completion bubbling |
| [Bindings, Conditions & Smoothing](bindings.md) | `FloatBinding` (`sensor`, `number`, `time`, `wave`, `lambda`, `curve`), `Smoothing`, `TextBinding`, and `Condition` predicates |
| [Colors, Gradients & Blend Modes](colors.md) | Linear-light rendering, `Color` formats, 12 `ColorScheme` generators, `GradientDirection`, `color_maps:`, `ColorBinding`, and 6 `BlendMode`s |
| [Transitions & Easing](transitions.md) | All 43 animated `TransitionType` effects (plus `none`), `reverse_on_prev`, and 6 `TransitionEasing` curves |
| [Fonts & Vector Icons](typography_and_icons.md) | `sdf_fonts:`, built-in zero-atlas `font: stroke`, ESPHome bitmap `font:`, and `sdf_icons:` (`mdi:*` and `.svg`) |
| [Custom Drawing & Canvas API](canvas.md) | C++ `Canvas` coordinate model, RAII guards (`push_clip`, `push_translate`, `push_layer`), vector shapes, and `sdf.h` primitives |
| [Engine Architecture](architecture.md) | Header layering, adaptive `RGB888`/`RGB565` `Surface`, `SurfacePool`, Flash tables, concurrency, and binary HTTP streaming |

### Abstract Base Elements

| Class | Exclusive Properties | Summary |
| :--- | :--- | :--- |
| [Element (Abstract)](elements/element.md) | `id`, `when`, `on_show`, `on_hide`, `on_complete` | Universal base class of every element in the display tree; owns identifiers, `when:` activeness gating, and lifecycle hooks. |
| [ContainerElement (Abstract)](elements/container.md) | `elements`, `active_mode`, `complete_mode` | Base class for multi-child layout and stacking containers that roll up child activeness (`active_mode`) and completions (`complete_mode`). |
| [SelectElement (Abstract)](elements/select.md) | `elements`, `transition`, `transition_duration`, `transition_easing`, `on_change`, `auto_advance`, `reset_on_hide`, `reverse_on_prev` | Base class for screen-switching containers that display one active child at a time, skip inactive children, and animate transitions. |
| [DelegateElement (Abstract)](elements/delegate.md) | `element` | Base class for single-child wrapper elements that modify timing, repeat counts, bounds, opacity, or transforms without altering the wrapped widget. |
| [AnimationElement & Procedural Animations](elements/animation.md) | `color_scheme`, `speed` | Base class for time-based procedural animations (`color_scheme`, `speed`) and reference for all 26 built-in shader, SDF, simulation, and 3D animations. |

### Concrete Elements (A–Z)

| YAML `type:` | Category | Guide | Summary |
| :--- | :--- | :--- | :--- |
| `bar` | Shape / Chart | [Bar](elements/bar.md) | Continuous progress bar or segmented level meter driven by any flat `FloatBinding` with smoothing and leading-tip highlights. |
| `blackhole_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Raymarched gravitational lensing & accretion disc |
| `caustics_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Water caustic light interference |
| `clock` | Widget | [Clock](elements/clock.md) | Anti-aliased analog clock with cached dial, configurable tick rings, tapered hands with counterweight tails, and smooth second-hand pause. |
| `clockwork_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Seeded interlocking clockwork gear trains |
| `custom` | Custom | [Custom](elements/custom.md) | Executes a custom C++ `draw:` lambda directly against `Canvas` (defaults to a built-in multicolor Lissajous curve when `draw:` is omitted). |
| `effect` | Delegate | [Effect](elements/effect.md) | Animates child layer opacity with continuous `PULSE`/`BLINK` modulation or one-shot completing `FADE_IN`/`FADE_OUT` transitions. |
| `fire_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Rising turbulent flame simulation |
| `flex` | Layout | [Flex, Horizontal & Vertical](elements/flex.md) | Distributes bounds along a row or column axis across active children (`horizontal` fixes `direction: ROW`; `vertical` fixes `direction: COLUMN`). |
| `fractal_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Animated 2D fractals (`julia`, `mandelbrot`, `sierpinski`, `tree`, `newton`, `koch`) |
| `frizzle_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Wandering multi-walker glowing trails |
| `gauge` | Shape / Chart | [Gauge](elements/gauge.md) | Anti-aliased radial arc meter with configurable span, ticks, tapered needle, smoothing, and dynamic color gradients. |
| `graph` | Shape / Chart | [Graph](elements/graph.md) | Continuously samples a numeric source into a background ring buffer and plots `LINE`, `AREA`, or `BARS` sparkline charts. |
| `horizontal` | Layout | [Flex, Horizontal & Vertical](elements/flex.md) | Distributes bounds along a row or column axis across active children (`horizontal` fixes `direction: ROW`; `vertical` fixes `direction: COLUMN`). |
| `icon` | Content | [Icon](elements/icon.md) | Renders scalable anti-aliased vector glyphs from `sdf_icons:` (`mdi:<name>` or `.svg`) with gradients, `color_maps:`, outlines, and glow. |
| `image` | Content | [Image](elements/image.md) | Draws static or animated ESPHome `image:` assets with exact 1:1 integer blits, linear-light bilinear upscaling, or cached box-filtered downscaling. |
| `interference_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Overlapping circular wave emitters |
| `kaleidoscope_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Symmetric folded geometric mandala |
| `lavalamp_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Smoothly blended rising wax blobs |
| `lorenz_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | 3D chaotic Lorenz attractor trajectory |
| `matrix_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Digital rain falling streaks |
| `meatballs_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Blobby implicit metaball iso-surfaces |
| `morph_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Continuous SDF morph across circle, star, and rounded box |
| `overlay` | Layout | [Overlay](elements/overlay.md) | Stacks children back-to-front with optional sub-box placement, opacity `alpha`, and linear-light `blend_mode` compositing. |
| `padding` | Delegate | [Padding](elements/padding.md) | Insets the drawing bounds passed to its wrapped child by pixel margins on each edge. |
| `plasma_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Classic multi-sine harmonic plasma |
| `priority` | Screen Selection | [Priority](elements/priority.md) | Always displays the first active child in declaration order so alerts and high-priority screens immediately preempt background carousels. |
| `random` | Screen Selection | [Random](elements/random.md) | Selects uniformly among active children using a non-repeating shuffle bag with history navigation and priority override queuing (`elements.push`). |
| `rectangle` | Shape / Chart | [Rectangle](elements/rectangle.md) | Draws filled and/or inset-bordered rectangles with rounded corners and independent fill and border `ColorBinding` gradients. |
| `repeat` | Delegate | [Repeat](elements/repeat.md) | Counts child `on_complete` emissions (such as scrolling text or timeouts) and emits its own `on_complete` after `count` cycles. |
| `ripples_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Expanding damped drop ripples |
| `sequence` | Screen Selection | [Sequence](elements/sequence.md) | Cycles deterministically forward and backward through active children, advancing automatically on `on_complete` or navigation actions. |
| `shadows_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Orbiting light casting analytic SDF soft shadows |
| `solid_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Spinning 3D polyhedral meshes (`wire`, `hidden`, `solid`) |
| `spectral_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Smooth harmonic equalizer bands |
| `spiral_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Rotating Archimedean swirl |
| `splatter_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Expanding paint drops and rings |
| `stars_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Perspective 3D starfield warp |
| `text` | Content | [Text](elements/text.md) | Renders single-line, wrapped multi-line, or scrolling text using `sdf_fonts:`, built-in `font: stroke`, or ESPHome bitmap fonts. |
| `timeout` | Delegate | [Timeout](elements/timeout.md) | Enforces exact (`duration`) or bounded (`min_duration` / `max_duration`) display times before emitting `on_complete`. |
| `topo_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Topographic elevation contour isolines |
| `transform` | Delegate | [Transform](elements/transform.md) | Applies static or live `FloatBinding` 2D translation, scaling, and clockwise rotation around a configurable `pivot`. |
| `truchet_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Animated quarter-circle Truchet maze tiles |
| `tunnel_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Perspective polar wormhole tunnel |
| `vertical` | Layout | [Flex, Horizontal & Vertical](elements/flex.md) | Distributes bounds along a row or column axis across active children (`horizontal` fixes `direction: ROW`; `vertical` fixes `direction: COLUMN`). |
| `voronoi_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Animated cellular Voronoi tessellation |
| `wave_animation` | Procedural Animation | [AnimationElement & Procedural Animations](elements/animation.md) | Soft undulating color wave background |
| `weather` | Widget | [Weather](elements/weather.md) | Animated procedural day and night scenes covering all 15 official Home Assistant weather conditions. |
<!-- END:GENERATED_INDEX -->
