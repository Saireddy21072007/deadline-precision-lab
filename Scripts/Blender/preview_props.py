"""Render a studio sheet of the exported FBX files, so what is checked is what ships."""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import bpy
from mathutils import Vector
import dlkit as k


def load(name, at=(0, 0, 0), yaw=0, scale=1):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(k.MESHES / f"{name}.fbx"))
    ob = (set(bpy.data.objects) - before).pop()
    for s in ob.material_slots:  # reattach the authored materials by name
        s.material = k.material(s.material.name.split(".")[0].removeprefix("imported_").removeprefix("M_"))
    ob.location = Vector(at) + ob.location
    ob.rotation_euler.z += math.radians(yaw)
    ob.scale = ob.scale * scale
    return ob


def camera(at, to, lens):
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    cam.data.lens = lens
    cam.data.clip_end = 20000
    cam.location = at
    cam.rotation_euler = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(cam)
    bpy.context.scene.camera = cam


def sun(rot, power, angle=2.0, colour=(1, .95, .88)):
    l = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    l.data.energy, l.data.angle, l.data.color = power, math.radians(angle), colour
    l.rotation_euler = [math.radians(a) for a in rot]
    bpy.context.scene.collection.objects.link(l)


def sky(elevation, turn, power):
    """Physical sky with its own sun."""
    w = world((1, 1, 1), power)
    t = w.node_tree.nodes.new("ShaderNodeTexSky")
    t.sun_elevation, t.sun_rotation = math.radians(elevation), math.radians(turn)
    t.sun_disc = False
    b = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
    w.node_tree.links.new(t.outputs[0], b.inputs[0])


def world(colour, power):
    w = bpy.data.worlds.new("W")
    w.use_nodes = True
    b = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
    b.inputs[0].default_value, b.inputs[1].default_value = (*colour, 1), power
    bpy.context.scene.world = w
    return w


def render(path, size=(1600, 900), samples=32):
    s = bpy.context.scene
    s.render.engine = "BLENDER_EEVEE"
    s.eevee.taa_render_samples = samples
    s.render.resolution_x, s.render.resolution_y = size
    s.render.filepath = str(path)
    s.view_settings.view_transform = "AgX"
    bpy.ops.render.render(write_still=True)


def task():
    k.reset()
    world((.50, .54, .58), .8)
    sun((48, 8, 40), 3.0, 6)
    sun((60, 0, -120), .9, 20, (.8, .9, 1))
    for n in ("SM_Instrument_Body", "SM_Instrument_Lens"):
        load(n)
    load("SM_Instrument_Bolt", (-.02, 0, .055))
    camera((-.62, -1.05, .34), (.17, 0, .03), 46)
    out = k.ROOT / "Documentation/Assets"
    render(out / "instrument.png")
    for o in list(bpy.data.objects):
        if o.type in {"MESH", "CAMERA", "EMPTY"}:
            bpy.data.objects.remove(o)
    y = 5.2
    for name, dy, z, extra in (("SM_Plate_Round", 0, 1.6, "SM_TargetStand"), ("SM_Plate_Square", 1.5, 1.6, "SM_TargetStand"),
                               ("SM_Robot_Base", 3.0, 0, None), ("SM_Rock_A", 4.6, 0, None), ("SM_Shrub", 6.0, 0, None),
                               ("SM_GrassClump", 7.0, 0, None), ("SM_Bench", 8.6, 0, None), ("SM_WindMast", 10.4, 0, None)):
        load(name, (0, y - dy, z))
        if extra:
            load(extra, (0, y - dy, z))
        if name == "SM_Robot_Base":
            load("SM_Robot_Torso", (0, y - dy, .90))
            load("SM_Robot_Head", (0, y - dy, 1.60))
        if name == "SM_WindMast":
            load("SM_Flag", (0, y - dy, 4.0), -60)
            load("SM_WindVane", (0, y - dy + .42, 4.75), -60)
            load("SM_AnemometerCups", (0, y - dy - .42, 4.75))
    load("SM_Pine_A", (7, 4.6, 0)); load("SM_Pine_B", (6, 1.0, 0)); load("SM_Shelter", (9, -4.4, 0), 180)
    bpy.ops.mesh.primitive_plane_add(size=80)
    bpy.context.object.data.materials.append(k.material("Dirt"))
    for l in bpy.context.object.data.uv_layers.active.data:
        l.uv = l.uv * 25
    camera((-11.5, 1.5, 3.4), (2, 0, 2.3), 34)
    render(out / "props.png")
    return "rendered"


if __name__ == "__main__":
    k.run(task, "preview_props.log")
