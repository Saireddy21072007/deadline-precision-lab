"""Assemble the exported valley in Blender from layout.json and render the deck view.

This checks scale, handedness and composition. It is a Blender render, not the game.
"""
import json
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import bpy
import dlkit as k
from preview_props import camera, load, render, sky, sun


def terrain_material(far):
    m = bpy.data.materials.new("M_TerrainPreview")
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Roughness"].default_value = .9
    geo = nt.nodes.new("ShaderNodeNewGeometry")

    def tex(name, scale):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(str(k.TEX / f"T_{name}.png"), check_existing=True)
        if scale:
            s = nt.nodes.new("ShaderNodeVectorMath")
            s.operation = "SCALE"
            s.inputs["Scale"].default_value = scale
            nt.links.new(geo.outputs["Position"], s.inputs[0])
            nt.links.new(s.outputs[0], t.inputs["Vector"])
            t.projection, t.projection_blend = "BOX", .3
        else:
            t.image.colorspace_settings.name = "Non-Color"
            t.extension = "EXTEND"
        return t.outputs["Color"]
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    if far:
        vc = nt.nodes.new("ShaderNodeVertexColor")
        vc.layer_name = "Splat"
        nt.links.new(vc.outputs["Color"], sep.inputs[0])
    else:
        nt.links.new(tex("TerrainMask", None), sep.inputs[0])

    def blend(name, near, wide):
        """Average two unrelated scales so neither repeat is visible."""
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs[0].default_value = .55
        c = [i for i in mix.inputs if i.type == "RGBA"]
        nt.links.new(tex(name, near), c[0])
        nt.links.new(tex(name, wide), c[1])
        return next(o for o in mix.outputs if o.type == "RGBA")
    prev = blend("Dirt_D", .22, .031)
    for i, (name, s) in enumerate((("Grass_D", (.15, .0173)), ("Rock_D", (.045, .0061)), ("Snow_D", (.05, .007)))):
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        nt.links.new(sep.outputs[i], mix.inputs[0])
        colour = [s_ for s_ in mix.inputs if s_.type == "RGBA"]
        nt.links.new(prev, colour[0])
        nt.links.new(blend(name, *s), colour[1])
        prev = next(o for o in mix.outputs if o.type == "RGBA")
    nt.links.new(prev, b.inputs["Base Color"])
    # Aerial haze, which the game gets from height fog.
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
    dist, fall, haze, mix = (nt.nodes.new("ShaderNode" + n) for n in ("CameraData", "MapRange", "Emission", "MixShader"))
    fall.inputs[1].default_value, fall.inputs[2].default_value, fall.inputs[4].default_value = 150, 5500, .72
    haze.inputs[0].default_value = (.50, .62, .78, 1)
    haze.inputs[1].default_value = .8
    nt.links.new(dist.outputs["View Distance"], fall.inputs[0])
    nt.links.new(fall.outputs[0], mix.inputs[0])
    nt.links.new(b.outputs[0], mix.inputs[1])
    nt.links.new(haze.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs[0])
    return m


VIEW = "overview" if "overview" in sys.argv else "deck"


def task():
    k.reset()
    L = json.loads((k.ROOT / "RawAssets/Terrain/layout.json").read_text())
    sky(38, 215, .12)
    sun((52, 0, 58), 3.6, .6, (1, .93, .82))
    near, far = terrain_material(False), terrain_material(True)
    for f in sorted(k.MESHES.glob("SM_Terrain_*.fbx")):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(f))
        for o in set(bpy.data.objects) - before:
            o.data.materials.clear()
            o.data.materials.append(far if "Far" in f.name else near)
    # Y is negated because exported meshes are mirrored for Unreal.
    for name, rows in L["foliage"].items():
        src = load(name, (0, 0, -500))
        base = src.scale.copy()
        rot = src.rotation_euler.copy()
        for x, y, z, yaw, s in rows:
            far = math.hypot(x, y)
            if x < -25 or (name in {"SM_GrassClump", "SM_Shrub", "SM_Rock_C"} and far > 110):
                continue
            o = bpy.data.objects.new(name, src.data)
            o.location, o.scale = (x, -y, z), base * s
            o.rotation_euler = (rot.x, rot.y, rot.z - math.radians(yaw))
            bpy.context.scene.collection.objects.link(o)
    for s in L["stations"]:
        x, y = s["x"], -s["y"]
        if s["id"].startswith("robot"):
            for part, z in (("Base", 0), ("Torso", 1.8), ("Head", 3.2)):
                load("SM_Robot_" + part, (x, y, s["ground"] + z / 2), scale=1)
        else:
            load("SM_Plate_Square" if "square" in s["id"] else "SM_Plate_Round", (x, y, s["centre"]), scale=.6)
            load("SM_TargetStand", (x, y, s["centre"]), scale=.6)
    for p in L["props"]:
        load(p["mesh"], (p["x"], -p["y"], p["z"]))
        if p.get("wind"):
            load("SM_Flag", (p["x"], -p["y"], p["z"] + 4.0), -70)
    s = bpy.context.scene
    s.view_settings.exposure = -.3
    eye = L["deck"]["z"] + 1.7
    out = k.ROOT / "Documentation/Assets"
    if VIEW == "deck":
        camera((-1.0, 0, eye), (120, 6, eye - 4), 28)
    else:
        camera((-20, 34, eye + 16), (150, -10, 2), 30)
    render(out / f"valley_{VIEW}.png", (1280, 720), 12)
    return "rendered"


k.run(task, f"preview_{VIEW}.log")
