"""Build every /Game asset and the mountain valley from RawAssets. Runs inside the Unreal Editor.

Runs by itself the first time the project opens. To repeat it, delete
Saved/content-ready.txt and reopen the project, or run:
  Scripts\\Build\\build.ps1 -Import
"""
import json
from pathlib import Path

import unreal

RAW = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "RawAssets"
LEVEL = "/Game/Levels/L_MountainValley"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
SURFACES = ["Bark", "Cloth", "Dirt", "Graphite", "Grass", "PaintOrange", "PaintWhite", "Polymer", "Rock", "RockA", "RockB", "RockC", "Snow", "Steel", "Wood"]
CARDS = {"PineBranch": (1.0, (1, 1, 1, 1)), "TreeFarA": (1.0, (.9, .95, .9, 1)), "TreeFarB": (1.0, (.9, .95, .9, 1)),  # sway, tint
         "GrassBlades": (.45, (.66, .78, .56, 1)), "Shrub": (.5, (.52, .60, .50, 1))}
LOOPS = ("Wind", "Leaves", "Rain", "Insects", "Stream", "MusicMenu")
SPAN = 100.0
TAG = "DeadlineGenerated"
READY = RAW.parent / "Saved/content-ready.txt"


def tools():
    return unreal.AssetToolsHelpers.get_asset_tools()


def import_files(files, folder, options=None):
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        for key, value in dict(filename=str(f), destination_path=folder, destination_name=f.stem,
                               automated=True, replace_existing=True, save=False).items():
            t.set_editor_property(key, value)
        if options:
            t.set_editor_property("options", options)
        tasks.append(t)
    tools().import_asset_tasks(tasks)
    missing = [f.stem for f, t in zip(files, tasks)
               if not t.get_editor_property("imported_object_paths") or not EAL.does_asset_exist(f"{folder}/{f.stem}")]
    if missing:
        raise RuntimeError(f"Import into {folder} failed for: {', '.join(missing)}")


def load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        raise RuntimeError(f"Missing asset {path}")
    return asset


# ---- textures and sound -------------------------------------------------------------

def import_textures():
    files = sorted((RAW / "Textures").glob("T_*.png"))
    import_files(files, "/Game/Textures")
    for f in files:
        t = load(f"/Game/Textures/{f.stem}")
        if f.stem.endswith("_N"):
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            t.set_editor_property("srgb", False)
        elif f.stem.endswith("_ORM") or f.stem == "T_TerrainMask":
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            t.set_editor_property("srgb", False)
        elif f.stem in {f"T_{n}_D" for n in CARDS}:
            # Without this the leaves average away in the distance and trees turn into bare poles.
            t.set_editor_property("do_scale_mips_for_alpha_coverage", True)
            t.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, .35))


def import_audio():
    files = sorted((RAW / "Audio").glob("S_*.wav"))
    import_files(files, "/Game/Audio")
    for f in files:
        if any(tag in f.stem for tag in LOOPS):
            load(f"/Game/Audio/{f.stem}").set_editor_property("looping", True)


# ---- materials ----------------------------------------------------------------------

