# DEADLINE · Precision Lab

## Runtime boundary

Single-player, one persistent valley. DeadlineCore owns all physical rules, scoring, review,
experiments and progression. Deadline adapts those values to UE 5.4+. Game mode is local
authority in standalone play. A network client would need a replicated state adapter.
Core vectors use +X forward, +Y right, +Z up. Convert positions once with Deadline::World
or Deadline::Spans (100 uu/m). Directions stay unit length. Keep doubles through review.
No UObject pointers inside core snapshots. Only FDeadlineHistory needs reflected storage.

## Implementation ownership

All paths below are relative to Source/Deadline/Private. Deadline.cpp is supplied bootstrap.
Header-only DeadlineTypes, DeadlineStyle and DeadlineAssets are shared contracts.

| Set | Exclusive .cpp files | Responsibility |
| --- | --- | --- |
| SET A | DeadlineFlow.cpp, DeadlineController.cpp, DeadlineCharacter.cpp, DeadlineInstrument.cpp | Session, catalogue, clock, Enhanced Input, movement and optics |
| SET A | DeadlineTarget.cpp, DeadlineEnvironment.cpp, DeadlineAudio.cpp, DeadlineTrajectory.cpp | Face assembly, weather and masts, mixing, replay geometry |
| SET B | DeadlineUI.cpp, DeadlineSettings.cpp, DeadlineSave.cpp | Slate screens and style application, config, persistence |

ADeadlineFlow sets DefaultPawnClass and PlayerControllerClass. BeginPlay loads Profile via
UDeadlineSave::Load, spawns presentation actors once and discovers placed environment or
creates one. Controller creates UDeadlineUI and adds it to viewport. Allow either startup
order. UI reads GetAuthGameMode<ADeadlineFlow>() each frame. Guard nulls during teardown.
Flow fields are read-only to UI except through commands. Instrument owns writes to Marker.
Use UDeadlineSettings::Get() for effective preferences and Gain(bus) for combined gain.

## Session and input

- Menu → environment select → practice setup → Start(Draft) → Ready. Catalogue entries
  carry stable IDs, mode, world-space face, base wind, hour and weather. Free Practice
  and Moving Target Lab use unlimited shots. Precision Challenge and Environmental
  Challenge lock catalogue parameters and use finite ShotLimit and PassMean.
- Training Academy → Lesson. Show the three Ideas, task, slider and numeric prediction.
  On submit validate index, finite input and bounds, call dl::PredictionPasses, then reveal
  Lab.Evaluate and sample Lab.Curve for the graph. CompleteModule on success, store and
  advance by user choice. Use dl::Lessons().size() as the module count.
- Ready → Launch → Flight → FinishFlight → Results. ContinueSession returns to Ready
  or menu after a final attempt. Results → BeginReplay → Replay → EndReplay → Results.
  ReturnToMenu cancels transient feedback and clears session state. Start resets totals.
- Pause overlays the current phase. SetPaused freezes the session clock, replay cursor,
  movement, look and pending spatial audio. Keep UI and back input responsive. Weather
  panel and settings return to their previous screen. Only allow environment edits
  during unrestricted Ready. Progression reads Profile and dl::Achievements().
- Controller binds each action once. DefaultBindings keys are stable slot names such as
  Launch.Keyboard and Launch.Gamepad. Use separate signed movement slots and axis inputs
  for sticks and mouse. Rebuild just the mapping context after a remap. Reject conflicts,
  persist overrides in Bindings. Handle releases and clear running/optics on focus loss.
- Character uses travelled ground distance to pace surface footsteps and head motion.
  Reduced motion suppresses cosmetic bob and sway. Instrument blends the camera from
  60 degrees to dl::lab::ViewAngle(Magnification). Slate draws the circular mask and
  reticle over the same viewport, avoiding another scene render. Minimal HUD retains
  the marker, focus and status. Use the same final camera ray for marker and launch.

## One bullet

1. PlaceMarker intersects the forward eye ray with the current face plane. Reject
   parallel and behind-eye intersections. Store signed Right and Up coordinates relative
   to CenterAt(Clock). Permit predictions outside the rings. Keep AimPoint separate.
2. Launch requires unpaused Ready. Snapshot Input.WorldTime, face, marker, effective wind,
   weather, hour and projectile AirDensity. AimPoint is the sight ray intersection with the
   plane. Arc Assist uses the point FocusSp along the ray. Signal failure if dl::ArcAssist
   returns false. Never run the solver every frame.
