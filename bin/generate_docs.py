#!/usr/bin/env python3
"""Synchronize generated documentation blocks from live ESPHome Elements schemas.

Usage:
  ./bin/generate_docs.py          # Update generated sections in place
  ./bin/generate_docs.py --check  # Exit non-zero if any generated block is stale
"""

from __future__ import annotations

import argparse
import difflib
import os
import re
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any


def _ensure_esphome_python() -> None:
    """Re-exec under the ESPHome Python interpreter if esphome is absent."""
    try:
        import esphome  # noqa: F401
        import voluptuous  # noqa: F401
        return
    except ImportError:
        pass

    esphome_bin = shutil.which("esphome")
    if esphome_bin:
        with open(esphome_bin, encoding="utf-8") as f:
            first_line = f.readline().strip()
        if first_line.startswith("#!"):
            parts = first_line[2:].strip().split()
            if parts:
                resolved = shutil.which(parts[0]) or parts[0]
                if len(parts) > 1 and os.path.basename(resolved) == "env":
                    arg = next((p for p in parts[1:] if not p.startswith("-")), None)
                    arg_resolved = shutil.which(arg) or arg if arg else None
                    if arg_resolved and os.path.abspath(arg_resolved) != os.path.abspath(
                        sys.executable
                    ):
                        os.execvp(parts[0], [*parts, *sys.argv])
                elif os.path.abspath(resolved) != os.path.abspath(sys.executable):
                    os.execvp(resolved, [resolved, *parts[1:], *sys.argv])

    print(
        "Error: Requires Python with 'esphome' installed.",
        file=sys.stderr,
    )
    sys.exit(1)


_ensure_esphome_python()

import voluptuous as vol  # noqa: E402
from esphome import config_validation as cv  # noqa: E402
from esphome.core import TimePeriod  # noqa: E402

PROJECT_ROOT = Path(__file__).resolve().parent.parent
BIN_DIR = Path(__file__).resolve().parent
DOCS_DIR = PROJECT_ROOT / "docs"

for p in (str(PROJECT_ROOT / "components"), str(BIN_DIR)):
    if p not in sys.path:
        sys.path.insert(0, p)

import doc_metadata as meta  # noqa: E402
import elements  # noqa: E402, F401
from elements import (  # noqa: E402
    animation_3d,
    animation_data,
    animation_element,
    binding,
    clock_element,
    component,
    container_element,
    delegate_element,
    element,
    element_registry,
    font as elements_font,
    icon_element,
    select_element,
    smoothing,
)


@dataclass
class IntrospectedField:
    name: str
    required: bool
    has_default: bool
    default_val: Any


def _extract_schema_dict(schema_obj: Any) -> dict[Any, Any]:
    """Recursively unwrap cv.All / vol.Schema wrappers to extract schema fields."""
    merged: dict[Any, Any] = {}
    if isinstance(schema_obj, vol.Schema):
        if isinstance(schema_obj.schema, dict):
            merged.update(schema_obj.schema)
        else:
            merged.update(_extract_schema_dict(schema_obj.schema))
    elif isinstance(schema_obj, dict):
        merged.update(schema_obj)
    elif hasattr(schema_obj, "validators"):
        for v in schema_obj.validators:
            merged.update(_extract_schema_dict(v))
    elif isinstance(schema_obj, (list, tuple)):
        for v in schema_obj:
            merged.update(_extract_schema_dict(v))
    return merged


def introspect_schema(schema_obj: Any) -> dict[str, IntrospectedField]:
    """Return ordered {key_name: IntrospectedField} from a Voluptuous/ESPHome schema."""
    raw = _extract_schema_dict(schema_obj)
    fields: dict[str, IntrospectedField] = {}
    for key_obj in raw:
        if isinstance(key_obj, vol.Marker):
            name = str(key_obj.schema)
            # Skip auto-generated internal IDs (e.g. CONF_TRIGGER_ID / RAW_DATA_ID)
            if isinstance(key_obj, cv.GenerateID) and name != "id":
                continue
            required = isinstance(key_obj, vol.Required)
            has_default = key_obj.default is not vol.UNDEFINED
            default_val = key_obj.default() if (has_default and callable(key_obj.default)) else key_obj.default
            fields[name] = IntrospectedField(
                name=name,
                required=required,
                has_default=has_default,
                default_val=default_val,
            )
        elif isinstance(key_obj, str):
            fields[key_obj] = IntrospectedField(
                name=key_obj,
                required=True,
                has_default=False,
                default_val=None,
            )
    return fields


