"""Shared modelling helpers for DEADLINE.

Author in Unreal axes (X forward, Y right, Z up) and spans (1 span = 1 m).
export() mirrors Y because Unreal's FBX import flips it back.
"""
import math
import pathlib
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.append(str(ROOT / "Scripts/Assets"))
import strip_paths  # noqa: E402

MESHES = ROOT / "RawAssets/Meshes"
TEX = ROOT / "RawAssets/Textures"
GLOW = {"GlowCyan": (0.10, 0.75, 1.0), "GlowAmber": (1.0, 0.45, 0.08)}
CARDS = {"PineBranch", "GrassBlades", "Shrub", "TreeFarA", "TreeFarB"}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def material(name):
    m = bpy.data.materials.get("M_" + name)
    if m and m.get("authored"):
        return m
    if m:  # an FBX import brought a texture-less copy
        m.name = "imported_" + name
    m = bpy.data.materials.new("M_" + name)
    m["authored"] = True
    m.use_nodes = True
    nt = m.node_tree
    b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")

    def tex(suffix, data):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(str(TEX / f"T_{name}_{suffix}.png"), check_existing=True)
        if data:
            n.image.colorspace_settings.name = "Non-Color"
        return n
    if name in GLOW:
        b.inputs["Emission Color"].default_value = (*GLOW[name], 1)
        b.inputs["Emission Strength"].default_value = 6
    elif name == "Glass":
        b.inputs["Base Color"].default_value = (.05, .10, .13, 1)
        b.inputs["Roughness"].default_value = .03
        b.inputs["Metallic"].default_value = .6
    elif name == "Rubber":
        b.inputs["Base Color"].default_value = (.02, .02, .022, 1)
        b.inputs["Roughness"].default_value = .75
    else:
        d = tex("D", False)
        nt.links.new(d.outputs["Color"], b.inputs["Base Color"])
        if name in CARDS:
            nt.links.new(d.outputs["Alpha"], b.inputs["Alpha"])
            b.inputs["Roughness"].default_value = .8
            # Blender flips normals on back faces; undo it so both sides of a leaf are lit from above.
            geo, sign, fix = nt.nodes.new("ShaderNodeNewGeometry"), nt.nodes.new("ShaderNodeMapRange"), nt.nodes.new("ShaderNodeVectorMath")
            sign.inputs[3].default_value, sign.inputs[4].default_value = 1, -1
            fix.operation = "SCALE"
            nt.links.new(geo.outputs["Backfacing"], sign.inputs[0])
            nt.links.new(geo.outputs["Normal"], fix.inputs[0])
            nt.links.new(sign.outputs[0], fix.inputs["Scale"])
            nt.links.new(fix.outputs[0], b.inputs["Normal"])
        else:
            sep = nt.nodes.new("ShaderNodeSeparateColor")
            nt.links.new(tex("ORM", True).outputs["Color"], sep.inputs[0])
            nt.links.new(sep.outputs[1], b.inputs["Roughness"])
            nt.links.new(sep.outputs[2], b.inputs["Metallic"])
            # Stored normals are DirectX style; Blender expects green pointing up.
            split, join, inv = nt.nodes.new("ShaderNodeSeparateColor"), nt.nodes.new("ShaderNodeCombineColor"), nt.nodes.new("ShaderNodeMath")
            inv.operation, inv.inputs[0].default_value = "SUBTRACT", 1
            nt.links.new(tex("N", True).outputs["Color"], split.inputs[0])
            nt.links.new(split.outputs[0], join.inputs[0])
            nt.links.new(split.outputs[1], inv.inputs[1])
            nt.links.new(inv.outputs[0], join.inputs[1])
            nt.links.new(split.outputs[2], join.inputs[2])
            nm = nt.nodes.new("ShaderNodeNormalMap")
            nt.links.new(join.outputs[0], nm.inputs["Color"])
            nt.links.new(nm.outputs[0], b.inputs["Normal"])
    return m


