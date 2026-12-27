"""Photograph scanned plants straight on to make foliage cards with real leaves and needles."""
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import bpy
import numpy as np
from mathutils import Matrix, Vector
import dlkit as k

SCANS = k.ROOT / ".build/scans"


def flat(name, diff, alpha=None):
    """Colour darkened by nearby occlusion only, so the game's own light does the rest."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    img = nt.nodes.new("ShaderNodeTexImage")
    img.image = diff
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.inputs["Distance"].default_value = .015
    em, out = nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(img.outputs[0], ao.inputs["Color"])
    nt.links.new(ao.outputs["Color"], em.inputs["Color"])
    shader = em.outputs[0]
    if alpha:
        a = nt.nodes.new("ShaderNodeTexImage")
        a.image = alpha
        a.image.colorspace_settings.name = "Non-Color"
        mix, clear = nt.nodes.new("ShaderNodeMixShader"), nt.nodes.new("ShaderNodeBsdfTransparent")
        nt.links.new(a.outputs[0], mix.inputs[0])
        nt.links.new(clear.outputs[0], mix.inputs[1])
        nt.links.new(shader, mix.inputs[2])
        shader = mix.outputs[0]
    nt.links.new(shader, out.inputs[0])
    return m


def append(asset, names):
    path = SCANS / asset / f"{asset}.blend"
    with bpy.data.libraries.load(str(path)) as (src, dst):
        dst.objects = [n for n in src.objects if n in names]
    got = {o.name.split(".")[0]: o for o in dst.objects}
    return [got[n] for n in names]


def image(asset, part):
    return bpy.data.images.load(str(next((SCANS / asset).rglob(f"{asset}_{part}_1k.*"))), check_existing=True)


def shoot(out, copies, centre, size, roll=0):
    """copies: (object, matrix) pairs. The camera looks along +Y."""
    s = bpy.context.scene
    obs = []
    for o, m in copies:
        c = bpy.data.objects.new("c", o.data)
        c.matrix_world = m
        s.collection.objects.link(c)
        obs.append(c)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    cam.data.type, cam.data.ortho_scale = "ORTHO", size
    cam.matrix_world = Matrix.Translation(Vector(centre) + Vector((0, -10, 0))) @ Matrix.Rotation(math.pi / 2, 4, "X") @ Matrix.Rotation(roll, 4, "Z")
    s.collection.objects.link(cam)
    s.camera = cam
    s.render.engine = "BLENDER_EEVEE"
    s.eevee.taa_render_samples = 24
    s.render.film_transparent = True
    s.render.resolution_x = s.render.resolution_y = 1024
    s.view_settings.view_transform = "Standard"
    s.render.image_settings.color_mode = "RGBA"
    s.render.filepath = str(out)
    bpy.ops.render.render(write_still=True)
    for o in obs + [cam]:
        bpy.data.objects.remove(o)
    bleed(out)


def bleed(path):
    """Spread leaf colour under the transparent texels so distant mips have no dark fringe."""
    im = bpy.data.images.load(str(path))
    im.colorspace_settings.name = "Non-Color"
    im.alpha_mode = "CHANNEL_PACKED"
    w, h = im.size
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    a = a.reshape(h, w, 4)
    solid = a[..., 3:] > .5
    levels = [(a[..., :3] * solid, solid.astype(np.float32))]
    while levels[-1][0].shape[0] > 1:
        levels.append(tuple(x.reshape(x.shape[0] // 2, 2, x.shape[1] // 2, 2, -1).sum((1, 3)) for x in levels[-1]))
    fill = levels[-1][0] / np.maximum(levels[-1][1], 1e-6)
    for c, n in reversed(levels[:-1]):
        fill = fill.repeat(2, 0).repeat(2, 1)
        fill = np.where(n > 0, c / np.maximum(n, 1e-6), fill)
    a[..., :3] = np.where(a[..., 3:] > .9, a[..., :3], fill)
    im.pixels.foreach_set(a.ravel())
    im.filepath_raw, im.file_format = str(path), "PNG"
    im.save()


def task():
    k.reset()
    rng = np.random.default_rng(5)
    # A young fir seen from the side has the shape and needles of a mature branch.
    fir = append("fir_sapling", ["fir_sapling_a", "fir_sapling_b"])
    for o in fir:
        o.data.materials[0] = flat("b", image("fir_sapling", "branches_diff"))
        o.data.materials[1] = flat("t", image("fir_sapling", "twigs_diff"), image("fir_sapling", "twigs_alpha"))
    side = Matrix.Diagonal((1.15, .4, 1, 1))  # flattened: branches spread sideways, not up
    shoot(k.TEX / "T_PineBranch_D.png", [(fir[0], side), (fir[1], Matrix.Translation((0, .1, .02)) @ side @ Matrix.Rotation(1.1, 4, "Z"))],
          (0, 0, .64), 1.32, math.pi / 2)

    kinds = ["tall_a", "tall_b", "tall_c", "mid_a", "mid_b", "small_a"]
    grass = append("grass_medium_01", [f"grass_medium_01_{n}_LOD0" for n in kinds])
    green = flat("g", image("grass_medium_01", "diff"), image("grass_medium_01", "alpha"))
    dry = flat("d", image("grass_medium_01", "dry_diff"), image("grass_medium_01", "alpha"))
    copies = []
    for o in grass:
        o.data.materials[0] = green
        d = o.copy()
        d.data = o.data.copy()
        d.data.materials[0] = dry
        for i in range(9):
            m = Matrix.Translation((rng.uniform(-.13, .13), rng.uniform(-.1, .1), 0)) @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z") @ Matrix.Scale(rng.uniform(.75, 1.15), 4)
            copies.append((d if i % 6 == 0 else o, m))
    shoot(k.TEX / "T_GrassBlades_D.png", copies, (0, 0, .175), .36)

    shrub = append("shrub_03", [f"shrub_03_{c}_LOD0" for c in "abcd"])
    leaf = flat("s", image("shrub_03", "diff"), image("shrub_03", "alpha"))
    copies = []
    for o in shrub:
        o.data.materials[0] = leaf
        for i in range(7):
            lean = rng.uniform(-.75, .75)
            m = Matrix.Translation((lean * .06, rng.uniform(-.08, .08), -.01)) @ Matrix.Rotation(lean, 4, "Y") @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z")
            copies.append((o, m))
    shoot(k.TEX / "T_Shrub_D.png", copies, (0, 0, .2), .44)
    return "PineBranch GrassBlades Shrub"


if __name__ == "__main__":
    k.run(task, "cards.log")