class Graph:
    """Small wrapper so a material reads as expressions rather than editor calls."""

    def __init__(self, name):
        path = f"/Game/Materials/{name}"
        if EAL.does_asset_exist(path):  # rebuild in place so instances and meshes keep their references
            self.mat = load(path)
            MEL.delete_all_material_expressions(self.mat)
        else:
            self.mat = tools().create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
        self.count = 0

    def node(self, cls, wires=None, **props):
        self.count += 1
        n = MEL.create_material_expression(self.mat, cls, -220 * (1 + self.count % 8), 140 * (self.count // 8))
        for key, value in props.items():
            n.set_editor_property(key, value)
        for pin, source in (wires or {}).items():
            self.link(source, n, pin)
        return n

    @staticmethod
    def link(source, node, pin):
        source, out = source if isinstance(source, tuple) else (source, "")
        if not MEL.connect_material_expressions(source, out, node, pin):
            raise RuntimeError(f"Could not connect {source.get_name()}.{out} to {node.get_name()}.{pin}")

    def out(self, source, prop):
        source, pin = source if isinstance(source, tuple) else (source, "")
        if not MEL.connect_material_property(source, pin, prop):
            raise RuntimeError(f"Could not connect {source.get_name()}.{pin} to {prop}")

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def vector(self, name, value):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value))

    def mul(self, a, b):
        return self.node(unreal.MaterialExpressionMultiply, {"A": a, "B": b})

    def lerp(self, a, b, alpha):
        return self.node(unreal.MaterialExpressionLinearInterpolate, {"A": a, "B": b, "Alpha": alpha})

    def const(self, v):
        return self.node(unreal.MaterialExpressionConstant, r=v)

    def texture(self, name, texture, uv=None, parameter=True):
        kind = unreal.MaterialSamplerType
        sampler = kind.SAMPLERTYPE_NORMAL if texture.endswith("_N") else \
            kind.SAMPLERTYPE_MASKS if texture.endswith(("_ORM", "Mask")) else kind.SAMPLERTYPE_COLOR
        cls = unreal.MaterialExpressionTextureSampleParameter2D if parameter else unreal.MaterialExpressionTextureSample
        props = dict(texture=load(f"/Game/Textures/{texture}"), sampler_type=sampler)
        if parameter:
            props["parameter_name"] = name
        else:  # the terrain needs more textures than there are private samplers
            props["sampler_source"] = unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS
        return self.node(cls, {"UVs": uv} if uv else None, **props)

    def custom(self, code, output, **inputs):
        pins = []
        for name in inputs:
            p = unreal.CustomInput()
            p.set_editor_property("input_name", name)
            pins.append(p)
        size = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 2: unreal.CustomMaterialOutputType.CMOT_FLOAT2,
                3: unreal.CustomMaterialOutputType.CMOT_FLOAT3}[output]
        return self.node(unreal.MaterialExpressionCustom, inputs, code=code, output_type=size, inputs=pins)

    def finish(self):
        MEL.recompile_material(self.mat)
        return self.mat


