import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.core import CORE, CoroPriority, coroutine_with_priority

from . import color
from . import element
from . import element_registry
from . import shared

CONF_BETA = "beta"
CONF_CANVAS = "canvas"
CONF_COLORING = "coloring"
CONF_COLOR_SCHEME = "color_scheme"
CONF_COOLING = "cooling"
CONF_COUNT = "count"
CONF_DENSITY = "density"
CONF_DRAW = "draw"
CONF_ELEMENT = "element"
CONF_FORMULA = "formula"
CONF_LENGTH = "length"
CONF_RHO = "rho"
CONF_SIGMA = "sigma"
CONF_SPEED = "speed"
CONF_STRENGTH = "strength"

FractalFormula = shared.elements_ns.enum("FractalFormula", is_class=True)
FRACTAL_FORMULA = {
    "JULIA": FractalFormula.JULIA,
    "MANDELBROT": FractalFormula.MANDELBROT,
    "SIERPINSKI": FractalFormula.SIERPINSKI,
    "TREE": FractalFormula.TREE,
    "NEWTON": FractalFormula.NEWTON,
    "KOCH": FractalFormula.KOCH,
}

FractalColoring = shared.elements_ns.enum("FractalColoring", is_class=True)
FRACTAL_COLORING = {
    "SMOOTH": FractalColoring.SMOOTH,
    "ORBIT_TRAP": FractalColoring.ORBIT_TRAP,
}


# Animation Element

AnimationElement = shared.elements_ns.class_("AnimationElement", element.Element)

ANIMATION_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.Optional(CONF_COLOR_SCHEME): color.COLOR_SCHEME_SCHEMA,
        cv.Optional(CONF_SPEED, default=1.0): shared.finite_float_range(min=0.0),
    }
)


async def animation_element_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if conf := config.get(CONF_COLOR_SCHEME):
        value = await color.color_scheme_to_code(conf)
        cg.add(var.set_color_scheme(value))
    if (conf := config.get(CONF_SPEED)) is not None:
        cg.add(var.set_speed(conf))
    return var


def register_animation(name, cpp_class, *, extra_schema=None, setters=None):
    """Declare and register an AnimationElement subclass with declarative options."""
    cls = shared.elements_ns.class_(cpp_class, AnimationElement)
    schema_fields = {cv.GenerateID(CONF_ID): cv.declare_id(cls)}
    if extra_schema:
        schema_fields.update(extra_schema)
    schema = ANIMATION_ELEMENT_SCHEMA.extend(schema_fields)

    async def to_code(config, component, parent):
        var = await animation_element_to_code(config, component, parent)
        for key, setter in setters or ():
            if (conf := config.get(key)) is not None:
                cg.add(getattr(var, setter)(conf))
        return var

    element_registry.register_element(name, schema, to_code)
    return cls, schema, to_code


# Shader & Simulation Animations

