[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Custom Elements & Canvas Drawing

> **Element Reference** — `custom` accepts universal attributes (`id`, [`when`](events_and_bindings.md#conditions-when), `on_show`, `on_hide`, `on_complete`), remains active whenever `when:` holds, and never emits `on_complete` automatically.

Write custom widgets, sensor graphics, or procedural overlays using `type: custom`, backed by the linear-light `Canvas` API and analytic SDF helpers (`sdf.h`).

---

## Custom Element (`type: custom`)

Executes a C++ `draw:` lambda inside element `bounds`; omitting `draw:` renders the built-in multicolor Lissajous curve.

### Gallery

| Preview | Variant | YAML Options |
| :---: | :--- | :--- |
| <img src="images/custom_default.webp" width="64" alt="custom default"> | **Default (no `draw:`)** | `type: custom` (omits `draw:`) |
| <img src="images/custom_sunny.webp" width="64" alt="custom sunny"> | **`sunny` branch** | `draw:` calls `canvas.fill_circle(center, 8.0f, Color(0xffff00))` |
| <img src="images/custom_cloudy.webp" width="64" alt="custom cloudy"> | **`else` / `cloudy` branch** | `draw:` calls `canvas.fill_rect({center.x - 8, center.y - 8, 16, 16}, Color(0x0000ff))` |

### Example

```yaml
type: custom
when: !lambda 'return id(outside_weather).has_state();'
draw: |-
  auto state = id(outside_weather).state;
  elements::Vec2 center = bounds.center();
  if (state == "sunny") {
    canvas.fill_circle(center, 8.0f, Color(0xffff00));
  } else {
    canvas.fill_rect({center.x - 8.0f, center.y - 8.0f, 16.0f, 16.0f}, Color(0x0000ff));
  }
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `draw` | lambda | Lissajous curve | Receives `element` (`CustomAnimationElement&`), `canvas` (`Canvas&`), `bounds` (`const Rect<float>&`), and `time` (`float`, `speed`-scaled seconds since show) |
| `color_scheme` | [`ColorScheme`](colors.md#color-schemes-colorscheme) / [`Color`](colors.md#color-formats) | — | Optional palette accessed in `draw` via `element.get_color_scheme()` |
| `speed` | float (`>= 0`) | `1.0` | Time multiplier passed to `time` |

---

## Coordinate Model & Scope Guards

- **Float primitives** (`fill_*`, `stroke_*`, `draw_surface`, `draw_image`, `draw_text`): pixel `(x, y)` has center `(x + 0.5f, y + 0.5f)`.
- **Integer pixel methods** (`set_pixel`, `blend_pixel`, `fill_span`, `blit`, `row_unchecked`): exact `1:1` surface pixel coordinates.
- Check visibility early inside custom callbacks (`if (bounds.empty() || !canvas.is_visible(bounds)) return;`) and use RAII scope guards (`canvas.push_*`) so clips, translations, and pooled layers restore automatically on scope exit:

| Method | Return Guard | Purpose |
| :--- | :--- | :--- |
| `canvas.push_clip(rect)` | `ScopedClip` | Intersects active clip rectangle with local `Rect<float>` or `Rect<int>` (`if (clip.is_empty()) return;`) |
| `canvas.push_translate(delta)` | `ScopedTransform` | Pushes a zero-allocation 2D pixel translation offset |
| `canvas.push_layer(bounds, alpha, mode)` | `ScopedLayer` | Isolates draws into a pooled `RGBA8888_PREMUL` layer and composites with `alpha` (`0..1`) and `BlendMode` |

---

## Vector Shapes & Styling (`Paint`, `Stroke`)

All `Canvas` shape methods accept `Paint` (implicitly constructible from `Color` or built via `Paint::solid(color, alpha, mode)` / `Paint::gradient(scheme, dir, bounds)`) and `Stroke(width, cap, aa)` (implicitly constructible from `float width`):

| Method | Parameters | Description |
| :--- | :--- | :--- |
| `fill_rect(rect, paint)` | `Rect<float>`, `Paint` | Fast-path filled rectangle (anti-aliased fractional edges) |
| `fill_rounded_rect(rect, radius, paint)` | `Rect<float>`, `float`, `Paint` | Filled rounded rectangle |
| `stroke_rounded_rect(rect, radius, stroke, paint)` | `Rect<float>`, `float`, `Stroke`, `Paint` | Rounded rectangle stroked centered on perimeter |
| `fill_circle(center, radius, paint)` | `Vec2`, `float`, `Paint` | Fast-path filled anti-aliased disc |
| `stroke_circle(center, radius, stroke, paint)` | `Vec2`, `float`, `Stroke`, `Paint` | Anti-aliased ring centered on `radius` |
| `stroke_line(a, b, stroke, paint)` | `Vec2`, `Vec2`, `Stroke`, `Paint` | Capsule-ended line segment (`LineCap::ROUND` or `BUTT`) |
| `stroke_polyline(pts, count, stroke, paint, closed)` | `const Vec2*`, `size_t`, `Stroke`, `Paint`, `bool` | Connected polyline segments |
| `stroke_arc(center, radius, a0, a1, stroke, paint)` | `Vec2`, `float`, `float`, `float`, `Stroke`, `Paint` | Circular arc spanning radians `[a0, a1]` |
| `fill_capsule(a, b, ra, rb, paint)` | `Vec2`, `Vec2`, `float`, `float`, `Paint` | Tapered capsule connecting `(a, ra)` to `(b, rb)` |
| `fill_triangle(a, b, c, paint)` | `Vec2`, `Vec2`, `Vec2`, `Paint` | Filled triangle |
| `fill_polygon(verts, count, paint)` | `const Vec2*`, `size_t`, `Paint` | Filled simple polygon |
| `fill_sdf(aabb, dist_fn, paint, aa)` | `Rect<float>`, `DistFn`, `Paint`, `float` | Rasterizes any signed-distance lambda `(float px, float py) -> float` (`<= 0` inside) |
| `stroke_sdf(aabb, dist_fn, stroke, paint)` | `Rect<float>`, `DistFn`, `Stroke`, `Paint` | Strokes zero iso-contour `abs(d) - 0.5f * width` of `dist_fn` |

---

## Pixels, Surfaces, Images & Typography

| Category | Key Methods |
| :--- | :--- |
| **Pixel Grid** | `clear(color)`, `set_pixel(x, y, color)`, `blend_pixel(x, y, color, alpha)`, `blend_pixel(x, y, color_f)`, `fill_span(y, x0, x1, color)`, `row_unchecked(sy)` (`RowView`) |
| **Surfaces & Images** | `blit(src, x, y, alpha, mode)`, `draw_surface(src, dst, filter, alpha, mode, corner_radius)`, `draw_surface_transformed(...)`, `draw_image(img, dst, filter, alpha, mode, corner_radius)` |
| **Typography** | `measure_text(text, font, style)`, `draw_text(pos, text, font, [metrics,] align, style)`, `printf(pos, font, align, style, fmt, ...)` (supports `StrokeFont::instance()`, `const SdfFont&`, or ESPHome `font::Font*`) |

---

## Analytic SDF Primitives (`sdf.h`)

Combine pure `float` signed-distance helpers from `sdf.h` with `canvas.fill_sdf(...)` or `canvas.stroke_sdf(...)`:

- **Shapes**: `sd_circle(px, py, cx, cy, r)`, `sd_box(px, py, cx, cy, hx, hy)`, `sd_rounded_box(px, py, cx, cy, hx, hy, r)`, `sd_segment(px, py, ax, ay, bx, by)`, `sd_polygon(px, py, verts, count)`, `sd_regular_polygon(px, py, r, sides)`, `sd_star_polygon(px, py, r, points, inner_ratio)`
- **Prepared / Fast-loop**: `prepare_uneven_capsule(...)` + `sd_prepared_uneven_capsule(...)`, `prepare_triangle(...)` + `sd_prepared_triangle(...)`, `prepare_polygon(...)` + `sd_prepared_polygon(...)`, `prepare_arc(...)` + `sd_prepared_arc(...)`
- **Operations & Falloff**: `sdf_smin(a, b, k)` (smooth organic union), `sdf_clamp01(v)`, `sdf_smoothstep(edge0, edge1, x)`, `sdf_aa_coverage(dist, aa)`