def wind_collection():
    path = "/Game/Materials/MPC_Wind"
    if EAL.does_asset_exist(path):
        return load(path)
    c = tools().create_asset("MPC_Wind", "/Game/Materials", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    v, s = unreal.CollectionVectorParameter(), unreal.CollectionScalarParameter()
    v.set_editor_property("parameter_name", "WindVector")
    v.set_editor_property("default_value", unreal.LinearColor(0, 3, 0, 0))
    s.set_editor_property("parameter_name", "SimTime")
    s.set_editor_property("default_value", 0.0)
    c.set_editor_property("vector_parameters", [v])
    c.set_editor_property("scalar_parameters", [s])
    return c


def surface_material():
    g = Graph("M_Surface")
    uv = g.mul(g.node(unreal.MaterialExpressionTextureCoordinate), g.scalar("Tiling", 1.0))
    base = g.mul(g.texture("BaseColour", "T_Steel_D", uv), (g.vector("Tint", (1, 1, 1, 1)), ""))
    orm = g.texture("ORM", "T_Steel_ORM", uv)
    g.out(base, MP.MP_BASE_COLOR)
    g.out(g.texture("Normal", "T_Steel_N", uv), MP.MP_NORMAL)
    for pin, prop in (("R", MP.MP_AMBIENT_OCCLUSION), ("G", MP.MP_ROUGHNESS), ("B", MP.MP_METALLIC)):
        g.out((orm, pin), prop)
    g.mat.set_editor_property("used_with_instanced_static_meshes", True)
    return g.finish()


def plain_material():
    g = Graph("M_Plain")
    g.out(g.vector("Tint", (.02, .02, .022, 1)), MP.MP_BASE_COLOR)
    g.out(g.scalar("Roughness", .75), MP.MP_ROUGHNESS)
    g.out(g.scalar("Metallic", 0), MP.MP_METALLIC)
    g.mat.set_editor_property("used_with_instanced_static_meshes", True)
    return g.finish()


def glint_material():
    g = Graph("M_Glint")
    g.mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.out(g.mul(g.vector("Tint", (.16, .91, .82, 1)), g.scalar("Intensity", 8)), MP.MP_EMISSIVE_COLOR)
    g.mat.set_editor_property("used_with_instanced_static_meshes", True)
    return g.finish()


SWAY = """
float speed = length(Wind.xy);
float2 dir = speed > 0.01 ? Wind.xy / speed : float2(1, 0);
float phase = dot(Pos.xy, float2(0.0011, 0.0017));
float slow = sin(Time * (0.9 + speed * 0.05) + phase);
float fast = sin(Time * (4.5 + speed * 0.35) + phase * 23.0 + Pos.z * 0.02);
float lean = speed * (3.2 + 1.7 * slow) + sqrt(speed) * 1.6 * fast;
float w = Weight * Weight;
return float3(dir * lean * w, -abs(lean) * w * 0.18 + fast * w * speed * 0.35) * Amount;
"""


def foliage_material(collection):
    g = Graph("M_Foliage")
    m = g.mat
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("opacity_mask_clip_value", .35)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    tex = g.texture("BaseColour", "T_PineBranch_D")
    # Give each plant its own shade so a forest does not look stamped.
    rand = g.node(unreal.MaterialExpressionPerInstanceRandom)
    shade = g.lerp(g.const(.72), g.const(1.25), rand)
    base = g.mul(g.mul((tex, "RGB"), shade), g.vector("Tint", (1, 1, 1, 1)))
    g.out(base, MP.MP_BASE_COLOR)
    g.out(g.mul(base, g.scalar("Translucency", .55)), MP.MP_SUBSURFACE_COLOR)
    g.out((tex, "A"), MP.MP_OPACITY_MASK)
    # The engine flips normals on back faces; undo it so both sides of a card are lit from above.
    up = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 1, 1))
    g.out(g.mul(up, g.node(unreal.MaterialExpressionTwoSidedSign)), MP.MP_NORMAL)
    g.out(g.scalar("Roughness", .82), MP.MP_ROUGHNESS)
    g.out(g.const(.2), MP.MP_SPECULAR)
    g.out(sway(g, collection), MP.MP_WORLD_POSITION_OFFSET)
    return g.finish()


def sway(g, collection):
    wind = g.node(unreal.MaterialExpressionCollectionParameter, collection=collection, parameter_name="WindVector")
    time = g.node(unreal.MaterialExpressionCollectionParameter, collection=collection, parameter_name="SimTime")
    return g.custom(SWAY, 3, Wind=wind, Time=time, Pos=g.node(unreal.MaterialExpressionWorldPosition),
                    Weight=(g.node(unreal.MaterialExpressionVertexColor), "R"), Amount=g.scalar("SwayAmount", 1.0))


def bark_material(collection):
    """The trunk must bend exactly as its branches do, or they separate."""
    g = Graph("M_Bark")
    orm = g.texture("ORM", "T_Bark_ORM")
    g.out(g.texture("BaseColour", "T_Bark_D"), MP.MP_BASE_COLOR)
    g.out(g.texture("Normal", "T_Bark_N"), MP.MP_NORMAL)
    g.out((orm, "G"), MP.MP_ROUGHNESS)
    g.out(sway(g, collection), MP.MP_WORLD_POSITION_OFFSET)
    g.mat.set_editor_property("used_with_instanced_static_meshes", True)
    return g.finish()


def cloth_material(collection):
    """Flag ripple. The mast actor turns the flag; this only adds the wave."""
    g = Graph("M_Flag")
    g.mat.set_editor_property("two_sided", True)
    wind = g.node(unreal.MaterialExpressionCollectionParameter, collection=collection, parameter_name="WindVector")
    time = g.node(unreal.MaterialExpressionCollectionParameter, collection=collection, parameter_name="SimTime")
    code = """
float speed = length(Wind.xy);
float2 dir = speed > 0.01 ? Wind.xy / speed : float2(1, 0);
float wave = sin(Weight * 9.0 - Time * (3.0 + speed * 1.3)) + 0.4 * sin(Weight * 21.0 - Time * (5.0 + speed * 2.1));
return float3(float2(-dir.y, dir.x) * wave * Weight * min(12.0, 3.0 + speed), 0);
"""
    g.out(g.custom(code, 3, Wind=wind, Time=time, Weight=(g.node(unreal.MaterialExpressionVertexColor), "R")), MP.MP_WORLD_POSITION_OFFSET)
    g.out(g.texture("BaseColour", "T_Cloth_D"), MP.MP_BASE_COLOR)
    g.out(g.texture("Normal", "T_Cloth_N"), MP.MP_NORMAL)
    g.out(g.const(.85), MP.MP_ROUGHNESS)
    return g.finish()


