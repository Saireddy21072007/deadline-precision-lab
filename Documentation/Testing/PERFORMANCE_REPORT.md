# Performance report

## Frame time

Radeon 780M (integrated), 1080p at 75% resolution scale, editor build without a window, 2026-12-27. Mean milliseconds per frame.

| View | Low | Medium | High |
| --- | --- | --- | --- |
| Menu | 13.5 | 21.7 | 26.6 |
| Deck | 13.4 | 16.9 | 23.2 |
| Scope | 13.7 | 16.7 | 25.8 |
| Heavy rain | 14.3 | 19.7 | 26.1 |
| Night | 13.6 | 18.6 | 24.6 |

Low is about 73 frames per second, Medium 46 to 60, High about 40. Medium was slower (22 to 31 ms) in earlier runs while other programs were busy. The packaged build has not been measured. Each shot costs one long frame, about 40 to 80 ms.

## Measured without the engine

| Item | Value |
| --- | --- |
| One 600 m shot in the solver | about 0.11 ms (Ryzen 7 8840HS, -O2) |
| Terrain | 529,520 triangles in 26 meshes |
| Trees | 9,800 |
| Grass patches, clumps, shrubs, rocks | about 18,500 · 11,300 · 1,100 · 1,440 |
| Rifle | 13,984 triangles |

## Targets

| Machine | Preset | Goal |
| --- | --- | --- |
| Radeon 780M, 16 GB shared | Low or Medium, 1080p at 75% resolution scale | 60 fps |
| Mid-range desktop GPU | High, 1080p | 60 fps |

## Choices made for a small GPU

- Conventional shadow maps; Lumen, Nanite, virtual shadow maps and distance fields are off.
- Scope view narrows the one camera instead of rendering the scene twice.
- Trees and grass are instanced, with cull distances of 130 to 150 m for grass near the deck, 750 m for grass in the lane and 2.2 km for trees.
- Low and Medium thin the foliage to 50% and 85% and shorten shadow distance. Low also turns off volumetric cloud, and both turn off volumetric fog.
- Sky lighting is recaptured only after a visible change, at most twice a second.

## Next

1. Find what makes the frame of a shot long.
2. Bring every Medium view under 16.7 ms. Clouds and grass overdraw are the likely costs; confirm with `ProfileGPU`.
3. Measure the packaged build in a window.