3. Run dl::Simulate once for the actual path, dl::ScoreShot and dl::ReviewShot for feedback.
   Retain FDeadlineShot in LastShot. Present only elapsed path during Flight. Suppress
   score and impact effects until Clock reaches launch time plus FlightTime.
4. FinishFlight changes phase once. Use the Wind contribution length for ShotFacts,
   RecordShot once, add accuracy to ScoreTotal and increment ShotsTaken. On completion
   compare integer MeanScore to PassMean, CompleteChallenge and append UTC history.
   Store once after the transaction. Replay never calls these functions.
5. Target uses Face.Shape and HalfSize for the active surface. Robot parts and supports
   are decorative. Match five visual rings to core normalized radius. Light the sensor
   only on a hit. On a non-crossing flight hide the comparison point and error.
6. Scrub clamps seconds to [0, FlightTime]. Rate zero holds the cursor. Interpolate
   stored path samples by their own timestamps, including the shortened last step.
   Draw separate actual and predicted points in the crossing frame, labelled by shape
   and colour. There is no inferred path for a single predicted point.

## Time, presentation and audio

Advance Clock only in Ready and Flight. Use dl::BlendWeather from BlendFrom and BlendStart
in Ready. Rebuild effective wind from Station.Wind each time, scaling speed and gust
once. Hold blending through Flight and resume by shifting BlendStart by flight duration.
DisplayTime is Input.WorldTime + ReplaySeconds in replay, otherwise Clock. Clamp Flight
at its terminal instant. Replay uses the recorded field including zones and seed.
WindField::Sample and TargetFace::CenterAt depend only on their inputs. Identical times
give identical positions and air samples on the same build, even after backward seeks.
Stored path samples avoid reintegration. Cosmetic particles and audio are outside this
guarantee. The clock never follows UE time dilation.

Environment maps hour to sun elevation, sky, fog and bounded exposure. Update sky capture
sparingly. Sample wind locally at each mast for flag, vane, cups and speed text. Use a
representative camera sample for foliage. Drive pooled rain, dust and leaf instances
from display time, or use WeatherOverride when assigned. Disable unused effects.
Audio.Play takes a stem without S_ or extension, e.g. UI_Click or Launch with Variants=3.
Resolve soft paths once, cache waves, exclude the last suffix when alternatives exist.
Source is optional world uu. Delay spatial cues by distance divided by the speed of sound
speed, apply distance falloff once and cancel timers on reset. Crossfade wind, leaves,
rain, stream, insects and menu layers. Keep UI local. Gain(Master) returns Master alone.

## Persistence

Slot Deadline_Profile, local user 0. SaveGame fields hold FormatVersion=1, History and
ProgressBytes. Encode with FMemoryWriter and decode with FMemoryReader in this order:
int32 Xp, Shots, Hits, double AccuracySum, int32 Predictions, double PredictionSum,
TMap<FString,int32> PersonalBest, TArray<FString> Modules and Earned. Convert IDs using
UTF-8. Never serialize STL object memory. Validate version, counts and finite values,
protect unreadable or newer slots against overwrite and expose bSaveFailed to UI.
Keep last 100 challenge attempts. Active flight and replay are transient.
UGameUserSettings persists per-device preferences separately. Apply settings immediately
and save on confirmation. Clamp gain, text scale and sensitivity before use.

## Editor and cook contract

Editor opens Entry so first boot has a valid world. Python startup resolves deadline_startup.py
from Content/Python and runs Scripts/Automation/setup_content.py as __main__ when the
valley is absent. Import RawAssets by basename, create dependencies first, then save
the valley last and load it for play. On later opens select the valley in the editor.
Packaged play uses GameDefaultMap directly. Cook soft-referenced directories explicitly.
Object paths use /Game/folder/Name.Name. The table gives exact package folders and names.