def target_material():
    """Five rings that match the scoring bands. Plate UVs are local metres with V flipped on import."""
    g = Graph("M_Target")
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    args = dict(UV=uv, Square=g.scalar("Square", 0), Show=g.scalar("ShowRings", 1))
    radius = "float2 p = abs(float2(UV.x, UV.y - 1.0)) * 2.0; float r = Square > 0.5 ? max(p.x, p.y) : length(p);"
    paint = g.custom(radius + """
float band = floor(saturate(r) * 5.0);
float3 c = band < 1.0 ? float3(0.85, 0.20, 0.03) : fmod(band, 2.0) > 0.5 ? float3(0.80, 0.79, 0.74) : float3(0.035, 0.045, 0.055);
float edge = abs(frac(r * 5.0 + 0.5) - 0.5) / max(fwidth(r * 5.0), 1e-4);
c = lerp(float3(0.42, 0.43, 0.44), c, saturate(edge));
return Show > 0.5 && r < 1.0 ? c : float3(0.72, 0.71, 0.67);
""", 3, **args)
    lit = g.custom(radius + " return smoothstep(0.90, 0.94, r) * (1.0 - smoothstep(0.97, 1.0, r)) * Sensor;", 1,
                   UV=uv, Square=args["Square"], Sensor=g.scalar("Sensor", 0))
    orm = g.texture("ORM", "T_PaintWhite_ORM")
    g.out(g.mul(paint, g.texture("Wear", "T_PaintWhite_D")), MP.MP_BASE_COLOR)
    g.out(g.mul(g.vector("SensorTint", (.1, 1, .75, 1)), g.mul(lit, g.const(14))), MP.MP_EMISSIVE_COLOR)
    g.out(g.texture("Normal", "T_PaintWhite_N"), MP.MP_NORMAL)
    g.out((orm, "G"), MP.MP_ROUGHNESS)
    g.out((orm, "B"), MP.MP_METALLIC)
    return g.finish()


