"""Rifle, targets, weather instruments, shelter. Run through run_blender.py."""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import bmesh
import bpy
from mathutils import Matrix, Vector
import dlkit as k


def rifle():
    """An unbranded bolt-action precision rifle. The bore runs along X at z = BORE."""
    B = .055
    m = k.Model("SM_Instrument_Body")
    lathe, box = m.lathe, m.box
    # Barrel with a gentle taper, then a three-port muzzle brake.
    lathe("Graphite", [(.10, .0165), (.16, .0165), (.22, .0140), (.70, .0112), (.70, .0045)], (0, 0, B), sides=40)
    lathe("Graphite", [(.695, .0112), (.697, .0165), (.708, .0165), (.708, .0125), (.718, .0125), (.718, .0165), (.734, .0165), (.734, .0125),
                       (.744, .0125), (.744, .0165), (.760, .0165), (.760, .0125), (.770, .0125), (.770, .0165), (.796, .0165), (.800, .0150), (.800, .0050), (.74, .0050)], (0, 0, B), sides=40)
    # Receiver: round, with a flat ejection port on the right.
    lathe("Graphite", [(-.135, .010), (-.135, .0185), (-.128, .0205), (-.040, .0205)], (0, 0, B), sides=40)
    lathe("Graphite", [(.030, .0205), (.098, .0205), (.105, .0180), (.105, .0165)], (0, 0, B), sides=40)
    box("Graphite", (-.005, -.012, B - .001), (.074, .016, .036), .003)
    box("Graphite", (-.005, 0, B - .014), (.074, .036, .010), .002)
    box("Steel", (-.005, .002, B - .006), (.068, .020, .003))
    # Optic rail with cross slots.
    box("Graphite", (-.015, 0, B + .0225), (.215, .0155, .006), .001)
    for i in range(20):
        box("Graphite", (-.1165 + i * .0107, 0, B + .0268), (.0055, .021, .0045), .0008)
    # Chassis: flat-sided fore-end with lightening slots.
    box("Polymer", (.235, 0, B - .026), (.36, .046, .036), .007, segments=3)
    box("Polymer", (.235, 0, B - .0475), (.35, .036, .014), .005)
    for i in range(6):
        for s in (-1, 1):
            box("Rubber", (.105 + i * .052, s * .0226, B - .026), (.036, .002, .012), .0009)
    box("Polymer", (-.030, 0, B - .036), (.20, .044, .044), .007, segments=3)
    # Magazine, trigger guard and trigger.
    box("Graphite", (.028, 0, B - .080), (.074, .024, .066), .004, ("Y", -4))
    box("Graphite", (.031, 0, B - .114), (.078, .027, .007), .002, ("Y", -4))
    for a, b in (((-.018, 0, B - .058), (-.026, 0, B - .088)), ((-.026, 0, B - .088), (-.072, 0, B - .088)), ((-.072, 0, B - .088), (-.084, 0, B - .062))):
        m.rod("Graphite", a, b, .0035, 12)
    m.rod("Steel", (-.046, 0, B - .058), (-.040, 0, B - .070), .0028, 10)
    m.rod("Steel", (-.040, 0, B - .070), (-.043, 0, B - .081), .0025, 10)
    # Pistol grip.
    box("Rubber", (-.106, 0, B - .098), (.044, .030, .092), .011, ("Y", 17), segments=4)
    # Stock: buffer beam, cheek rest, butt and pad.
    box("Polymer", (-.215, 0, B - .030), (.19, .036, .046), .009, segments=3)
    box("Polymer", (-.345, 0, B - .050), (.115, .034, .110), .013, segments=4)
    box("Rubber", (-.285, 0, B + .006), (.150, .038, .026), .011, segments=4)
    for x in (-.32, -.25):
        m.rod("Steel", (x, 0, B - .03), (x, 0, B + .002), .004, 12)
    box("Rubber", (-.412, 0, B - .048), (.022, .038, .128), .009, segments=4)
    # Folded bipod under the fore-end.
    box("Graphite", (.385, 0, B - .060), (.034, .042, .014), .003)
    for s in (-1, 1):
        m.rod("Graphite", (.385, s * .020, B - .066), (.205, s * .025, B - .071), .0055, 16)
        m.rod("Steel", (.205, s * .025, B - .071), (.165, s * .026, B - .072), .0040, 14)
        lathe("Rubber", [(-.012, 0), (-.012, .0075), (.006, .0085), (.010, .004)], (.157, s * .0265, B - .072), sides=16)
    # Action and rail screws.
    for x, y, z in ((-.095, .0222, B - .036), (.045, .0222, B - .036), (.40, .0232, B - .026)):
        for s in (-1, 1):
            lathe("Steel", [(0, .0042), (s * .0012, .0038), (s * .0012, 0)], (x, s * y, z), "Y", 12)
    # Scope: tube, eyepiece, objective, elevation, windage and focus drums, rings.
    A = (-.05, 0, .125)
    lathe("Graphite", [(-.160, .0170), (-.160, .0215), (-.150, .0225), (-.100, .0225), (-.092, .0190), (-.078, .0155), (.055, .0155), (.075, .0190),
                       (.100, .0285), (.165, .0285), (.168, .0265), (.150, .0250)], A)
    lathe("Rubber", [(-.108, .0226), (-.108, .0242), (-.092, .0242), (-.092, .0200)], A)
    lathe("Rubber", [(-.170, .0175), (-.172, .0215), (-.158, .0226), (-.158, .0170)], A)
    box("Graphite", (-.055, 0, .125), (.036, .034, .034), .006, segments=3)
    drum = [(0, .0125), (.004, .0135), (.020, .0135), (.0225, .0115), (.0225, 0)]
    lathe("Graphite", drum, (-.055, 0, .141), "Z", 32)
    lathe("Graphite", drum, (-.055, .016, .125), "Y", 32)
    lathe("Graphite", [(-d, r) for d, r in drum], (-.055, -.016, .125), "Y", 32)
    for x in (-.095, -.005):
        lathe("Graphite", [(-.009, .0155), (-.009, .0195), (.009, .0195), (.009, .0155)], (x, 0, .125))
        box("Graphite", (x, 0, .098), (.018, .024, .036), .003)
        for s in (-1, 1):
            box("Graphite", (x, s * .020, .125), (.016, .007, .012), .0015)
            lathe("Steel", [(0, .0026), (.002, .0026), (.002, 0)], (x, s * .020, .131), "Z", 10)
    k.export(m.finish())

    m = k.Model("SM_Instrument_Lens")
    m.lathe("Glass", [(.146, .0255), (.152, .018), (.155, .009), (.156, 0)], A)
    m.lathe("Glass", [(-.152, 0), (-.153, .009), (-.155, .0175)], A)
    k.export(m.finish())

    m = k.Model("SM_Instrument_Bolt")  # origin on the bore axis; turns about X, then slides back
    m.lathe("Steel", [(-.115, 0), (-.115, .0085), (-.105, .0105), (.048, .0105), (.050, .008), (.050, 0)], sides=32)
    m.lathe("Graphite", [(-.140, 0), (-.140, .0100), (-.134, .0135), (-.118, .0135), (-.115, .0105)], sides=32)
    m.rod("Steel", (-.098, .008, -.002), (-.106, .040, -.020), .0042, 14)
    m.lathe("Graphite", [(-.017, 0), (-.016, .0065), (-.004, .0105), (.010, .0105), (.017, .006), (.018, 0)], (-.108, .054, -.028), "Y", 24)
    k.export(m.finish())


