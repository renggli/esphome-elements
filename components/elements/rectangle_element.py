import esphome.config_validation as cv
import esphome.codegen as cg
from esphome.const import CONF_ID

from . import color
from . import element
from . import element_registry
from . import shared

CONF_COLOR = "color"
CONF_COLOR_SCHEME = "color_scheme"
CONF_DIRECTION = "direction"

# Gradient Direction

GradientDirection = shared.elements_ns.enum("GradientDirection", is_class=True)

GRADIENT_DIRECTION = {
    "HORIZONTAL": GradientDirection.HORIZONTAL,
    "VERTICAL": GradientDirection.VERTICAL,
    "DIAGONAL": GradientDirection.DIAGONAL,
    "RADIAL": GradientDirection.RADIAL,
}

# Rectangle Element

RectangleElement = shared.elements_ns.class_("RectangleElement", element.Element)

RECTANGLE_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(RectangleElement),
        cv.Exclusive(CONF_COLOR, "fill"): color.COLOR_SCHEMA,
        cv.Exclusive(CONF_COLOR_SCHEME, "fill"): color.COLOR_SCHEME_SCHEMA,
        cv.Optional(CONF_DIRECTION, default="HORIZONTAL"): cv.enum(
            GRADIENT_DIRECTION, upper=True
        ),
    }
)


async def rectangle_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if conf := config.get(CONF_COLOR):
        value = await color.color_to_code(conf)
        cg.add(var.set_color(value))
    if conf := config.get(CONF_COLOR_SCHEME):
        value = await color.color_scheme_to_code(conf)
        cg.add(var.set_color_scheme(value))
    if (conf := config.get(CONF_DIRECTION)) != "HORIZONTAL":
        cg.add(var.set_direction(GRADIENT_DIRECTION[conf]))
    return var


element_registry.register_element(
    "rectangle", RECTANGLE_ELEMENT_SCHEMA, rectangle_element_to_code
)
