# Potential Improvements

This document lists concrete ways to make ESPHome Elements more capable, predictable, and efficient on ESP32 hardware. These ideas come from a line-by-line review of `components/elements/`.

---

## 1. Layout and Visual Capabilities

- **Flexible container sizing and collapsing**: `HorizontalElement` and `VerticalElement` always divide space equally (`width / N` or `height / N`) and keep empty slots for inactive children. Adding child weights, padding/gaps, and an option to collapse inactive children would let a single active line fill the whole screen instead of leaving half blank.
- **Screen transitions and layer blending**: `SelectElement` switches screens instantly. An optional transition mode using off-screen `ImageDisplay` snapshots could support crossfades, wipes, and slides. `OverlayElement` also overwrites pixels directly; supporting blend modes such as alpha or additive blending would improve text-over-animation overlays.
- **Scroll only when text overflows**: Scrolling `TextElement`s scroll every string, even short ones like `"OK"` or `"42"`. An option such as `scroll_overflow_only` could render text statically when it fits inside the viewport, optionally pausing for a short time before completing.
- **Named colors in color schemes**: `components/elements/color.py` evaluates hex, RGB, and HSV literals at build time, while named ESPHome `color:` IDs inside a `color_scheme` fall back to white. Resolving ESPHome `ColorStruct` definitions in Python would let users share theme colors across text and animation palettes.

---

## 2. Execution and Frame Model

- **Shared frame context (`frame_time`, `dt`, `read_only`)**: Elements currently call `millis()` independently inside `draw()`, `update_state()`, and scroll updates, and `/icon.bmp` calls `draw()` directly outside the normal refresh schedule. Passing a shared `FrameContext` into `update_state()` and `draw()` would:
  - Keep all elements on screen aligned to one frame timestamp.
  - Make stateful simulations (`FireAnimationElement`, `LorenzAnimationElement`) step according to `dt` instead of stepping faster when `/icon.bmp` is polled or refresh rates change.
  - Keep `/icon.bmp` preview snapshots from advancing scrolling text or mutating simulation state.
- **Scoped state updates and text caching**: `SelectElement::update_state()` currently walks hidden screens on every `loop()` tick, and `TextElement` evaluates `get_text()` multiple times across `is_active()`, `ContainerElement::on_child_complete()`, and `draw()`. Skipping `update_state()` on inactive branches where appropriate and caching `get_text()` per frame would reduce wasted CPU work for lambda and `strftime` elements.
- **Time sync awareness**: `ClockElement` and `TimeTextElement` assume `time_->now()` is valid. Checking `time_->now().is_valid()` inside `is_active()` would automatically skip clock screens until SNTP or Home Assistant syncs the time.

---

## 3. Performance and Memory Efficiency (ESP32)

- **Deduplicate flash assets**: `solid_animation` emits separate `PROGMEM` `verts`, `edges`, `faces`, and `normals` arrays for every element instance, even when two elements use the same shape. `color.py` also generates a new `ColorScheme` table for every animation even when palettes match. Sharing flash arrays by shape name and color-scheme signature would cut flash usage.
- **Hoist loop invariants in animations**: Several shaders in `components/elements/animation_element.cpp` recompute per-frame or per-row values inside the inner `(x, y)` pixel loop:
  - `MetaballsAnimationElement`, `RipplesAnimationElement`, and `VoronoiAnimationElement` compute blob, wave, and site positions `(cx, cy)` inside every pixel instead of once per frame.
  - `PlasmaAnimationElement` and `SpectralAnimationElement` can precompute 1D `x` and `y` tables once per frame.
  - `StarsAnimationElement` runs three hashes per pixel on every frame, even for dark background pixels.
  Moving these calculations outside the pixel loop would noticeably improve frame rates, especially on larger LCD panels (`320x480` in `screen.yaml`).
- **Release hidden buffers and avoid copies**:
  - `SolidAnimationElement` keeps function-local `static std::vector`s in RAM forever, including `depth_buffer` (`width * height * 2` bytes, over 300 KB at `320x480`). Moving these into a shared scratch buffer released on `on_hide()` saves RAM when no 3D shape is visible.
  - `FireAnimationElement::on_hide()`, `LorenzAnimationElement::on_show()`, and `SplatterAnimationElement::on_hide()` call `.clear()`, which keeps vector heap capacity allocated. Calling `shrink_to_fit()` or swapping with an empty vector frees that memory when hidden.
  - `FireAnimationElement` copies `next_heat_` into `heat_buffer_` on every frame; swapping the two vectors is `O(1)`.
  - Precomputing face-to-edge adjacency in `animation_data.py` avoids scanning every edge inside the face loop on every 3D solid frame.
- **Cache scaled images and lighten `SubDisplay`**: `ImageElement::draw_scaled_()` recomputes box-filtered scaling on every frame; caching the scaled output until `image_` or viewport size changes saves CPU. `SubDisplay` also constructs a full `display::Display` object on the stack for each child per frame; a lightweight offset/clipping wrapper would reduce per-frame overhead.
- **Faster and safer `/icon.bmp` streaming**: `ElementComponentHandler::handleRequest()` writes BMP pixels one byte at a time and accepts unbounded `?width=&height=` parameters. Writing buffered rows and enforcing a maximum preview size would speed up requests and prevent out-of-memory crashes.

---

## 4. Modularity and Bug Fixes

- **Split large animation files**: `components/elements/animation_element.cpp` (~1,460 lines) and `components/elements/animation_element.py` (~700 lines) hold 20 animations, the 3D rasterizer, and the custom element in one pair of files. Splitting them by category with a table-driven Python registration helper would reduce boilerplate.
- **Fix edge-case bugs found during review**:
  - `ColorScheme::get_color(float p)` in `components/elements/color.h`: `std::lround` returns a signed `long`, which is cast to `size_t` before clamping. Negative `p` values wrap around to a large unsigned index and return the last color instead of index `0`. Clamping `p` to `[0.0f, 1.0f]` first fixes this.
  - `SubDisplay` constructor in `components/elements/display.h`: `w_` and `h_` clamp against `display.get_width() - x` before `x` is clamped, so a negative `x` can let `w_` exceed the display width.
  - `TextElement::on_show()` in `components/elements/text_element.cpp`: Scrolling overwrites `anchor_.fraction` and `align_` in place. Preserving the configured base anchor and alignment avoids losing them if `scroll_mode` changes at runtime.
  - **Unused animation options**: `InterferenceAnimationElement` has `count_`, `SpectralAnimationElement` has `length_`, and `components/elements/animation_element.py` defines `CONF_FADE_STEPS`, but none of them are used during rendering. Either wire them into the shaders or remove them from the schema.