def _format_default(val: Any) -> str:
    if isinstance(val, bool):
        return "`true`" if val else "`false`"
    if isinstance(val, TimePeriod):
        ms = int(val.total_milliseconds)
        if ms >= 1000 and ms % 1000 == 0:
            s = ms // 1000
            if s >= 60 and s % 60 == 0:
                return f"`{s // 60}min`"
            return f"`{s}s`"
        return f"`{ms}ms`"
    if isinstance(val, float):
        if abs(val - round(val)) < 1e-9:
            return f"`{val:.1f}`"
        return f"`{round(val, 4):g}`"
    if isinstance(val, int):
        return f"`{val}`"
    if isinstance(val, str):
        if val == "":
            return '`""`'
        return f"`{val}`"
    if isinstance(val, list):
        if not val:
            return "`[]`"
        formatted = ", ".join(
            f"{int(round(v * 100))}%" if isinstance(v, float) and 0.0 <= v <= 1.0 else str(v)
            for v in val
        )
        return f"`[{formatted}]`"
    if isinstance(val, dict):
        if not val:
            return "`{}`"
        return f"`{val}`"
    return f"`{val}`"


def format_default_cell(field: IntrospectedField | None, pdoc: meta.PropDoc) -> str:
    if pdoc.default_override is not None:
        return pdoc.default_override
    if field is None:
        return "—"
    if field.required:
        return "**Required**"
    if field.has_default:
        return _format_default(field.default_val)
    return "—"


def _element_by_id() -> dict[str, meta.ElementDocSpec]:
    return {spec.id: spec for spec in meta.ELEMENT_DOCS}


def _ancestor_chain(spec: meta.ElementDocSpec, by_id: dict[str, meta.ElementDocSpec]) -> list[meta.ElementDocSpec]:
    chain: list[meta.ElementDocSpec] = []
    cur = by_id[spec.parent] if spec.parent else None
    while cur is not None:
        chain.append(cur)
        cur = by_id[cur.parent] if cur.parent else None
    chain.reverse()
    return chain


def _rel_link(from_doc_rel: str, to_doc_rel: str) -> str:
    from_dir = Path(from_doc_rel).parent
    return Path(os.path.relpath(to_doc_rel, from_dir)).as_posix()


