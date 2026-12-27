"""Trees, rocks and ground cover. Vertex colour red is the wind weight."""
import math
import pathlib
import random
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import bmesh
import bpy
from mathutils import Matrix, Vector, noise
import dlkit as k


def pine(name, seed, height, whorls, per, width, bare):
    rnd = random.Random(seed)
    m = k.Model(name)
    bend = lambda c: .35 * max(0, c.z / height) ** 1.6
    p = bmesh.new()
    rings, sides = [], 8 if whorls > 9 else 5
    for i in range(6):
        u = i / 5
        r = .014 * height * (1 - u) ** .8 + .012 + (.02 * height * math.exp(-u * 26))
        z = -.4 + u * (height + .2)
        rings.append([p.verts.new((r * math.cos(a * math.tau / sides), r * math.sin(a * math.tau / sides), z)) for a in range(sides)])
    for a, b in zip(rings, rings[1:]):
        for i in range(sides):
            p.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
    m.absorb(p, "Bark", wind=bend)
    for w in range(whorls):
        u = w / (whorls - 1)
        z = height * (bare + (1 - bare) * u ** .92)
        L = max(.55, width * (1 - u) ** .7 * rnd.uniform(.72, 1.15)) * (.75 + .25 * min(1, u * 6))
        n = max(3, round(per * (1 - .45 * u)))
        for i in range(n):
            yaw = (i + rnd.random() * .5) * math.tau / n + w * 1.1
            pitch = math.radians(-24 + 52 * u + rnd.uniform(-7, 7))
            d = Vector((math.cos(yaw) * math.cos(pitch), math.sin(yaw) * math.cos(pitch), math.sin(pitch)))
            side = Vector((-math.sin(yaw), math.cos(yaw), rnd.uniform(-.35, .35))).normalized() * L * .56
            o = Vector((0, 0, z))
            tip = o + d * L
            sag = Vector((0, 0, -.10 * L))
            weight = lambda c, d=d: min(1, bend(c) + .45 * max(0, c.x * d.x + c.y * d.y) / width)  # zero at the trunk
            m.card("PineBranch", (o - side, tip - side + sag, tip + side + sag, o + side), weight)
    for i in range(2):
        a = i * math.pi / 2
        s = Vector((math.cos(a), math.sin(a), 0)) * .32
        b, t = Vector((0, 0, height * .90)), Vector((0, 0, height * 1.06))
        m.card("PineBranch", (b - s, t - s, t + s, b + s), bend)
    return m


PINES = [("SM_Pine_A", 3, 11.0, 27, 8, 2.6, .07), ("SM_Pine_B", 8, 7.5, 21, 7, 2.1, .03)]
# name, card, tree height, picture size (m), sideways stretch in the picture; see bake_trees.py
FAR = [("SM_Pine_A_LOD1", "TreeFarA", 11.0, 12.0, 1.9), ("SM_Pine_B_LOD1", "TreeFarB", 7.5, 8.2, 1.65)]


def far_tree(name, card, height, size, stretch):
    """Three upright pictures of the near tree. Flat branch cards would be edge-on, and so invisible, from afar."""
    m = k.Model(name)
    upright(m, card, height, size, stretch)
    return m


def upright(m, card, height, size, stretch, narrow=1):
    for i in range(3):
        a = i * math.pi / 3
        s = Vector((math.cos(a), math.sin(a), 0)) * size / 2 / stretch * narrow
        b, t = Vector((0, 0, -.15)), Vector((0, 0, size - .15))
        m.card(card, (b - s, b + s, t + s, t - s), lambda c: .35 * max(0, c.z / height) ** 1.6)


def puff_normals(ob, height):
    """Point foliage normals outward from the trunk so a tree shades as one soft volume."""
    me = ob.data
    ns = []
    for l in me.loops:
        c = me.vertices[l.vertex_index].co
        ns.append(Vector((c.x, c.y, .35 * height * max(0, c.z / height - .2))).normalized() if Vector((c.x, c.y)).length > .15 else Vector((0, 0, 1)))
    me.normals_split_custom_set([tuple(n) for n in ns])


