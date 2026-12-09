import math

import esphome.codegen as cg
import esphome.config_validation as cv


def finite_float(value):
    val = cv.float_(value)
    if not math.isfinite(val):
        raise cv.Invalid(f"Expected a finite float, got {value!r}")
    return val


def finite_float_range(min=None, max=None, min_included=True, max_included=True):
    return cv.All(
        finite_float,
        cv.float_range(
            min=min,
            max=max,
            min_included=min_included,
            max_included=max_included,
        ),
    )


# Elements namespace
elements_ns = cg.esphome_ns.namespace("elements")
ElementRef = elements_ns.class_("Element").operator("ref")
ElementConstRef = elements_ns.class_("Element").operator("const").operator("ref")
CanvasRef = elements_ns.class_("Canvas").operator("ref")
RectFConstRef = (
    elements_ns.class_("Rect")
    .template(cg.float_)
    .operator("const")
    .operator("ref")
)

# Other types
nullptr = cg.esphome_ns.class_("nullptr")
nullopt = cg.esphome_ns.class_("nullopt")
