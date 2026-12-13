# Architecture

ESPHome Elements is a display and procedural graphics engine for ESPHome. It lets you describe multi-screen interfaces, typography, custom vector graphics, and procedural animations in YAML for both small LED matrices (for example `32x32` or `64x64`) and larger color LCD panels (for example `320x480`). Instead of writing display-specific drawing glue per screen, you compose modular elements into a tree and let the engine handle layout, clipping, compositing, linear-light anti-aliasing, scrolling, timing, and screen transitions.

## How It All Fits Together

The component (under `components/elements/`) splits work between build time in Python and runtime in C++. Performing heavy validation and precomputation on the host keeps startup instant and minimizes SRAM usage on constrained ESP32 microcontrollers.

At build time, Python validates the recursive YAML schema, enforces finite bounds and Flash table limits, bakes color palettes and FreeType SDF glyph atlases into constant Flash tables, exports 3D polyhedral meshes, emits the C++ element tree, and wires up deferred automations. At runtime, `ElementComponent` drives that tree, renders the active branch into an internal offscreen `Surface` through `Canvas`, flushes the completed frame once to either an `AddressableLightState` (`elements.light:` with single-pass linear gain + 4×4 spatial/temporal Bayer dithering and zero dark-pixel clamping) or ESPHome's `display::Display`, and optionally streams changed RGB565 frames to a live browser preview.

```mermaid
flowchart LR
    YAML["YAML Config"] --> Build["Build-Time Validation & Codegen"]
    Build --> Flash["Flash Tables (ColorScheme, LinearLut, SdfFont, 3D Meshes)"]
    Build --> Tree["Runtime Element Tree"]
    Flash --> Tree
    Loop["ESPHome Main Loop"] --> Tree
    Render["Canvas + Surface + SurfacePool"] --> Flush["AddressableLight (Dither) / Display"]
    Render --> Web["Web Preview (/preview, /stream)"]
    Tree --> Render
```

Five principles guide the design:

1. **Uniform element tree**: Text, images, shapes, analog clock, weather icons, 26 animations, containers, selectors, and delegates all implement the same `Element` interface and compose arbitrarily.
2. **Layout-free children**: Containers and padding delegates pass a continuous bounding rectangle (`Rect<float>`) down to children via `Canvas`, so any element behaves identically full-screen or nested inside a split pane.
3. **Single offscreen render target (`Surface` + `Canvas`)**: Elements never talk directly to `display::Display`, `light::AddressableLight`, or `esphome::font::Font::print`. Everything renders through `Canvas` into an adaptive offscreen `Surface`, then flushes once per frame (single-pass linear gain + optional 4×4 spatial/temporal Bayer dithering directly via `set_raw()` in `light:` mode, or `Surface::flush_to()` in `display:` mode).
4. **Analytic SDF & linear-light blending**: Vector shapes, outlines, strokes, and scalable typography evaluate signed distance fields paired with 16-bit linear-light gamma correction so curved edges and thin strokes stay crisp and free of dark fringes even at `32x32`.
5. **Flash over heap & zero idle cost**: Color LUTs, 3D geometry, stroke fonts, and FreeType SDF atlases reside in Flash. Optional compositing layers and screen transitions allocate zero heap memory until configured and active, releasing scratch buffers in `on_hide()`.

## The Display and Rendering Framework

The rendering engine under `components/elements/` is organized as a strict header stack with single-responsibility boundaries:

