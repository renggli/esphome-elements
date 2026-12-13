[← Docs](../README.md) · **Layout** · Inherits: [`ContainerElement`](container.md)

# Flex, Horizontal & Vertical (`type: flex`, `horizontal`, `vertical`)

Distributes bounds along a primary axis across active children with optional gaps, weights (`flex` / `flex_grow`), fixed slots (`flex_basis`), overflow shrinking (`flex_shrink`), and leftover-space justification. `horizontal` is shorthand for `flex` with fixed `direction: ROW`; `vertical` is shorthand for `flex` with fixed `direction: COLUMN`.

Reports active according to [`active_mode`](container.md) (`ALL` by default).

<!-- BEGIN:GENERATED_INHERITANCE -->
- **Inherits from:** [`Element`](element.md) → [`ContainerElement`](container.md)
- **YAML `type:`:** `flex`, `horizontal`, `vertical`
<!-- END:GENERATED_INHERITANCE -->

## Properties

<!-- BEGIN:GENERATED_PROPS -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `direction` | `ROW` \| `COLUMN` | `ROW` | Main layout axis (`flex` only; fixed to `ROW` on `horizontal` and `COLUMN` on `vertical`). |
| `gap` | int (`>= 0`) | `0` | Pixel spacing inserted between adjacent active children. |
| `justify_content` | `START` \| `CENTER` \| `END` \| `SPACE_BETWEEN` \| `SPACE_AROUND` \| `SPACE_EVENLY` | `START` | Distribution of leftover main-axis space when total child size is smaller than the container. |
| `collapse_inactive` | boolean | `true` | Omit inactive children from layout (`false` preserves their allocated slot as blank space). |
<!-- END:GENERATED_PROPS -->

### Per-Child Sizing Fields

Attach these optional sizing fields directly onto any child entry inside `elements:`:

<!-- BEGIN:GENERATED_SUBPROPS:flex_item -->
| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `flex` | float (`>= 0`) | `1.0` (if no `flex_basis`) | Shorthand setting `flex_grow` with `flex_basis: 0` (mutually exclusive with `flex_grow`). |
| `flex_grow` | float (`>= 0`) | `1.0` (or `0.0` with `flex_basis`) | Proportional share of positive leftover space. |
| `flex_shrink` | float (`>= 0`) | `1.0` | Proportional shrink factor when children overflow the main axis. |
| `flex_basis` | int (`>= 0`) | `0` | Initial fixed main-axis size in pixels before grow/shrink distribution. |
<!-- END:GENERATED_SUBPROPS:flex_item -->

### Property Visuals

Every visual below uses **uniform colored blocks** to isolate the exact effect of each layout property:

#### `direction` (`ROW` / `horizontal` vs. `COLUMN` / `vertical`)
| `direction: ROW` (`type: horizontal`) | `direction: COLUMN` (`type: vertical`) |
| :---: | :---: |
| <img src="../images/flex_prop_dir_row.webp" width="64" alt="direction row"> | <img src="../images/flex_prop_dir_col.webp" width="64" alt="direction column"> |

#### `gap`
| `gap: 0` (default) | `gap: 2` | `gap: 5` |
| :---: | :---: | :---: |
| <img src="../images/flex_prop_gap_0.webp" width="64" alt="gap 0"> | <img src="../images/flex_prop_gap_2.webp" width="64" alt="gap 2"> | <img src="../images/flex_prop_gap_5.webp" width="64" alt="gap 5"> |

#### `justify_content` (three `flex_basis: 6` children inside `32px`)
| `START` (default) | `CENTER` | `END` | `SPACE_BETWEEN` | `SPACE_AROUND` | `SPACE_EVENLY` |
| :---: | :---: | :---: | :---: | :---: | :---: |
| <img src="../images/flex_prop_justify_start.webp" width="64" alt="justify start"> | <img src="../images/flex_prop_justify_center.webp" width="64" alt="justify center"> | <img src="../images/flex_prop_justify_end.webp" width="64" alt="justify end"> | <img src="../images/flex_prop_justify_between.webp" width="64" alt="space between"> | <img src="../images/flex_prop_justify_around.webp" width="64" alt="space around"> | <img src="../images/flex_prop_justify_evenly.webp" width="64" alt="space evenly"> |

#### `collapse_inactive` (middle green child inactive)
| `collapse_inactive: true` (default) | `collapse_inactive: false` |
| :---: | :---: |
| <img src="../images/flex_prop_collapse_true.webp" width="64" alt="collapse true"> | <img src="../images/flex_prop_collapse_false.webp" width="64" alt="collapse false"> |

#### Per-Child `flex`, `flex_grow`, `flex_basis` & `flex_shrink`
| Equal `flex: 1` (`1:1:1`) | Weighted `flex: 1`, `2`, `1` | Fixed `flex_basis: 8` + `flex: 1` | Equal `flex_shrink: 1` (3×16px) | First `flex_shrink: 0` (keeps 16px) |
| :---: | :---: | :---: | :---: | :---: |
| <img src="../images/flex_prop_grow_equal.webp" width="64" alt="equal flex"> | <img src="../images/flex_prop_grow_weighted.webp" width="64" alt="weighted flex"> | <img src="../images/flex_prop_basis_fixed.webp" width="64" alt="fixed basis"> | <img src="../images/flex_prop_shrink_equal.webp" width="64" alt="equal shrink"> | <img src="../images/flex_prop_shrink_zero.webp" width="64" alt="zero shrink"> |

---

## Examples

| Fixed Header + Clock Body (`vertical`) | Icon + Value + Progress Bar (`horizontal` + `vertical`) |
| :---: | :---: |
| <img src="../images/flex_ex_header_clock.webp" width="64" alt="header clock example"> | <img src="../images/flex_ex_sensor_row.webp" width="64" alt="sensor row example"> |

### Fixed Header + Live Clock Body

```yaml
type: vertical
gap: 1
elements:
  - type: overlay
    flex_basis: 10
    elements:
      - type: rectangle
        fill: "#1565c0"
      - type: text
        font: font_roboto_sdf
        font_size: 9
        color: "#ffffff"
        text: "TIME"
  - type: overlay
    flex: 1
    elements:
      - type: rectangle
        fill: "#051633"
      - type: text
        font: font_roboto_sdf
        font_size: 12
        color: "#00e5ff"
        text:
          time: current_time
          format: "%H:%M"
```

### Compact Power Meter Dashboard

```yaml
type: padding
vertical: 4
horizontal: 2
element:
  type: vertical
  gap: 2
  elements:
    - type: horizontal
      flex: 1
      gap: 1
      elements:
        - type: icon
          flex_basis: 11
          icon: bolt_icon
          size: 10
          color: "#ffd54f"
        - type: text
          flex: 1
          font: font_roboto_sdf
          font_size: 8.5
          color: "#ffffff"
          text:
            sensor: solar_power_kw
            format: "%.1fk"
    - type: bar
      flex_basis: 6
      sensor: solar_power_kw
      min: 0
      max: 10
      border_radius: 2
      background: "#142638"
      fill:
        type: gradient
        from: "#3e1000"
        to: "#ff8f00"
```
