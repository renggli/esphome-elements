[← Docs](../README.md) · **Content** · Inherits: [`Element`](element.md)

# Text (`type: text`)

Draws single-line, wrapped multi-line, or scrolling text using [`sdf_fonts:`](../typography_and_icons.md#sdf-fonts-sdf_fonts), the built-in zero-atlas `font: stroke`, or standard ESPHome bitmap `font:` assets.

Automatically reports inactive (`is_active() == false`) when the resolved text is empty (`""`) unless `fallback:` is set. When `scroll_mode` is active (other than `NONE`), completing one scroll pass/cycle emits `on_complete` (and when `scroll_overflow_only: true` keeps fitting text static, `scroll_overflow_pause` fires `on_complete` after that dwell time).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md)
- **YAML `type:`:** `text`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `font` | ID / `stroke` | **Required** | [`sdf_fonts:`](../typography_and_icons.md#sdf-fonts-sdf_fonts) ID, ESPHome `font:` ID, or built-in zero-atlas `stroke`. |
| `text` | [`TextBinding`](../bindings.md#string-bindings-textbinding) | — | Static text, sensor/number/time format, text entity, or lambda (`TextElement& element`). |
| `font_size` | float (`>= 1.0`) | native / `12.0` (`stroke`) | Target em height in pixels (`SdfFont` and `stroke` only). |
| `weight` | float (`-4.0..4.0`) | `0.0` | Morphological SDF boldness (`> 0` thickens, `< 0` thins; `SdfFont` and `stroke`). |
| `letter_spacing` | float (`-8.0..16.0`) | `0.0` | Extra horizontal tracking between glyphs in pixels. |
| `color` | [`ColorBinding`](../colors.md#color-binding-colorbinding) | `#ffffff` | Solid color, `ColorScheme` gradient, or `{ color_map, source? }`. |
| `color_direction` | [`GradientDirection`](../colors.md#gradient-directions-gradientdirection) | `HORIZONTAL` | Gradient sweep axis across the rendered text bounds. |
| `background_color` | [`Color`](../colors.md#color-formats) | transparent | Optional solid backdrop rectangle drawn behind the text bounding box. |
| `outline_color` | [`Color`](../colors.md#color-formats) | `#000000` | Outline stroke color (`SdfFont` and `stroke` only). |
| `outline_width` | float (`0.0..8.0`) | `0.0` | Outline thickness in pixels (`SdfFont` and `stroke` only). |
| `glow_color` | [`Color`](../colors.md#color-formats) | `#000000` | Outer glow color (`SdfFont` and `stroke` only). |
| `glow_radius` | float (`0.0..16.0`) | `0.0` | Outer glow falloff radius in pixels. |
| `glow_alpha` | float (`0.0..1.0`) | `0.0` | Peak outer glow opacity multiplier. |
| `anchor` | [`Anchor`](../layout.md#anchor--align) | `{ fraction: { x: 0.5, y: 0.5 }, offset: { x: 0, y: 0 } }` | Reference point inside parent bounds. |
| `align` | [`Align`](../layout.md#anchor--align) | `CENTER` | Text box and per-line alignment relative to `anchor` (supports `BASELINE_*`). |
| `wrap` | `NONE` \| `WORD` \| `CHAR` | `NONE` | Line breaking mode (`NONE` honors explicit `\n`; `WORD` wraps at whitespace with character fallback; `CHAR` wraps per glyph). |
| `line_spacing` | float | `0.0` | Extra vertical pixel spacing added between wrapped lines. |
| `max_lines` | int (`>= 1`) | unlimited | Maximum number of rendered lines before clamping. |
| `ellipsis` | boolean | `false` | Appends `"..."` onto the final kept line when `max_lines` truncates text. |
| `scroll_mode` | `NONE` \| `LEFT_TO_RIGHT` \| `RIGHT_TO_LEFT` \| `BOTTOM_TO_TOP` \| `TOP_TO_BOTTOM` | `NONE` | Scroll axis and travel direction. |
| `scroll_style` | `RESET` \| `MARQUEE` \| `BOUNCE` | `RESET` | Looping pattern when `scroll_mode` is active (`RESET` exits & restarts; `MARQUEE` loops continuously; `BOUNCE` ping-pongs). |
| `scroll_speed` | float (`>= 0`) | `10.0` | Scroll velocity in pixels per second. |
| `scroll_gap` | float (`>= 0`) | `8.0` | Pixel separation between repeated copies in `MARQUEE` mode. |
| `scroll_pause` | time | `0ms` | Dwell duration at each endpoint in `BOUNCE` mode before reversing. |
| `scroll_edge_fade` | float (`>= 0`) | `0.0` | Linear-light alpha fade width in pixels along active scrolling viewport edges. |
| `scroll_overflow_only` | boolean | `false` | Scroll only when rendered text exceeds `bounds` along the scroll axis; fitting text draws statically. |
| `scroll_overflow_pause` | time | `0ms` | Dwell duration before firing `on_complete` when fitting text draws statically via `scroll_overflow_only`. |
<!-- END:GENERATED_PROPS -->

### Property Visuals

#### Font, Weight, Spacing & Styling

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/text_prop_font_stroke.webp" width="64" alt="stroke font"> | `font: stroke` | Built-in vector stroke font (no Flash font asset required). |
| <img src="../images/text_prop_font_sdf.webp" width="64" alt="sdf font"> | `font: <sdf_fonts id>` | Smooth resolution-independent SDF typography. |
| <img src="../images/text_prop_size_sm.webp" width="64" alt="font size 7"> | `font_size: 7` | Small compact text for labels and secondary readouts. |
| <img src="../images/text_prop_size_md.webp" width="64" alt="font size 11"> | `font_size: 11` | Medium primary text size. |
| <img src="../images/text_prop_size_lg.webp" width="64" alt="font size 16"> | `font_size: 16` | Large hero readout text. |
| <img src="../images/text_prop_weight_thin.webp" width="64" alt="weight thin"> | `weight: -0.8` | Lighter strokes via negative SDF edge bias. |
| <img src="../images/text_prop_weight_normal.webp" width="64" alt="weight normal"> | `weight: 0.0` | Default glyph stem thickness. |
| <img src="../images/text_prop_weight_bold.webp" width="64" alt="weight bold"> | `weight: 1.2` | Bolder strokes via positive SDF edge bias. |
| <img src="../images/text_prop_spacing_tight.webp" width="64" alt="letter spacing -1"> | `letter_spacing: -1.0` | Tightens inter-character tracking. |
| <img src="../images/text_prop_spacing_normal.webp" width="64" alt="letter spacing 0"> | `letter_spacing: 0.0` | Natural font glyph advance spacing (default). |
| <img src="../images/text_prop_spacing_wide.webp" width="64" alt="letter spacing 2"> | `letter_spacing: 2.0` | Expands spacing between characters. |
| <img src="../images/text_prop_color_solid.webp" width="64" alt="solid color"> | Solid `color` | Uniform text color fill. |
| <img src="../images/text_prop_color_gradient.webp" width="64" alt="gradient color"> | Gradient `color` | Sweeps a `ColorScheme` along `color_direction`. |
| <img src="../images/text_prop_bg.webp" width="64" alt="background color"> | `background_color` | Draws a tight solid backdrop behind text pixels. |
| <img src="../images/text_prop_outline.webp" width="64" alt="outline"> | `outline_color` + `outline_width` | Adds an anti-aliased halo border around SDF glyphs. |
| <img src="../images/text_prop_glow.webp" width="64" alt="glow"> | `glow_color` / `radius` / `alpha` | Renders a soft diffuse glow behind glyphs. |
| <img src="../images/text_prop_align.webp" width="64" alt="anchor align"> | `anchor` + `align` | Anchors text alignment box inside parent bounds. |

#### Multi-Line Wrapping & Scrolling

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/text_prop_wrap_none.webp" width="64" alt="wrap none"> | `wrap: NONE` (`\n`) | Breaks lines strictly on explicit `\n` newlines (default). |
| <img src="../images/text_prop_wrap_word.webp" width="64" alt="wrap word"> | `wrap: WORD` | Wraps text cleanly on word boundaries to fit bounds width. |
| <img src="../images/text_prop_wrap_char.webp" width="64" alt="wrap char"> | `wrap: CHAR` | Wraps any overflowing character cleanly (ideal for codes/URLs). |
| <img src="../images/text_prop_line_spacing.webp" width="64" alt="line spacing"> | `line_spacing: 4` | Adds extra vertical spacing between wrapped/multiline lines. |
| <img src="../images/text_prop_ellipsis.webp" width="64" alt="ellipsis"> | `max_lines: 2`, `ellipsis: true` | Caps rendered line count and appends `...` when truncated. |
| <img src="../images/text_prop_scroll_ltr.webp" width="64" alt="scroll ltr"> | `scroll_mode: LEFT_TO_RIGHT` | Scrolls text horizontally across bounds (classic left-reading ticker). |
| <img src="../images/text_prop_scroll_rtl.webp" width="64" alt="scroll rtl"> | `scroll_mode: RIGHT_TO_LEFT` | Scrolls text in the opposite horizontal direction. |
| <img src="../images/text_prop_scroll_btt.webp" width="64" alt="scroll btt"> | `scroll_mode: BOTTOM_TO_TOP` | Credits-style upward vertical scrolling across bounds height. |
| <img src="../images/text_prop_scroll_ttb.webp" width="64" alt="scroll ttb"> | `scroll_mode: TOP_TO_BOTTOM` | Downward vertical scrolling across bounds height. |
| <img src="../images/text_prop_style_reset.webp" width="64" alt="style reset"> | `scroll_style: RESET` | Scrolls across once, dwells briefly, then resets back to start. |
| <img src="../images/text_prop_style_marquee.webp" width="64" alt="style marquee"> | `scroll_style: MARQUEE` | Seamless continuous ticker separated by `scroll_gap`. |
| <img src="../images/text_prop_style_bounce.webp" width="64" alt="style bounce"> | `scroll_style: BOUNCE` | Ping-pongs back and forth between overflowing ends. |
| <img src="../images/text_prop_edge_fade.webp" width="64" alt="edge fade"> | `scroll_edge_fade: 5.0` | Smoothly feathers alpha across entry and exit edges while scrolling. |

---

## Examples

### Color-Mapped Live Sensor Readout

<img src="../images/text_ex_temp.webp" width="64" alt="temperature text example">

```yaml
# Live sensor temperature formatted to one decimal place with colors sampled from temp_scale.
type: text
font: font_roboto_sdf
font_size: 10.5
color:
  color_map: temp_scale
text:
  sensor: outside_temperature
  format: "%.1f°"
  fallback: "--.-"
```

### Smooth Edge-Faded Marquee Station Ticker

<img src="../images/text_ex_ticker.webp" width="64" alt="marquee ticker example">

```yaml
# Seamless horizontal marquee over a dark navy backdrop with 3px feathered left/right entry edges.
type: overlay
elements:
  - type: rectangle
    fill: "#051633"
  - type: text
    font: font_roboto_sdf
    font_size: 9
    color: "#69f0ae"
    scroll_mode: LEFT_TO_RIGHT
    scroll_style: MARQUEE
    scroll_speed: 20
    scroll_gap: 8
    scroll_edge_fade: 3.0
    text: "ZURICH HB"
```
