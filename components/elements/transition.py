import esphome.config_validation as cv

from . import shared

TransitionType = shared.elements_ns.enum("TransitionType", is_class=True)

TRANSITION_TYPE = {
    "NONE": TransitionType.NONE,
    "FADE": TransitionType.FADE,
    "FADE_BLACK": TransitionType.FADE_BLACK,
    "DISSOLVE": TransitionType.DISSOLVE,
    "SLIDE_LEFT": TransitionType.SLIDE_LEFT,
    "SLIDE_RIGHT": TransitionType.SLIDE_RIGHT,
    "SLIDE_UP": TransitionType.SLIDE_UP,
    "SLIDE_DOWN": TransitionType.SLIDE_DOWN,
    "COVER_LEFT": TransitionType.COVER_LEFT,
    "COVER_RIGHT": TransitionType.COVER_RIGHT,
    "COVER_UP": TransitionType.COVER_UP,
    "COVER_DOWN": TransitionType.COVER_DOWN,
    "REVEAL_LEFT": TransitionType.REVEAL_LEFT,
    "REVEAL_RIGHT": TransitionType.REVEAL_RIGHT,
    "REVEAL_UP": TransitionType.REVEAL_UP,
    "REVEAL_DOWN": TransitionType.REVEAL_DOWN,
    "WIPE_LEFT": TransitionType.WIPE_LEFT,
    "WIPE_RIGHT": TransitionType.WIPE_RIGHT,
    "WIPE_UP": TransitionType.WIPE_UP,
    "WIPE_DOWN": TransitionType.WIPE_DOWN,
    "WIPE_UP_LEFT": TransitionType.WIPE_UP_LEFT,
    "WIPE_UP_RIGHT": TransitionType.WIPE_UP_RIGHT,
    "WIPE_DOWN_LEFT": TransitionType.WIPE_DOWN_LEFT,
    "WIPE_DOWN_RIGHT": TransitionType.WIPE_DOWN_RIGHT,
    "SPLIT_HORIZONTAL_OUT": TransitionType.SPLIT_HORIZONTAL_OUT,
    "SPLIT_HORIZONTAL_IN": TransitionType.SPLIT_HORIZONTAL_IN,
    "SPLIT_VERTICAL_OUT": TransitionType.SPLIT_VERTICAL_OUT,
    "SPLIT_VERTICAL_IN": TransitionType.SPLIT_VERTICAL_IN,
    "BLINDS_HORIZONTAL": TransitionType.BLINDS_HORIZONTAL,
    "BLINDS_VERTICAL": TransitionType.BLINDS_VERTICAL,
    "IRIS_OUT": TransitionType.IRIS_OUT,
    "IRIS_IN": TransitionType.IRIS_IN,
    "DIAMOND_OUT": TransitionType.DIAMOND_OUT,
    "DIAMOND_IN": TransitionType.DIAMOND_IN,
    "BOX_OUT": TransitionType.BOX_OUT,
    "BOX_IN": TransitionType.BOX_IN,
    "CLOCK_CW": TransitionType.CLOCK_CW,
    "CLOCK_CCW": TransitionType.CLOCK_CCW,
    "CHECKERBOARD": TransitionType.CHECKERBOARD,
    "ZOOM_IN": TransitionType.ZOOM_IN,
    "ZOOM_OUT": TransitionType.ZOOM_OUT,
    "FLIP_HORIZONTAL": TransitionType.FLIP_HORIZONTAL,
    "FLIP_VERTICAL": TransitionType.FLIP_VERTICAL,
    "PIXELATE": TransitionType.PIXELATE,
}

TransitionEasing = shared.elements_ns.enum("TransitionEasing", is_class=True)

TRANSITION_EASING = {
    "LINEAR": TransitionEasing.LINEAR,
    "EASE_IN": TransitionEasing.EASE_IN,
    "EASE_OUT": TransitionEasing.EASE_OUT,
    "EASE_IN_OUT": TransitionEasing.EASE_IN_OUT,
    "EASE_IN_OUT_CUBIC": TransitionEasing.EASE_IN_OUT_CUBIC,
    "EASE_OUT_BACK": TransitionEasing.EASE_OUT_BACK,
}

_REVERSE_PAIRS = {
    "SLIDE_LEFT": "SLIDE_RIGHT",
    "SLIDE_UP": "SLIDE_DOWN",
    "COVER_LEFT": "COVER_RIGHT",
    "COVER_UP": "COVER_DOWN",
    "REVEAL_LEFT": "REVEAL_RIGHT",
    "REVEAL_UP": "REVEAL_DOWN",
    "WIPE_LEFT": "WIPE_RIGHT",
    "WIPE_UP": "WIPE_DOWN",
    "WIPE_UP_LEFT": "WIPE_DOWN_RIGHT",
    "WIPE_UP_RIGHT": "WIPE_DOWN_LEFT",
    "SPLIT_HORIZONTAL_OUT": "SPLIT_HORIZONTAL_IN",
    "SPLIT_VERTICAL_OUT": "SPLIT_VERTICAL_IN",
    "IRIS_OUT": "IRIS_IN",
    "DIAMOND_OUT": "DIAMOND_IN",
    "BOX_OUT": "BOX_IN",
    "CLOCK_CW": "CLOCK_CCW",
    "ZOOM_IN": "ZOOM_OUT",
}
_REVERSE_MAP = {**_REVERSE_PAIRS, **{v: k for k, v in _REVERSE_PAIRS.items()}}


def reverse_transition_name(name: str) -> str:
    return _REVERSE_MAP.get(name, name)


TRANSITION_TYPE_VALIDATOR = cv.enum(TRANSITION_TYPE, upper=True, space="_")
TRANSITION_EASING_VALIDATOR = cv.enum(TRANSITION_EASING, upper=True, space="_")
