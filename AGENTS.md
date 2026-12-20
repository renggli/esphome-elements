# ESPHome Elements Development

Authoritative guide for coding agents working in this repository. Keep documentation, code, tests, and host previews aligned with the `Canvas` / `Surface` / SDF architecture.

## Build, Test & Verification Commands

- **Run all unit tests**: `./bin/test.sh` (or `./bin/test.sh python` / `./bin/test.sh cpp`)
  - Python tests (`tests/python/test_*.py`): `unittest` modules covering YAML schemas, finite-float validation, Flash codegen, `ColorScheme` LUTs, `SdfFont` atlas generation, and 3D mesh topology; run against the Python environment with `esphome` installed.
  - C++ host tests (`tests/cpp/test_*.cpp`): C++20 suites compiled with `-std=c++20 -Wall -Wextra -fsanitize=address,undefined -DUSE_WEBSERVER -DUSE_LIGHT` against lightweight ESPHome header mocks in `tests/cpp/mocks/` (`test_helpers.h` provides `TestCanvas`, `MockFont`, `MockElement`, `MockDisplay`).
- **Format C++ code**: `./bin/format.sh` (runs `clang-format -i` across `components/` and `tests/cpp/`).
- **Verify zero `double` usage**: `rg -n '\bdouble\b' components/elements/*.h components/elements/*.cpp` (must return 0 matches).
- **Check code duplication**: `npx --yes jscpd components/elements --ignore "**/animation_data.py" --min-lines 6 --min-tokens 40`.
- **Regenerate element preview tiles**: `./bin/export_previews.py` (renders 96×96 WebP tiles into `docs/images/`, supporting `--list` and `--filter <glob>`). Re-run after visual/rendering changes and verify whether `git diff docs/images/` matches intent.
- **Sync generated documentation blocks**: `./bin/generate_docs.py` (and `--check` to verify live Python schemas, property ownership, and indexes are in sync without edits).
- **Compile firmware configs**: `esphome compile <config.yaml>` (`elements.yaml`, `example_text.yaml`, `example_composition.yaml`, `example_animations.yaml`, `example_transitions.yaml`, `example_blends.yaml`, `example_charts.yaml`, `example_weather.yaml`).
- **Blender mesh inspection export**: `./bin/export_blender.py` (writes `build/shapes.blend`).
- **CI**: `.github/workflows/ci.yml` runs `./bin/test.sh python`, `./bin/test.sh cpp`, and the firmware matrix build.

## Code Style & Header Layering

- **C++20, Google style** (2-space indent via `./bin/format.sh`, linted with `.clang-tidy`).
- **Strictly `float` only**: never use `double` in runtime C++ (`double` is software-emulated on ESP32). Use `float` literals (`0.5f`, `PI_F`, `TWO_PI_F`, `std::numbers::pi_v<float>`).
- **Maintain strict header layering**:
  1. `mutex.h` (standalone; ESPHome HAL / FreeRTOS or host `<mutex>`)
  2. `geometry.h` (`Point<T>`, `Vec2`, `Rect<T>`, `Insets`, `Anchor`, `Align`)
  3. `ram_buffer.h` (`RAMBuffer<T>`)
  4. `color.h` (`ColorF`, `Rgba8`, `Paint`, `PreparedPaint`, `Stroke`, `LinearLut`, `ColorScheme`, `float_to_u8`, `mix_color`, `blend_over`)
  5. `fast_math.h` (`fast_sin`, `fast_cos`, `fast_atan2`, `fast_exp_neg`, `fast_rsqrt`)
  6. `smoothing.h` (`ValueSmoother`, `SmoothingMode`, `SmoothingConfig`)
  7. `binding.h` (`FloatBinding`, `TextBinding`, `ColorMap`, `ColorBinding`, `CurvePoint`)
  8. `sdf.h` (depends ONLY on `geometry.h`; pure stateless analytic SDFs and `prepare_*` / `sd_prepared_*` primitives)
  9. `font.h` (`TextFont`, `BitmapFont`, `SdfFont`, `StrokeFont`)
  10. `canvas.h` (`Surface`, `SurfacePool`, `RowView`, `Canvas`, `ScopedClip`, `ScopedTransform`, `ScopedLayer`)
  11. `transition.h` (`TransitionType`, `TransitionEasing`, `reverse_transition`, `TransitionRunner`)
  12. `component.h` (`PowerState`, `ElementComponent`) → `element.h` → concrete elements (`*_element.h`, `animation_*.h`)
- **Include & import hygiene**:
  - Do not add redundant transitive `#include`s (elements inheriting `element.h` already get `canvas.h`, `font.h`, `sdf.h`, `color.h`, `geometry.h`, and `mutex.h`).
  - Keep `esphome/components/display/display.h` and `esphome/components/light/addressable_light.h` out of public headers when forward declarations suffice (include them only in `.cpp` files like `component.cpp` and `canvas.cpp`).
  - Keep single-element SDF shapes inside that element's `.cpp` anonymous namespace rather than `sdf.h`.
  - Remove unused Python imports cleanly.