| Folder | Objects |
| --- | --- |
| /Game/Meshes | SM_Instrument_Body, SM_Instrument_Lens, SM_Instrument_Bolt, SM_Plate_Round, SM_Plate_Square, SM_TargetStand, SM_Rail, SM_Robot_Base, SM_Robot_Torso, SM_Robot_Head, SM_WindMast, SM_WindVane, SM_AnemometerCups, SM_Flag, SM_Bench, SM_Shelter, SM_Pine_A, SM_Pine_B, SM_Rock_A, SM_Rock_B, SM_Rock_C, SM_GrassClump, SM_Shrub, SM_Leaf, SM_RainStreak |
| /Game/Audio | S_WindLow, S_WindHigh, S_Leaves, S_RainLight, S_RainHeavy, S_Thunder_1, S_Thunder_2, S_Bird_1, S_Bird_2, S_Bird_3, S_Bird_4, S_Insects, S_Stream, S_Step_Grass_1, S_Step_Grass_2, S_Step_Grass_3, S_Step_Grass_4, S_Step_Rock_1, S_Step_Rock_2, S_Step_Rock_3, S_Step_Rock_4, S_Cloth_1, S_Cloth_2, S_Launch_1, S_Launch_2, S_Launch_3, S_LaunchTail, S_Steel_Small_1, S_Steel_Small_2, S_Steel_Small_3, S_Steel_Large_1, S_Steel_Large_2, S_Steel_Large_3, S_Dirt_1, S_Dirt_2, S_Dirt_3, S_ServoLoop, S_RingChime, S_UI_Hover, S_UI_Click, S_UI_Confirm, S_UI_Back, S_OpticIn, S_OpticOut, S_ZoomTick, S_MusicMenu |
| /Game/Materials | M_Surface, M_Foliage, M_Target, M_Glint, MPC_Wind |
| /Game/Levels | L_MountainValley |
| /Game/Textures | T_Bark_D, T_Bark_N, T_Bark_ORM, T_Cloth_D, T_Cloth_N, T_Cloth_ORM, T_Dirt_D, T_Dirt_N, T_Dirt_ORM, T_Graphite_D, T_Graphite_N, T_Graphite_ORM, T_GrassBlades_D, T_Grass_D, T_Grass_N, T_Grass_ORM, T_PaintOrange_D, T_PaintOrange_N, T_PaintOrange_ORM, T_PaintWhite_D, T_PaintWhite_N, T_PaintWhite_ORM, T_PineBranch_D, T_Rock_D, T_Rock_N, T_Rock_ORM, T_Shrub_D, T_Snow_D, T_Snow_N, T_Snow_ORM, T_Steel_D, T_Steel_N, T_Steel_ORM, T_TerrainMask, T_Wood_D, T_Wood_N, T_Wood_ORM |

MPC_Wind exposes WindVector (XYZ m/s) and SimTime (seconds). M_Foliage reads both.
M_Target uses Square, ShowRings and Sensor scalar parameters. M_Glint uses Tint vector
and Intensity scalar on engine sphere geometry. M_Surface supports base colour, normal
and ORM textures. Texture dependencies cook through materials. Terrain and imported
material instances may remain map dependencies. Keep station lanes open and align
PlayerStart toward +X. Core tests face crossings only, with no scenery collision.

## Performance and verification

| Preset | Resolution % | Cascades | Foliage / grass | Volumetric clouds and fog |
| --- | --- | --- | --- | --- |
| Low | 65 | 1 | 25% / 20% | off |
| Medium, first run | 75 | 2 | 45% / 40% | off |
| High | 90 | 3 | 75% / 70% | on |
| Epic | 100 | 4 | 100% / 100% | on |

Settings applies resolution separately from quality groups. Default to Medium and 60 fps
in SetToDefaults as well as config. Enable density scaling on foliage types. Use conventional
shadows, raster meshes and sky lighting throughout. Reserve Lumen, Nanite and virtual
shadow maps for a future high-end configuration after profiling shared memory.
Verify first-run import, second launch, cooked asset resolution, both input devices,
pause in flight, backward scrub, save round trip and frame time on the 780M.
UE headers, UHT, Python startup and packaged rendering require a Windows UE toolchain.

## Addenda after contract review

- Multi-target runs: FDeadlineStation::Course and TimeLimit. Flow spawns one ADeadlineTarget per
  entry; ActiveTarget() is the one the marker, launch and scoring use. Snapshots copy its face.
  A timed run that expires in Flight finishes the flight first, then completes.
- Station coordinates come from Private/StationLayout.inl, generated with the terrain so a
  target can never be buried or hidden. Do not type coordinates by hand.
- The importer also creates SM_Terrain_<x><y> (25 tiles), SM_Terrain_Far and the pine LOD1
  meshes. They are map dependencies and are not referenced from C++.
- Simulate now ends exactly at MaxTime.
