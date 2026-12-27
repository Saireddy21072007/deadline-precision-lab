"""Shape the mountain valley and scatter its contents.

Writes to RawAssets/Terrain:
  terrain.npz   heights for the Blender tile exporter
  layout.json   stations, props and foliage transforms in spans (X forward, Y right, Z up)
and RawAssets/Textures/T_TerrainMask.png (R grass, G rock, B snow; remainder is dirt).
"""
import json
import pathlib

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = pathlib.Path(__file__).resolve().parents[2]
rng = np.random.default_rng(42)
X0, Y0, SIZE, CELL = -600.0, -1000.0, 2000.0, 4.0
N = int(SIZE / CELL) + 1
EYE = 1.7

xs = X0 + np.arange(N) * CELL
ys = Y0 + np.arange(N) * CELL
Y, X = np.meshgrid(ys, xs)  # indexed [ix, iy]


def value_noise(scale, seed, x=X, y=Y):
    r = np.random.default_rng(seed)
    g = r.random((96, 96))
    u, v = (x + 9000) / scale % 96, (y + 9000) / scale % 96
    return ndimage.map_coordinates(g, [u, v], order=3, mode="grid-wrap") * 2 - 1


def fbm(scale, seed, octaves=5, ridged=False, x=X, y=Y):
    out, amp, tot = 0, 1.0, 0
    for i in range(octaves):
        n = value_noise(scale / 2 ** i, seed + i, x, y)
        out = out + amp * ((1 - np.abs(n)) ** 2 * 2 - 1 if ridged else n)
        tot += amp
        amp *= .5
    return out / tot


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def heights(x, y):
    axis = 60 * np.sin(x / 420) * smooth(420, 900, x)          # the valley bends only beyond the range
    side = np.abs(y - axis)
    wall = smooth(130, 820, side) ** 1.25
    end = smooth(620, 1500, x) * .8 + smooth(-150, -620, x) * .55
    rise = np.clip(wall + end, 0, 1.6)
    ridge = fbm(420, 11, 6, True, x, y)
    h = rise * (300 + 170 * ridge) + rise * 40 * fbm(120, 31, 4, False, x, y)
    h = h + 7 * fbm(170, 51, 4, False, x, y) * smooth(40, 200, side + np.abs(x) * .1) + .8 * fbm(28, 71, 3, False, x, y)
    stream = np.exp(-((y - (-78 + 16 * np.sin(x / 95))) / 9) ** 2)
    h = h - 3.4 * stream * smooth(700, 350, x)
    knoll = 11 * np.exp(-((x + 6) ** 2 + y ** 2) / (2 * 30 ** 2))
    h = h * (1 - .75 * np.exp(-(x ** 2 + y ** 2) / (2 * 45 ** 2))) + knoll
    deck = smooth(16, 7, np.hypot(x, y))
    return h * (1 - deck) + 10.5 * deck


H = heights(X, Y)


def height_at(x, y):
    return ndimage.map_coordinates(H, [np.atleast_1d((np.asarray(x) - X0) / CELL), np.atleast_1d((np.asarray(y) - Y0) / CELL)], order=1, mode="nearest")


def line_of_sight(target, z):
    """Smallest gap between the ground and the sight line; negative means blocked."""
    u = np.linspace(.03, .985, 200)
    eye = float(height_at(0, 0)[0]) + EYE
    return float((eye + (z - eye) * u - height_at(target[0] * u, target[1] * u)).min())


gx, gy = np.gradient(H, CELL)
slope = np.degrees(np.arctan(np.hypot(gx, gy)))
broken = fbm(60, 91, 4)
rock = smooth(30, 44, slope + 7 * broken)
snow = smooth(235, 320, H + 45 * broken) * smooth(60, 40, slope)
stream_d = np.abs(Y - (-78 + 16 * np.sin(X / 95)))
bare = np.maximum(smooth(9, 4, stream_d) * smooth(700, 350, X), smooth(12, 5, np.hypot(X, Y)))
bare = np.maximum(bare, smooth(.34, .7, fbm(19, 131, 4)) * .6)  # small worn spots
grass = (1 - rock) * (1 - snow) * (1 - bare)
mask = np.stack([grass, rock * (1 - snow), snow], -1)

stations = [("near_plate", 80, 7, 1.6), ("near_ring", 120, -16, 1.6), ("mid_square", 200, 24, 1.7), ("mid_shuttle", 250, -10, 1.8),
            ("robot_a", 150, -38, 0.0), ("robot_b", 300, 44, 0.0), ("far_plate", 350, 4, 2.0), ("far_ring", 430, -36, 2.0),
            ("ridge_plate", 500, 52, 2.2), ("long_plate", 600, 10, 2.4)]