def boulder(name, asset, lod, slot, size, keep):
    """A scanned stone, scaled to `size` metres long and standing on the ground."""
    with bpy.data.libraries.load(str(k.ROOT / f".build/scans/{asset}/{asset}.blend")) as (src, dst):
        names = [n for n in src.objects if n.startswith(asset)]
        dst.objects = [f"{asset}_LOD{lod}" if f"{asset}_LOD{lod}" in names else sorted(names)[0]]
    ob = dst.objects[0]
    bpy.context.scene.collection.objects.link(ob)
    s = size / max(ob.dimensions)
    zs = [v.co.z for v in ob.data.vertices]
    ob.data.transform(Matrix.Scale(s, 4) @ Matrix.Translation((0, 0, -min(zs))))
    ob.matrix_world = Matrix()
    ob.name = name
    ob.data.materials.clear()
    ob.data.materials.append(k.material(slot))
    for m in list(ob.modifiers):
        ob.modifiers.remove(m)
    ob.modifiers.new("Simplify", "DECIMATE").ratio = keep  # applied by the FBX exporter
    return ob


def cards(name, mat, count, w, h, seed, spread):
    rnd = random.Random(seed)
    m = k.Model(name)
    for i in range(count):
        a = i * math.pi / count + rnd.uniform(-.2, .2)
        s = Vector((math.cos(a), math.sin(a), 0)) * w / 2
        o = Vector((rnd.uniform(-spread, spread), rnd.uniform(-spread, spread), -.02))
        lean = Vector((rnd.uniform(-.12, .12), rnd.uniform(-.12, .12), 0)) * h
        top = Vector((0, 0, h * rnd.uniform(.85, 1.1))) + lean
        m.card(mat, (o - s, o + s, o + s + top, o - s + top), lambda c: max(0, min(1, c.z / h)))
    return m


def up_normals(ob):
    ob.data.normals_split_custom_set([(0, 0, 1)] * len(ob.data.loops))


def task():
    k.reset()
    for s, far in zip(PINES, FAR):
        m = pine(*s)
        upright(m, *far[1:], .82)  # fills the gaps between branches seen edge-on
        ob = m.finish()
        puff_normals(ob, s[2])
        k.export(ob)
    for args in FAR:
        ob = far_tree(*args).finish()
        puff_normals(ob, args[2])
        k.export(ob)
    for args in (("SM_Rock_A", "moon_rock_02", 2, "RockA", 1.2, .5), ("SM_Rock_B", "boulder_01", 3, "RockC", 1.8, .28), ("SM_Rock_C", "rock_09", 3, "RockB", .7, .5)):
        k.export(boulder(*args))
    for args in (("SM_GrassClump", "GrassBlades", 5, .62, .55, 2, .12), ("SM_Shrub", "Shrub", 6, 1.1, 1.0, 4, .14),
                 ("SM_GrassPatch", "GrassBlades", 18, .62, .34, 9, .75), ("SM_GrassPatchFar", "GrassBlades", 12, .8, .36, 9, .75)):
        ob = cards(*args).finish()
        up_normals(ob)
        k.export(ob)
    m = k.Model("SM_Leaf")
    m.card("Shrub", ((-.05, -.03, 0), (.05, -.03, 0), (.05, .03, .012), (-.05, .03, .012)))
    k.export(m.finish())
    m = k.Model("SM_RainStreak")
    m.card("Glass", ((0, -.004, -.35), (0, .004, -.35), (0, .004, .35), (0, -.004, .35)))
    m.card("Glass", ((-.004, 0, -.35), (.004, 0, -.35), (.004, 0, .35), (-.004, 0, .35)))
    k.export(m.finish())
    return "\n".join(f"{o.name} {sum(len(p.vertices) - 2 for p in o.data.polygons)}" for o in bpy.data.objects)


if __name__ == "__main__":
    k.run(task, "nature.log")