| Layer | Files | Responsibility |
| :--- | :--- | :--- |
| Concurrency | `mutex.h` | Standalone recursive `ElementMutex` and RAII `ElementLockGuard` (`std::recursive_mutex` on host, FreeRTOS recursive semaphore on ESP32/LibreTiny) |
| Geometry | `geometry.h` | Templated `Point<T>`, `Vec2`, `Rect<T>` (`Rect<int>`, `Rect<float>`), `Insets`, `Anchor`, and `Align` |
| Allocation | `ram_buffer.h` | `RAMBuffer<T>` capacity-retaining buffer backed by ESPHome's PSRAM-aware `RAMAllocator<T>` |
| Color & LUT | `color.h`, `color.cpp` | `ColorF`, `Rgba8`, `BlendMode`, `Paint`, `PreparedPaint`, `LinearLut`, `ColorScheme`, `float_to_u8`, `mix_color`, `blend_over` |
| Math & SDF | `fast_math.h`, `sdf.h` | Fast `float`-only trig/exp/rsqrt approximations; pure stateless SDF evaluators, `prepare_*` / `sd_prepared_*` primitives, and `sdf_smin` / `sdf_aa_coverage` |
| Bindings & Smoothing | `smoothing.h`, `binding.h` | `ValueSmoother` (`exponential`, `linear`, `spring`), `FloatBinding`, `TextBinding`, `ColorMap`, and `ColorBinding` |
| Typography | `font.h`, `font.cpp` | `TextFont` interface with `SdfFont`, `StrokeFont`, and `BitmapFont` adapters |
| Canvas & Surface | `canvas.h`, `canvas.cpp` | `Surface`, `SurfacePool`, `RowView`, `Canvas`, `ScopedClip`, `ScopedTransform`, `ScopedLayer`, vector rasterizers, and image resamplers |
| Transitions | `transition.h`, `transition.cpp` | `TransitionType`, `TransitionEasing`, `reverse_transition`, and `TransitionRunner` |
| Component & Tree | `component.h/.cpp`, `element.h/.cpp`, `*_element.*`, `animation_*.*`, `web_server.*` | Lifecycle, thread safety, element implementations, and HTTP binary streaming |

### Adaptive `Surface`, `RAMBuffer<T>`, and `SurfacePool`

`ElementComponent` renders into a target `Surface` whose pixel format scales with display size:

- **`RGB888`** for displays up to 4096 pixels (`<= 64x64`, e.g. LED matrices): 24-bit per pixel in fast SRAM with direct byte-wise blending and zero quantization loss.
- **`RGB565`** for larger displays (`> 4096` pixels, e.g. `320x480` LCDs): compact 2-byte pixels allocated via `RAMBuffer<uint8_t>` in PSRAM when available.
- **`RGBA8888_PREMUL`** for offscreen compositing layers (`ScopedLayer`), `ClockElement` static dial caching, and `ImageElement` downscale caches. Premultiplied alpha (`cr, cg, cb, ca`) avoids background fringe artifacts when partially transparent layers composite over dark LEDs, and opaque readouts (`get_pixel()`, `flush_to()`, `copy_rgb565_to()`) flatten premultiplied pixels directly over black. (`TransitionRunner` owns two adaptive `from_buf_` / `to_buf_` `Surface` members formatted via `surface_format_for(bw, bh)` — `RGB888` for small `<= 4096 px` displays and `RGB565` for larger displays.)

To avoid heap fragmentation during animations and transitions, `SurfacePool` maintains up to four reusable `Surface` slots whose backing buffers keep capacity across frames (`SurfacePool::shrink()` releases them when `ElementComponent` is disabled).

### Dual Coordinate Model & RAII Canvas State

`Canvas` separates integer-grid operations from continuous anti-aliased geometry:

- **Integer pixel-grid API** (`set_pixel`, `blend_pixel`, `fill_span`, `blit`, `RowView`): operates 1:1 on the discrete pixel grid when integer alignment is desired.
- **Continuous float API** (`fill_rect`, `fill_rounded_rect`, `stroke_rounded_rect`, `fill_circle`, `stroke_circle`, `stroke_line`, `stroke_polyline`, `stroke_arc`, `fill_capsule`, `fill_triangle`, `fill_polygon`, `fill_sdf`, `stroke_sdf`, `draw_surface`, `draw_image`, `draw_text`, `printf`): operates in continuous pixel space where pixel `(x, y)` has center `(x + 0.5f, y + 0.5f)`.