def plates():
    for name, sides in (("SM_Plate_Round", 64), ("SM_Plate_Square", 4)):
        m = k.Model(name)  # half size 0.5; the actor scales it
        if sides == 64:
            m.lathe("PaintWhite", [(-.02, 0), (-.02, .485), (-.012, .5), (.012, .5), (.02, .485), (.02, 0)], sides=64)
        else:
            m.box("PaintWhite", (0, 0, 0), (.04, 1, 1), .012)
        for s in (-1, 1):
            m.lathe("Steel", [(-.030, 0), (-.030, .018), (-.022, .026), (-.018, .026)], (0, s * .28, .36 if sides == 64 else .42), sides=6)
        k.export(m.finish())

    m = k.Model("SM_TargetStand")  # origin at the plate centre; the feet run well below ground
    for s in (-1, 1):
        m.rod("Graphite", (.09, s * .34, .16), (.16, s * .46, -4.0), .032, 20)
        m.rod("Steel", (.03, s * .28, .36), (.09, s * .34, .16), .012)
        m.lathe("PaintOrange", [(-.03, .034), (-.03, .042), (.03, .042), (.03, .034)], (.1005, s * .358, -.45), "Z", 20)
    m.box("Graphite", (.10, 0, .06), (.05, .74, .05), .008)
    m.box("Graphite", (.13, 0, -1.0), (.04, .82, .04), .008)
    m.box("GlowCyan", (.074, 0, .06), (.002, .30, .010))
    k.export(m.finish())

    m = k.Model("SM_Rail")  # one span along Y, tiled by the actor
    for x in (-.11, .11):
        m.box("Steel", (x, 0, 0), (.035, 1, .05), .006)
        m.box("Steel", (x, 0, -.035), (.075, 1, .014))
    m.box("Graphite", (0, 0, -.06), (.42, .14, .04), .008)
    k.export(m.finish())


