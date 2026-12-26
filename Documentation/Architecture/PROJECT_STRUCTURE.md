# Project structure

```
Deadline.uproject
Config/                 engine, input and scalability defaults
Content/Python/         editor start-up hook; every other /Game asset is generated
RawAssets/              FBX, PNG, WAV and terrain layout, made by scripts
Source/DeadlineCore/    simulation rules; C++ standard library only
Source/Deadline/        Unreal module: flow, player, targets, environment, audio, UI, save
Scripts/Assets/         scan download; audio, texture and terrain generators
Scripts/Blender/        mesh generators and previews
Scripts/Automation/     setup_content.py, the /Game builder
Scripts/Build/          build.ps1
Scripts/Validation/     test runners and the Unreal type check
Tests/                  core tests and the importer test
Documentation/          Design, Architecture, Assets, Testing
```

## Differences from the brief

- `Content/` holds Meshes, Textures, Materials, Audio and Levels only. Folders such as Weather or GameModes would be empty, since those systems are C++.
- The Unreal module keeps `Public` and `Private` flat. It has about twenty source files; nine subfolders would hide more than they organise.
- Binary `.uasset` files are not in the repository because Unreal was not available to create them. Commit `Content/` after the first import.