def terrain_material(name, far):
    g = Graph(name)
    pos = g.node(unreal.MaterialExpressionWorldPosition)

    def plane(axes, metres):
        mask = g.node(unreal.MaterialExpressionComponentMask, {"": pos}, r="X" in axes, g="Y" in axes, b="Z" in axes, a=False)
        return g.mul(mask, g.const(1 / (metres * SPAN)))

    def two_scales(tex, near, wide, axes="XY"):
        return g.lerp(g.texture("", tex, plane(axes, near), False), g.texture("", tex, plane(axes, wide), False), g.const(.55))

    nrm = g.node(unreal.MaterialExpressionVertexNormalWS)
    side = g.custom("float2 a = pow(abs(N.xy), 4); return a.x / max(a.x + a.y, 1e-4);", 1, N=nrm)
    rock = g.lerp(two_scales("T_Rock_D", 22, 160, "XZ"), two_scales("T_Rock_D", 22, 160, "YZ"), side)
    # Cooler, greyer stone with deeper cracks than the scan, which carries a lot of yellow lichen.
    rock = g.custom("float l = dot(C, float3(0.3, 0.59, 0.11)); float3 k = lerp(l.xxx, C, 0.45) * float3(0.96, 0.98, 1.04); return k * lerp(0.55, 1.15, saturate(l * 3.6));", 3, C=rock)
    if far:
        splat = g.node(unreal.MaterialExpressionVertexColor)
    else:
        splat = g.node(unreal.MaterialExpressionTextureSample, texture=load("/Game/Textures/T_TerrainMask"),
                       sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    c = g.mul(two_scales("T_Dirt_D", 2.2, 17), g.const(.72))
    # Ragged edges between grass and soil, and broad drifts of tone so the valley floor is not one flat green.
    noise = g.texture("", "T_Dirt_D", plane("XY", 9), False)
    turf = g.custom("return saturate((R - 0.5) * 2.4 + 0.5 + (dot(Noise, 0.333) - 0.28) * 3.0 * (1 - abs(R * 2 - 1)));", 1, R=(splat, "R"), Noise=noise)
    drift = g.texture("", "T_Grass_D", plane("XY", 310), False)
    tone = g.custom("float v = saturate((dot(Drift, 0.333) - 0.12) * 5.0); return lerp(float3(0.72, 0.90, 0.62), float3(1.12, 1.18, 0.86), v);", 3, Drift=drift)
    c = g.lerp(c, g.mul(two_scales("T_Grass_D", 6.5, 58), tone), turf)
    c = g.lerp(c, rock, (splat, "G"))
    c = g.lerp(c, g.texture("", "T_Snow_D", plane("XY", 20), False), (splat, "B"))
    g.out(c, MP.MP_BASE_COLOR)
    g.out(g.lerp(g.const(.93), g.const(.62), (splat, "B")), MP.MP_ROUGHNESS)
    g.out(g.const(.25), MP.MP_SPECULAR)
    # Bend the smooth terrain normal in world space, along the same planes the colours are projected on.
    g.mat.set_editor_property("tangent_space_normal", False)
    ground = g.texture("", "T_Grass_N", plane("XY", 6.5), False)
    detail = dict(G=ground, X=g.texture("", "T_Rock_N", plane("XZ", 22), False), Y=g.texture("", "T_Rock_N", plane("YZ", 22), False),
                  XW=g.texture("", "T_Rock_N", plane("XZ", 190), False), YW=g.texture("", "T_Rock_N", plane("YZ", 190), False))
    g.out(g.custom("""
float2 x = X.xy + 1.6 * XW.xy, y = Y.xy + 1.6 * YW.xy;
float3 rock = lerp(float3(x.x, 0, x.y), float3(0, y.x, y.y), Side);
float3 bend = lerp(float3(G.xy, 0), rock, Mask);
return normalize(N + bend * 0.8);
""", 3, N=nrm, Side=side, Mask=(splat, "G"), **detail), MP.MP_NORMAL)
    return g.finish()


def instance(name, parent, textures=None, scalars=None, vectors=None):
    path = f"/Game/Materials/{name}"
    mi = load(path) if EAL.does_asset_exist(path) else \
        tools().create_asset(name, "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, parent)
    for key, value in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, key, load(f"/Game/Textures/{value}"))
    for key, value in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, key, value)
    for key, value in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(*value))
    MEL.update_material_instance(mi)
    return mi


def build_materials():
    """Return material slot name -> material for the slots authored in Blender."""
    wind = wind_collection()
    surface, plain, glint, foliage = surface_material(), plain_material(), glint_material(), foliage_material(wind)
    target_material()
    slots = {f"M_{n}": instance(f"MI_{n}", surface, dict(BaseColour=f"T_{n}_D", Normal=f"T_{n}_N", ORM=f"T_{n}_ORM")) for n in SURFACES}
    slots["M_Bark"], slots["M_Cloth"] = bark_material(wind), cloth_material(wind)
    slots.update({f"M_{n}": instance(f"MI_{n}", foliage, dict(BaseColour=f"T_{n}_D"), dict(SwayAmount=sway_by), dict(Tint=tint)) for n, (sway_by, tint) in CARDS.items()})
    slots["M_GlowCyan"] = instance("MI_GlowCyan", glint, None, dict(Intensity=6), dict(Tint=(.10, .75, 1, 1)))
    slots["M_GlowAmber"] = instance("MI_GlowAmber", glint, None, dict(Intensity=6), dict(Tint=(1, .45, .08, 1)))
    slots["M_Rubber"] = instance("MI_Rubber", plain)
    slots["M_Glass"] = instance("MI_Glass", plain, None, dict(Roughness=.04, Metallic=.6), dict(Tint=(.05, .10, .13, 1)))
    slots["M_Rain"] = instance("MI_Rain", glint, None, dict(Intensity=.35), dict(Tint=(.55, .62, .70, 1)))
    slots["M_Terrain"] = terrain_material("M_Terrain", False)
    slots["M_TerrainFar"] = terrain_material("M_TerrainFar", True)
    return slots