def verify_ownership_and_schemas() -> dict[str, dict[str, IntrospectedField]]:
    """Verify 100% single-definition property ownership across all schemas."""
    by_id = _element_by_id()
    registry = element_registry._ELEMENT_REGISTRY

    # 1. Every registered YAML type must map to an ElementDocSpec.
    yaml_to_spec: dict[str, meta.ElementDocSpec] = {}
    for spec in meta.ELEMENT_DOCS:
        for ytype in spec.yaml_types:
            if ytype in yaml_to_spec:
                raise AssertionError(f"Duplicate YAML type '{ytype}' in ELEMENT_DOCS")
            yaml_to_spec[ytype] = spec

    missing_from_docs = set(registry.keys()) - set(yaml_to_spec.keys())
    extra_in_docs = set(yaml_to_spec.keys()) - set(registry.keys())
    if missing_from_docs or extra_in_docs:
        raise AssertionError(
            f"Element registry mismatch: missing={sorted(missing_from_docs)}, extra={sorted(extra_in_docs)}"
        )

    # 2. Check no property is owned by both a child and an ancestor.
    for spec in meta.ELEMENT_DOCS:
        ancestors = _ancestor_chain(spec, by_id)
        anc_props: set[str] = set()
        for anc in ancestors:
            overlap = set(anc.own_props) & set(spec.own_props)
            # ContainerElement & SelectElement are sibling abstract branches (both own `elements`),
            # never ancestor-child of each other.
            if overlap:
                raise AssertionError(
                    f"Property ownership overlap between ancestor '{anc.id}' and '{spec.id}': {sorted(overlap)}"
                )
            anc_props.update(anc.own_props)

    # 3. Introspect every registered concrete schema and verify exact key coverage.
    schema_cache: dict[str, dict[str, IntrospectedField]] = {}
    for ytype, (schema_obj, _) in registry.items():
        fields = introspect_schema(schema_obj)
        spec = yaml_to_spec[ytype]

        # Special handling for Flex / Overlay child item keys
        schema_keys = set(fields.keys())
        if ytype == "custom":
            # CustomAnimationElement inherits speed from AnimationElement but does not use color_scheme
            inherited_keys = {"id", "when", "on_show", "on_hide", "on_complete", "speed"}
        else:
            ancestors = _ancestor_chain(spec, by_id)
            inherited_keys = set()
            for anc in ancestors:
                inherited_keys.update(anc.own_props)
            if ytype.endswith("_animation"):
                inherited_keys.update(spec.own_props)

        if ytype in ("bar", "gauge", "graph"):
            expected_flat = set(meta.FLAT_FLOAT_BINDING_KEYS)
            if ytype == "graph":
                expected_flat.discard("smoothing")
            inherited_keys |= expected_flat

        remaining = schema_keys - inherited_keys

        if ytype in ("horizontal", "vertical"):
            # Shorthand omits `direction`
            expected_own = set(spec.own_props) - {"direction"}
            if remaining != expected_own:
                raise AssertionError(f"Key mismatch for '{ytype}': {remaining} != {expected_own}")
        elif ytype == "priority":
            # Priority does not include stepping-only select keys (`auto_advance`, `reset_on_hide`, `reverse_on_prev`)
            if remaining:
                raise AssertionError(f"Unexpected keys on 'priority': {sorted(remaining)}")
        elif ytype.endswith("_animation"):
            anim_extra_expected = {
                "meatballs_animation": {"count"},
                "ripples_animation": {"count"},
                "voronoi_animation": {"count"},
                "interference_animation": {"count"},
                "matrix_animation": {"length", "density"},
                "fire_animation": {"strength", "cooling"},
                "stars_animation": {"density"},
                "lorenz_animation": {"length", "sigma", "rho", "beta"},
                "clockwork_animation": {"count"},
                "fractal_animation": {"formula", "coloring"},
                "frizzle_animation": {"count"},
                "spectral_animation": {"length"},
                "splatter_animation": {"count"},
                "shadows_animation": {"count"},
                "lavalamp_animation": {"count"},
                "kaleidoscope_animation": {"count"},
                "truchet_animation": {"count"},
                "topo_animation": {"count"},
                "solid_animation": {"shape", "mode"},
            }.get(ytype, set())
            if remaining != anim_extra_expected:
                raise AssertionError(
                    f"Animation '{ytype}' extra keys mismatch: {remaining} != {anim_extra_expected}"
                )
        else:
            if remaining != set(spec.own_props):
                raise AssertionError(
                    f"Key mismatch for '{ytype}': schema remaining={sorted(remaining)} vs own_props={sorted(spec.own_props)}"
                )
        schema_cache[ytype] = fields

    # 4. Verify FlexItem & OverlayItem child constants in container_element.py
    flex_item_constants = {
        container_element.CONF_FLEX,
        container_element.CONF_FLEX_GROW,
        container_element.CONF_FLEX_SHRINK,
        container_element.CONF_FLEX_BASIS,
    }
    if flex_item_constants != set(by_id["flex"].subprops["flex_item"]):
        raise AssertionError("FlexItem subprops mismatch")

    overlay_item_constants = {
        container_element.CONF_BLEND_MODE,
        container_element.CONF_ALPHA,
        container_element.CONF_WIDTH,
        container_element.CONF_HEIGHT,
        container_element.CONF_ANCHOR,
        container_element.CONF_ALIGN,
        container_element.CONF_OFFSET,
    }
    if overlay_item_constants != set(by_id["overlay"].subprops["overlay_item"]):
        raise AssertionError("OverlayItem subprops mismatch")

    # 5. Verify top-level / shared sub-schemas
    schema_cache["__element__"] = introspect_schema(element.ELEMENT_SCHEMA)
    schema_cache["__container__"] = introspect_schema(container_element.FLEX_ELEMENT_SCHEMA)
    schema_cache["__select__"] = introspect_schema(select_element.SEQUENCE_ELEMENT_SCHEMA)
    schema_cache["__delegate__"] = introspect_schema(delegate_element.DELEGATE_ELEMENT_SCHEMA)
    schema_cache["__animation__"] = introspect_schema(animation_element.ANIMATION_ELEMENT_SCHEMA)
    schema_cache["__clock_options__"] = introspect_schema(
        clock_element.clock_options_schema(0.0, 1.0, "#ffffff", tip_radius=0.0, smooth=False, pause="0ms")
    )
    from elements import weather_element
    schema_cache["__sun_night__"] = introspect_schema(weather_element._SUN_NIGHT_SCHEMA)
    schema_cache["__component__"] = introspect_schema(component.ELEMENT_COMPONENT_SCHEMA)
    schema_cache["__light__"] = introspect_schema(component.LIGHT_OUTPUT_SCHEMA)
    schema_cache["__pixel_map__"] = introspect_schema(component.PIXEL_MAP_SCHEMA)
    schema_cache["__pixel_map_panel__"] = introspect_schema(component.PIXEL_MAP_PANEL_SCHEMA)
    schema_cache["__sdf_font__"] = introspect_schema(elements_font.SDF_FONT_SCHEMA)
    schema_cache["__sdf_icon__"] = introspect_schema(icon_element.SDF_ICON_SCHEMA)
    schema_cache["__color_map__"] = introspect_schema(binding.COLOR_MAP_SCHEMA)
    schema_cache["__smoothing__"] = introspect_schema(smoothing.SMOOTHING_SCHEMA)
    schema_cache["__wave__"] = introspect_schema(binding.WAVE_SCHEMA)
    schema_cache["__time_float__"] = introspect_schema(binding.TIME_FLOAT_SCHEMA)

    schema_checks = (
        ("component", "__component__", {"setup_priority"}),
        ("light", "__light__", set()),
        ("pixel_map", "__pixel_map__", set()),
        ("pixel_map_panel", "__pixel_map_panel__", set()),
        ("sdf_font", "__sdf_font__", set()),
        ("sdf_icon", "__sdf_icon__", set()),
        ("color_map", "__color_map__", set()),
        ("smoothing", "__smoothing__", set()),
        ("wave", "__wave__", set()),
        ("time_float", "__time_float__", set()),
        ("clock_options", "__clock_options__", set()),
        ("sun_night", "__sun_night__", set()),
    )
    for owner, cache_key, ignored in schema_checks:
        actual = set(schema_cache[cache_key].keys()) - ignored
        documented = {k for (o, k) in meta.PROP_DOCS if o == owner}
        if actual != documented:
            raise AssertionError(
                f"Sub-schema '{owner}' key mismatch: actual={sorted(actual)} vs documented={sorted(documented)}"
            )

    # 6. Verify animation groups match all 26 procedural animations & 37 solid shapes
    grouped_anims = {
        name for _, _, items in meta.ANIMATION_GROUPS for name, _, _ in items
    }
    expected_anims = set(by_id["animation"].yaml_types)
    if grouped_anims != expected_anims:
        raise AssertionError(
            f"ANIMATION_GROUPS mismatch: missing={sorted(expected_anims - grouped_anims)}, extra={sorted(grouped_anims - expected_anims)}"
        )

    grouped_shapes = {
        s for _, _, items in meta.SOLID_SHAPE_GROUPS for s, _ in items
    }
    expected_shapes = set(animation_data.SHAPE_DATA.keys())
    if grouped_shapes != expected_shapes:
        raise AssertionError(
            f"SOLID_SHAPE_GROUPS mismatch: missing={sorted(expected_shapes - grouped_shapes)}, extra={sorted(grouped_shapes - expected_shapes)}"
        )

    grouped_fractals = {name for name, _ in meta.FRACTAL_FORMULAS}
    expected_fractals = {k.lower() for k in animation_element.FRACTAL_FORMULA}
    if grouped_fractals != expected_fractals:
        raise AssertionError(
            f"FRACTAL_FORMULAS mismatch: missing={sorted(expected_fractals - grouped_fractals)}, extra={sorted(grouped_fractals - expected_fractals)}"
        )

    return schema_cache


