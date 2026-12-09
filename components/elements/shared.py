import esphome.codegen as cg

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
