# Test report

## What has not been tested

Unreal Engine is not installed on this machine yet. So there has been **no Unreal compile, no Unreal Header Tool run, no content import in the editor, no play session, no packaged build, no frame rate measurement and nobody has listened to the audio**. Every statement below is about checks that ran without the engine.

## What ran

| Check | Command | Result |
| --- | --- | --- |
| Simulation core | `Scripts/Validation/run_core_tests.py` | 819 checks, 0 failures, with Clang and with MSVC 14.44 |
| Gameplay and interface C++ against stand-in engine headers | `Scripts/Validation/typecheck.py` | 23 files, no type errors; see note |
| Content importer against a stand-in editor | `Tests/test_setup_content.py` | 2 tests, pass |
| Station visibility from the deck | `Scripts/Assets/make_terrain.py` | 10 of 10 visible, smallest clearance 0.65 m |
| Loop seams and silence in 47 sounds | `Scripts/Assets/make_audio.py` | 0 problems |
| Mesh export and preview renders | `Scripts/Blender/run_blender.py` | completed; renders inspected by eye |
| Build script without an engine | `Scripts/Build/build.ps1` | stops with a clear message |

**Type check note.** The headers in `Tests/engine_stubs` were written by hand from knowledge of the Unreal API. The check finds typos, wrong argument types, header mismatches and helper-name clashes. If a declaration there is wrong, the same mistake can pass. A real build is the only proof.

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

## Review findings not changed

- The audit suggested world-space normals for foliage. The cards already carry upward normals from Blender, and the importer keeps them, so the tangent-space result is the same.
- The audit suggested distance limits for tree shadows and sway. These wait for a GPU profile; see `PERFORMANCE_REPORT.md`.
- Weather still holds still on the results screen. Conditions are kept as they were when the shot was fired, so the review matches the scene.
