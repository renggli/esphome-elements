[← Back to README](../README.md)

# Text & Vector Icons

Render scalable, anti-aliased typography (`text` with `sdf_fonts:`, built-in `font: stroke`, or ESPHome bitmap fonts) and resolution-independent vector icons (`icon` with `sdf_icons:` from Pictogrammers `mdi:*` or `.svg` files).

## Text Element (`type: text`)

### Previews

| Preview | Variant | Key Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/text_static.png" width="64" alt="static"> | **Static text** | `text: "HELLO"`, SDF font |
| <img src="../assets/previews/text_dynamic.png" width="64" alt="lambda"> | **Dynamic text** | `lambda:` / `sensor:` + `format:` / `text_sensor:` |
| <img src="../assets/previews/text_bg.png" width="64" alt="background"> | **Background box** | `background_color: "#1565c0"` |
| <img src="../assets/previews/text_align.png" width="64" alt="anchor and align"> | **Anchor & align** | Per-corner `anchor` + `align` |
| <img src="../assets/previews/text_scroll.webp" width="64" alt="reset scroll"> | **Default scroll (`RESET`)** | `scroll_mode: LEFT_TO_RIGHT`, `scroll_style: RESET` |
| <img src="../assets/previews/text_stroke.png" width="64" alt="stroke font"> | **Built-in `stroke` font** | `font: stroke` (zero Flash glyph atlas) |
| <img src="../assets/previews/text_sdf.png" width="64" alt="sdf font"> | **SDF bitmap font** | `font: font_roboto_sdf` (`gfonts://Roboto`) |
| <img src="../assets/previews/text_sdf_gradient.png" width="64" alt="sdf gradient"> | **SDF gradient** | `color: { type: gradient, ... }`, `color_direction: horizontal` |
| <img src="../assets/previews/text_sdf_outline.png" width="64" alt="sdf outline"> | **SDF outline** | `outline_color`, `outline_width: 0.6` |
| <img src="../assets/previews/text_sdf_glow.png" width="64" alt="sdf glow"> | **SDF / Stroke glow** | `glow_color`, `glow_radius: 3.0`, `glow_alpha: 0.85` |
| <img src="../assets/previews/text_multiline.png" width="64" alt="multiline"> | **Explicit newlines** | `text: "MAX\n21.4°"`, `line_spacing: 1.5` |
| <img src="../assets/previews/text_wrap_ellipsis.png" width="64" alt="wrap and ellipsis"> | **Wrap + ellipsis** | `wrap: WORD`, `max_lines: 2`, `ellipsis: true` |
| <img src="../assets/previews/text_marquee.webp" width="64" alt="marquee scroll"> | **Marquee loop** | `scroll_style: MARQUEE`, `scroll_gap: 8` |
| <img src="../assets/previews/text_bounce.webp" width="64" alt="bounce scroll"> | **Ping-pong bounce** | `scroll_style: BOUNCE`, `scroll_pause: 300ms` |
| <img src="../assets/previews/text_edge_fade.webp" width="64" alt="edge fade scroll"> | **Smooth edge fade** | `scroll_edge_fade: 4.0` over colored backdrop |

### Source & Typography Attributes

