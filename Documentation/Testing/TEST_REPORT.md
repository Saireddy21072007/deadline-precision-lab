# Test report

## What has not been tested

- Gamepad input, key remapping and a restart with saved settings, by hand.
- Firing in the packaged build. Its menu and academy were used with a mouse; the shots below were fired in the editor build.
- The sounds, by ear.
- The Epic preset, other graphics cards, and long sessions.

## What ran (2026-12-27, Unreal Engine 5.9.0)

| Check | Command | Result |
| --- | --- | --- |
| Compile and content import | `Scripts/Build/build.ps1 -Import` | succeeds |
| Play-through of 21 steps: every screen, two shots, scope, replay, fog, rain, sunset, night | `Scripts/Validation/play_tour.ps1` | finishes without a crash on Low, Medium and High; screenshots inspected by eye |
| Packaged Shipping build | `Scripts/Build/build.ps1 -Package` | succeeds, 0 cook errors and warnings, 707 MB; starts and shows the valley |
| Simulation core | `Scripts/Validation/run_core_tests.py` | 819 checks, 0 failures, with Clang and with MSVC 14.44 |
| Content importer against a stand-in editor | `Tests/test_setup_content.py` | 2 tests, pass |
| Station visibility from the deck | `Scripts/Assets/make_terrain.py` | 10 of 10 visible, smallest clearance 0.65 m; no tree within 7 m of a sight line |
| Loop seams and silence in 47 sounds | `Scripts/Assets/make_audio.py` | 0 problems |
| Mesh export and preview renders | `Scripts/Blender/run_blender.py` | completed; renders inspected by eye |
| Build script without an engine | `Scripts/Build/build.ps1` | stops with a clear message |

The stand-in engine headers used before Unreal was installed are gone; the real compiler replaces them.

## Problems found and fixed

| Found by | Problem | Fix |
| --- | --- | --- |
| Architecture review | Solver could step past the maximum flight time | Last step is shortened |
| Core tests | One test used a negative wind speed, which the model clamps | Test corrected |
| Importer test | A material helper argument name collided | Renamed |
| Renders | Leaves were black on their back faces | Normals corrected in Blender and in the material |
| Audit | A failed import could look complete | A marker is written only after the last save, and both entry points check it |
| Audit | Importing twice deleted materials still in use and failed on the existing map | Materials rebuild in place; only generated actors are replaced |
| Audit | Editor opened an empty map after a successful import | Valley is the start-up map |
| Audit | Terrain orientation check accepted wrong tiles | All 25 tiles are checked on all four sides |
| Audit | Releasing a key cancelled the same action held on a gamepad | Held inputs are tracked per device |
| Audit | Branch roots swayed apart from the trunk | Wind weight is zero at the trunk |
| Code review | One good shot could pass the timed course | Unused shots count as zero |
| Code review | 18:30 rendered as night | Sunset is at 19:00, matching the sound |
| Code review | Weather froze in the menu | The clock runs there |
| Code review | Switching windows left the timer running | The game pauses |
| Code review | Dust from a miss appeared before the bullet got there | Dust and sound wait for the remaining distance |
| Code review | Sparks hung in the air after a fast Continue | Cleared on Continue |
| Type check | Two interface files each defined a helper called `Pair`, which breaks a combined build | One renamed |
| Integration | The wind slider went to 14 m/s but the model stops at 10 | Slider limited to 10 |
| First Unreal build | Helper names clashed with engine names | Renamed |
| Play-through | The interface crashed on lines of zero length | Repeated points are dropped |
| Play-through | Distant trees were bare poles | Second level of detail uses its own picture |
| Play-through | A tree hid the robot target | Trees stay 8 m off every sight line, and the generator checks it |
| Play-through | The sun faced the shooter, so every target was in shadow | The sun now moves behind the range |
| Import | A second import rejected slots added by the first | They are recognised and reused |

**Shot scatter.** One of eleven automatic shots from the hip at the robot missed. Hip sway reaches about 22 cm at 155 m and the disc has a radius of 15 cm, so this is expected.

## Review findings not changed

- The audit suggested world-space normals for foliage. The cards already carry upward normals from Blender, and the importer keeps them, so the tangent-space result is the same.
- The audit suggested distance limits for tree shadows and sway. These wait for a GPU profile; see `PERFORMANCE_REPORT.md`.
- Weather still holds still on the results screen. Conditions are kept as they were when the shot was fired, so the review matches the scene.
