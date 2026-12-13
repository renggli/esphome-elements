import esphome.config_validation as cv
from esphome.components import font as esphome_font, number, sensor, text, text_sensor
from esphome.const import (
    CONF_ADDRESSABLE_LIGHT_ID,
    CONF_COLOR_CORRECT,
    CONF_DEFAULT_TRANSITION_LENGTH,
    CONF_GAMMA_CORRECT,
    CONF_ID,
    CONF_PLATFORM,
)
import esphome.final_validate as fv

from . import component
from . import (
    animation_3d,
    animation_element,
    bar_element,
    binding,
    clock_element,
    container_element,
    delegate_element,
    effect_element,
    font as elements_font,
    gauge_element,
    graph_element,
    icon_element,
    image_element,
    rectangle_element,
    select_element,
    text_element,
    weather_element,
)

AUTO_LOAD = ["display", "image", "time"]
CODEOWNERS = ["@renggli"]
DEPENDENCIES = []
MULTI_CONF = True

CONFIG_SCHEMA = component.ELEMENT_COMPONENT_SCHEMA

CONF_POWER_ESTIMATION = "power_estimation"


def _find_declaring_config(id_, fconf, domain=None):
    if id_ is None or fconf is None:
        return None
    if hasattr(fconf, "get_path_for_id"):
        try:
            return fv.get_declaring_config(id_, fconf)
        except (KeyError, TypeError):
            return None
    if domain and isinstance(fconf, dict):
        target_str = str(id_)
        for entry in fconf.get(domain, []):
            if isinstance(entry, dict) and str(entry.get(CONF_ID, "")) == target_str:
                return entry
    return None


def _resolve_id_domain_and_type(id_, fconf, elements_entries):
    target_str = str(id_)
    for entry in elements_entries:
        if not isinstance(entry, dict):
            continue
        for sdf in entry.get(component.CONF_SDF_FONTS, []) or []:
            if isinstance(sdf, dict) and str(sdf.get(CONF_ID, "")) == target_str:
                return ("elements.sdf_fonts", elements_font.SdfFont)
        for icon in entry.get(component.CONF_SDF_ICONS, []) or []:
            if isinstance(icon, dict) and str(icon.get(CONF_ID, "")) == target_str:
                return ("elements.sdf_icons", icon_element.SdfIcon)
        for cmap in entry.get(component.CONF_COLOR_MAPS, []) or []:
            if isinstance(cmap, dict) and str(cmap.get(CONF_ID, "")) == target_str:
                return ("elements.color_maps", binding.ColorMap)

    if fconf is None:
        return None
    if hasattr(fconf, "get_path_for_id"):
        try:
            path = fconf.get_path_for_id(id_)
            decl = fv.get_declaring_config(id_, fconf)
        except (KeyError, TypeError):
            return None
        decl_id = decl.get(CONF_ID) if isinstance(decl, dict) else None
        decl_type = getattr(decl_id, "type", None)
        if path and len(path) >= 3 and path[0] == "elements" and isinstance(path[2], str):
            return (f"elements.{path[2]}", decl_type)
        if path:
            return (str(path[0]), decl_type)
        return (None, decl_type)

    if isinstance(fconf, dict):
        def _walk(node, domain):
            if isinstance(node, dict):
                if CONF_ID in node and str(node[CONF_ID]) == target_str:
                    return (domain, getattr(node[CONF_ID], "type", None))
                for k, v in node.items():
                    sub_domain = (
                        f"elements.{k}"
                        if domain == "elements"
                        and k in ("sdf_fonts", "sdf_icons", "color_maps")
                        else domain
                    )
                    res = _walk(v, sub_domain)
                    if res is not None:
                        return res
            elif isinstance(node, list):
                for item in node:
                    res = _walk(item, domain)
                    if res is not None:
                        return res
            return None

        for dom, val in fconf.items():
            res = _walk(val, dom)
            if res is not None:
                return res
    return None


def _validate_element_tree_ids(node, fconf, entries, path):
    if isinstance(node, list):
        for idx, item in enumerate(node):
            _validate_element_tree_ids(item, fconf, entries, [*path, idx])
        return
    if not isinstance(node, dict):
        return

    id_obj = node.get(CONF_ID)
    is_text = node.get("type") == "text" or (
        id_obj is not None and getattr(id_obj, "type", None) is text_element.TextElement
    )
    if is_text and text_element.CONF_FONT in node:
        font_ref = node[text_element.CONF_FONT]
        if font_ref is not None and not isinstance(font_ref, str):
            resolved = _resolve_id_domain_and_type(font_ref, fconf, entries)
            if resolved is not None:
                domain, decl_type = resolved
                valid = (
                    domain in ("font", "elements.sdf_fonts")
                    or decl_type is esphome_font.Font
                    or decl_type is elements_font.SdfFont
                )
                if not valid:
                    raise cv.FinalExternalInvalid(
                        f"Text 'font' ID '{font_ref}' must reference a font::Font or "
                        f"elements::SdfFont (found in '{domain}' / {decl_type}).",
                        path=[*path, text_element.CONF_FONT],
                    )

    if binding.CONF_COLOR_MAP in node and binding.CONF_SOURCE in node:
        src_ref = node[binding.CONF_SOURCE]
        if src_ref is not None:
            resolved = _resolve_id_domain_and_type(src_ref, fconf, entries)
            if resolved is not None:
                domain, decl_type = resolved
                valid = (
                    domain in ("sensor", "text_sensor", "number", "text")
                    or decl_type is sensor.Sensor
                    or decl_type is text_sensor.TextSensor
                    or decl_type is number.Number
                    or decl_type is text.Text
                )
                if not valid:
                    raise cv.FinalExternalInvalid(
                        f"Color map 'source' ID '{src_ref}' must reference a "
                        f"sensor::Sensor, text_sensor::TextSensor, "
                        f"number::Number, or text::Text "
                        f"(found in '{domain}' / {decl_type}).",
                        path=[*path, binding.CONF_SOURCE],
                    )

    for key, val in node.items():
        _validate_element_tree_ids(val, fconf, entries, [*path, key])