def render_inheritance_block(spec: meta.ElementDocSpec, by_id: dict[str, meta.ElementDocSpec]) -> str:
    lines: list[str] = []
    if spec.parent:
        chain = _ancestor_chain(spec, by_id)
        chain_links = " → ".join(
            f"[`{a.title.replace(' (Abstract)', '')}`]({_rel_link(spec.doc_path, a.doc_path)})"
            for a in chain
        )
        lines.append(f"- **Inherits from:** {chain_links}")
    else:
        lines.append("- **Base Class:** Root abstract class of all elements")

    if spec.id == "custom":
        lines.append("- **Note:** Inherits `speed` from [`AnimationElement`](animation.md), does not accept `color_scheme`.")

    if spec.abstract:
        children = [s for s in meta.ELEMENT_DOCS if s.parent == spec.id]
        if spec.id == "animation":
            lines.append(
                f"- **Subclasses:** 26 procedural `*_animation` types (below) and [`custom`](custom.md)"
            )
        elif children:
            child_links = ", ".join(
                f"[`{c.yaml_types[0]}`]({_rel_link(spec.doc_path, c.doc_path)})"
                if c.yaml_types
                else f"[`{c.title.replace(' (Abstract)', '')}`]({_rel_link(spec.doc_path, c.doc_path)})"
                for c in children
            )
            lines.append(f"- **Subclasses:** {child_links}")
    elif spec.yaml_types:
        types_str = ", ".join(f"`{t}`" for t in spec.yaml_types)
        lines.append(f"- **YAML `type:`:** {types_str}")

    return "\n".join(lines)


