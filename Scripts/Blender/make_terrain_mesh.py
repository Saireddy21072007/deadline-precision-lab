"""Cut the shaped height grid into tiles and export them with the distant ring."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import bpy
import numpy as np
import dlkit as k

STEP = 100  # cells per tile edge


def build(name, verts, faces, uv, normals=None, colour=None, mat="M_Terrain"):
    me = bpy.data.meshes.new(name)
    v = verts.copy()
    v[:, 1] *= -1  # undone by Unreal's FBX import
    me.from_pydata(v.tolist(), [], faces[:, ::-1].tolist())
    layer = me.uv_layers.new(name="UVMap")
    idx = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", idx)
    layer.data.foreach_set("uv", uv[idx].astype(np.float32).ravel())
    me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    if normals is not None:  # shared normals keep tile seams invisible
        n = normals.copy()
        n[:, 1] *= -1
        me.normals_split_custom_set_from_vertices(n.tolist())
    if colour is not None:  # splat weights; the mask image does not reach this far
        a = me.color_attributes.new("Splat", "FLOAT_COLOR", "CORNER")
        a.data.foreach_set("color", np.c_[colour, np.ones(len(colour))][idx].astype(np.float32).ravel())
    me.materials.append(bpy.data.materials.get(mat) or bpy.data.materials.new(mat))
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    k.export(ob)
    return len(faces) * 2


def grid_faces(nx, ny, wrap=False):
    i, j = np.meshgrid(np.arange(nx if wrap else nx - 1), np.arange(ny - 1), indexing="ij")
    i, j = i.ravel(), j.ravel()
    a, b = i * ny + j, ((i + 1) % nx) * ny + j
    return np.stack([a, b, b + 1, a + 1], 1)


def task():
    k.reset()
    d = np.load(k.ROOT / "RawAssets/Terrain/terrain.npz")
    H, x0, y0, c = d["H"], float(d["x0"]), float(d["y0"]), float(d["cell"])
    n = H.shape[0]
    gx, gy = np.gradient(H, c)
    N = np.stack([-gx, -gy, np.ones_like(H)], -1)
    N /= np.linalg.norm(N, axis=-1, keepdims=True)
    tris = 0
    for tx in range((n - 1) // STEP):
        for ty in range((n - 1) // STEP):
            I, J = np.meshgrid(np.arange(tx * STEP, (tx + 1) * STEP + 1), np.arange(ty * STEP, (ty + 1) * STEP + 1), indexing="ij")
            v = np.stack([x0 + I * c, y0 + J * c, H[I, J]], -1).reshape(-1, 3)
            uv = np.stack([I / (n - 1), 1 - J / (n - 1)], -1).reshape(-1, 2)  # the mask image has Y running down
            tris += build(f"SM_Terrain_{tx}{ty}", v.astype(float), grid_faces(STEP + 1, STEP + 1), uv, N[I, J].reshape(-1, 3))
    ring = d["ring"]
    v = ring.reshape(-1, 3).astype(float)
    uv = np.stack([(v[:, 0] - x0) / ((n - 1) * c), 1 - (v[:, 1] - y0) / ((n - 1) * c)], -1)
    tris += build("SM_Terrain_Far", v, grid_faces(ring.shape[0], ring.shape[1], True)[:, ::-1], uv,
                  colour=d["ring_mask"].reshape(-1, 3), mat="M_TerrainFar")
    return f"terrain triangles {tris}"


k.run(task, "terrain_mesh.log")