def _final_validate(config):
    fconf = fv.full_config.get(None)
    if fconf is None:
        return config
    all_elements = (
        fconf.get("elements")
        if isinstance(fconf, dict) and isinstance(fconf.get("elements"), list)
        else (config if isinstance(config, list) else [config])
    )
    if isinstance(config, list):
        targets = list(enumerate(config))
    else:
        resolved_idx = 0
        for i, cand in enumerate(all_elements):
            if cand is config or (
                isinstance(cand, dict)
                and isinstance(config, dict)
                and CONF_ID in config
                and str(cand.get(CONF_ID, "")) == str(config[CONF_ID])
            ):
                resolved_idx = i
                break
        targets = [(resolved_idx, config)]
    for idx, entry in targets:
        if not isinstance(entry, dict):
            continue
        if light_cfg := entry.get(component.CONF_LIGHT):
            light_id = light_cfg[CONF_ID]
            target = _find_declaring_config(light_id, fconf, "light")
            if target is not None:
                if target.get(CONF_POWER_ESTIMATION) is not None:
                    raise cv.FinalExternalInvalid(
                        f"Light '{light_id}' bound via 'elements.light' cannot use "
                        "'power_estimation' (incompatible with raw LED writes).",
                        path=[cv.ROOT_CONFIG_PATH, "elements", idx, component.CONF_LIGHT],
                    )
                if target.get(CONF_COLOR_CORRECT) is not None:
                    raise cv.FinalExternalInvalid(
                        f"Light '{light_id}' bound via 'elements.light' must not set "
                        "'color_correct'; use 'elements.light.color_balance' instead "
                        "so scaling happens once in linear light.",
                        path=[cv.ROOT_CONFIG_PATH, "elements", idx, component.CONF_LIGHT],
                    )
                gamma = target.get(CONF_GAMMA_CORRECT)
                if gamma is not None and abs(float(gamma) - 1.0) > 1e-3:
                    raise cv.FinalExternalInvalid(
                        f"Light '{light_id}' bound via 'elements.light' must set "
                        f"'gamma_correct: 1.0' (got {gamma}) so gamma LUT mapping is "
                        "not applied twice.",
                        path=[cv.ROOT_CONFIG_PATH, "elements", idx, component.CONF_LIGHT],
                    )
                dtl = target.get(CONF_DEFAULT_TRANSITION_LENGTH)
                if dtl is not None and getattr(dtl, "total_milliseconds", 0) > 0:
                    raise cv.FinalExternalInvalid(
                        f"Light '{light_id}' bound via 'elements.light' must set "
                        "'default_transition_length: 0s' so ESPHome light fades do not "
                        "interfere with elements.",
                        path=[cv.ROOT_CONFIG_PATH, "elements", idx, component.CONF_LIGHT],
                    )
        elif disp_id := entry.get(component.CONF_DISPLAY):
            disp_cfg = _find_declaring_config(disp_id, fconf, "display")
            if (
                isinstance(disp_cfg, dict)
                and disp_cfg.get(CONF_PLATFORM) == "addressable_light"
                and CONF_ADDRESSABLE_LIGHT_ID in disp_cfg
            ):
                light_id = disp_cfg[CONF_ADDRESSABLE_LIGHT_ID]
                target = _find_declaring_config(light_id, fconf, "light")
                if target is not None:
                    gamma = target.get(CONF_GAMMA_CORRECT)
                    if gamma is not None and abs(float(gamma) - 2.2) > 1e-3:
                        raise cv.FinalExternalInvalid(
                            f"AddressableLight '{light_id}' behind display '{disp_id}' "
                            f"should set 'gamma_correct: 2.2' (got {gamma}) to match "
                            "Elements' sRGB linear blending LUT, or switch to 'elements.light'.",
                            path=[cv.ROOT_CONFIG_PATH, "elements", idx, component.CONF_DISPLAY],
                        )
        _validate_element_tree_ids(
            entry, fconf, all_elements, [cv.ROOT_CONFIG_PATH, "elements", idx]
        )
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


def PREFETCH_FILES(entries):
    sdf_entries = []
    icon_entries = []
    for entry in entries:
        if not isinstance(entry, dict):
            continue
        if isinstance(fonts := entry.get(component.CONF_SDF_FONTS), list):
            sdf_entries.extend(f for f in fonts if isinstance(f, dict))
        if isinstance(icons := entry.get(component.CONF_SDF_ICONS), list):
            icon_entries.extend(i for i in icons if isinstance(i, dict))
    if sdf_entries:
        yield from esphome_font.PREFETCH_FILES(sdf_entries)
    if icon_entries:
        yield from icon_element.prefetch_sdf_icons(icon_entries)


async def to_code(config):
    await component.element_component_to_code(config)
