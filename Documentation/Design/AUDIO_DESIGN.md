# Audio design

Every sound is synthesised by `Scripts/Assets/make_audio.py`. There are 47 files and no recordings.

| Group | Method |
| --- | --- |
| Wind, leaves, rain | Noise shaped in the frequency domain, so each loop is periodic and has no seam |
| Stream | Noise bed plus about 900 rising bubble tones |
| Birds, insects | Pitched chirps with a short outdoor tail; pulsed carriers |
| Steel | Eleven inharmonic plate modes with slight splitting, small and large, three takes each |
| Rifle | Pressure pulse, muzzle blast, low thump and near reflections, three takes; a separate 7 s tail of valley echoes that grow later and duller |
| Bolt | Five metal strikes and two slides, timed to the bolt animation, two takes |
| Interface | Short two-partial tones in E minor, matching the menu music |
| Music | A 32-second four-chord pad that wraps onto itself |

## Behaviour

- Layers crossfade with weather and wind speed. Birds sing only in fair weather by day.
- Impact sound arrives after a delay at 340 m/s, so a plate at 600 m answers about 1.8 s after it is hit.
- Repeated sounds have several takes and never play the same one twice in a row.
- Five volumes: Master, Environment, Gameplay, Music, Interface.

## Known limits

MetaSounds, occlusion and indoor/outdoor reverb are not implemented. MetaSound graphs are editor assets and need Unreal to author. The sounds are synthetic; recorded ambience would be richer and can replace any file under the same name.