class Model:
    """Collects parts into one mesh with one slot per material."""

    def __init__(self, name):
        self.name, self.bm, self.mats = name, bmesh.new(), []
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.col = self.bm.loops.layers.float_color.new("Wind")

    def _slot(self, mat):
        if mat not in self.mats:
            self.mats.append(mat)
        return self.mats.index(mat)

    def absorb(self, part, mat, uv_scale=1.0, wind=None, box_uv=True, smooth=True):
        slot = self._slot(mat)
        part.normal_update()
        uv = part.loops.layers.uv.verify()
        for f in part.faces:
            f.material_index, f.smooth = slot, smooth
            if box_uv:
                a = max(range(3), key=lambda i: abs(f.normal[i]))
                i, j = ((1, 2), (0, 2), (0, 1))[a]
                for l in f.loops:
                    l[uv].uv = (l.vert.co[i] * uv_scale, l.vert.co[j] * uv_scale)
        verts = {v: self.bm.verts.new(v.co) for v in part.verts}
        for f in part.faces:
            g = self.bm.faces.new([verts[v] for v in f.verts])
            g.material_index, g.smooth = f.material_index, f.smooth
            for a, b in zip(f.loops, g.loops):
                b[self.uv].uv = a[uv].uv
                w = wind(a.vert.co) if wind else 0
                b[self.col] = (w, w, w, 1)
        for e in part.edges:
            if not e.smooth:
                n = self.bm.edges.get([verts[v] for v in e.verts])
                if n:
                    n.smooth = False
        part.free()

    def box(self, mat, centre, size, bevel=0.0, rot=None, segments=2, **kw):
        p = bmesh.new()
        bmesh.ops.create_cube(p, size=1, matrix=Matrix.Diagonal((*size, 1)))
        if bevel:
            bmesh.ops.bevel(p, geom=p.edges[:], offset=bevel, segments=segments, profile=.7, affect="EDGES")
        self._place(p, centre, rot)
        sharpen(p, 50)
        self.absorb(p, mat, **kw)

    def lathe(self, mat, profile, origin=(0, 0, 0), axis="X", sides=48, sharp=30, **kw):
        """Revolve (distance along axis, radius) pairs."""
        p = bmesh.new()
        rings = []
        for d, r in profile:
            if r < 1e-6:
                rings.append([p.verts.new((d, 0, 0))])
            else:
                rings.append([p.verts.new((d, r * math.cos(k * math.tau / sides), r * math.sin(k * math.tau / sides))) for k in range(sides)])
        for a, b in zip(rings, rings[1:]):
            for k in range(sides):
                q = (k + 1) % sides
                f = [a[k % len(a)], a[q % len(a)], b[q % len(b)], b[k % len(b)]]
                f = list(dict.fromkeys(f))
                if len(f) > 2:
                    p.faces.new(f)
        bmesh.ops.recalc_face_normals(p, faces=p.faces)
        self._place(p, origin, {"X": None, "Y": Matrix.Rotation(math.pi / 2, 4, "Z"), "Z": Matrix.Rotation(-math.pi / 2, 4, "Y")}[axis])
        sharpen(p, sharp)
        self.absorb(p, mat, **kw)

    def rod(self, mat, a, b, r, sides=16, **kw):
        a, b = Vector(a), Vector(b)
        p = bmesh.new()
        bmesh.ops.create_cone(p, cap_ends=True, segments=sides, radius1=r, radius2=kw.pop("r2", r), depth=(b - a).length)
        self._place(p, (a + b) / 2, Vector((0, 0, 1)).rotation_difference(b - a).to_matrix().to_4x4())
        sharpen(p, 50)
        self.absorb(p, mat, **kw)

    def card(self, mat, corners, wind=None):
        p = bmesh.new()
        f = p.faces.new([p.verts.new(c) for c in corners])
        uv = p.loops.layers.uv.verify()
        for l, c in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
            l[uv].uv = c
        self.absorb(p, mat, wind=wind, box_uv=False)

    @staticmethod
    def _place(p, centre, rot):
        m = Matrix.Translation(centre)
        if rot is not None:
            m = m @ (rot if isinstance(rot, Matrix) else Matrix.Rotation(math.radians(rot[1]), 4, rot[0]))
        bmesh.ops.transform(p, matrix=m, verts=p.verts)

    def finish(self):
        bmesh.ops.transform(self.bm, matrix=Matrix.Scale(-1, 4, (0, 1, 0)), verts=self.bm.verts)
        bmesh.ops.reverse_faces(self.bm, faces=self.bm.faces)
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for m in self.mats:
            me.materials.append(material(m))
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        return ob


def sharpen(p, degrees):
    p.normal_update()
    for e in p.edges:
        if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(degrees):
            e.smooth = False


def export(ob):
    MESHES.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=str(MESHES / f"{ob.name}.fbx"), use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", colors_type="LINEAR", use_tspace=False, add_leaf_bones=False,
                             bake_anim=False, path_mode="STRIP")
    strip_paths.strip(MESHES / f"{ob.name}.fbx")


def run(task, log_name):
    """The Store build of Blender detaches from the console, so report through a log file."""
    import traceback
    log = ROOT / ".build" / log_name
    log.parent.mkdir(exist_ok=True)
    try:
        text = "OK\n" + (task() or "")
    except Exception:
        text = "FAILED\n" + traceback.format_exc()
    log.write_text(text)
