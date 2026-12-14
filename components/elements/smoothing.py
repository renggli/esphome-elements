import esphome.codegen as cg
import esphome.config_validation as cv

from . import shared

CONF_DURATION = "duration"
CONF_MODE = "mode"
CONF_SNAP_ON_SHOW = "snap_on_show"

SmoothingMode = shared.elements_ns.enum("SmoothingMode", is_class=True)
SmoothingConfig = shared.elements_ns.struct("SmoothingConfig")

SMOOTHING_MODE = {
    "NONE": SmoothingMode.NONE,
    "EXPONENTIAL": SmoothingMode.EXPONENTIAL,
    "LINEAR": SmoothingMode.LINEAR,
    "SPRING": SmoothingMode.SPRING,
}

SMOOTHING_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_MODE, default="SPRING"): cv.enum(
            SMOOTHING_MODE, upper=True, space="_"
        ),
        cv.Optional(
            CONF_DURATION, default="350ms"
        ): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_SNAP_ON_SHOW, default=True): cv.boolean,
    }
)


def smoothing_to_code(config):
    mode = SMOOTHING_MODE[config[CONF_MODE]]
    duration_s = float(config[CONF_DURATION].total_milliseconds) / 1000.0
    snap_on_show = bool(config[CONF_SNAP_ON_SHOW])
    return cg.StructInitializer(
        SmoothingConfig,
        ("mode", mode),
        ("duration_s", duration_s),
        ("snap_on_show", snap_on_show),
    )
