[← Docs](README.md) · **Concepts:** [Setup](setup.md) · [Layout](layout.md) · [Events](events.md) · [Bindings](bindings.md) · [Colors](colors.md) · [Transitions](transitions.md) · **Fonts & Icons** · [Canvas](canvas.md) · [Architecture](architecture.md)

# Fonts & Vector Icons

How to declare build-time signed-distance-field fonts (`sdf_fonts:`), use the built-in zero-atlas `font: stroke` or ESPHome bitmap `font:` assets, and declare scalable vector icons (`sdf_icons:`).

---

## Font Options for [`text`](elements/text.md)

| Option | Flash Cost | Scalable (`font_size`) | Weight / Outline / Glow | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `font: stroke` | **0 bytes** | Yes | Yes | Built-in analytic polyline vector font covering printable ASCII + `°` |
| `sdf_fonts:` ID | Compact 8-bit SDF atlas | Yes | Yes | Crisp TrueType/OpenType typography (`gfonts://...`, URL, or local `.ttf`/`.otf`) |
| ESPHome `font:` ID | Per-size bitmap | Native size only | No | `1/2/4/8` bpp ESPHome `font:` rendered with linear-light 2D sub-pixel blending |

---

## SDF Fonts (`sdf_fonts:`)

Declare pre-rasterized FreeType signed-distance-field glyph atlases under top-level [`elements:`](setup.md#top-level-elements-options).

<!-- BEGIN:GENERATED_SUBPROPS:sdf_font -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Font ID referenced by [`type: text`](elements/text.md). |
| `file` | FontFile | **Required** | Local `.ttf`/`.otf` path, URL, or `"gfonts://<Family>"`. |
| `atlas_size` | int (`8..64`) | `24` | Baked raster size in pixels per glyph (`24` gives crisp edges down to `6px`). |
| `spread` | int (`2..16`) | `4` | Signed distance field padding radius around glyphs. |
| `glyphs` | list[str] / str | `[]` | Explicit characters to include (**replaces** default ASCII + `°` set when non-empty). |
| `glyphsets` | list[str] | `[]` | ESPHome glyphset names (for example `GF_Latin_Core`). |
<!-- END:GENERATED_SUBPROPS:sdf_font -->

> [!NOTE]
> When both `glyphs` and `glyphsets` are omitted, `sdf_fonts:` includes printable ASCII (`0x20..0x7E`) plus the degree symbol (`°`). Specifying `glyphs:` **replaces** that default set so you can trim Flash size down to only the characters your screen uses.

```yaml
elements:
  light:
    id: led_light
    width: 32
    height: 32
  sdf_fonts:
    - id: font_roboto_sdf
      file: "gfonts://Roboto"
      glyphs: "0123456789°%+-. "
  element:
    type: text
    font: font_roboto_sdf
    font_size: 10
    text: "21.4°"
```

---

## SDF Icons (`sdf_icons:`)

Declare Pictogrammers Material Design Icons (`mdi:<name>`) or local `.svg` paths under top-level [`elements:`](setup.md#top-level-elements-options) `sdf_icons:` to bake resolution-independent SDF bitmaps into Flash at compile time for [`icon`](elements/icon.md).

<!-- BEGIN:GENERATED_SUBPROPS:sdf_icon -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | ID | **Required** | Icon ID referenced by [`type: icon`](elements/icon.md). |
| `source` | string | **Required** | Pictogrammers `mdi:<name>` or local `.svg` file path. |
| `atlas_size` | int (`16..64`) | `32` | Baked SDF bitmap size in pixels. |
| `spread` | int (`1..16`) | `4` | Distance field spread radius in pixels. |
<!-- END:GENERATED_SUBPROPS:sdf_icon -->

```yaml
elements:
  light:
    id: led_light
    width: 32
    height: 32
  sdf_icons:
    - id: home_icon
      source: mdi:home
    - id: star_icon
      source: icons/star.svg
  element:
    type: icon
    icon: home_icon
    size: 20
    color: "#4fc3f7"
```
