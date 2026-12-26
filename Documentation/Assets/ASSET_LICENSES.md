# Asset licences

## Third-party scans

All from [Poly Haven](https://polyhaven.com), released under **CC0 1.0** (public domain; credit not required, given anyway). `Scripts/Assets/fetch_scans.py` downloads them.

| Asset | Used as |
| --- | --- |
| rocky_terrain_02 | Grass ground |
| rock_ground_02 | Dirt and gravel |
| mossy_rock | Mountain rock |
| snow_02 | Snow |
| bark_brown_02 | Tree trunks |
| weathered_planks | Shelter and bench |
| moon_rock_02, rock_09, boulder_01 | Boulders and stones |
| fir_sapling, grass_medium_01, shrub_03 | Photographed in Blender to make branch, grass and shrub cards |

## Made for this project

| Asset | Source |
| --- | --- |
| Rifle, targets, robots, shelter, masts, trees | `Scripts/Blender/*.py`, generated in Blender |
| Steel, graphite, polymer, paint, cloth | `Scripts/Assets/make_textures.py` |
| Terrain | `Scripts/Assets/make_terrain.py`; no real elevation data |
| Audio | `Scripts/Assets/make_audio.py`; no recordings or samples |

## Engine and tools

The interface uses Unreal Engine's bundled font, clouds and basic shapes under the Unreal Engine EULA. Shipping the game requires accepting that EULA. Blender (GPL; the licence does not extend to output), NumPy, SciPy and Pillow were used to make assets.
