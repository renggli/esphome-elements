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

#### `font` (`stroke` vs. `SdfFont`)
| `font: stroke` | `font: <sdf_fonts id>` |
| :---: | :---: |
| <img src="../images/text_prop_font_stroke.webp" width="64" alt="stroke font"> | <img src="../images/text_prop_font_sdf.webp" width="64" alt="sdf font"> |

#### `font_size`
| `font_size: 7` | `font_size: 11` | `font_size: 16` |
| :---: | :---: | :---: |
| <img src="../images/text_prop_size_sm.webp" width="64" alt="font size 7"> | <img src="../images/text_prop_size_md.webp" width="64" alt="font size 11"> | <img src="../images/text_prop_size_lg.webp" width="64" alt="font size 16"> |

#### `weight`
| `weight: -0.8` | `weight: 0.0` (default) | `weight: 1.2` |
| :---: | :---: | :---: |
| <img src="../images/text_prop_weight_thin.webp" width="64" alt="weight thin"> | <img src="../images/text_prop_weight_normal.webp" width="64" alt="weight normal"> | <img src="../images/text_prop_weight_bold.webp" width="64" alt="weight bold"> |

#### `letter_spacing`
| `letter_spacing: -1.0` | `letter_spacing: 0.0` (default) | `letter_spacing: 2.0` |
| :---: | :---: | :---: |
| <img src="../images/text_prop_spacing_tight.webp" width="64" alt="letter spacing -1"> | <img src="../images/text_prop_spacing_normal.webp" width="64" alt="letter spacing 0"> | <img src="../images/text_prop_spacing_wide.webp" width="64" alt="letter spacing 2"> |

#### `color`, `background_color`, `outline_*`, `glow_*` & `anchor`/`align`
| Solid `color` | Gradient `color` | `background_color` | `outline_color` / `width` | `glow_color` / `radius` / `alpha` | `anchor` & `align` |
| :---: | :---: | :---: | :---: | :---: | :---: |
| <img src="../images/text_prop_color_solid.webp" width="64" alt="solid color"> | <img src="../images/text_prop_color_gradient.webp" width="64" alt="gradient color"> | <img src="../images/text_prop_bg.webp" width="64" alt="background color"> | <img src="../images/text_prop_outline.webp" width="64" alt="outline"> | <img src="../images/text_prop_glow.webp" width="64" alt="glow"> | <img src="../images/text_prop_align.webp" width="64" alt="anchor align"> |

#### Multi-Line (`wrap`, `line_spacing`, `max_lines`, `ellipsis`)
| `wrap: NONE` (`\n`) | `wrap: WORD` | `wrap: CHAR` | `line_spacing: 4` | `max_lines: 2`, `ellipsis: true` |
| :---: | :---: | :---: | :---: | :---: |
| <img src="../images/text_prop_wrap_none.webp" width="64" alt="wrap none"> | <img src="../images/text_prop_wrap_word.webp" width="64" alt="wrap word"> | <img src="../images/text_prop_wrap_char.webp" width="64" alt="wrap char"> | <img src="../images/text_prop_line_spacing.webp" width="64" alt="line spacing"> | <img src="../images/text_prop_ellipsis.webp" width="64" alt="ellipsis"> |

#### Scrolling (`scroll_mode`, `scroll_style`, `scroll_edge_fade`)
| `LEFT_TO_RIGHT` | `RIGHT_TO_LEFT` | `BOTTOM_TO_TOP` | `TOP_TO_BOTTOM` |
| :---: | :---: | :---: | :---: |
| <img src="../images/text_prop_scroll_ltr.webp" width="64" alt="scroll ltr"> | <img src="../images/text_prop_scroll_rtl.webp" width="64" alt="scroll rtl"> | <img src="../images/text_prop_scroll_btt.webp" width="64" alt="scroll btt"> | <img src="../images/text_prop_scroll_ttb.webp" width="64" alt="scroll ttb"> |

| `scroll_style: RESET` | `scroll_style: MARQUEE` | `scroll_style: BOUNCE` | `scroll_edge_fade: 5.0` |
| :---: | :---: | :---: | :---: |
| <img src="../images/text_prop_style_reset.webp" width="64" alt="style reset"> | <img src="../images/text_prop_style_marquee.webp" width="64" alt="style marquee"> | <img src="../images/text_prop_style_bounce.webp" width="64" alt="style bounce"> | <img src="../images/text_prop_edge_fade.webp" width="64" alt="edge fade"> |

---

## Examples

### Color-Mapped Live Sensor Readout

<img src="../images/text_ex_temp.webp" width="64" alt="temperature text example">

```yaml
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
