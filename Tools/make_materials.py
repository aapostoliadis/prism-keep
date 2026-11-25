# Builds Prism Keep's master materials into /Game/Prism.
# Run headless:  UnrealEditor-Cmd.exe Game.uproject -run=pythonscript -script=<this file>
# Every material keeps the parameter names the C++ code sets: Color, Roughness (and Rim).
import unreal

PATH = "/Game/Prism"
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty


def node(m, cls, x, y, **props):
    e = MEL.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, a_out, b, b_in):
    if MEL.connect_material_expressions(a, a_out, b, b_in):
        return
    for alt in ("XYZ", "RGB", "Result", "Output"):
        if MEL.connect_material_expressions(a, alt, b, b_in):
            return
    if True:
        raise RuntimeError("could not link %s -> %s.%s" % (a.get_name(), b.get_name(), b_in))


def new_material(name):
    full = "%s/%s" % (PATH, name)
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    m = AT.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("used_with_static_lighting", False)
    return m, full


def surface(m, rim_default):
    """Shared colour graph: Color x large-scale and fine world-space noise, plus a rim term.
    Returns (base colour node, rim emissive node)."""
    col = node(m, unreal.MaterialExpressionVectorParameter, -1400, -200,
               parameter_name="Color", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1400, 100)
    # large patches of slightly lighter and darker colour
    macro = node(m, unreal.MaterialExpressionNoise, -1150, 60,
                 scale=0.012, levels=3, output_min=0.84, output_max=1.12, quality=1)
    link(wp, "", macro, "")
    # fine grain so flat faces never read as plastic
    fine = node(m, unreal.MaterialExpressionNoise, -1150, 260,
                scale=0.35, levels=2, output_min=0.93, output_max=1.05, quality=1)
    link(wp, "", fine, "")
    m1 = node(m, unreal.MaterialExpressionMultiply, -900, -100)
    link(col, "", m1, "A")
    link(macro, "", m1, "B")
    base = node(m, unreal.MaterialExpressionMultiply, -700, -100)
    link(m1, "", base, "A")
    link(fine, "", base, "B")

    # soft rim light (Fresnel) tinted by the surface colour
    fres = node(m, unreal.MaterialExpressionFresnel, -900, 300, exponent=3.2, base_reflect_fraction=0.0)
    rimk = node(m, unreal.MaterialExpressionScalarParameter, -900, 460, parameter_name="Rim", default_value=rim_default)
    r1 = node(m, unreal.MaterialExpressionMultiply, -700, 320)
    link(fres, "", r1, "A")
    link(rimk, "", r1, "B")
    rim = node(m, unreal.MaterialExpressionMultiply, -500, 320)
    link(r1, "", rim, "A")
    link(base, "", rim, "B")
    return base, rim, fine


def make_soft():
    m, full = new_material("M_PrismSoft")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
    base, rim, fine = surface(m, 0.16)
    MEL.connect_material_property(base, "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(rim, "", MP.MP_EMISSIVE_COLOR)
    # subsurface: light glows through leaves, petals and soft bodies in a deeper tone
    sss = node(m, unreal.MaterialExpressionMultiply, -300, 500)
    link(base, "", sss, "A")
    tint = node(m, unreal.MaterialExpressionConstant3Vector, -500, 600, constant=unreal.LinearColor(0.9, 0.62, 0.45, 1.0))
    link(tint, "", sss, "B")
    MEL.connect_material_property(sss, "", MP.MP_SUBSURFACE_COLOR)
    amount = node(m, unreal.MaterialExpressionConstant, -300, 700, r=0.28)
    MEL.connect_material_property(amount, "", MP.MP_OPACITY)
    # roughness with grain
    rough = node(m, unreal.MaterialExpressionScalarParameter, -700, 800, parameter_name="Roughness", default_value=0.7)
    rr = node(m, unreal.MaterialExpressionMultiply, -500, 800)
    link(rough, "", rr, "A")
    link(fine, "", rr, "B")
    MEL.connect_material_property(rr, "", MP.MP_ROUGHNESS)
    spec = node(m, unreal.MaterialExpressionConstant, -300, 900, r=0.42)
    MEL.connect_material_property(spec, "", MP.MP_SPECULAR)
    return m, full


def make_gloss():
    m, full = new_material("M_PrismGloss")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    base, rim, fine = surface(m, 0.22)
    MEL.connect_material_property(base, "", MP.MP_BASE_COLOR)
    MEL.connect_material_property(rim, "", MP.MP_EMISSIVE_COLOR)
    rough = node(m, unreal.MaterialExpressionScalarParameter, -700, 800, parameter_name="Roughness", default_value=0.25)
    MEL.connect_material_property(rough, "", MP.MP_ROUGHNESS)
    # clear coat left unconnected: engine default is a full coat (1.0) at roughness 0.1
    spec = node(m, unreal.MaterialExpressionConstant, -300, 1100, r=0.6)
    MEL.connect_material_property(spec, "", MP.MP_SPECULAR)
    return m, full


def make_glow():
    m, full = new_material("M_PrismGlow")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    col = node(m, unreal.MaterialExpressionVectorParameter, -900, 0,
               parameter_name="Color", default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    boost = node(m, unreal.MaterialExpressionScalarParameter, -900, 250, parameter_name="Boost", default_value=2.2)
    # brighter core facing the camera, softer edge
    fres = node(m, unreal.MaterialExpressionFresnel, -900, 400, exponent=2.0, base_reflect_fraction=0.0)
    inv = node(m, unreal.MaterialExpressionOneMinus, -700, 400)
    link(fres, "", inv, "")
    core = node(m, unreal.MaterialExpressionLinearInterpolate, -500, 400)
    c06 = node(m, unreal.MaterialExpressionConstant, -700, 520, r=0.65)
    c13 = node(m, unreal.MaterialExpressionConstant, -700, 600, r=1.35)
    link(c06, "", core, "A")
    link(c13, "", core, "B")
    link(inv, "", core, "Alpha")
    a = node(m, unreal.MaterialExpressionMultiply, -500, 100)
    link(col, "", a, "A")
    link(boost, "", a, "B")
    b = node(m, unreal.MaterialExpressionMultiply, -300, 100)
    link(a, "", b, "A")
    link(core, "", b, "B")
    MEL.connect_material_property(b, "", MP.MP_EMISSIVE_COLOR)
    return m, full


made = []
for fn in (make_soft, make_gloss, make_glow):
    mat, full = fn()
    MEL.recompile_material(mat)
    EAL.save_asset(full, only_if_is_dirty=False)
    made.append(full)
unreal.log("PRISM_MATERIALS_OK " + " ".join(made))