def robot():
    """A plainly mechanical trainer: rover base, slab torso with a sensor dish, camera-bar head."""
    m = k.Model("SM_Robot_Base")
    m.box("Graphite", (0, 0, .22), (.62, .50, .16), .035, segments=3)
    m.box("PaintOrange", (0, 0, .315), (.44, .34, .05), .014)
    for s in (-1, 1):
        m.box("Rubber", (0, s * .31, .15), (.74, .11, .24), .10, segments=6)
        for x in (-.24, 0, .24):
            m.lathe("Steel", [(-.004, .075), (.006, .075), (.012, .03), (.012, 0)] if s > 0 else [(-.012, 0), (-.012, .03), (-.006, .075), (.004, .075)], (x, s * .366, .15), "Y", 24)
    m.lathe("Steel", [(.33, .10), (.37, .10), (.39, .06), (.86, .055), (.88, .075), (.92, .075)], axis="Z", sides=32)
    for a in range(4):
        d = Vector((math.cos(a * math.pi / 2 + .78), math.sin(a * math.pi / 2 + .78), 0))
        m.rod("Graphite", d * .13 + Vector((0, 0, .35)), d * .065 + Vector((0, 0, .72)), .014)
    k.export(m.finish())

    m = k.Model("SM_Robot_Torso")  # origin at the waist joint
    m.lathe("Graphite", [(0, .08), (.05, .10), (.07, .10)], axis="Z")
    m.box("PaintWhite", (0, 0, .36), (.24, .44, .52), .05, segments=4)
    m.box("Graphite", (0, 0, .36), (.26, .30, .56), .03)
    for s in (-1, 1):
        m.lathe("Graphite", [(0, .085), (.02, .095), (.09, .095), (.11, .075), (.11, 0)] if s > 0 else [(-.11, 0), (-.11, .075), (-.09, .095), (-.02, .095), (0, .085)], (0, s * .22, .52), "Y", 32)
        m.rod("Steel", (0, s * .30, .52), (0, s * .33, .20), .030, 20)
        m.lathe("PaintOrange", [(-.05, .034), (-.04, .044), (.04, .044), (.05, .034)], (0, s * .322, .30), "Z", 24)
        m.box("Graphite", (0, s * .335, .15), (.07, .05, .12), .015)
    # The plate face looks back at the player, toward -X.
    m.lathe("Steel", [(-.165, 0), (-.165, .135), (-.155, .150), (-.12, .150)], (0, 0, .37), sides=48)
    for r in (.045, .09, .135):
        m.lathe("GlowAmber", [(-.1665, r - .003), (-.1665, r + .003)], (0, 0, .37), sides=48)
    m.lathe("Steel", [(.62, .05), (.68, .04), (.70, .04)], axis="Z", sides=24)
    k.export(m.finish())

    m = k.Model("SM_Robot_Head")  # origin at the neck joint
    m.box("PaintWhite", (0, 0, .13), (.20, .30, .15), .035, segments=4)
    m.box("Graphite", (-.08, 0, .13), (.06, .26, .075), .02)
    m.box("GlowCyan", (-.111, 0, .13), (.002, .20, .016))
    m.rod("Steel", (.05, .10, .20), (.05, .10, .36), .005)
    m.lathe("GlowAmber", [(-.008, 0), (0, .010), (.008, 0)], (.05, .10, .365), "Z", 12)
    k.export(m.finish())


