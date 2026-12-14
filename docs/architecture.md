[← Docs](README.md) · **Concepts:** [Setup](setup.md) · [Layout](layout.md) · [Events](events.md) · [Bindings](bindings.md) · [Colors](colors.md) · [Transitions](transitions.md) · [Fonts & Icons](typography_and_icons.md) · [Canvas](canvas.md) · **Architecture**

# Engine Architecture

Internal architecture of _ESPHome Elements_, explaining build-time Python codegen, the [`Canvas`](canvas.md) / `Surface` rendering stack, element tree roles, concurrency, and binary live streaming.

---

## How It All Fits Together

The component (under `components/elements/`) splits work between build time in Python and runtime in C++. Performing heavy validation and precomputation on the host keeps startup instant and minimizes SRAM usage on constrained ESP32 microcontrollers.

At build time, Python validates the recursive YAML schema, enforces finite bounds and Flash table limits, bakes color palettes and FreeType SDF glyph atlases into constant Flash tables, exports 3D polyhedral meshes, emits the C++ element tree, and wires up deferred automations. At runtime, `ElementComponent` drives that tree, renders the active branch into an internal offscreen `Surface` through `Canvas`, flushes the completed frame once to either an `AddressableLightState` ([`elements.light:`](setup.md#direct-addressable-light-output-light) with single-pass linear gain + 4×4 spatial/temporal Bayer dithering and zero dark-pixel clamping) or ESPHome's `display::Display`, and optionally streams changed RGB565 frames to a live browser preview.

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

1. **Uniform element tree**: Every widget, animation, container, selector, and delegate implements [`Element`](elements/element.md) and composes arbitrarily.
2. **Layout-free children**: Containers and [`padding`](elements/padding.md) pass a continuous bounding rectangle (`Rect<float>`) down to children via [`Canvas`](canvas.md), so any element behaves identically full-screen or nested inside a split pane.
3. **Single offscreen render target (`Surface` + `Canvas`)**: Elements never talk directly to `display::Display`, `light::AddressableLight`, or `esphome::font::Font::print`. Everything renders through `Canvas` into an adaptive offscreen `Surface`, then flushes once per frame.
4. **Analytic SDF & linear-light blending**: Vector shapes, outlines, strokes, and scalable typography evaluate signed distance fields paired with 16-bit linear-light gamma correction so curved edges and thin strokes stay crisp and free of dark fringes even at `32x32`.
5. **Flash over heap & zero idle cost**: Color LUTs, 3D geometry, stroke fonts, and FreeType SDF atlases reside in Flash. Optional compositing layers and screen transitions allocate zero heap memory until configured and active, releasing scratch buffers in `on_hide()`.

---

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
| Component & Tree | `component.*`, `element.*`, `*_element.*`, `animation_*.*`, `web_server.*` | Lifecycle, thread safety, element implementations, and HTTP binary streaming |

### Adaptive `Surface`, `RAMBuffer<T>`, and `SurfacePool`

`ElementComponent` renders into a target `Surface` whose pixel format scales with display size:

- **`RGB888`** for displays up to 4096 pixels (`<= 64x64`, e.g. LED matrices): 24-bit per pixel in fast SRAM with direct byte-wise blending and zero quantization loss.
- **`RGB565`** for larger displays (`> 4096` pixels, e.g. `320x480` LCDs): compact 2-byte pixels allocated via `RAMBuffer<uint8_t>` in PSRAM when available.
- **`RGBA8888_PREMUL`** for offscreen compositing layers (`ScopedLayer`), [`ClockElement`](elements/clock.md) static dial caching, and [`ImageElement`](elements/image.md) downscale caches. Premultiplied alpha (`cr, cg, cb, ca`) avoids background fringe artifacts when partially transparent layers composite over dark LEDs, and opaque readouts flatten premultiplied pixels directly over black. (`TransitionRunner` owns two adaptive `from_buf_` / `to_buf_` `Surface` members formatted via `surface_format_for(bw, bh)`.)

To avoid heap fragmentation during animations and transitions, `SurfacePool` maintains up to four reusable `Surface` slots whose backing buffers keep capacity across frames (`SurfacePool::shrink()` releases them when `ElementComponent` is disabled).

### Dual Coordinate Model & RAII Canvas State

`Canvas` separates integer-grid operations from continuous anti-aliased geometry:

- **Integer pixel-grid API** (`set_pixel`, `blend_pixel`, `fill_span`, `blit`, `RowView`): operates 1:1 on the discrete pixel grid when integer alignment is desired.
- **Continuous float API** (`fill_rect`, `fill_rounded_rect`, `stroke_rounded_rect`, `fill_circle`, `stroke_circle`, `stroke_line`, `stroke_polyline`, `stroke_arc`, `fill_capsule`, `fill_triangle`, `fill_polygon`, `fill_sdf`, `stroke_sdf`, `draw_surface`, `draw_image`, `draw_text`, `printf`): operates in continuous pixel space where pixel `(x, y)` has center `(x + 0.5f, y + 0.5f)`.

Every draw honors stacked RAII guards (`ScopedTransform`, `ScopedClip`, and `ScopedLayer`) documented in [Custom Drawing & Canvas API](canvas.md#coordinate-model--scope-guards).

### Linear-Light Compositing (`LinearLut`)

Blending sRGB colors directly in 8-bit integer space darkens anti-aliased edges and skews hue gradients. `LinearLut::srgb_2_2()` stores a 256-entry 16-bit forward sRGB-to-linear table (`[0..65535]`) in Flash paired with a compact two-level inverse Flash LUT and fast paths for `alpha == 0`, `alpha == 255`, and `src == dst`. Maintaining 16 bits in linear space prevents near-black values (common on dimmed LED matrices) from collapsing to zero after rounding.

### Analytic SDF Vector Rendering & Fast Paths

Custom and built-in vector primitives go through `Canvas::fill_sdf` / `Canvas::stroke_sdf`, which evaluate `dist_fn(px, py)` at pixel centers `(x + 0.5f, y + 0.5f)` inside `visible_rect(padded_aabb)`, convert distance to coverage via `sdf_aa_coverage(dist, aa)`, and apply `PreparedPaint` (solid or gradient `ColorScheme`).

Key optimizations keep rendering fast on ESP32 and ESP32-S3:
- **Solid-interior span fast paths**: `fill_rect`, `fill_rounded_rect`, and `fill_circle` split each scanline around the opaque inner span (`rasterize_span_with_solid_interior`), filling the interior with `memset`/word writes and evaluating SDF coverage only on anti-aliased border pixels.
- **Precomputed geometry (`prepare_*`)**: `prepare_triangle`, `prepare_polygon`, `prepare_arc`, and `prepare_uneven_capsule` hoist invariants, reciprocals, and tight AABBs out of pixel loops (`sd_prepared_*`).
- **Segment AABB culling**: `stroke_polyline` tests per-segment bounding boxes against the tightest distance squared so multi-segment paths skip distant segments on every pixel.
- **Pixel shader viewports & phase wrapping**: `animation_viewport(canvas, bounds)` pre-clips pixel loops to `vp.vis`, `row_unchecked` writes directly into `Surface` memory without per-pixel clip checks, `fast_math.h` provides fast polynomial `float` approximations, and long-running animations wrap cyclic phases with `std::fmod` to avoid `float` precision loss after long uptimes.
- **Floating-point robustness**: Geometry predicates and `Canvas` entry points reject `NaN` and non-finite coordinates without triggering signed conversion UB.

### Image Resampling (`FilterMode`)

`Canvas::draw_surface` and `Canvas::draw_image` support three `FilterMode` strategies (plus optional SDF `corner_radius` masking):
- **`FilterMode::NEAREST`**: Fast 1:1 integer-aligned copy (`blit_surface_` / fast row copy) when unscaled and unmasked.
- **`FilterMode::BILINEAR`**: 2×2 bilinear interpolation in linear light used for smooth upscaling ([`image`](elements/image.md) when `scale > 1.0f`) and sub-pixel offsets without allocating an upscaled cache surface.
- **`FilterMode::BOX`**: Exact fractional edge-weighted 2D box integration over each destination pixel's source footprint for alias-free non-integer downscaling (`ImageElement` caches downscaled results into an internal `RGBA8888_PREMUL` `Surface` until image/scale/visibility changes).

### Unified Typography Pipeline (`TextFont`)

All text rendering goes through `TextFont` (`measure`, `draw`, and `draw_measured`):
- **`SdfFont` & `SdfIcon`** ([`sdf_fonts:`](typography_and_icons.md#sdf-fonts-sdf_fonts), [`sdf_icons:`](typography_and_icons.md#sdf-icons-sdf_icons)): Python pre-renders FreeType `FT_RENDER_MODE_SDF` glyph atlases and vector icons (`mdi:<name>`, local `.svg` via `resvg_py` + 2-pass Felzenszwalb EDT) into Flash with `uint8_t` / `int16_t` bounds checks.
- **`StrokeFont`** (`font: stroke`): Built-in zero-atlas analytic polyline vector font covering printable ASCII + `°`.
- **`BitmapFont`**: Adapter around ESPHome's compiled `font::Font` (`1/2/4/8` bpp) supporting linear-light compositing and 2D sub-pixel blending.

---

## The Element Tree

Every node inherits from [`Element`](elements/element.md) and participates in four behaviors (`is_active()`, `update_visibility()`, `can_complete()` / `on_complete()`, and `draw()`). A shared `FrameContext` (`frame_time`, `dt`, `read_only`) aligns all visible elements to a single frame clock and ensures non-live snapshot renders never mutate scroll offsets, smoothers, or simulation state.

| Role | Element Pages | What They Do |
| :--- | :--- | :--- |
| **Content & Widgets** | [`text`](elements/text.md), [`icon`](elements/icon.md), [`image`](elements/image.md), [`weather`](elements/weather.md), [`clock`](elements/clock.md), [`rectangle`](elements/rectangle.md), [`bar`](elements/bar.md), [`gauge`](elements/gauge.md), [`graph`](elements/graph.md), [`custom`](elements/custom.md), [26 animations](elements/animation.md) | Render content onto `Canvas` within parent bounds |
| **Composition Containers** | [`ContainerElement`](elements/container.md) → [`flex`](elements/flex.md) (`horizontal`, `vertical`), [`overlay`](elements/overlay.md) | Arrange or stack multiple children and roll up activeness and completions |
| **Selection Containers** | [`SelectElement`](elements/select.md) → [`priority`](elements/priority.md), [`sequence`](elements/sequence.md), [`random`](elements/random.md) | Show one active child at a time, skip inactive ones, and animate transitions via `TransitionRunner` |
| **Delegates** | [`DelegateElement`](elements/delegate.md) → [`timeout`](elements/timeout.md), [`repeat`](elements/repeat.md), [`padding`](elements/padding.md), [`effect`](elements/effect.md), [`transform`](elements/transform.md) | Wrap one child to constrain timing, repeat counts, drawing bounds, opacity effects, or 2D transforms |

---

## From YAML to Flash

At compile time, `element_registry.py` maps each element type name to its schema and async code generator:
- **Finite validation & Flash safety**: `shared.finite_float_range` rejects `NaN` and `Inf` on unbounded float YAML options. `font.py` rejects `SdfGlyph` bitmaps exceeding `uint8_t` (`255`) or metrics exceeding `int16_t`. `animation_3d.py` validates mesh index bounds (`<= 256` vertices, `<= 65534` edges).
- **Deduplicated Flash tables**: `color.py` emits deduplicated Flash `ColorScheme` LUTs (`hue_offset`, `sweep`, `gradient`, `mirror`, `sequence`). `animation_data.py` + `animation_3d.py` emit deduplicated `PROGMEM` vertex, edge, face, normal, and face-edge adjacency tables.
- **Deferred automations**: Triggers (`on_show`, `on_hide`, `on_change`, `on_complete`) are built in a deferred pass (`CoroPriority.AUTOMATION`) once every element ID in the tree is declared.

---

## Runtime Loops, Concurrency & Live Web Preview

Two runtime loops drive `ElementComponent`:

1. **Control loop (`ElementComponent::loop`)**: Runs on ESPHome's main loop, maintains `web_handler_->poll(now)`, reconciles prior visibility changes, runs `update_state(ctx)` across selectors and timers, and propagates new visibility (`on_show` / `on_hide`) before the next draw.
2. **Render loop (`draw_locked_` / `flush_to_light_locked_`)**: Triggered either by ESPHome's `DisplayPage` writer (`Surface::flush_to(display)`) or by `ElementComponent`'s direct `light:` timer inside `loop()` (flushing linear-light `RGB888` pixels with `LinearLut`, `brightness`, `color_balance`, and dithering via `AddressableLight::set_raw()`).

**Thread safety**: A recursive `ElementMutex` (`mutex.h`, accessible via `ElementComponent::lock()` and `Element::lock_component_()`) synchronizes the control loop, display refresh, runtime YAML setters, and HTTP web preview handlers. `ElementComponent::enabled_` uses atomic acquire/release ordering so callers short-circuit cleanly.

**Live Web Preview (`/preview` & `/stream`)**: When `USE_WEBSERVER` is enabled, `ElementComponentHandler` captures changed frames straight from the rendered `Surface` via `copy_rgb565_to` without re-rendering the tree, deduplicates unchanged frames, encodes packets with a 10-byte header (`0x45`, format, `uint16_t width`, `uint16_t height`, `uint32_t payload_len`) choosing PackBits RLE when smaller than raw RGB565, and streams non-blockingly over HTTP (dispatching ESP32 socket sends onto the `httpd` task via `httpd_queue_work` with per-session stall timeouts).
