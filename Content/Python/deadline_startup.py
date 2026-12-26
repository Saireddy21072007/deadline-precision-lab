"""Build the game content the first time the project is opened in the editor."""
from pathlib import Path
import runpy

import unreal

ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))


def start_deadline(_delta):
    unreal.unregister_slate_post_tick_callback(handle)
    runpy.run_path(str(ROOT / "Scripts/Automation/setup_content.py"), run_name="__main__")


# build.ps1 -Import runs the setup itself. Otherwise wait for the first editor tick, when a level can be created.
if not (ROOT / "Saved/content-ready.txt").is_file() and "-executepythonscript" not in unreal.SystemLibrary.get_command_line().lower():
    handle = unreal.register_slate_post_tick_callback(start_deadline)
