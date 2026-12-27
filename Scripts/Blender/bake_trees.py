"""Photograph the near trees from the side for the upright cards used far away. Run before make_nature."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import bpy
from mathutils import Matrix
import dlkit as k
from bake_cards import shoot
from make_nature import FAR, PINES, pine


def unlit(name, reach):
    """Texture colour only, darker near the trunk where less light gets in."""
    m = bpy.data.materials.new("far_" + name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    new, link = nt.nodes.new, nt.links.new
    img = new("ShaderNodeTexImage")
    img.image = bpy.data.images.load(str(k.TEX / f"T_{name}_D.png"), check_existing=True)
    pos, flat, length, ramp, shade = new("ShaderNodeTexCoord"), new("ShaderNodeVectorMath"), new("ShaderNodeVectorMath"), new("ShaderNodeMapRange"), new("ShaderNodeVectorMath")
    flat.operation, flat.inputs[1].default_value = "MULTIPLY", (1, 1, 0)
    length.operation, shade.operation = "LENGTH", "SCALE"
    ramp.inputs[2].default_value, ramp.inputs[3].default_value, ramp.inputs[4].default_value = reach, .45, 1.1
    em, clear, mix, out = new("ShaderNodeEmission"), new("ShaderNodeBsdfTransparent"), new("ShaderNodeMixShader"), new("ShaderNodeOutputMaterial")
    link(pos.outputs["Object"], flat.inputs[0])
    link(flat.outputs[0], length.inputs[0])
    link(length.outputs["Value"], ramp.inputs[0])
    link(img.outputs["Color"], shade.inputs[0])
    link(ramp.outputs[0], shade.inputs["Scale"])
    link(shade.outputs[0], em.inputs["Color"])
    if name in k.CARDS:
        link(img.outputs["Alpha"], mix.inputs[0])
    else:
        mix.inputs[0].default_value = 1
    link(clear.outputs[0], mix.inputs[1])
    link(em.outputs[0], mix.inputs[2])
    link(mix.outputs[0], out.inputs[0])
    return m


def task():
    k.reset()
    for spec, (_, card, _, size, stretch) in zip(PINES, FAR):
        ob = pine(*spec).finish()
        for i, slot in enumerate(ob.data.materials):
            ob.data.materials[i] = unlit(slot.name[2:], spec[5])
        ob.hide_render = True
        shoot(k.TEX / f"T_{card}_D.png", [(ob, Matrix.Diagonal((stretch, 1, 1, 1)))], (0, 0, size / 2 - .15), size)
    return "TreeFarA TreeFarB"


if __name__ == "__main__":
    k.run(task, "trees.log")