Every draw honors stacked RAII guards:

- **`ScopedTransform`** (`push_translate(Vec2)`): shifts the local drawing origin by fractional pixel offsets without allocating intermediate buffers (used for sub-pixel scrolling, slide transitions, and nested layout placement).
- **`ScopedClip`** (`push_clip(Rect<float>)` / `push_clip(Rect<int>)`): intersects the active clip rectangle in world pixels and restores it automatically on scope exit. `push_clip(Rect<int>)` delegates directly to `push_clip(Rect<float>)` so `visible_rect()` rounding matches under fractional transforms.
- **`ScopedLayer`** (`push_layer(Rect<float>, alpha, BlendMode)`): borrows a tight-fitted `RGBA8888_PREMUL` `Surface` from `SurfacePool`, redirects drawing into the offscreen buffer, and composites back into the parent target on scope exit using `BlendMode::NORMAL`, `ADD`, `SCREEN`, `MULTIPLY`, `LIGHTEN`, or `DARKEN`. Nested transforms/clips outside the layer bounds skip allocation cleanly (`is_empty() == true`).

### Linear-Light Compositing (`LinearLut`)

Blending sRGB colors directly in 8-bit integer space darkens anti-aliased edges and skews hue gradients. `LinearLut::srgb_2_2()` stores a 256-entry 16-bit forward sRGB-to-linear table (`[0..65535]`) in Flash paired with a compact two-level inverse Flash LUT and fast paths for `alpha == 0`, `alpha == 255`, and `src == dst`. Maintaining 16 bits in linear space prevents near-black values (common on dimmed LED matrices) from collapsing to zero after rounding.

### Analytic SDF Vector Rendering & Fast Paths

Custom and built-in vector primitives go through `Canvas::fill_sdf` / `Canvas::stroke_sdf`, which evaluate `dist_fn(px, py)` at pixel centers `(x + 0.5f, y + 0.5f)` inside `visible_rect(padded_aabb)`, convert distance to coverage via `sdf_aa_coverage(dist, aa)`, and apply `PreparedPaint` (solid color or `HORIZONTAL`, `VERTICAL`, `DIAGONAL`, `RADIAL`, or `CONIC` `ColorScheme` gradients).

Key optimizations keep SDF rendering fast on ESP32 and ESP32-S3:

- **Solid-interior span fast paths**: `fill_rect`, `fill_rounded_rect`, and `fill_circle` split each scanline around the opaque inner span (`rasterize_span_with_solid_interior`), filling the interior with `memset`/word writes and evaluating SDF coverage only on anti-aliased border pixels.
- **Precomputed geometry (`prepare_*`)**: `prepare_triangle`, `prepare_polygon`, `prepare_arc`, and `prepare_uneven_capsule` hoist invariants, reciprocals, and tight AABBs out of pixel loops (`sd_prepared_*`).
- **Segment AABB culling**: `stroke_polyline` tests per-segment bounding boxes against the tightest distance squared so multi-segment paths skip distant segments on every pixel.
- **Pixel shader viewports & phase wrapping**: `animation_viewport(canvas, bounds)` pre-clips pixel loops to `vp.vis`, `row_unchecked` writes directly into `Surface` memory without per-pixel clip checks, `fast_math.h` provides fast polynomial `float` approximations (`fast_sin`, `fast_cos`, `fast_atan2`, `fast_exp_neg`, `fast_rsqrt`), and long-running animations wrap cyclic phases with `std::fmod` to avoid `float` precision loss after long uptimes.
- **Floating-point robustness**: Geometry predicates (`Rect<float>::empty()`, `Paint::is_invisible()`, `float_to_u8()`) and `Canvas` entry points reject `NaN` and non-finite coordinates without triggering signed conversion UB.

### Image Resampling (`FilterMode`)

`Canvas::draw_surface` and `Canvas::draw_image` support three `FilterMode` strategies (plus optional SDF `corner_radius` masking):