def weather():
    m = k.Model("SM_WindMast")
    m.box("Graphite", (0, 0, -.1), (.5, .5, .3), .03)
    m.rod("Steel", (0, 0, 0), (0, 0, 5.0), .045, 24, r2=.03)
    m.rod("Steel", (0, -.42, 4.55), (0, .42, 4.55), .014)
    for s in (-1, 1):
        m.rod("Steel", (0, s * .42, 4.55), (0, s * .42, 4.72), .014)
    for z in (.9, 1.15):
        m.lathe("PaintOrange", [(z, .044), (z, .049), (z + .12, .048), (z + .12, .043)], axis="Z", sides=24)
    m.box("PaintWhite", (0, 0, 1.55), (.16, .24, .32), .02)
    m.box("GlowCyan", (-.0815, 0, 1.60), (.002, .16, .08))
    k.export(m.finish())

    m = k.Model("SM_WindVane")  # pivots about Z; +X points the way the air moves
    m.lathe("Graphite", [(-.02, 0), (-.02, .022), (.04, .022), (.05, 0)], axis="Z", sides=20)
    m.rod("Steel", (-.24, 0, .02), (.26, 0, .02), .007)
    m.lathe("PaintOrange", [(-.34, 0), (-.24, .024), (-.23, 0)], (0, 0, .02), sides=20)
    m.box("PaintOrange", (.25, 0, .04), (.16, .004, .14), .0015)
    k.export(m.finish())

    m = k.Model("SM_AnemometerCups")
    m.lathe("Graphite", [(-.02, 0), (-.02, .02), (.035, .02), (.045, 0)], axis="Z", sides=20)
    for i in range(3):
        r = Matrix.Rotation(i * math.tau / 3, 4, "Z")
        m.rod("Steel", r @ Vector((0, 0, .01)), r @ Vector((.15, 0, .01)), .005, 10)
        p = bmesh.new()
        bmesh.ops.create_uvsphere(p, u_segments=20, v_segments=12, radius=.042)
        bmesh.ops.delete(p, geom=[v for v in p.verts if v.co.y > .001], context="VERTS")
        bmesh.ops.solidify(p, geom=p.faces[:], thickness=.003)
        bmesh.ops.transform(p, matrix=r @ Matrix.Translation((.17, 0, .01)), verts=p.verts)
        m.absorb(p, "PaintOrange")
    k.export(m.finish())

    m = k.Model("SM_Flag")  # hangs from its left edge, streams along +X
    p = bmesh.new()
    bmesh.ops.create_grid(p, x_segments=24, y_segments=14, size=.5)
    bmesh.ops.transform(p, matrix=Matrix.Rotation(math.pi / 2, 4, "X") @ Matrix.Translation((.5, 0, 0)), verts=p.verts)
    bmesh.ops.transform(p, matrix=Matrix.Diagonal((1.3, 1, .8, 1)), verts=p.verts)
    m.absorb(p, "Cloth", wind=lambda c: max(0, min(1, c.x / 1.3)))
    k.export(m.finish())


