# Progress

## 2026-12-26 to 27

1. Inspected the machine: no Unreal, no C++ toolset. Blender, Python and Git present.
2. Built the engine-free simulation core with tests, using a portable compiler.
3. Wrote the architecture and public headers.
4. Generated terrain, props, sounds and the content importer.
5. Changed direction at the owner's request: real units and gravity, a realistic rifle, a natural environment from photographed scans.
6. Wrote gameplay code, then interface, settings and save.
7. Audit and code review; findings fixed (see `../Testing/TEST_REPORT.md`).
8. Wrote stand-in engine headers so all 23 source files can be type-checked without Unreal.
9. Installed Visual Studio 2022 Build Tools and the Epic Games Launcher. The core tests pass with MSVC. Unreal Engine itself is not installed yet.

10. Installed Unreal Engine 5.9. Compiled, imported all content and played through every screen with `Scripts/Validation/play_tour.ps1`. Fixed a HUD crash, long key prompts, a cut-off weather panel and distant trees that used the bark material.

11. Graphics pass: a full meadow, grey rock, denser forest stands, the sun behind the shooter, light bounced from the ground, shaped rest bags and visible rain. Trees stay off every sight line.
12. First packaged Windows build.

**Next:** the long frame at each shot, a hand test with a gamepad, sound balance.
