import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.core as core
from esphome.const import CONF_ID

from . import animation_data
from . import animation_element
from . import element_registry
from . import shared

CONF_MODE = "mode"
CONF_SHAPE = "shape"

# Solid Animation (3D polyhedra)

SolidAnimationElement = shared.elements_ns.class_(
    "SolidAnimationElement", animation_element.AnimationElement
)

SHAPE_DATA = animation_data.SHAPE_DATA

SolidMode = shared.elements_ns.enum("SolidMode", is_class=True)

# 3D solid animation rendering modes:
# - wire: Wireframe rendering showing all edges without occlusion (transparent/see-through).
# - hidden: Wireframe rendering with occluded/back edges hidden behind front faces.
# - solid: Solid filled faces with directional lighting mapped to the color palette.
SOLID_MODE = {
    "WIRE": SolidMode.WIRE,
    "HIDDEN": SolidMode.HIDDEN,
    "SOLID": SolidMode.SOLID,
}

SOLID_ANIMATION_ELEMENT_SCHEMA = animation_element.ANIMATION_ELEMENT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_ID): cv.declare_id(SolidAnimationElement),
        cv.Optional(CONF_SHAPE, default="icosahedron"): cv.one_of(
            *SHAPE_DATA.keys(), lower=True
        ),
        cv.Optional(CONF_MODE, default="wire"): cv.enum(
            SOLID_MODE, upper=True, space="_"
        ),
    }
)

Vec3Struct = shared.elements_ns.struct("Vec3")
EdgeStruct = shared.elements_ns.struct("Edge")
FaceStruct = shared.elements_ns.struct("Face")
FaceEdgesStruct = shared.elements_ns.struct("FaceEdges")


async def solid_animation_to_code(config, component, parent):
    var = await animation_element.animation_element_to_code(config, component, parent)
    shape_name = config[CONF_SHAPE]
    cache = core.CORE.data.setdefault("elements_solid_shapes", {})
    if shape_name not in cache:
        shape = SHAPE_DATA[shape_name]
        if len(shape["verts"]) > 256:
            raise cv.Invalid(
                f"Solid shape '{shape_name}' exceeds uint8 vertex index limit (256)"
            )
        if len(shape["edges"]) > 0xFFFE:
            raise cv.Invalid(
                f"Solid shape '{shape_name}' exceeds uint16 edge index limit (65534)"
            )

        verts = [[float(value) for value in vert] for vert in shape["verts"]]
        verts_id = core.ID(
            f"solid_shape_{shape_name}_verts",
            is_declaration=True,
            type=Vec3Struct,
        )
        verts_array = cg.progmem_array(verts_id, verts)

        edges = [[int(value) for value in edge] for edge in shape["edges"]]
        edges_id = core.ID(
            f"solid_shape_{shape_name}_edges",
            is_declaration=True,
            type=EdgeStruct,
        )
        edges_array = cg.progmem_array(edges_id, edges)

        faces = [[int(value) for value in face] for face in shape["faces"]]
        faces_id = core.ID(
            f"solid_shape_{shape_name}_faces",
            is_declaration=True,
            type=FaceStruct,
        )
        faces_array = cg.progmem_array(faces_id, faces)

        normals = [[float(value) for value in normal] for normal in shape["normals"]]
        normals_id = core.ID(
            f"solid_shape_{shape_name}_normals",
            is_declaration=True,
            type=Vec3Struct,
        )
        normals_array = cg.progmem_array(normals_id, normals)

        face_edges = animation_data.compute_face_edges(shape)
        face_edges_id = core.ID(
            f"solid_shape_{shape_name}_face_edges",
            is_declaration=True,
            type=FaceEdgesStruct,
        )
        face_edges_array = cg.progmem_array(face_edges_id, face_edges)

        cache[shape_name] = (
            verts_array,
            len(verts),
            edges_array,
            len(edges),
            faces_array,
            normals_array,
            face_edges_array,
            len(faces),
        )

    (
        verts_array,
        num_verts,
        edges_array,
        num_edges,
        faces_array,
        normals_array,
        face_edges_array,
        num_faces,
    ) = cache[shape_name]
    cg.add(var.set_points(verts_array, num_verts))
    cg.add(var.set_edges(edges_array, num_edges))
    cg.add(var.set_faces(faces_array, normals_array, num_faces))
    cg.add(var.set_face_edges(face_edges_array, num_faces))
    cg.add(var.set_mode(config[CONF_MODE]))

    return var


element_registry.register_element(
    "solid_animation",
    SOLID_ANIMATION_ELEMENT_SCHEMA,
    solid_animation_to_code,
)

# Black Hole Animation (Gravitational black hole simulation)

animation_element.register_animation(
    "blackhole_animation", "BlackholeAnimationElement"
)
