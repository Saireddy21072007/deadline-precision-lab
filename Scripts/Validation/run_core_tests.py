"""Build and run the engine-free simulation tests.

Uses clang++/g++ from PATH, or the portable compiler from `pip install ziglang`
(looked up in this Python first, then in %LOCALAPPDATA%/deadline-toolchain).
"""
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def compiler():
    for name in ("clang++", "g++"):
        if shutil.which(name):
            return [name]
    pythons = [sys.executable, os.path.expandvars(r"%LOCALAPPDATA%\deadline-toolchain\Scripts\python.exe")]
    for py in pythons:
        if os.path.exists(py) and subprocess.run([py, "-m", "ziglang", "version"], capture_output=True).returncode == 0:
            return [py, "-m", "ziglang", "c++"]
    sys.exit("No C++ compiler found. Run: python -m pip install ziglang")


def main():
    out = ROOT / ".build"
    out.mkdir(exist_ok=True)
    exe = out / "core_tests.exe"
    subprocess.run([*compiler(), "-std=c++20", "-O2", "-Wall", "-Wextra", "-Wshadow", "-Werror",
                    "-I", str(ROOT / "Source/DeadlineCore/Public"), str(ROOT / "Tests/core_tests.cpp"), "-o", str(exe)], check=True)
    return subprocess.run([str(exe)]).returncode


if __name__ == "__main__":
    sys.exit(main())
