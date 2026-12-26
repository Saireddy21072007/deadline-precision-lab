# Environment design

## Mountain Valley (built)

A 2 km × 2 km valley running along +X, with a ring of distant peaks out to 9 km. The deck sits on a knoll about 10 m above the valley floor, so the player looks down the range and sees each target against ground instead of sky.

- **Foreground:** shelter, bench, grass, shrubs, a mast with a flag at 12 m.
- **Middle:** ten stations between 80 and 600 m, three more masts beside the lane, a stream on the left.
- **Background:** forest climbing to rock, then snow, then the distant ring.

`Scripts/Assets/make_terrain.py` shapes it. The script rejects any layout where a station is hidden from the deck, and keeps tall plants out of the lane.

| Content | Count |
| --- | --- |
| Terrain tiles | 25 of 400 m, plus the ring; 530k triangles |
| Pines | 7,200, with a lighter second level of detail |
| Rocks | 1,440 |
| Shrubs | 1,100 |
| Grass clumps | 10,718 around the deck and near lane |

Ground, rock, snow, bark and plants are photographed CC0 scans from Poly Haven (`../Assets/ASSET_LICENSES.md`). Grass grows in drifts set by a noise mask, so it does not read as a carpet.

The terrain is static mesh tiles instead of an Unreal Landscape because editor Python cannot dependably import a height map into a Landscape. Tiles import with a normal, testable FBX step.

## Planned, not built

Dense Forest, Desert and Open Training Ground. The environment screen labels them as planned. Each needs its own shaping function, scatter rules and ambience.