def _render_props_table(
    owner: str,
    prop_names: tuple[str, ...],
    fields: dict[str, IntrospectedField],
    *,
    include_applies_to: bool = False,
    prepend_flat_binding: bool = False,
    has_smoothing: bool = True,
    element_ref_type: str = "",
) -> str:
    if not prop_names and not prepend_flat_binding:
        return "_This element adds no properties beyond those inherited from its parent class._"

    if include_applies_to:
        rows = [
            "| Property | Type | Default | Supported On | Description |",
            "| :--- | :--- | :--- | :--- | :--- |",
        ]
    else:
        rows = [
            "| Property | Type | Default | Description |",
            "| :--- | :--- | :--- | :--- |",
        ]

    if prepend_flat_binding:
        extra = " (including `smoothing`)" if has_smoothing else " (`smoothing` is not supported)"
        rows.append(
            f"| `value` / `sensor` / `number` / `time` / `wave` / `lambda` / `curve`{' / `smoothing`' if has_smoothing else ''} "
            f"| Flat [`FloatBinding`](../bindings.md#numeric-bindings-floatbinding) "
            f"| — "
            f"| Numeric data source{extra}; lambda receives `{element_ref_type}` |"
        )

    for name in prop_names:
        pdoc = meta.PROP_DOCS[(owner, name)]
        field = fields.get(name)
        default_str = format_default_cell(field, pdoc)
        if include_applies_to:
            applies = pdoc.applies_to or "all"
            rows.append(f"| `{name}` | {pdoc.type_md} | {default_str} | {applies} | {pdoc.desc} |")
        else:
            rows.append(f"| `{name}` | {pdoc.type_md} | {default_str} | {pdoc.desc} |")

    return "\n".join(rows)


def render_element_props_block(
    spec: meta.ElementDocSpec,
    schema_cache: dict[str, dict[str, IntrospectedField]],
) -> str:
    if spec.id == "element":
        fields = dict(schema_cache["__element__"])
        fields["id"] = IntrospectedField("id", required=False, has_default=False, default_val=None)
        return _render_props_table("element", spec.own_props, fields)
    if spec.id == "container":
        return _render_props_table("container", spec.own_props, schema_cache["__container__"])
    if spec.id == "select":
        return _render_props_table("select", spec.own_props, schema_cache["__select__"], include_applies_to=True)
    if spec.id == "delegate":
        return _render_props_table("delegate", spec.own_props, schema_cache["__delegate__"])
    if spec.id == "animation":
        return _render_props_table("animation", spec.own_props, schema_cache["__animation__"])

    fields = schema_cache[spec.yaml_types[0]]
    prepend_flat = spec.id in ("bar", "gauge", "graph")
    ref_map = {
        "bar": "`BarElement& element`",
        "gauge": "`GaugeElement& element`",
        "graph": "`GraphElement& element`",
    }
    return _render_props_table(
        spec.id,
        spec.own_props,
        fields,
        prepend_flat_binding=prepend_flat,
        has_smoothing=(spec.id != "graph"),
        element_ref_type=ref_map.get(spec.id, ""),
    )


