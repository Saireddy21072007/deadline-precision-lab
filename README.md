# DEADLINE: Precision Lab

A first-person precision-shooting and physics game for Windows, made with Unreal Engine 5.9. Stand above a mountain valley, read the wind, say where the bullet will land on a steel plate, fire, and see exactly what moved it.

![Main menu over the valley](Documentation/Assets/game_menu.jpg)

| Evening on the deck | Through the scope | Heavy rain |
| --- | --- | --- |
| ![Evening](Documentation/Assets/game_evening.jpg) | ![Scope](Documentation/Assets/game_scope.jpg) | ![Rain](Documentation/Assets/game_rain.jpg) |

*Screenshots from the running game, Medium preset.*

## State

Playable. The game compiles, imports its content, plays through every screen and packages as a standalone Windows build with Unreal Engine 5.9. Gamepad input and sound balance still need a person to check them. Results and known gaps are in [TEST_REPORT.md](Documentation/Testing/TEST_REPORT.md).

## Set up (once)

1. Install the [Epic Games Launcher](https://store.epicgames.com/download), sign in, and install **Unreal Engine 5.9** from its Unreal Engine tab. Allow about 60 GB.
2. Install **Visual Studio 2022** (Community is free) with the workload **Game development with C++**, including a Windows 11 SDK.
3. Copy this folder to a short path outside OneDrive, for example `C:\Dev\Deadline`. Unreal writes many gigabytes of temporary files that OneDrive would try to upload, and long paths can break builds.

## Build and play

In PowerShell, from the project folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\Build\build.ps1 -Import -Play
```

This compiles the code, builds all `/Game` content from `RawAssets`, and starts the game. Later runs need only `-Play`. Use `-Package` for a standalone build; start it with `Saved\Package\Windows\Deadline.exe`.

If the build fails, the messages near the end of the window name the file and line. If the import fails, look near the end of `Saved\Logs\Deadline.log`.

## Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Move, run | WASD, Left Shift | Left stick, press left stick |
| Look | Mouse | Right stick |
| Scope | Right mouse | Left trigger |
| Fire | Left mouse | Right trigger |
| Zoom | Wheel | D-pad up and down |
| Focus distance | Q, E | Shoulder buttons |
| Place prediction | F | X |
| Weather panel | Tab | View |
| Replay, continue | R, Space | Y, A |
| Pause | Esc | Menu |

All of them can be changed in Settings.

## Checks that run without Unreal

```powershell
python Scripts\Validation\run_core_tests.py     # physics, scoring, lessons, progression
python Tests\test_setup_content.py              # content importer against a stand-in editor
```

They need Python 3.10+ and either clang++, g++ or `python -m pip install ziglang`.

With Unreal installed, `Scripts\Validation\play_tour.ps1` plays through the game without a window and saves screenshots and frame times in `.build\TourUser\Saved\Tour`.

## Documents

[Vision](Documentation/Design/PRODUCT_VISION.md) · [Game design](Documentation/Design/GAME_DESIGN_DOCUMENT.md) · [Physics](Documentation/Design/PHYSICS_MODEL_SPEC.md) · [Architecture](Documentation/Architecture/TECHNICAL_ARCHITECTURE.md) · [Structure](Documentation/Architecture/PROJECT_STRUCTURE.md) · [Tasks](Documentation/Project/TASK_TRACKER.md) · [Progress](Documentation/Project/PROGRESS.md) · [Performance](Documentation/Testing/PERFORMANCE_REPORT.md) · [Licences](Documentation/Assets/ASSET_LICENSES.md) · [Safety scope](Documentation/Design/SAFETY_AND_SIMULATION_SCOPE.md)
