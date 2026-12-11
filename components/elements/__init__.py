from esphome.components import font as esphome_font

from . import component
from . import (
    animation_3d,
    animation_element,
    bar_element,
    clock_element,
    container_element,
    delegate_element,
    font as elements_font,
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


def PREFETCH_FILES(entries):
    sdf_entries = []
    for entry in entries:
        if isinstance(entry, dict) and isinstance(
            fonts := entry.get(component.CONF_SDF_FONTS), list
        ):
            sdf_entries.extend(f for f in fonts if isinstance(f, dict))
    if not sdf_entries:
        return
    yield from esphome_font.PREFETCH_FILES(sdf_entries)


async def to_code(config):
    await component.element_component_to_code(config)
