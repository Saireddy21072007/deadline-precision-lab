# Blender asset pipeline

Blender 5.3.1 (Microsoft Store build) ran headless to make every mesh in `RawAssets/Meshes`.

```
python Scripts/Assets/fetch_scans.py      # downloads CC0 scans from Poly Haven
python Scripts/Assets/make_textures.py    # man-made surfaces
python Scripts/Assets/make_terrain.py
python Scripts/Blender/run_blender.py bake_cards          # leaf cards from scanned plants
python Scripts/Blender/run_blender.py bake_trees          # pictures of whole pines for distant trees; run after make_nature, then import again
python Scripts/Blender/run_blender.py                     # props, nature, terrain tiles in parallel
python Scripts/Blender/run_blender.py preview_props preview_valley:deck
```

`run_blender.py` finds Blender through `DEADLINE_BLENDER`, then PATH, then the Store alias. The Store alias detaches from the console, so scripts report through logs in `.build/`.

## Conventions

- Author in Unreal axes: X forward, Y right, Z up. One unit is one metre.
- `dlkit.export` mirrors Y because Unreal's FBX import flips it back. The importer checks every terrain tile and stops if it is wrong.
- Material slots are named `M_<Surface>`; the importer maps them to Unreal materials.
- Vertex colour red is wind weight. The distant ring uses vertex colour for ground type.
- Pivots sit where things move: vane and cups on their axes, robot parts at joints, stands at the plate centre.

## Triangle counts

Rifle 13,984 (body, bolt, lenses) · robot 5,584 · shelter 6,168 · mast 788 · pine 420 and 312, second level 178 and 162 · scanned rocks, simplified on export · terrain 529,520 in total.

`Documentation/Assets/game_*.jpg` are screenshots of the game. The `*.png` files are **Blender renders of the exported FBX files**, used to check shape, scale and handedness.