Specify at most one of `text`, `sensor`, `text_sensor`, or `lambda`. Empty strings or unavailable (`NaN`) sensors mark the element inactive (`is_active() == false`) so selection containers skip it automatically.

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `font` | ID / `stroke` | **Required** | References a `font:` ID, `sdf_fonts:` ID, or built-in analytic `"stroke"` |
| `text` | string | — | Fixed string (can be omitted and updated at runtime via `set_text`) |
| `sensor` | ID | — | Bound ESPHome numeric `sensor` formatted via `format` |
| `format` | string | `"%.1f"` | `printf` format string when `sensor` is set |
| `text_sensor` | ID | — | Bound ESPHome `text_sensor` |
| `lambda` | lambda | — | Lambda returning `std::string` (`TextElement& element`) |
| `font_size` | float (`1.0..128.0`) | `0.0` (native) | Target em height in pixels (`SdfFont` and `stroke`) |
| `weight` | float (`-2.0..4.0`) | `0.0` | Morphological SDF boldness (`> 0` thickens, `< 0` thins) |
| `letter_spacing` | float (`-8.0..16.0`) | `0.0` | Extra horizontal tracking between glyphs in pixels |
| `color` | ColorBinding | `#ffffff` | Solid color, `ColorScheme` gradient, or `{ color_map, source? }` |
| `color_direction` | GradientDirection | `HORIZONTAL` | Gradient sweep axis across text bounds |
| `background_color` | Color | — | Optional solid rectangular fill behind the text bounding box |
| `outline_color` | Color | `#000000` | SDF / `stroke` outline color |
| `outline_width` | float (`0.0..8.0`) | `0.0` | Outline thickness in pixels |
| `glow_color` | Color | `#000000` | Outer glow tint for SDF and `stroke` fonts |
| `glow_radius` | float (`0.0..16.0`) | `0.0` | Glow falloff radius in pixels |
| `glow_alpha` | float (`0.0..1.0`) | `0.0` | Peak glow alpha multiplier |
| `anchor` | Anchor | `{0.5, 0.5}` | Reference point inside bounds ([see Bindings](bindings.md#anchor--align)) |
| `align` | Align | `CENTER` | Text box and per-line alignment relative to `anchor` |

### Multi-Line Layout & Scrolling Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `wrap` | enum | `NONE` | `NONE` (still splits explicit `\n`), `WORD` (whitespace wrap + char fallback), or `CHAR` |
| `line_spacing` | float | `0.0` | Extra vertical pixel spacing between wrapped lines |
| `max_lines` | int (`>= 1`) | unlimited | Maximum rendered lines before clamping |
| `ellipsis` | boolean | `false` | Appends `"..."` onto the last kept line when `max_lines` truncates text |
| `scroll_mode` | enum | `NONE` | `NONE`, `LEFT_TO_RIGHT`, `RIGHT_TO_LEFT`, `BOTTOM_TO_TOP`, `TOP_TO_BOTTOM` |
| `scroll_style` | enum | `RESET` | `RESET` (exit & restart), `MARQUEE` (seamless loop), or `BOUNCE` (endpoint ping-pong) |
| `scroll_speed` | float (`>= 0`) | `10.0` | Scroll velocity in pixels per second |
| `scroll_gap` | float (`>= 0`) | `8.0` | Pixel separation between repeated copies in `MARQUEE` mode |
| `scroll_pause` | time | `0ms` | Dwell time at each endpoint of a `BOUNCE` sweep before reversing |
| `scroll_edge_fade` | float (`>= 0`) | `0.0` | Linear-light alpha fade width in pixels along active scrolling edges (isolated via layer) |
| `scroll_overflow_only` | boolean | `false` | Scrolls only when text exceeds `bounds` along the scroll axis; otherwise draws statically |
| `scroll_overflow_pause` | time | `0ms` | Completion timer duration when fitting text is drawn statically via `scroll_overflow_only` |

```yaml
type: text
font: font_roboto_sdf
font_size: 9
wrap: word
max_lines: 2
ellipsis: true
scroll_mode: LEFT_TO_RIGHT
scroll_style: MARQUEE
scroll_speed: 20
scroll_edge_fade: 2.0
text: "Zurich Central Station Departure"
```

---

## SDF Fonts (`sdf_fonts:`)

Declare pre-rasterized FreeType signed-distance-field glyph atlases under `elements:` from local `.ttf`/`.otf` files, web URLs, or Google Fonts shorthands (`"gfonts://Roboto"`):

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Font ID referenced by `text` elements |
| `file` | FontFile | **Required** | Local `.ttf`/`.otf`, URL, or `"gfonts://<Family>"` |
| `atlas_size` | int (`8..64`) | `24` | Baked raster size in pixels per glyph (`24` gives crisp edges down to 6px) |
| `spread` | int (`2..16`) | `4` | Distance field padding radius around glyphs |
| `glyphs` | list[str] | `[]` | Additional Unicode characters beyond default ASCII + `°` |
| `glyphsets` | list[str] | `[]` | ESPHome glyphsets (for example `GF_Latin_Core`) |

For zero glyph Flash cost on secondary labels, use `font: stroke` directly without an `sdf_fonts:` entry.

---

## Icon Element (`type: icon`) & SDF Icons (`sdf_icons:`)

Render sharp scalable vector icons from Pictogrammers Material Design Icons (`mdi:<name>`) or local `.svg` files with gradients, outlines, glow, or `color_maps:`:

### Previews

| Preview | Variant | Key Options |
| :---: | :--- | :--- |
| <img src="../assets/previews/icon_home.png" width="64" alt="solid icon"> | **Solid MDI / SVG** | `icon: icon_home`, `color: "#4fc3f7"`, `size: 22` |
| <img src="../assets/previews/icon_gradient.png" width="64" alt="gradient icon"> | **Vertical gradient** | `color: { type: gradient, ... }`, `direction: VERTICAL` |
| <img src="../assets/previews/icon_outline.png" width="64" alt="outlined icon"> | **Outlined over card** | `outline_color: "#ff6f00"`, `outline_width: 1.25` |
| <img src="../assets/previews/icon_glow.png" width="64" alt="glow icon"> | **Outer glow** | `glow_color: "#00b0ff"`, `glow_radius: 3.5`, `glow_alpha: 0.85` |
| <img src="../assets/previews/icon_small.png" width="64" alt="scaled icon"> | **Scaled (`size: 14`)** | Cleanly resampled bilinear SDF downscale |
| <img src="../assets/previews/icon_star.png" width="64" alt="vector svg"> | **Local `.svg` via EDT** | `source: assets/icons/star.svg` |

### `sdf_icons:` Asset Declaration

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Icon ID referenced by `type: icon` elements |
| `source` | string | **Required** | Pictogrammers `mdi:<name>` (for example `mdi:home`) or local `.svg` path |
| `atlas_size` | int (`16..64`) | `32` | Baked SDF atlas size |
| `spread` | int (`1..16`) | `4` | Distance field spread radius |

### `icon` Element Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `icon` | ID | **Required** | ID from `sdf_icons:` |
| `color` | ColorBinding | `#ffffff` | Solid color, `ColorScheme` gradient, or `{ color_map, source? }` |
| `direction` | GradientDirection | `VERTICAL` | Gradient sweep axis across icon bounds |
| `size` | float (`>= 0`) | `0.0` (fit) | Rendered icon box size in pixels (`0` fits `min(bounds.w, bounds.h)`) |
| `anchor` | Anchor | `{0.5, 0.5}` | Reference point inside bounds |
| `align` | Align | `CENTER` | Icon alignment relative to `anchor` |
| `weight` | float (`-2.0..4.0`) | `0.0` | SDF edge thickness bias |
| `outline_color` | Color | `#000000` | Outline color |
| `outline_width` | float (`0.0..8.0`) | `0.0` | Outline width in pixels |
| `glow_color` | Color | `#000000` | Outer glow color |
| `glow_radius` | float (`0.0..16.0`) | `0.0` | Glow falloff radius in pixels |
| `glow_alpha` | float (`0.0..1.0`) | `0.0` | Glow peak alpha multiplier |

```yaml
elements:
  sdf_icons:
    - id: home_icon
      source: mdi:home
  element:
    type: icon
    icon: home_icon
    size: 18
    color: "#4fc3f7"
    glow_color: "#0288d1"
    glow_radius: 2.0
    glow_alpha: 0.45
```
