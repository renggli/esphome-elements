import esphome.config_validation as cv
from esphome.components import font as esphome_font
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


def _final_validate(config):
    fconf = fv.full_config.get(None)
    if fconf is None:
        return config
    entries = config if isinstance(config, list) else [config]
    for idx, entry in enumerate(entries):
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
