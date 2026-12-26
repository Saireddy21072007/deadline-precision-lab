"""Download the CC0 scans used by DEADLINE from Poly Haven and name them for the project.

Surfaces become T_<Name>_D/_N/_ORM (their "arm" map is already occlusion/roughness/metallic).
Models are cached in .build/scans for the Blender scripts.
"""
import io
import json
import pathlib
import urllib.request
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
CACHE = ROOT / ".build/scans"
TEX = ROOT / "RawAssets/Textures"
SURFACES = {"Grass": ("rocky_terrain_02", "2k"), "Dirt": ("rock_ground_02", "2k"), "Rock": ("mossy_rock", "2k"), "Snow": ("snow_02", "1k"),
            "Bark": ("bark_brown_02", "1k"), "Wood": ("weathered_planks", "1k")}
MODELS = {"moon_rock_02": "RockA", "rock_09": "RockB", "boulder_01": "RockC", "fir_sapling": None, "grass_medium_01": None, "shrub_03": None}


def get(url):
    req = urllib.request.Request(url, headers={"User-Agent": "asset-fetch/1.0"})
    return urllib.request.urlopen(req, timeout=60).read()


def files(asset):
    return json.loads(get(f"https://api.polyhaven.com/files/{asset}"))


def maps(info, res, name):
    for key, suffix in (("Diffuse", "D"), ("nor_dx", "N"), ("arm", "ORM")):
        Image.open(io.BytesIO(get(info[key][res]["jpg"]["url"]))).convert("RGB").save(TEX / f"T_{name}_{suffix}.png")


def surface(item):
    name, (asset, res) = item
    maps(files(asset), res, name)
    return f"{name} <- {asset}"


def model(item):
    asset, name = item
    info = files(asset)
    if name:
        maps(info, "1k", name)
    f = info["blend"]["1k"]["blend"]
    out = CACHE / asset
    for rel, url in [(f"{asset}.blend", f["url"])] + [(k, v["url"]) for k, v in f["include"].items()]:
        p = (out / rel).resolve()
        if not p.is_relative_to(out.resolve()):
            raise ValueError(f"unexpected path {rel}")
        p.parent.mkdir(parents=True, exist_ok=True)
        if not p.exists():
            p.write_bytes(get(url))
    return f"model {asset}"


if __name__ == "__main__":
    TEX.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(6) as pool:
        jobs = [pool.submit(surface, i) for i in SURFACES.items()] + [pool.submit(model, i) for i in MODELS.items()]
        for j in jobs:
            print(j.result())