def render_subprops_block(
    tag: str,
    schema_cache: dict[str, dict[str, IntrospectedField]],
) -> str:
    by_id = _element_by_id()
    if tag == "flex_item":
        return _render_props_table("flex_item", by_id["flex"].subprops["flex_item"], {})
    if tag == "overlay_item":
        return _render_props_table("overlay_item", by_id["overlay"].subprops["overlay_item"], {})
    if tag == "clock_options":
        return _render_props_table(
            "clock_options",
            by_id["clock"].subprops["clock_options"],
            schema_cache["__clock_options__"],
        )
    if tag == "sun_night":
        return _render_props_table(
            "sun_night",
            by_id["weather"].subprops["sun_night"],
            schema_cache["__sun_night__"],
        )
    schema_map = {
        "component": ("component", "__component__"),
        "light": ("light", "__light__"),
        "pixel_map": ("pixel_map", "__pixel_map__"),
        "pixel_map_panel": ("pixel_map_panel", "__pixel_map_panel__"),
        "sdf_font": ("sdf_font", "__sdf_font__"),
        "sdf_icon": ("sdf_icon", "__sdf_icon__"),
        "color_map": ("color_map", "__color_map__"),
        "smoothing": ("smoothing", "__smoothing__"),
        "wave": ("wave", "__wave__"),
        "time_float": ("time_float", "__time_float__"),
    }
    if tag in schema_map:
        owner, cache_key = schema_map[tag]
        fields = {
            k: v
            for k, v in schema_cache[cache_key].items()
            if not (owner == "component" and k == "setup_priority")
        }
        return _render_props_table(owner, tuple(fields.keys()), fields)
    raise KeyError(f"Unknown GENERATED_SUBPROPS tag: {tag}")


def _format_validator_bounds(schema_obj: Any, key_name: str) -> str:
    raw = _extract_schema_dict(schema_obj)
    for k, val in raw.items():
        if isinstance(k, vol.Marker) and str(k.schema) == key_name:
            return _describe_validator(val)
    return ""


def _describe_validator(val: Any) -> str:
    s = repr(val)
    # Check common ESPHome validators
    if hasattr(val, "validators"):
        parts = [_describe_validator(v) for v in val.validators]
        parts = [p for p in parts if p]
        return ", ".join(parts)
    if hasattr(val, "__name__") and val.__name__ == "finite_float":
        return "float"
    # cv.int_range / cv.float_range closure introspection
    if hasattr(val, "__closure__") and val.__closure__:
        free = val.__code__.co_freevars
        vals = {n: c.cell_contents for n, c in zip(free, val.__closure__)}
        if "min_value" in vals or "max_value" in vals:
            mn = vals.get("min_value")
            mx = vals.get("max_value")
            if mn is not None and mx is not None:
                return f"{mn}..{mx}"
            if mn is not None:
                return f">= {mn}"
            if mx is not None:
                return f"<= {mx}"
    return ""


_SPACER = "&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;&#8288;&emsp;"


