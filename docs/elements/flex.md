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

#### Direction, Gap & Axis Distribution (`justify_content`)

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/flex_prop_dir_row.webp" width="64" alt="direction row"> | `direction: ROW` (`type: horizontal`) | Packs children side-by-side left-to-right. |
| <img src="../images/flex_prop_dir_col.webp" width="64" alt="direction column"> | `direction: COLUMN` (`type: vertical`) | Stacks children top-to-bottom. |
| <img src="../images/flex_prop_gap_0.webp" width="64" alt="gap 0"> | `gap: 0` | Leaves zero spacing between adjacent children (default). |
| <img src="../images/flex_prop_gap_2.webp" width="64" alt="gap 2"> | `gap: 2` | Inserts a 2-pixel gap between adjacent active children. |
| <img src="../images/flex_prop_gap_5.webp" width="64" alt="gap 5"> | `gap: 5` | Widens inter-child spacing to 5 pixels. |
| <img src="../images/flex_prop_justify_start.webp" width="64" alt="justify start"> | `justify_content: START` | Packs non-growing children against the start edge (default). |
| <img src="../images/flex_prop_justify_center.webp" width="64" alt="justify center"> | `justify_content: CENTER` | Centers children together along the main axis. |
| <img src="../images/flex_prop_justify_end.webp" width="64" alt="justify end"> | `justify_content: END` | Packs children against the end edge. |
| <img src="../images/flex_prop_justify_between.webp" width="64" alt="space between"> | `justify_content: SPACE_BETWEEN` | Puts outer children flush to edges and distributes remaining space evenly inside. |
| <img src="../images/flex_prop_justify_around.webp" width="64" alt="space around"> | `justify_content: SPACE_AROUND` | Equal space around each child (`1:2:2:1` gaps). |
| <img src="../images/flex_prop_justify_evenly.webp" width="64" alt="space evenly"> | `justify_content: SPACE_EVENLY` | Identical spacing before, between, and after every child (`1:1:1:1`). |

#### Flex Sizing & Inactive Collapse (`flex*`, `collapse_inactive`)

| &emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp; | Setting | Effect |
| :---: | :--- | :--- |
| <img src="../images/flex_prop_collapse_true.webp" width="64" alt="collapse true"> | `collapse_inactive: true` | Inactive middle child yields its space so active neighbors expand (default). |
| <img src="../images/flex_prop_collapse_false.webp" width="64" alt="collapse false"> | `collapse_inactive: false` | Preserves the inactive middle child's blank slot geometry. |
| <img src="../images/flex_prop_grow_equal.webp" width="64" alt="equal flex"> | Equal `flex: 1` (`1:1:1`) | Splits remaining space equally across all three children. |
| <img src="../images/flex_prop_grow_weighted.webp" width="64" alt="weighted flex"> | Weighted `flex: 1`, `2`, `1` | Allocates `25%` / `50%` / `25%` width proportions. |
| <img src="../images/flex_prop_basis_fixed.webp" width="64" alt="fixed basis"> | Fixed `flex_basis: 8` + `flex: 1` | Pins the first child to 8px while the remaining child fills the rest. |
| <img src="../images/flex_prop_shrink_equal.webp" width="64" alt="equal shrink"> | Equal `flex_shrink: 1` (3×16px) | Shrinks overflowing children proportionally to fit 32px bounds. |
| <img src="../images/flex_prop_shrink_zero.webp" width="64" alt="zero shrink"> | First `flex_shrink: 0` | Locks the first child at 16px while shrinking remaining children. |

---

## Examples

### Fixed Header + Live Clock Body

<img src="../images/flex_ex_header_clock.webp" width="64" alt="header clock example">

```yaml
# Top fixed-height header banner (flex_basis: 10) paired with a live clock filling remaining vertical space (flex: 1).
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

<img src="../images/flex_ex_sensor_row.webp" width="64" alt="sensor row example">

```yaml
# Nested vertical + horizontal split pairing an icon and numeric readout row above a slim power bar.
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