# ---- meshes -------------------------------------------------------------------------

def import_meshes(slots):
    # The newer importer ignores FbxImportUI, so use the classic one where the switch exists.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    ui = unreal.FbxImportUI()
    for key, value in dict(import_mesh=True, import_as_skeletal=False, import_animations=False, import_materials=False, import_textures=False,
                           mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH, automated_import_should_detect_type=False).items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("static_mesh_import_data")
    for key, value in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
                           normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                           vertex_color_import_option=unreal.VertexColorImportOption.REPLACE).items():
        data.set_editor_property(key, value)
    files = sorted((RAW / "Meshes").glob("SM_*.fbx"))
    import_files(files, "/Game/Meshes", ui)

    unknown = set()
    for f in files:
        mesh = load(f"/Game/Meshes/{f.stem}")
        for i, slot in enumerate(mesh.get_editor_property("static_materials")):
            name = str(slot.get_editor_property("material_slot_name"))
            name = "M_" + name[3:] if name.startswith("MI_") else name  # a slot added by an earlier import
            if f.stem == "SM_RainStreak":
                name = "M_Rain"
            if name in slots:
                mesh.set_material(i, slots[name])
            else:
                unknown.add(f"{f.stem}:{name}")
        if f.stem.startswith(("SM_Terrain", "SM_Bench", "SM_Shelter", "SM_Rock", "SM_Plate")):
            mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if unknown:
        raise RuntimeError(f"Material slots without a material: {sorted(unknown)}")

    size = load("/Game/Meshes/SM_Plate_Round").get_bounding_box()
    width = size.max.y - size.min.y
    if abs(width - SPAN) > 1:
        raise RuntimeError(f"Mesh scale is wrong: the unit plate is {width:.2f} units wide, expected {SPAN}")
    # Every ground tile must sit exactly where the layout expects it, which rules out mirrored or swapped axes.
    x0, y0, side = -600, -1000, 400
    for f in sorted((RAW / "Meshes").glob("SM_Terrain_[0-9][0-9].fbx")):
        tx, ty = int(f.stem[-2]), int(f.stem[-1])
        box = load(f"/Game/Meshes/{f.stem}").get_bounding_box()
        want = (x0 + tx * side, y0 + ty * side, x0 + (tx + 1) * side, y0 + (ty + 1) * side)
        got = (box.min.x, box.min.y, box.max.x, box.max.y)
        if any(abs(g - w * SPAN) > SPAN for g, w in zip(got, want)):
            raise RuntimeError(f"{f.stem} landed at {got}, expected {[w * SPAN for w in want]}: FBX axes were converted differently")

    lods = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for tree, far in (("SM_Pine_A", "M_TreeFarA"), ("SM_Pine_B", "M_TreeFarB")):
        mesh = load(f"/Game/Meshes/{tree}")
        if lods.set_lod_from_static_mesh(mesh, 1, load(f"/Game/Meshes/{tree}_LOD1"), 0, True) < 0:
            raise RuntimeError(f"Could not add the distant version of {tree}")
        # The copied section points at the first slot, which is bark, so point it at the tree picture.
        used = [s.get_editor_property("material_interface") for s in mesh.get_editor_property("static_materials")]
        index = used.index(slots[far]) if slots[far] in used else mesh.get_material_index(mesh.add_material(slots[far]))
        lods.set_lod_material_slot(mesh, index, 1, 0)
        if lods.get_lod_material_slot(mesh, 1, 0) != index:
            raise RuntimeError(f"Could not set the distant material of {tree}")


