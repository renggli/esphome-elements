[← README](../README.md) · **Concepts:** [Setup](setup.md) · [Events & Bindings](events_and_bindings.md) · [Colors](colors.md) · [Positioning & Transitions](positioning_and_transitions.md)  
**Elements:** [Text & Icons](text_and_icons.md) · [Images, Weather & Clocks](media_and_widgets.md) · [Shapes & Charts](shapes_and_charts.md) · [Animations](animations.md) · [Layouts & Selection](layout_and_selection.md) · [Delegates](delegates.md) · [Custom & Canvas](canvas.md)

# Text & Vector Icons

> **Element Reference** — All elements below also accept universal attributes (`id`, [`when`](events_and_bindings.md#conditions-when), `on_show`, `on_hide`, `on_complete`).

---

## Text Element (`type: text`)

Draws single-line, multi-line, or scrolling text using [`sdf_fonts:`](#sdf-fonts-sdf_fonts), the built-in zero-atlas `font: stroke`, or standard ESPHome bitmap fonts. Empty strings or unavailable (`NaN`) sensors automatically report inactive (`is_active() == false`) unless `fallback:` is set. When `scroll_mode` is active (other than `NONE`) or `scroll_overflow_pause > 0`, finishing a scroll cycle fires `on_complete`.

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/text_static.webp" width="64" alt="static"> | **Static text** | `font: font_roboto_sdf`, `font_size: 9`, `color: "#ffffff"`, `text: "HELLO"` |
| <img src="images/text_dynamic.webp" width="64" alt="lambda"> | **Dynamic text** | `font: font_roboto_sdf`, `font_size: 8.5`, `color: "#ff9800"`, `lambda:` (or `sensor:` + `format:`) |
| <img src="images/text_bg.webp" width="64" alt="background"> | **Background box** | `font: font_roboto_sdf`, `font_size: 9`, `color: "#ffffff"`, `background_color: "#1565c0"`, `text: "LIVE"` |
| <img src="images/text_align.webp" width="64" alt="anchor and align"> | **Anchor & align** | `{ anchor: { fraction: { x: 0, y: 0 }, offset: { x: 2, y: 3 } }, align: TOP_LEFT }` & `BOTTOM_RIGHT` |
| <img src="images/text_stroke.webp" width="64" alt="stroke font"> | **Built-in `stroke` font** | `font: stroke`, `font_size: 11`, `color: "#00e5ff"`, `text: "ABC"` |
| <img src="images/text_sdf.webp" width="64" alt="sdf font"> | **SDF bitmap font** | `font: font_roboto_sdf`, `font_size: 10`, `color: "#e6f4ff"`, `text: "21.4°"` |
| <img src="images/text_sdf_gradient.webp" width="64" alt="sdf gradient"> | **SDF gradient** | `font_size: 10.5`, `color_direction: horizontal`, `color: { type: gradient, from: "#ffe066", to: "#c92a2a" }` |
| <img src="images/text_sdf_outline.webp" width="64" alt="sdf outline"> | **SDF outline** | `color: "#ffffff"`, `outline_color: "#050a19"`, `outline_width: 0.6` |
| <img src="images/text_sdf_glow.webp" width="64" alt="sdf glow"> | **SDF / Stroke glow** | `font: stroke`, `font_size: 13`, `glow_color: "#008cff"`, `glow_radius: 3.0`, `glow_alpha: 0.85` |
| <img src="images/text_multiline.webp" width="64" alt="multiline"> | **Explicit newlines** | `font_size: 8`, `line_spacing: 1.5`, `text: "MAX\n21.4°"` |
| <img src="images/text_wrap_ellipsis.webp" width="64" alt="wrap and ellipsis"> | **Wrap + ellipsis** | `font_size: 7.5`, `wrap: word`, `max_lines: 2`, `ellipsis: true`, `text: "ZURICH MAIN STATION"` |
| <img src="images/text_scroll.webp" width="64" alt="reset scroll"> | **Default scroll (`RESET`)** | `scroll_mode: LEFT_TO_RIGHT`, `scroll_style: RESET`, `text: "HELLO WORLD"` |
| <img src="images/text_marquee.webp" width="64" alt="marquee scroll"> | **Marquee loop** | `scroll_mode: LEFT_TO_RIGHT`, `scroll_style: MARQUEE`, `scroll_gap: 8` |
| <img src="images/text_bounce.webp" width="64" alt="bounce scroll"> | **Ping-pong bounce** | `scroll_mode: LEFT_TO_RIGHT`, `scroll_style: BOUNCE`, `scroll_pause: 325ms` |
| <img src="images/text_edge_fade.webp" width="64" alt="edge fade scroll"> | **Smooth edge fade** | `scroll_style: MARQUEE`, `scroll_gap: 8`, `scroll_edge_fade: 4.0` |

### Example

```yaml
type: text
font: font_roboto_sdf
font_size: 9
color:
  color_map: temp_scale
text:
  sensor: outside_temperature
  format: "%.1f°"
  fallback: "--.-"
wrap: word
max_lines: 2
ellipsis: true
```

```yaml
type: text
font: stroke
font_size: 9
color: "#69f0ae"
scroll_mode: LEFT_TO_RIGHT
scroll_style: MARQUEE
scroll_speed: 20
scroll_gap: 8
scroll_edge_fade: 3.0
text: "ZURICH MAIN STATION"
```

### Attributes

#### Source & Typography

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `font` | ID / `stroke` | **Required** | `font:` ID, `sdf_fonts:` ID, or built-in analytic `"stroke"` |
| `text` | [`TextBinding`](events_and_bindings.md#string-bindings-textbinding) | — | Static string or `{ text_sensor, fallback? }`, `{ sensor, format?, fallback? }`, or `lambda` |
| `sensor` | ID | — | Top-level shorthand for `text: { sensor: ... }` |
| `format` | string | `"%.1f"` | `printf` format string when `sensor` is set |
| `text_sensor` | ID | — | Top-level shorthand for `text: { text_sensor: ... }` |
| `fallback` | string | `""` | Fallback text shown while a bound `sensor` or `text_sensor` is unavailable |
| `lambda` | lambda | — | C++ lambda returning `std::string` (`TextElement& element`) |
| `font_size` | float (`1.0..128.0`) | `0.0` (native) | Target em height in pixels (`SdfFont` and `stroke`) |
| `weight` | float (`-2.0..4.0`) | `0.0` | Morphological SDF boldness (`> 0` thickens, `< 0` thins) |
| `letter_spacing` | float (`-8.0..16.0`) | `0.0` | Extra horizontal tracking between glyphs in pixels |
| `color` | [`ColorBinding`](colors.md#color-binding-colorbinding) | `#ffffff` | Solid color, `ColorScheme` gradient, or `{ color_map, source? }` |
| `color_direction` | [`GradientDirection`](colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis across text bounds |
| `background_color` | [`Color`](colors.md#color-formats) | transparent | Optional solid rectangle behind the text bounding box |
| `outline_color` | [`Color`](colors.md#color-formats) | `#000000` | SDF / `stroke` outline color |
| `outline_width` | float (`0.0..8.0`) | `0.0` | Outline thickness in pixels |
| `glow_color` | [`Color`](colors.md#color-formats) | `#000000` | Outer glow tint for SDF and `stroke` fonts |
| `glow_radius` | float (`0.0..16.0`) | `0.0` | Glow falloff radius in pixels |
| `glow_alpha` | float (`0.0..1.0`) | `0.0` | Peak glow alpha multiplier |
| `anchor` | [`Anchor`](positioning_and_transitions.md#positioning-anchor--align) | `{0.5, 0.5}` | Reference point inside parent bounds |
| `align` | [`Align`](positioning_and_transitions.md#positioning-anchor--align) | `CENTER` | Text box and per-line alignment relative to `anchor` |

#### Multi-Line Layout & Scrolling

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `wrap` | enum | `NONE` | `NONE` (splits explicit `\n`), `WORD` (whitespace wrap + char fallback), or `CHAR` |
| `line_spacing` | float | `0.0` | Extra vertical pixel spacing between wrapped lines |
| `max_lines` | int (`>= 1`) | unlimited | Maximum rendered lines before clamping |
| `ellipsis` | boolean | `false` | Appends `"..."` onto the last kept line when `max_lines` truncates text |
| `scroll_mode` | enum | `NONE` | `NONE`, `LEFT_TO_RIGHT`, `RIGHT_TO_LEFT`, `BOTTOM_TO_TOP`, `TOP_TO_BOTTOM` |
| `scroll_style` | enum | `RESET` | `RESET` (exit & restart), `MARQUEE` (seamless loop), or `BOUNCE` (endpoint ping-pong) |
| `scroll_speed` | float (`>= 0`) | `10.0` | Scroll velocity in pixels per second |
| `scroll_gap` | float (`>= 0`) | `8.0` | Pixel separation between repeated copies in `MARQUEE` mode |
| `scroll_pause` | time | `0ms` | Dwell time at each endpoint of a `BOUNCE` sweep before reversing |
| `scroll_edge_fade` | float (`>= 0`) | `0.0` | Linear-light alpha fade width in pixels along active scrolling edges |
| `scroll_overflow_only` | boolean | `false` | Scrolls only when text exceeds `bounds` along the scroll axis; otherwise draws statically |
| `scroll_overflow_pause` | time | `0ms` | Completion timer duration when fitting text draws statically via `scroll_overflow_only` |

---

## SDF Fonts (`sdf_fonts:`)

Declare pre-rasterized FreeType signed-distance-field glyph atlases under top-level `elements:` from local `.ttf`/`.otf` files, URLs, or Google Fonts (`"gfonts://Roboto"`). For zero glyph Flash overhead on secondary labels, use `font: stroke` directly without an `sdf_fonts:` block.

### Example

```yaml
elements:
  light: ...
  sdf_fonts:
    - id: font_roboto_sdf
      file: "gfonts://Roboto"
      atlas_size: 24
      glyphs: "0123456789°%+-. "
  element:
    type: text
    font: font_roboto_sdf
    font_size: 10
    text: "21.4°"
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Font ID referenced by `text` elements |
| `file` | FontFile | **Required** | Local `.ttf`/`.otf`, URL, or `"gfonts://<Family>"` |
| `atlas_size` | int (`8..64`) | `24` | Baked raster size in pixels per glyph (`24` gives crisp edges down to `6px`) |
| `spread` | int (`2..16`) | `4` | Distance field padding radius around glyphs |
| `glyphs` | list[str] / str | `[]` | Explicit character set replacing the default printable ASCII + `°` set when non-empty |
| `glyphsets` | list[str] | `[]` | ESPHome glyphsets (for example `GF_Latin_Core`) |

---

## Icon Element (`type: icon`)

Renders resolution-independent vector glyphs from `sdf_icons:` with solid fills, gradients, `color_maps:`, outlines, glow, and sub-pixel scaling. Always active unless gated by `when:`; does not emit `on_complete`.

### Gallery

| Preview | Style | YAML Options |
| :---: | :--- | :--- |
| <img src="images/icon_home.webp" width="64" alt="solid icon"> | **Solid MDI** | `icon: home_icon`, `size: 22`, `color: "#4fc3f7"` |
| <img src="images/icon_gradient.webp" width="64" alt="gradient icon"> | **Vertical gradient** | `size: 24`, `direction: vertical`, `color: { type: gradient, from: "#ffe066", to: "#c92a2a" }` |
| <img src="images/icon_outline.webp" width="64" alt="outlined icon"> | **Outlined** | `size: 22`, `color: "#ffffff"`, `outline_color: "#ff6f00"`, `outline_width: 1.25` |
| <img src="images/icon_glow.webp" width="64" alt="glow icon"> | **Outer glow** | `size: 20`, `color: "#c8f8ff"`, `glow_color: "#00b0ff"`, `glow_radius: 3.5`, `glow_alpha: 0.85` |
| <img src="images/icon_small.webp" width="64" alt="scaled icon"> | **Downscaled (`size: 14`)** | `icon: home_icon`, `size: 14`, `color: "#69f0ae"` |
| <img src="images/icon_star.webp" width="64" alt="vector svg"> | **Local `.svg` via EDT** | `sdf_icons` `source: assets/icons/star.svg` |

### Example

```yaml
elements:
  light: ...
  sdf_icons:
    - id: home_icon
      source: mdi:home
  element:
    type: icon
    icon: home_icon
    size: 20
    color: "#4fc3f7"
    glow_color: "#0288d1"
    glow_radius: 2.0
    glow_alpha: 0.45
```

### Attributes

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `icon` | ID | **Required** | ID from [`sdf_icons:`](#sdf-icons-sdf_icons) |
| `color` | [`ColorBinding`](colors.md#color-binding-colorbinding) | `#ffffff` | Solid color, `ColorScheme` gradient, or `{ color_map, source? }` |
| `direction` | [`GradientDirection`](colors.md#gradient-directions-gradientdirection) | `VERTICAL` | Gradient sweep axis across icon bounds |
| `size` | float (`>= 0`) | `0.0` (fit) | Rendered icon square size in pixels (`0` fits `min(bounds.w, bounds.h)`) |
| `anchor` | [`Anchor`](positioning_and_transitions.md#positioning-anchor--align) | `{0.5, 0.5}` | Reference point inside bounds |
| `align` | [`Align`](positioning_and_transitions.md#positioning-anchor--align) | `CENTER` | Icon alignment relative to `anchor` |
| `weight` | float (`-2.0..4.0`) | `0.0` | Morphological SDF edge bias |
| `outline_color` | [`Color`](colors.md#color-formats) | `#000000` | Outline color |
| `outline_width` | float (`0.0..8.0`) | `0.0` | Outline thickness in pixels |
| `glow_color` | [`Color`](colors.md#color-formats) | `#000000` | Outer glow color |
| `glow_radius` | float (`0.0..16.0`) | `0.0` | Glow falloff radius in pixels |
| `glow_alpha` | float (`0.0..1.0`) | `0.0` | Glow peak alpha multiplier |

---

## SDF Icons (`sdf_icons:`)

Declare Pictogrammers Material Design Icons (`mdi:<name>`) or local `.svg` paths under top-level `elements:` `sdf_icons:` to bake anti-aliased SDF atlases into Flash at compile time.

| Attribute | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Icon ID referenced by [`type: icon`](#icon-element-type-icon) |
| `source` | string | **Required** | Pictogrammers `mdi:<name>` (e.g., `mdi:home`) or local `.svg` file path |
| `atlas_size` | int (`16..64`) | `32` | Baked SDF atlas size in pixels |
| `spread` | int (`1..16`) | `4` | Distance field spread radius |