## Using the Display & Rendering Framework

When implementing or modifying elements, animations, typography, or transitions, follow these patterns strictly:

### 1. Never Access `display::Display` Inside Elements

- Elements override `void draw(Canvas& canvas, const Rect<float>& bounds, const FrameContext& ctx)` (`animation_element` subclasses override `draw(Canvas&, const Rect<float>&, float time, const FrameContext&)`).
- Never call `display::Display`, `light::AddressableLight`, or `esphome::font::Font::print` methods inside elements. `ElementComponent` owns the single target `Surface` (`RGB888` for `<= 4096` px or direct `light:` grids, `RGB565` for larger LCDs) and either flushes directly to `AddressableLight` (single-pass `LinearLut` + `brightness` + `color_balance` + temporal Bayer dithering via `set_raw()`) or calls `Surface::flush_to(display)` once per frame.

### 2. Coordinates, Visibility, Clipping & Transforms

- Respect the dual coordinate model:
  - **Float methods** (`fill_*`, `stroke_*`, `draw_surface`, `draw_image`, `draw_text`, `printf`): pixel `(x, y)` has center `(x + 0.5f, y + 0.5f)`.
  - **Integer methods** (`set_pixel`, `blend_pixel`, `fill_span`, `blit`, `RowView`): exact 1:1 pixel grid.
- Always early-out when invisible: `if (bounds.empty() || !canvas.is_visible(bounds)) return;`.
- Constrain child/effect drawing with RAII guards:
  - `auto clip = canvas.push_clip(bounds); if (clip.is_empty()) return;` (`push_clip(Rect<int>)` delegates to `Rect<float>` so both match under fractional origins).
  - `auto xf = canvas.push_translate(offset);` for zero-buffer translation (scrolling, slide transitions, sub-layouts).
  - `auto layer = canvas.push_layer(bounds, alpha, blend_mode);` (`RGBA8888_PREMUL` pooled via `SurfacePool`) for group opacity or blend modes (`NORMAL`, `ADD`, `SCREEN`, `MULTIPLY`, `LIGHTEN`, `DARKEN`). Never allocate ad-hoc offscreen `Surface`s when `push_layer` works.

### 3. Choosing the Right Drawing Path

- **Standard vector shapes**: Prefer `Canvas` primitives (`fill_rect`, `fill_rounded_rect`, `stroke_rounded_rect`, `fill_circle`, `stroke_circle`, `stroke_line`, `stroke_polyline`, `stroke_arc`, `fill_capsule`, `fill_triangle`, `fill_polygon`) with `Paint` (solid or `ColorScheme` + `GradientDirection`) and `Stroke`. `fill_rect`, `fill_rounded_rect`, and `fill_circle` automatically take fast solid-interior span paths.
- **Custom analytic shapes**: Compose functions from `sdf.h` (`sd_circle`, `sd_box`, `sd_rounded_box`, `sdf_smin`, `prepare_triangle`, `prepare_polygon`, `prepare_arc`, `prepare_uneven_capsule`) and pass them to `canvas.fill_sdf(aabb, dist_fn, paint, aa)` or `canvas.stroke_sdf(...)`. Hoist `prepare_*` outside pixel loops.
- **Pixel shaders & animations**: Use `const AnimationViewport vp = animation_viewport(canvas, bounds); if (vp.empty()) return;` and write directly with `RowView row = canvas.row_unchecked(vp.oy + y);` over `[vp.y0(), vp.y1())` × `[vp.x0(), vp.x1())`. Use `fast_math.h` in hot loops and wrap elapsed cyclic phases with `std::fmod(..., TWO_PI_F)` so long uptimes do not lose `float` precision.
- **Multi-layer float-RGBA compositing** (such as `ClockElement` or `WeatherElement`): Accumulate into `ColorF acc{0.0f, 0.0f, 0.0f, 0.0f}` using `blend_over(acc, color, cov)` and `mix_color(a, b, t)` (`color.h`), then emit to the canvas row via `row.blend_premul(px, acc)` (or `float_to_u8` into `RGBA8888_PREMUL` cache surfaces).

### 4. Typography (`TextFont`)

- Draw text through `Canvas::draw_text` / `Canvas::measure_text` using `TextFont` (`SdfFont`, `StrokeFont::instance()`, or `BitmapFont`) and `TextStyle` (`fill`, `background`, `outline_paint`, `outline_width`, `glow_color`, `glow_radius`, `glow_alpha`, `size`, `weight`, `letter_spacing`).
- When you already called `measure_text`, pass the `TextMetrics` to `canvas.draw_text(pos, text, font, metrics, align, style)` so fonts (especially `BitmapFont` and multi-glyph `SdfFont`) do not re-measure.

### 5. Images (`FilterMode`)

- Use `FilterMode::NEAREST` for 1:1 unscaled blits, `FilterMode::BILINEAR` for upscaling and sub-pixel offsets (drawn directly without allocating an upscaled cache), and `FilterMode::BOX` for high-quality area-weighted downscaling (cached in `ImageElement` when `scale < 1.0f`).

