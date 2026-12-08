import esphome.config_validation as cv
import esphome.codegen as cg
from esphome.const import CONF_ID

from . import color
from . import element
from . import element_registry
from . import shared

CONF_BORDER = "border"
CONF_BORDER_DIRECTION = "border_direction"
CONF_BORDER_RADIUS = "border_radius"
CONF_BORDER_WIDTH = "border_width"
CONF_FILL = "fill"
CONF_FILL_DIRECTION = "fill_direction"

# Gradient Direction

GradientDirection = shared.elements_ns.enum("GradientDirection", is_class=True)

GRADIENT_DIRECTION = {
    "HORIZONTAL": GradientDirection.HORIZONTAL,
    "VERTICAL": GradientDirection.VERTICAL,
    "DIAGONAL": GradientDirection.DIAGONAL,
    "RADIAL": GradientDirection.RADIAL,
    "CONIC": GradientDirection.CONIC,
}

# Rectangle Element

RectangleElement = shared.elements_ns.class_("RectangleElement", element.Element)

RECTANGLE_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(RectangleElement),
        cv.Optional(CONF_FILL): color.COLOR_SCHEME_SCHEMA,
        cv.Optional(CONF_BORDER): color.COLOR_SCHEME_SCHEMA,
        cv.Optional(CONF_FILL_DIRECTION, default="HORIZONTAL"): cv.enum(
            GRADIENT_DIRECTION, upper=True
        ),
        cv.Optional(CONF_BORDER_DIRECTION, default="HORIZONTAL"): cv.enum(
            GRADIENT_DIRECTION, upper=True
        ),
        cv.Optional(CONF_BORDER_WIDTH, default=1): cv.int_range(min=0),
        cv.Optional(CONF_BORDER_RADIUS, default=0): cv.int_range(min=0),
    }
)


async def rectangle_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if conf := config.get(CONF_FILL):
        cg.add(var.set_fill_scheme(await color.color_scheme_to_code(conf)))
    if conf := config.get(CONF_BORDER):
        cg.add(var.set_border_scheme(await color.color_scheme_to_code(conf)))
    if (conf := config.get(CONF_FILL_DIRECTION)) != "HORIZONTAL":
        cg.add(var.set_fill_direction(GRADIENT_DIRECTION[conf]))
    if (conf := config.get(CONF_BORDER_DIRECTION)) != "HORIZONTAL":
        cg.add(var.set_border_direction(GRADIENT_DIRECTION[conf]))
    if (border_width := config.get(CONF_BORDER_WIDTH, 1)) != 1:
        cg.add(var.set_border_width(border_width))
    if (border_radius := config.get(CONF_BORDER_RADIUS, 0)) != 0:
        cg.add(var.set_border_radius(border_radius))
    return var


element_registry.register_element(
    "rectangle", RECTANGLE_ELEMENT_SCHEMA, rectangle_element_to_code
)
