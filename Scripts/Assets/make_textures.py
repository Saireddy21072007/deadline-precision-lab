"""Generate the man-made surfaces: metals, paint, polymer and cloth.

Natural surfaces are scans; see fetch_scans.py and Scripts/Blender/bake_cards.py.

Each surface writes T_<Name>_D (colour), _N (normal, DirectX green) and
_ORM (occlusion, roughness, metallic).
"""
import pathlib

import numpy as np
from PIL import Image
from scipy import ndimage

OUT = pathlib.Path(__file__).resolve().parents[2] / "RawAssets/Textures"
rng = np.random.default_rng(7)
N = 1024
FX, FY = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N)


def noise(beta=1.8, lo=1, hi=400, stretch=(1, 1)):
    """Periodic fractal noise in 0..1."""
    f = np.hypot(FX * stretch[0], FY * stretch[1])
    amp = np.where((f >= lo) & (f <= hi), np.maximum(f, 1) ** (-beta), 0)
    x = np.fft.ifft2(amp * np.exp(2j * np.pi * rng.random((N, N)))).real
    lo_, hi_ = np.percentile(x, (0.5, 99.5))
    return np.clip((x - lo_) / (hi_ - lo_), 0, 1)


def cells(count):
    """Periodic Worley distances F1, F2 scaled to cell size."""
    p = rng.random((count, 2)) * N
    pts = np.concatenate([p + [dx * N, dy * N] for dx in (-1, 0, 1) for dy in (-1, 0, 1)])
    from scipy.spatial import cKDTree
    gx, gy = np.meshgrid(np.arange(N), np.arange(N))
    d, _ = cKDTree(pts).query(np.stack([gx, gy], -1).reshape(-1, 2), k=2, workers=4)
    s = N / np.sqrt(count)
    return d[:, 0].reshape(N, N) / s, d[:, 1].reshape(N, N) / s


def ramp(x, stops):
    ks = np.array([s[0] for s in stops])
    cs = np.array([s[1] for s in stops], float)
    return np.stack([np.interp(x, ks, cs[:, i]) for i in range(3)], -1)


def write(name, colour, height, rough, metal=0.0, strength=6.0):
    def img(a):
        return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength * 8
    gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength * 8
    inv = 1 / np.sqrt(gx ** 2 + gy ** 2 + 1)
    # Rows run downward, so -gy is already the DirectX (Y down) convention.
    normal = np.stack([-gx * inv, -gy * inv, inv], -1) * 127.5 + 127.5
    blur = ndimage.gaussian_filter(height, 12, mode="wrap")
    ao = np.clip(1 - (blur - height) * 2.2, 0.35, 1)
    orm = np.stack([ao, np.broadcast_to(rough, (N, N)), np.broadcast_to(metal, (N, N))], -1) * 255
    img(colour).save(OUT / f"T_{name}_D.png")
    img(normal).save(OUT / f"T_{name}_N.png")
    img(orm).save(OUT / f"T_{name}_ORM.png")


def metal(name, base, scratch, paint=None, wear=.93):
    brushed, big, fine = noise(.4, 40, 500, (.06, 1)), noise(1.6, 1, 60), noise(.8, 40, 480)
    edge = np.clip((noise(1.1, 6, 400) - (wear if paint else 2)) * 9, 0, 1)
    c = np.array(paint if paint else base, float) * (.86 + .2 * big + .08 * fine)[..., None]
    c = c * (1 - edge[..., None]) + np.array(base, float) * edge[..., None]
    m = edge if paint else np.ones((N, N))
    r = np.clip((.52 if paint else .30) + .18 * big + scratch * (brushed - .5) - .15 * edge, .1, 1)
    write(name, c, .012 * brushed + .006 * fine - .05 * edge, r, m, strength=2)


def cloth():
    gy, gx = np.mgrid[0:N, 0:N] * 2 * np.pi * 128 / N
    weave = .5 + .25 * np.sin(gx) + .25 * np.sin(gy)
    c = np.array([226, 92, 40]) * (.82 + .2 * weave + .08 * noise(1.5, 1, 40))[..., None]
    write("Cloth", c, .3 * weave, .85, strength=2)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    cloth()
    metal("Steel", (172, 174, 178), .28)
    metal("Graphite", (150, 152, 156), .10, paint=(30, 31, 33), wear=.985)
    metal("Polymer", (92, 90, 72), .05, paint=(84, 82, 64), wear=2)
    metal("PaintWhite", (150, 150, 150), .10, paint=(214, 212, 204))
    metal("PaintOrange", (150, 150, 150), .10, paint=(214, 96, 28))
    print(len(list(OUT.glob("T_*.png"))), "textures,", sum(p.stat().st_size for p in OUT.glob("T_*.png")) // 2 ** 20, "MB")