def render_animations_table(group_id: str, schema_cache: dict[str, dict[str, IntrospectedField]]) -> str:
    registry = element_registry._ELEMENT_REGISTRY
    for gid, _, items in meta.ANIMATION_GROUPS:
        if gid != group_id:
            continue
        rows = [
            f"| {_SPACER} | YAML `type:` | Extra Properties & Defaults | Description |",
            "| :---: | :--- | :--- | :--- |",
        ]
        for anim_type, img_key, desc in items:
            schema_obj, _ = registry[anim_type]
            fields = schema_cache[anim_type]
            extra_keys = [k for k in fields if k not in ("id", "when", "on_show", "on_hide", "on_complete", "color_scheme", "speed")]
            if extra_keys:
                parts = []
                for k in extra_keys:
                    f = fields[k]
                    def_s = _format_default(f.default_val) if f.has_default else "—"
                    bounds = _format_validator_bounds(schema_obj, k)
                    detail = f"{bounds}, default {def_s}" if bounds else f"default {def_s}"
                    parts.append(f"`{k}` ({detail})")
                extra_str = ", ".join(parts)
            else:
                extra_str = "—"
            alt = anim_type.removesuffix("_animation")
            rows.append(
                f'| <img src="../images/{img_key}.webp" width="64" alt="{alt}"> '
                f"| `{anim_type}` | {extra_str} | {desc} |"
            )
        return "\n".join(rows)
    raise KeyError(f"Unknown animation group: {group_id}")


def render_fractals_table() -> str:
    rows = [
        f"| {_SPACER} | YAML `formula:` | Description |",
        "| :---: | :--- | :--- |",
    ]
    for formula_name, desc in meta.FRACTAL_FORMULAS:
        rows.append(
            f'| <img src="../images/fractal_{formula_name}.webp" width="64" alt="{formula_name}"> '
            f"| `{formula_name}` | {desc} |"
        )
    return "\n".join(rows)


def render_shapes_table(group_id: str) -> str:
    for gid, _, items in meta.SOLID_SHAPE_GROUPS:
        if gid != group_id:
            continue
        rows = [
            f"| {_SPACER} | YAML `shape:` | Description |",
            "| :---: | :--- | :--- |",
        ]
        for shape_name, desc in items:
            rows.append(
                f'| <img src="../images/shape_{shape_name}.webp" width="64" alt="{shape_name}"> '
                f"| `{shape_name}` | {desc} |"
            )
        return "\n".join(rows)
    raise KeyError(f"Unknown shape group: {group_id}")


def render_docs_index() -> str:
    lines: list[str] = []
    lines.append("### General Guides")
    lines.append("")
    lines.append("| Guide | Topics Covered |")
    lines.append("| :--- | :--- |")
    for g in meta.GENERAL_GUIDES:
        lines.append(f"| [{g['title']}]({g['path']}) | {g['topics']} |")

    lines.append("")
    lines.append("### Abstract Base Elements")
    lines.append("")
    lines.append("| Class | Exclusive Properties | Summary |")
    lines.append("| :--- | :--- | :--- |")
    for spec in meta.ELEMENT_DOCS:
        if not spec.abstract:
            continue
        props = ", ".join(f"`{p}`" for p in spec.own_props) or "—"
        lines.append(f"| [{spec.title}]({spec.doc_path}) | {props} | {spec.summary} |")

    lines.append("")
    lines.append("### Concrete Elements (A–Z)")
    lines.append("")
    lines.append("| YAML `type:` | Category | Guide | Summary |")
    lines.append("| :--- | :--- | :--- | :--- |")

    entries: list[tuple[str, str, str, str]] = []
    for spec in meta.ELEMENT_DOCS:
        if spec.abstract:
            continue
        for ytype in spec.yaml_types:
            entries.append((ytype, spec.category, f"[{spec.title}]({spec.doc_path})", spec.summary))
    for gid, _, items in meta.ANIMATION_GROUPS:
        for anim_type, _, desc in items:
            entries.append(
                (anim_type, "Procedural Animation", "[AnimationElement & Procedural Animations](elements/animation.md)", desc)
            )
    for ytype, cat, link, summ in sorted(entries, key=lambda e: e[0]):
        lines.append(f"| `{ytype}` | {cat} | {link} | {summ} |")
    return "\n".join(lines)


def render_readme_index() -> str:
    lines: list[str] = []
    lines.append("### Concepts & Architecture")
    lines.append("")
    lines.append("| Guide | Topics Covered |")
    lines.append("| :--- | :--- |")
    for g in meta.GENERAL_GUIDES:
        lines.append(f"| [{g['title']}](docs/{g['path']}) | {g['topics']} |")

    lines.append("")
    lines.append("### Elements Reference (Abstract & Concrete)")
    lines.append("")
    lines.append("| Guide | YAML `type:` / Role | Summary |")
    lines.append("| :--- | :--- | :--- |")
    for spec in meta.ELEMENT_DOCS:
        if spec.abstract and spec.id != "animation":
            role = "Abstract base"
        elif spec.id == "animation":
            role = "Abstract base + 26 `*_animation` types"
        else:
            role = ", ".join(f"`{t}`" for t in spec.yaml_types)
        lines.append(f"| [{spec.title}](docs/{spec.doc_path}) | {role} | {spec.summary} |")
    return "\n".join(lines)


