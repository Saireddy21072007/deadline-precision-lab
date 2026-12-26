"""Entry point for build.ps1 -Import. A bare file name avoids quoting trouble when the project path has spaces."""
from pathlib import Path
import runpy

import unreal

runpy.run_path(str((Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Scripts/Automation/setup_content.py")), run_name="__main__")