out_stations = []
for name, x, y, up in stations:
    z = float(height_at(x, y)[0])
    gap = line_of_sight((x, y), z + max(up, 1.2))
    lift = 0.0
    while gap < .35 and lift < 14:  # raise the stand until the view is clear
        lift += .25
        gap = line_of_sight((x, y), z + max(up, 1.2) + lift)
    out_stations.append(dict(id=name, x=x, y=y, ground=round(z, 3), centre=round(z + up + lift, 3), lift=lift, clearance=round(gap, 2)))


def scatter(count, density, scale, sink, min_gap=0.0, clear=0.0):
    """Rejection-sample points; density is evaluated on the height grid."""
    got, tries = [], 0
    cells = set()
    while len(got) < count and tries < 40:
        tries += 1
        px = rng.uniform(X0 + 8, X0 + SIZE - 8, count * 4)
        py = rng.uniform(Y0 + 8, Y0 + SIZE - 8, count * 4)
        d = ndimage.map_coordinates(density, [(px - X0) / CELL, (py - Y0) / CELL], order=1)
        keep = rng.random(px.size) < d
        # Keep the firing lane, which fans out from the deck, free of tall things.
        lane = (px > -8) & (px < 640) & (np.abs(py - 4) < 17 + px * .125)
        for _, sx, sy, _ in stations:  # and every sight line, wherever its target stands
            along = np.clip((px * sx + py * sy) / (sx * sx + sy * sy), 0, 1.03)
            lane |= np.hypot(px - sx * along, py - sy * along) < 8
        near = np.hypot(px, py) < 14
        keep &= ~near & (~lane if clear else True)
        for a, b in zip(px[keep], py[keep]):
            if min_gap:
                key = (int(a // min_gap), int(b // min_gap))
                if key in cells:
                    continue
                cells.add(key)
            got.append((a, b))
            if len(got) >= count:
                break
    p = np.array(got)
    z = height_at(p[:, 0], p[:, 1]) - sink
    s = rng.uniform(*scale, len(p))
    yaw = rng.uniform(0, 360, len(p))
    return np.round(np.stack([p[:, 0], p[:, 1], z, yaw, s], 1), 2).tolist()


tufts = np.clip(fbm(26, 77, 3) * 2.2 + .45, .04, 1)  # grass grows in drifts, not as a carpet
forest = np.clip(fbm(150, 151, 4) * 2.6 + .35, .01, 1) * (1 - rock) * smooth(300, 230, H) * smooth(40, 34, slope) * smooth(0, 14, stream_d - 5)
near_field = np.exp(-(np.hypot(X - 40, Y) / 95) ** 2)
foliage = {
    "SM_Pine_A": scatter(5600, forest, (.75, 1.35), .15, 3.5, True),
    "SM_Pine_B": scatter(4200, forest, (.6, 1.25), .15, 3.5, True),
    "SM_Rock_A": scatter(420, np.clip(rock * .5 + bare * .5 + .04, 0, 1), (.5, 2.6), .25, 0, True),
    "SM_Rock_B": scatter(320, np.clip(rock * .6 + .05, 0, 1), (.6, 3.2), .3, 0, True),
    "SM_Rock_C": scatter(700, np.clip(bare + .05, 0, 1), (.25, .9), .06),
    "SM_Shrub": scatter(1100, grass * tufts * .5 * smooth(320, 60, np.hypot(X, Y)), (.6, 1.4), .05, 0, True),
    "SM_GrassClump": scatter(22000, grass * tufts * near_field, (.45, 1.25), .03),
}


def carpet(points, step, scale, thin=None):
    """Grass patches on a jittered grid, so the ground is covered evenly."""
    p = np.asarray(points) + rng.uniform(-.4 * step, .4 * step, (len(points), 2))
    grow = ndimage.map_coordinates(grass * np.clip(tufts * 1.6 + .25, 0, 1), [(p[:, 0] - X0) / CELL, (p[:, 1] - Y0) / CELL], order=1)
    if thin:
        grow = grow * thin(p[:, 0], p[:, 1])
    p = p[(rng.random(len(p)) < grow * 1.25) & (np.hypot(p[:, 0], p[:, 1]) > 11)]
    return np.round(np.stack([p[:, 0], p[:, 1], height_at(p[:, 0], p[:, 1]) - .03, rng.uniform(0, 360, len(p)), rng.uniform(*scale, len(p))], 1), 2).tolist()


def grid(cx, cy, reach, step):
    a = np.arange(-reach, reach, step)
    g = np.stack(np.meshgrid(cx + a, cy + a), -1).reshape(-1, 2)
    return g[np.hypot(g[:, 0] - cx, g[:, 1] - cy) < reach]


meadow = grid(55, 0, 110, 1.35)
foliage["SM_GrassPatch"] = carpet(meadow[meadow[:, 0] > -12], 1.35, (.8, 1.35), lambda x, y: smooth(112, 80, np.hypot(x - 55, y)))
# The scope shows the ground around each target from far away, so these stay visible at any distance.
around = [grid(x, y, 13, 1.3) for _, x, y, _ in stations if x > 140]
foliage["SM_GrassPatchFar"] = carpet(np.concatenate(around), 1.3, (.8, 1.4))
# Larger, sparser patches carry the meadow down the lane and thin out toward its edges.
lane = np.stack(np.meshgrid(np.arange(85, 470, 2.4), np.arange(-120, 120, 2.4)), -1).reshape(-1, 2)
foliage["SM_GrassPatchFar"] += carpet(lane, 2.4, (1.5, 2.3), lambda x, y: smooth(85, 125, x) * smooth(470, 330, x) * smooth(115, 45, np.abs(y - 4)))
props = [dict(mesh="SM_Shelter", x=-7.5, y=0, yaw=0), dict(mesh="SM_Bench", x=1.6, y=0, yaw=0)]
for x, y in ((9, 8), (150, 34), (300, -30), (480, 26)):
    props.append(dict(mesh="SM_WindMast", x=x, y=y, yaw=0, wind=True))
for p in props:
    p["z"] = round(float(height_at(p["x"], p["y"])[0]), 3)

out = ROOT / "RawAssets/Terrain"
out.mkdir(parents=True, exist_ok=True)

# Distant ring: coarse polar grid that starts under the edge of the main terrain.
A, R = np.meshgrid(np.linspace(0, 2 * np.pi, 361)[:-1], np.geomspace(930, 9000, 42), indexing="ij")
RX, RY = 400 + R * np.cos(A), R * np.sin(A)
edge = heights(np.clip(RX, X0, X0 + SIZE), np.clip(RY, Y0, Y0 + SIZE))
peaks = 380 + 900 * smooth(1200, 5200, R) * (fbm(2100, 211, 6, True, RX, RY) * .55 + .45) + 140 * fbm(500, 231, 4, True, RX, RY)
blend = smooth(1000, 1900, R)
RH = edge * (1 - blend) + peaks * blend
inside = (RX > X0) & (RX < X0 + SIZE) & (RY > Y0) & (RY < Y0 + SIZE)
RH = np.where(inside, np.minimum(RH, height_at(RX.ravel(), RY.ravel()).reshape(RX.shape)) - 25, RH)
dr = np.gradient(RH, axis=1) / np.gradient(R, axis=1)
da = (np.roll(RH, -1, 0) - np.roll(RH, 1, 0)) / (2 * R * 2 * np.pi / 360)
ring_slope = np.degrees(np.arctan(np.hypot(dr, da)))
ring_noise = fbm(260, 261, 4, False, RX, RY)
ring_snow = smooth(330, 520, RH + 120 * ring_noise) * smooth(64, 46, ring_slope)
ring_rock = smooth(20, 34, ring_slope + 10 * ring_noise + smooth(250, 420, RH) * 14)
ring_mask = np.stack([(1 - ring_rock) * (1 - ring_snow), ring_rock * (1 - ring_snow), ring_snow], -1)
np.savez_compressed(out / "terrain.npz", H=H.astype(np.float32), x0=X0, y0=Y0, cell=CELL,
                    ring=np.stack([RX, RY, RH], -1).astype(np.float32), ring_mask=ring_mask.astype(np.float32))
img = (np.clip(mask, 0, 1) * 255).astype(np.uint8).transpose(1, 0, 2)  # row = Y, column = X
Image.fromarray(img).resize((2048, 2048), Image.BICUBIC).save(ROOT / "RawAssets/Textures/T_TerrainMask.png")
layout = dict(units="metres", deck=dict(x=0, y=0, z=round(float(height_at(0, 0)[0]), 3)), stations=out_stations, props=props,
              foliage_columns=["x", "y", "z", "yaw", "scale"], foliage=foliage)
(out / "layout.json").write_text(json.dumps(layout, separators=(",", ":")))
rows = "\n".join(f'{{TEXT("{s["id"]}"), {{{s["x"]}, {s["y"]}, {s["centre"]}}}, {s["ground"]}}},' for s in out_stations)
(ROOT / "Source/Deadline/Private/StationLayout.inl").write_text(
    "// Written by Scripts/Assets/make_terrain.py. Id, face centre (m), ground height (m).\n" + rows + "\n")
print("height range", H.min().round(1), H.max().round(1), "| foliage", {k: len(v) for k, v in foliage.items()})
for s in out_stations:
    print(s)
for tree in ("SM_Pine_A", "SM_Pine_B"):
    t = np.array(foliage[tree])[:, :2]
    for name, sx, sy, _ in stations:
        along = np.clip((t @ (sx, sy)) / (sx * sx + sy * sy), 0, 1)
        assert np.hypot(*(t - np.outer(along, (sx, sy))).T).min() > 7, f"a tree hides {name}"
assert all(s["clearance"] >= .35 for s in out_stations), "a station is hidden from the deck"