- **`FilterMode::NEAREST`**: Fast 1:1 integer-aligned copy (`blit_surface_` / fast row copy) when unscaled and unmasked.
- **`FilterMode::BILINEAR`**: 2×2 bilinear interpolation in linear light used for smooth upscaling (`ImageElement` when `scale > 1.0f`) and sub-pixel offsets without allocating an upscaled cache surface.
- **`FilterMode::BOX`**: Exact fractional edge-weighted 2D box integration over each destination pixel's source footprint `[u0, u1) x [v0, v1)` for alias-free non-integer downscaling (`ImageElement` caches downscaled results into an internal `RGBA8888_PREMUL` `Surface` until image/scale/visibility changes).

### Unified Typography Pipeline (`TextFont`)

All text rendering goes through `TextFont` (`measure`, `draw`, and `draw_measured` to avoid double measurement when computing bounds and scroll offsets):

- **`SdfFont` & `SdfIcon`** (`sdf_fonts:`, `sdf_icons:`): Python pre-renders FreeType `FT_RENDER_MODE_SDF` glyph atlases and vector icons (`mdi:<name>` via Pictogrammers MDI, local `.svg` via `resvg_py` + 2-pass Felzenszwalb EDT) into Flash with `uint8_t` / `int16_t` bounds checks. At runtime, shared `draw_sdf_bitmap(...)` samples SDFs with bilinear interpolation across arbitrary target scales, supporting `weight`, `letter_spacing`, `outline`, `glow`, and gradient `color_scheme` / `color_map` paints in linear light.
- **`StrokeFont`** (`font: stroke`): Built-in zero-atlas analytic polyline vector font covering printable ASCII + `°`, giving scalable vector typography with `weight`, `outline`, and `glow` at zero glyph-atlas Flash cost.
- **`BitmapFont`**: Adapter around ESPHome's compiled `font::Font` (`1/2/4/8` bpp) supporting linear-light compositing and 2D sub-pixel horizontal and vertical (`x` + `y`) blending during sub-pixel scrolling or centered placement.

## The Element Tree

Every node in the tree participates in four behaviors: activeness (`is_active()`, gating universal `when` predicates before subclass `is_active_self()`), visibility tracking (`update_visibility()` + `on_show()`/`on_hide()`), completion (`can_complete()` + `on_complete()` / `on_child_complete()`), and drawing (`draw(Canvas&, const Rect<float>&, const FrameContext&)`). A shared `FrameContext` (`frame_time`, `dt`, `read_only`) aligns all visible elements to a single frame clock and ensures non-live snapshot renders never mutate scroll offsets, smoothers, or simulation state.

The elements fall into four roles:

| Role | Types | What They Do |
| :--- | :--- | :--- |
| Content | `text`, `image`, `icon`, `rectangle`, `bar`, `gauge`, `graph`, `clock`, `weather`, `custom`, 26 procedural animations | Render content onto `Canvas` within parent bounds |
| Composition | `flex` (`horizontal`, `vertical`), `overlay` | Arrange or stack multiple children and roll up activeness and completions |
| Selection | `priority`, `sequence`, `random` | Show one active child at a time and skip inactive ones |
| Delegates | `timeout`, `repeat`, `padding`, `effect`, `transform` | Wrap one child to constrain timing, repeat counts, drawing bounds, opacity effects, or 2D transforms |