# ---- level --------------------------------------------------------------------------

def build_level():
    layout = json.loads((RAW / "Terrain/layout.json").read_text())
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    exists = EAL.does_asset_exist(LEVEL)
    if not (levels.load_level(LEVEL) if exists else levels.new_level(LEVEL)):
        raise RuntimeError(f"Could not open {LEVEL}")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if exists:  # replace what an earlier run placed and keep anything added by hand
        for a in actors.get_all_level_actors():
            if TAG in [str(t) for t in a.get_editor_property("tags")]:
                actors.destroy_actor(a)

    def place(what, x, y, z, yaw=0.0, label=None):
        at, turn = unreal.Vector(x * SPAN, y * SPAN, z * SPAN), unreal.Rotator(0, 0, yaw)
        spawn = actors.spawn_actor_from_class if isinstance(what, type) else actors.spawn_actor_from_object
        a = spawn(what, at, turn)
        if a is None:
            raise RuntimeError(f"Could not place {label or what}")
        a.set_editor_property("tags", [unreal.Name(TAG)])
        if label:
            a.set_actor_label(label)
        return a

    for f in sorted((RAW / "Meshes").glob("SM_Terrain_*.fbx")):
        a = place(load(f"/Game/Meshes/{f.stem}"), 0, 0, 0, label=f.stem)
        a.static_mesh_component.set_editor_property("cast_shadow", not f.stem.endswith("Far"))
    for i, p in enumerate(layout["props"]):
        if p.get("wind"):
            place(unreal.DeadlineWindMast, p["x"], p["y"], p["z"], p["yaw"], f"WindMast_{i}")
        else:
            place(load(f"/Game/Meshes/{p['mesh']}"), p["x"], p["y"], p["z"], p["yaw"], p["mesh"])

    cull = {"SM_GrassClump": 130, "SM_GrassPatch": 150, "SM_GrassPatchFar": 750, "SM_Rock_C": 220, "SM_Shrub": 320, "SM_Rock_A": 1200, "SM_Rock_B": 1200, "SM_Pine_A": 2200, "SM_Pine_B": 2200}
    solid = {"SM_Rock_A", "SM_Rock_B"}
    for name, rows in layout["foliage"].items():
        a = place(unreal.DeadlineScatter, 0, 0, 0, label=f"Scatter_{name[3:]}")
        spots = [unreal.Transform(unreal.Vector(x * SPAN, y * SPAN, z * SPAN), unreal.Rotator(0, 0, yaw), unreal.Vector(s, s, s))
                 for x, y, z, yaw, s in rows]
        a.fill(load(f"/Game/Meshes/{name}"), spots, cull[name] * SPAN, name in solid, not name.startswith("SM_Grass") and name != "SM_Rock_C")

    place(unreal.DeadlineEnvironment, 0, 0, 0, label="Environment")
    place(unreal.PlayerStart, -1.2, 0, layout["deck"]["z"] + 1.0, label="PlayerStart")


def main():
    steps = 5
    READY.unlink(missing_ok=True)
    with unreal.ScopedSlowTask(steps, "Building DEADLINE content") as task:
        task.make_dialog(False)
        for label, step in (("textures", import_textures), ("audio", import_audio)):
            task.enter_progress_frame(1, f"Importing {label}")
            step()
        task.enter_progress_frame(1, "Building materials")
        slots = build_materials()
        task.enter_progress_frame(1, "Importing meshes")
        import_meshes(slots)
        # Save assets before the level so a failed level build can be repeated cheaply.
        if not EAL.save_directory("/Game", False, True):
            raise RuntimeError("Some imported assets could not be saved. Close other programs using the project folder and retry")
        task.enter_progress_frame(1, "Assembling the valley")
        build_level()
        if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
            raise RuntimeError("The valley was built but could not be saved")
    READY.parent.mkdir(exist_ok=True)
    READY.write_text("Written after a complete content import. Delete it to import again.\n")
    unreal.log("DEADLINE content is ready. Press Play.")


if __name__ == "__main__":
    main()