_ANIMATIONS = (
    (
        "meatballs_animation",
        "MetaballsAnimationElement",
        {cv.Optional(CONF_COUNT, default=3): cv.int_range(min=1, max=32)},
        ((CONF_COUNT, "set_count"),),
    ),
    ("plasma_animation", "PlasmaAnimationElement", None, None),
    (
        "ripples_animation",
        "RipplesAnimationElement",
        {cv.Optional(CONF_COUNT, default=8): cv.int_range(min=1, max=32)},
        ((CONF_COUNT, "set_count"),),
    ),
    ("spiral_animation", "SpiralAnimationElement", None, None),
    (
        "voronoi_animation",
        "VoronoiAnimationElement",
        {cv.Optional(CONF_COUNT, default=5): cv.int_range(min=1, max=32)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "interference_animation",
        "InterferenceAnimationElement",
        {cv.Optional(CONF_COUNT, default=3): cv.int_range(min=1, max=12)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "fractal_animation",
        "FractalAnimationElement",
        {
            cv.Optional(CONF_FORMULA, default="julia"): cv.enum(
                FRACTAL_FORMULA, upper=True, space="_"
            ),
            cv.Optional(CONF_COLORING, default="smooth"): cv.enum(
                FRACTAL_COLORING, upper=True, space="_"
            ),
        },
        ((CONF_FORMULA, "set_formula"), (CONF_COLORING, "set_coloring")),
    ),
    (
        "matrix_animation",
        "MatrixAnimationElement",
        {
            cv.Optional(CONF_LENGTH, default=10.0): shared.finite_float_range(min=1.0),
            cv.Optional(CONF_DENSITY, default=0.5): shared.finite_float_range(min=0.0, max=1.0),
        },
        ((CONF_LENGTH, "set_length"), (CONF_DENSITY, "set_density")),
    ),
    (
        "fire_animation",
        "FireAnimationElement",
        {
            cv.Optional(CONF_STRENGTH, default=0.98): shared.finite_float_range(min=0.0, max=5.0),
            cv.Optional(CONF_COOLING, default=0.02): shared.finite_float_range(min=0.0, max=1.0),
        },
        ((CONF_STRENGTH, "set_strength"), (CONF_COOLING, "set_cooling")),
    ),
    ("tunnel_animation", "TunnelAnimationElement", None, None),
    ("wave_animation", "WaveAnimationElement", None, None),
    (
        "stars_animation",
        "StarsAnimationElement",
        {cv.Optional(CONF_DENSITY, default=0.05): shared.finite_float_range(min=0.0, max=1.0)},
        ((CONF_DENSITY, "set_density"),),
    ),
    (
        "lorenz_animation",
        "LorenzAnimationElement",
        {
            cv.Optional(CONF_LENGTH, default=300): cv.int_range(min=10, max=1000),
            cv.Optional(CONF_SIGMA, default=10.0): shared.finite_float_range(min=0.1, max=50.0),
            cv.Optional(CONF_RHO, default=28.0): shared.finite_float_range(min=0.1, max=100.0),
            cv.Optional(CONF_BETA, default=8.0 / 3.0): shared.finite_float_range(min=0.1, max=20.0),
        },
        (
            (CONF_LENGTH, "set_length"),
            (CONF_SIGMA, "set_sigma"),
            (CONF_RHO, "set_rho"),
            (CONF_BETA, "set_beta"),
        ),
    ),
    ("caustics_animation", "CausticsAnimationElement", None, None),
    (
        "clockwork_animation",
        "ClockworkAnimationElement",
        {cv.Optional(CONF_COUNT, default=3): cv.int_range(min=1, max=3)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "frizzle_animation",
        "FrizzleAnimationElement",
        {cv.Optional(CONF_COUNT, default=6): cv.int_range(min=1, max=12)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "spectral_animation",
        "SpectralAnimationElement",
        {cv.Optional(CONF_LENGTH, default=12.0): shared.finite_float_range(min=1.0)},
        ((CONF_LENGTH, "set_length"),),
    ),
    (
        "splatter_animation",
        "SplatterAnimationElement",
        {cv.Optional(CONF_COUNT, default=5): cv.int_range(min=1, max=8)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "shadows_animation",
        "ShadowsAnimationElement",
        {cv.Optional(CONF_COUNT, default=4): cv.int_range(min=1, max=8)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "lavalamp_animation",
        "LavaLampAnimationElement",
        {cv.Optional(CONF_COUNT, default=5): cv.int_range(min=1, max=10)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "kaleidoscope_animation",
        "KaleidoscopeAnimationElement",
        {cv.Optional(CONF_COUNT, default=6): cv.int_range(min=3, max=16)},
        ((CONF_COUNT, "set_count"),),
    ),
    ("morph_animation", "MorphAnimationElement", {}, ()),
    (
        "truchet_animation",
        "TruchetAnimationElement",
        {cv.Optional(CONF_COUNT, default=4): cv.int_range(min=1, max=12)},
        ((CONF_COUNT, "set_count"),),
    ),
    (
        "topo_animation",
        "TopoAnimationElement",
        {cv.Optional(CONF_COUNT, default=5): cv.int_range(min=2, max=12)},
        ((CONF_COUNT, "set_count"),),
    ),
)

for _name, _cpp_class, _extra_schema, _setters in _ANIMATIONS:
    register_animation(
        _name, _cpp_class, extra_schema=_extra_schema, setters=_setters
    )


# Custom Animation Element

CustomAnimationElement = shared.elements_ns.class_(
    "CustomAnimationElement", AnimationElement
)
CustomAnimationElementRef = CustomAnimationElement.operator("ref")

CUSTOM_ANIMATION_ELEMENT_SCHEMA = element.ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(CustomAnimationElement),
        cv.Optional(CONF_SPEED, default=1.0): shared.finite_float_range(min=0.0),
        cv.Optional(CONF_DRAW): cv.lambda_,
    }
)


@coroutine_with_priority(CoroPriority.AUTOMATION)
async def _build_custom_animation_draw(conf, var):
    value = await cg.process_lambda(
        conf,
        [
            (CustomAnimationElementRef, CONF_ELEMENT),
            (shared.CanvasRef, CONF_CANVAS),
            (shared.RectFConstRef, "bounds"),
            (cg.float_, "time"),
        ],
        return_type=cg.void,
    )
    cg.add(var.set_draw(value))


async def custom_animation_to_code(config, component, parent):
    var = await element.element_to_code(config, component, parent)
    if (conf := config.get(CONF_SPEED)) is not None:
        cg.add(var.set_speed(conf))
    if conf := config.get(CONF_DRAW):
        CORE.add_job(_build_custom_animation_draw, conf, var)
    return var


element_registry.register_element(
    "custom",
    CUSTOM_ANIMATION_ELEMENT_SCHEMA,
    custom_animation_to_code,
)