def rest_bag(m, centre, size):
    """A filled canvas bag: a rounded block with sagging sides, a saddle on top and creases."""
    p = bmesh.new()
    bmesh.ops.create_cube(p, size=2)
    bmesh.ops.subdivide_edges(p, edges=p.edges[:], cuts=15, use_grid_fill=True)
    for v in p.verts:
        n = sum(abs(c) ** 3.6 for c in v.co) ** (1 / 3.6)
        x, y, z = v.co / n
        crease = .018 * math.sin(9 * y + 3 * z) + .014 * math.sin(17 * y - 6 * x) * (1 - abs(z)) + .010 * math.sin(23 * x + 11 * y)
        swell = 1 + crease + .06 * (1 - z) * (1 - y * y)
        z -= .16 * max(0, z) * math.exp(-(y / .32) ** 2)
        v.co = (x * swell * size[0] / 2, y * (1 + crease) * size[1] / 2, max(z, -.9) * size[2] / 2)
    p.normal_update()
    m._place(p, centre, None)
    m.absorb(p, "Polymer", uv_scale=3)


def structures():
    m = k.Model("SM_Bench")
    for i in range(4):
        m.box("Wood", (-.21 + i * .14, 0, 1.0), (.13, 1.9, .045), .006)
    for s in (-1, 1):
        for x in (-.2, .2):
            m.rod("Graphite", (x * .7, s * .75, .98), (x * 1.3, s * .82, -.6), .022)
        m.rod("Steel", (-.2, s * .78, .45), (.2, s * .78, .45), .014)
    rest_bag(m, (.12, 0, 1.08), (.19, .36, .13))  # front rest bag
    rest_bag(m, (-.17, .02, 1.06), (.14, .22, .09))  # rear bag
    k.export(m.finish())

    m = k.Model("SM_Shelter")  # open toward +X, the range
    W, D, H = 7.0, 5.0, 3.0
    for i in range(20):
        m.box("Wood", (-D / 2 + .125 + i * .25, 0, .06), (.235, W, .07), .008)
    for x in (-D / 2 + .1, D / 2 - .1):
        for y in (-W / 2 + .1, 0, W / 2 - .1):
            if x > 0 and y == 0:
                continue
            m.box("Graphite", (x, y, H / 2 - .5), (.12, .12, H + 1.0), .012)
    slope = ("Y", 6)
    m.box("Graphite", (0, 0, H + .12), (D + 1.4, W + .8, .08), .02, slope)
    m.box("Steel", (0, 0, H + .19), (D + 1.5, W + .9, .035), .01, slope)
    for i in range(6):
        m.box("Wood", (0, -W / 2 + .5 + i * (W - 1) / 5, H + .03), (D + 1.0, .08, .13), .008, slope)
    for i in range(12):
        m.box("Wood", (-D / 2 + .06, 0, .22 + i * .205), (.045, W - .3, .19), .008)
    for s in (-1, 1):
        for i in range(5):
            m.box("Wood", (-D / 4 - .2, s * (W / 2 - .1), .22 + i * .205), (D / 2, .045, .19), .008)
    m.box("Graphite", (-1.9, 1.6, .75), (.5, 1.5, 1.35), .03)
    m.box("Rubber", (-1.645, 1.6, 1.12), (.004, 1.1, .30))
    m.box("PaintOrange", (-1.9, -1.9, .42), (.7, 1.1, .62), .03)
    k.export(m.finish())


def task():
    k.reset()
    rifle(); plates(); robot(); weather(); structures()
    return "\n".join(f"{o.name} {sum(len(p.vertices) - 2 for p in o.data.polygons)}" for o in bpy.data.objects)


k.run(task, "props.log")
