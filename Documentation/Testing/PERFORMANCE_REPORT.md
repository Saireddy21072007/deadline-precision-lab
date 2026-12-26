# Performance report

**No frame rate has been measured.** Unreal has not run this project yet. This page holds measured facts about the content, the targets, and what to measure first.

## Measured without the engine

| Item | Value |
| --- | --- |
| One 600 m shot in the solver | about 0.11 ms (Ryzen 7 8840HS, -O2) |
| Terrain | 529,520 triangles in 26 meshes |
| Trees | 7,200; 420 and 312 triangles, second level 178 and 162 |
| Grass, shrubs, rocks | 10,718 · 1,100 · 1,440 |
| Rifle | 13,984 triangles |

## Targets

| Machine | Preset | Goal |
| --- | --- | --- |
| Radeon 780M, 16 GB shared | Low or Medium, 1080p at 75% resolution scale | 60 fps |
| Mid-range desktop GPU | High, 1080p | 60 fps |

## Choices made for a small GPU

- Conventional shadow maps; Lumen, Nanite, virtual shadow maps and distance fields are off.
- Scope view narrows the one camera instead of rendering the scene twice.
- Trees and grass are instanced, with cull distances of 90 m for grass and 2.2 km for trees.
- Low and Medium thin the foliage to 25% and 45%, shorten shadow distance, and turn off volumetric cloud and fog.
- Sky lighting is recaptured only after a visible change, at most twice a second.

## Measure first

Stand on the deck facing the valley at Low and run `stat unit`, then `ProfileGPU`. The likely cost, in order: masked foliage and its animated shadows, terrain shading, then post-processing. If foliage leads, stop shadows on trees beyond about 300 m and turn off sway beyond 150 m on Low.
