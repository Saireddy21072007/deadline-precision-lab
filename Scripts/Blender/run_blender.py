"""Run DEADLINE Blender scripts headlessly and in parallel.

usage: python run_blender.py [make_props make_nature make_terrain_mesh ...]

Looks for DEADLINE_BLENDER, then blender on PATH, then the Microsoft Store alias.
The Store alias returns before Blender finishes, so completion is read from logs.
"""
import os
import pathlib
import shutil
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
BUILD = HERE.parents[1] / ".build"
LOGS = {"make_props": "props.log", "make_nature": "nature.log", "make_terrain_mesh": "terrain_mesh.log", "bake_cards": "cards.log", "bake_trees": "trees.log",
        "preview_props": "preview_props.log", "preview_valley:deck": "preview_deck.log",
        "preview_valley:overview": "preview_overview.log"}


def blender():
    for c in (os.environ.get("DEADLINE_BLENDER"), shutil.which("blender"),
              os.path.expandvars(r"%LOCALAPPDATA%\Microsoft\WindowsApps\blender-launcher.exe")):
        if c and os.path.lexists(c):
            return c
    sys.exit("Blender not found. Set DEADLINE_BLENDER to blender.exe")


def main():
    names = sys.argv[1:] or ["make_props", "make_nature", "make_terrain_mesh"]
    BUILD.mkdir(exist_ok=True)
    for n in names:
        (BUILD / LOGS[n]).unlink(missing_ok=True)
        subprocess.Popen([blender(), "--background", "--factory-startup", "--python", str(HERE / f"{n.split(':')[0]}.py"), "--", n.partition(":")[2]],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    end, failed = time.time() + 100, False
    for n in names:
        log = BUILD / LOGS[n]
        while not (log.exists() and log.stat().st_size) and time.time() < end:
            time.sleep(.3)
        text = log.read_text() if log.exists() else "TIMED OUT"
        failed |= not text.startswith("OK")
        print(f"== {n}: {text.strip()}")
    sys.exit(failed)


if __name__ == "__main__":
    main()