- **Content elements**: Text elements (`TextElement`) support multi-line layout (`measure_layout` / `draw_layout` with `\n`, `WORD`/`CHAR` wrapping, `line_spacing`, `max_lines`, and `ellipsis`), cache measured `TextMetrics` & laid-out lines to avoid redundant passes, report inactive when empty, support `RESET` / continuous `MARQUEE` / endpoint-pausing `BOUNCE` scroll styles plus layer-isolated linear-light `scroll_edge_fade`, pad exit bounds by `weight` / `outline_width` / active `glow_radius`, and fire `on_complete` per pass/cycle (or after `scroll_overflow_pause`). `ClockElement` caches its static dial into a tight `RGBA8888_PREMUL` `Surface` (on small displays) and renders tapered SDF hands over it. `WeatherElement` evaluates procedural SDF weather scenes in a normalized `17×17` coordinate space with nocturnal palettes, motion, and localized geometry. Procedural animations are grouped into base/custom (`animation_element`), 2D shaders (`animation_shader`), stateful simulations (`animation_simulation`), 2D SDF effects (`animation_sdf`), and 3D polyhedra/blackhole raymarching (`animation_3d`).
- **Composition containers**: `FlexElement` allocates space along row/column axes according to `flex_basis`, `flex_grow`, `flex_shrink`, `gap`, `justify_content`, and `collapse_inactive`. `OverlayElement` draws direct layers immediately, clips placed sub-boxes (`width`, `height`, `anchor`, `align`), or composites blended layers (`blend_mode`, `alpha`) through `Canvas::push_layer`.
- **Selection containers**: `PriorityElement` picks the first active child; `SequenceElement` and `RandomElement` track history/queues and reuse the shared `TransitionRunner` (`transition.h`) alongside `ElementComponent` enable/disable lifecycle transitions (`slide_*`, `cover_*`, `reveal_*`, `wipe_{left,right,up,down}`, `split_*`, and `blinds_*` live-rendering via `ScopedTransform` + `ScopedClip`; single-buffer `fade_black`, `flip_*`, and `pixelate`; and dual-buffer `fade`, `dissolve`, diagonal wipes, `iris_*`, `diamond_*`, `box_*`, `clock_*`, `checkerboard`, and `zoom_*` composited via `TransitionRunner`'s adaptive `RGB888`/`RGB565` `from_buf_` / `to_buf_` surface buffers with linear-light AA masking or `draw_surface` scaling). Supports `nullptr` endpoints for component power-on (`nullptr -> root_`) and power-off (`root_ -> nullptr`) transitions.
- **Delegates**: `TimeoutElement`, `RepeatElement`, `PaddingElement`, `EffectElement` (pooled-layer `pulse`, `blink`, `fade_in`, `fade_out` with completion hooks), and `TransformElement` (zero-alloc translation fast path or `Canvas::draw_surface_transformed` affine scale/rotation) decorate a single child without modifying its implementation.

The Dishwasher screen in `elements.yaml` illustrates how roles compose without custom scripts:

```mermaid
flowchart TD
    Root["Random Screen Selector (auto-advance)"] --> Timeout["Timeout (max 30s)"]
    Timeout --> Repeat["Repeat (2 cycles)"]
    Repeat --> Vert["Vertical Layout (active if any line has text)"]
    Vert --> Line1["Scrolling Status Line"]
    Vert --> Line2["Scrolling Notification Line"]
```

If both dishwasher sensors are empty, the vertical container reports inactive and the random selector skips the screen altogether. When one or both lines have text, the vertical container waits for every active line to finish scrolling, `repeat` counts two cycles, `timeout` caps display time at 30 seconds, and the selector advances automatically.

## From YAML to Flash

At compile time, `element_registry.py` maps each element type name to its schema and async code generator:

- **Finite validation & Flash safety**: `shared.finite_float_range` rejects `NaN` and `Inf` on unbounded float YAML options (`scale`, `speed`, `font_size`, `scroll_speed`, `length`, `flex_grow`, `fraction`). `font.py` rejects `SdfGlyph` bitmaps exceeding `uint8_t` (`255`) or metrics exceeding `int16_t` (`-32768..32767`). `animation_3d.py` validates mesh index bounds (`<= 256` vertices, `<= 65534` edges).
- **Deduplicated Flash tables**: `color.py` converts declarative palettes and harmony modifiers into deduplicated Flash `ColorScheme` LUTs (`hue_offset`, `sweep`, `gradient`, `mirror`, `sequence`). `animation_data.py` + `animation_3d.py` emit deduplicated `PROGMEM` vertex, edge, face, normal, and face-edge adjacency tables.
- **Deferred automations**: Triggers (`on_show`, `on_hide`, `on_change`, `on_complete`) are built in a deferred pass (`CoroPriority.AUTOMATION`) once every element ID in the tree is declared, avoiding forward-reference ordering restrictions.

## Runtime Loops, Concurrency & Live Web Preview

Two runtime loops drive `ElementComponent`:

1. **Control loop (`ElementComponent::loop`)**: Runs on ESPHome's main loop, maintains `web_handler_->poll(now)`, reconciles prior visibility changes, runs `update_state(ctx)` across selectors and timers, and propagates new visibility (`on_show` / `on_hide`) before the next draw.
2. **Render loop (`draw_locked_` / `flush_to_light_locked_`)**: Triggered either by ESPHome's `DisplayPage` writer (`display_writer_t`, calling `Surface::flush_to(display)` once per frame) or by `ElementComponent`'s direct `light:` timer inside `loop()` (flushing linear-light `RGB888` pixels with `LinearLut`, `brightness`, `color_balance`, and dithering via `AddressableLight::set_raw()`).

**Thread safety**: A recursive `ElementMutex` (`mutex.h`, accessible via `ElementComponent::lock()` and `Element::lock_component_()`) synchronizes the control loop, display refresh, runtime YAML setters across `Element` subclasses, and HTTP web preview handlers. `ElementComponent::enabled_` uses atomic acquire/release ordering so callers can short-circuit cleanly.

**Live Web Preview (`/preview` & `/stream`)**: When `USE_WEBSERVER` is enabled, `ElementComponentHandler` captures changed frames straight from the rendered `Surface` via `copy_rgb565_to` without re-rendering the tree, deduplicates unchanged frames, encodes packets with a 10-byte header (`0x45`, format, `uint16_t width`, `uint16_t height`, `uint32_t payload_len` supporting `320x480`+ frames) choosing PackBits RLE when smaller than raw RGB565, and streams non-blockingly over HTTP (dispatching ESP32 socket sends and LRU refreshes onto the `httpd` task via `httpd_queue_work` with per-session stall timeouts). Non-ESP32 HTTP requests acquire `component_->lock()` before reading shared encoded buffers or rendering a `read_only` snapshot.

## Events and Completion Bubbling

Control and drawing flow top-down, while completion bubbles bottom-up from leaves to parents. Whenever an element completes, it executes its `on_complete` automations and notifies its parent via `on_child_complete()`: containers wait until all active completable children finish, `RepeatElement` counts cycles, `TimeoutElement` enforces minimum duration, and auto-advancing `SequenceElement` / `RandomElement` containers transition to the next active screen.

```mermaid
sequenceDiagram
    participant Engine as Engine
    participant Selector as Random Selector
    participant Timeout as Timeout (max 30s)
    participant Repeat as Repeat (2x)
    participant Layout as Vertical Layout
    participant Line1 as Short Line
    participant Line2 as Long Line

    Engine->>Selector: Draw frame
    Line1-->>Layout: Pass 1 complete
    Note over Layout: Short line done, waiting for long line
    Line1-->>Layout: Short line loops and completes again
    Line2-->>Layout: Pass 1 complete
    Note over Layout: Both lines done, reset flags
    Layout-->>Repeat: Cycle 1 complete
    Line1-->>Layout: Cycle 2 completes...
    Line2-->>Layout: Cycle 2 completes...
    Layout-->>Repeat: Cycle 2 complete
    Note over Repeat: 2 cycles reached, reset counter
    Repeat-->>Timeout: Repeat complete
    Timeout-->>Selector: Screen complete
    Note over Selector: Advance to next active screen
    Engine->>Selector: Control loop updates visibility
    Selector->>Timeout: Hide old screen, show next screen
```