### 6. Memory, `ctx.read_only`, Concurrency & `NaN` Safety

- Allocate frame-sized dynamic buffers via `RAMBuffer<T>` (`ram_buffer.h`) so large allocations prefer PSRAM and fail safely on OOM; release scratch/caches in `on_hide()`.
- When `ctx.read_only` is `true` (e.g., snapshot web requests), never mutate animations, caches, scroll state, timers, or completion flags.
- Guard all mutable public setters and getters on `ElementComponent` and `Element` subclasses via `LockedAccessMixin` (`set_locked_`, `get_locked_`, `with_lock_`, `lock_ref_` in `mutex.h`), returning `LockedRef<T>` (never raw unlocked references) for binding accessors. Put trivial accessors inline in `.h` (out-of-line in `.cpp` only for multi-step logic, lifecycle/buffers, or forward-declared types), and keep `set_enabled` / `is_enabled` atomic-safe.
- Guard public C++ setters, drawing, geometry, and style inputs against `NaN` / `Inf` using the `geometry.h` helpers (`finite_or`, `clamp_finite`, `min_finite`, `positive_finite`) and `std::isfinite(...)` / `!(v > 0.0f)` checks, because `custom` lambdas and unavailable sensors routinely pass `NAN` at runtime.

### 7. Python Schema & Codegen Rules

- Register every element in `element_registry.py` and import its Python module in `components/elements/__init__.py`.
- Use `shared.finite_float` / `shared.finite_float_range` instead of raw `cv.float_` / `cv.positive_float` / unbounded `cv.float_range` so `.inf` / `.nan` YAML inputs fail at compile time.
- Validate fixed-width Flash struct bounds in Python during codegen (for example `uint8_t`/`int16_t` glyph limits in `font.py` and `uint8_t`/`uint16_t` mesh counts in `animation_3d.py`).
- Build triggers/automations in deferred `CORE.add_job(..., CoroPriority.AUTOMATION)` jobs so sibling/forward element IDs resolve regardless of YAML declaration order.

### 8. Visual Contrast & LED Matrix Readability

- **Always maintain high foreground-to-background contrast** on every screen and element, especially on emissive 32×32 RGB LED matrices where bright pixels bloom into adjacent pixels:
  - **Never place white or light text/icons on bright or mid-to-high luminance fills** (such as yellow, orange, cyan, light green, pink, or bright red — white washes out and becomes illegible).
  - Prefer **pure black (`#000000`) or very dark tinted backdrops** (deep navy `#051633`, dark crimson `#360a0f`, dark teal `#04242b`, dark olive `#112407`, dark amber `#241800`, luminance `< 15%`) behind bright or white foregrounds, **or** solid black (`#000000`) foregrounds on bright accent badges.
  - On emissive RGB LEDs, any foreground with a full R, G, or B channel (`#ff0000`, `#00ff00`, `#0000ff`, or combinations thereof) is strongly visible on `#000000`; avoid only genuinely dim low-value foregrounds (all RGB channels low) on dark backgrounds.

## Key Files

- `components/elements/` — Component Python schemas/codegen (`*.py`) and C++ runtime:
  - Core infra: `mutex.h`, `geometry.h`, `ram_buffer.h`, `color.*`, `fast_math.h`, `smoothing.*`, `binding.*`, `sdf.h`, `font.*`, `canvas.*`, `transition.*`, `component.*`, `element.*`, `web_server.*`
  - Elements: `text_element.*`, `image_element.*`, `icon_element.*`, `rectangle_element.*`, `bar_element.*`, `gauge_element.*`, `graph_element.*`, `clock_element.*`, `weather_element.*`, `container_element.*`, `select_element.*`, `delegate_element.*`, `effect_element.*`
  - Animations: `animation_element.*`, `animation_fractal.*`, `animation_shader.*`, `animation_simulation.*`, `animation_sdf.*`, `animation_3d.*`, `animation_data.py`
- `bin/` — `test.sh`, `format.sh`, `export_previews.py`, `export_blender.py`, `generate_docs.py`, `doc_metadata.py`
- `tests/` — Parallel `tests/python/test_*.py` (including `test_docs.py`), `tests/cpp/test_*.cpp`, and `tests/cpp/mocks/`
- `common/` — Shared YAML configs (`animations.yaml`, `display.yaml`, `fonts.yaml`, `hardware.yaml`)
- `docs/` — General user guides (`README.md`, `setup.md`, `layout.md`, `events.md`, `bindings.md`, `colors.md`, `transitions.md`, `typography_and_icons.md`, `canvas.md`, `architecture.md`), one reference page per abstract and concrete element under `docs/elements/*.md`, and generated WebP preview tiles (`docs/images/*.webp`).
- `assets/` — Material color palette and hero animation.
- `*.yaml` — `elements.yaml` (`32x32` primary) and `example_*.yaml` showcases

## Local Development

- `.esphome/` holds generated ESPHome build artifacts and IDF build directories.
- `.vscode/settings.json` configures `clangd` against `.esphome/build/`. Run `esphome compile elements.yaml` once so generated headers exist for IDE indexing.
