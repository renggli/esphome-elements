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


def positive_time_period_ms(min_ms=1, max_ms=None):
    def validator(value):
        period = cv.positive_time_period_milliseconds(value)
        if period.total_milliseconds < min_ms:
            raise cv.Invalid(
                f"Expected duration >= {min_ms}ms (got {period.total_milliseconds}ms)"
            )
        if max_ms is not None and period.total_milliseconds > max_ms:
            raise cv.Invalid(
                f"Expected duration <= {max_ms}ms (got {period.total_milliseconds}ms)"
            )
        return period

    return validator


# Elements namespace
elements_ns = cg.esphome_ns.namespace("elements")
ElementRef = elements_ns.class_("Element").operator("ref")
CanvasRef = elements_ns.class_("Canvas").operator("ref")
RectFConstRef = (
    elements_ns.class_("Rect")
    .template(cg.float_)
    .operator("const")
    .operator("ref")
)

# Other types
nullptr = cg.esphome_ns.class_("nullptr")