_MARKER_RE = re.compile(
    r"(<!-- BEGIN:GENERATED_([A-Z0-9_]+)(?::([a-z0-9_]+))? -->\n)(.*?)(<!-- END:GENERATED_\2(?::\3)? -->)",
    re.DOTALL,
)


def update_markdown_text(
    rel_path: str,
    text: str,
    schema_cache: dict[str, dict[str, IntrospectedField]],
) -> str:
    by_id = _element_by_id()
    doc_to_spec = {f"docs/{s.doc_path}": s for s in meta.ELEMENT_DOCS}

    def _replace(match: re.Match[str]) -> str:
        prefix, kind, arg, _old_body, suffix = match.groups()
        if kind == "INHERITANCE":
            spec = doc_to_spec[rel_path]
            new_body = render_inheritance_block(spec, by_id)
        elif kind == "PROPS":
            spec = doc_to_spec[rel_path]
            new_body = render_element_props_block(spec, schema_cache)
        elif kind == "SUBPROPS":
            new_body = render_subprops_block(arg, schema_cache)
        elif kind == "ANIMATIONS_TABLE":
            new_body = render_animations_table(arg, schema_cache)
        elif kind == "FRACTALS_TABLE":
            new_body = render_fractals_table()
        elif kind == "SHAPES_TABLE":
            new_body = render_shapes_table(arg)
        elif kind == "INDEX":
            new_body = render_docs_index()
        elif kind == "README_INDEX":
            new_body = render_readme_index()
        else:
            raise KeyError(f"Unknown generated block kind '{kind}' in {rel_path}")
        body_with_nl = f"{new_body}\n" if new_body else ""
        return f"{prefix}{body_with_nl}{suffix}"

    return _MARKER_RE.sub(_replace, text)


def collect_target_files() -> list[Path]:
    targets = [PROJECT_ROOT / "README.md"]
    if DOCS_DIR.is_dir():
        targets.extend(sorted(DOCS_DIR.rglob("*.md")))
    return [p for p in targets if p.is_file()]


def run_sync(*, check: bool = False) -> list[tuple[str, str]]:
    """Return list of (rel_path, unified_diff) for out-of-sync files."""
    schema_cache = verify_ownership_and_schemas()
    diffs: list[tuple[str, str]] = []
    for path in collect_target_files():
        rel_path = path.relative_to(PROJECT_ROOT).as_posix()
        original = path.read_text(encoding="utf-8")
        updated = update_markdown_text(rel_path, original, schema_cache)
        if updated != original:
            diff_text = "".join(
                difflib.unified_diff(
                    original.splitlines(keepends=True),
                    updated.splitlines(keepends=True),
                    fromfile=rel_path,
                    tofile=f"{rel_path} (generated)",
                )
            )
            diffs.append((rel_path, diff_text))
            if not check:
                path.write_text(updated, encoding="utf-8")
    return diffs


def main() -> int:
    parser = argparse.ArgumentParser(description="Synchronize generated ESPHome Elements docs.")
    parser.add_argument(
        "--check",
        action="store_true",
        help="Check whether generated blocks are up-to-date without modifying files.",
    )
    args = parser.parse_args()

    diffs = run_sync(check=args.check)
    if args.check:
        if diffs:
            print("Documentation is out of sync with schemas:", file=sys.stderr)
            for rel_path, diff_text in diffs:
                print(f"\n--- {rel_path} ---\n{diff_text}", file=sys.stderr)
            return 1
        print("All generated documentation blocks are up to date.")
        return 0

    if diffs:
        print(f"Updated {len(diffs)} documentation file(s): {', '.join(r for r, _ in diffs)}")
    else:
        print("All generated documentation blocks already up to date.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
