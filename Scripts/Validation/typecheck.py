"""Type-check the gameplay C++ against hand-written engine declarations, without Unreal.

This finds typos, wrong argument types and header/source mismatches. It does not run
Unreal Header Tool and does not prove that a real build succeeds.
"""
import pathlib
import re
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from run_core_tests import compiler

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / ".build/typecheck"


def main():
    shutil.rmtree(OUT, ignore_errors=True)
    src = OUT / "src"
    stubs = OUT / "stubs"
    src.mkdir(parents=True)
    own = {p.name for p in (ROOT / "Source").rglob("*.h")}
    for p in (ROOT / "Source").rglob("*"):
        if p.suffix not in {".h", ".cpp", ".inl"}:
            continue
        text = p.read_text(encoding="utf-8")
        # What Unreal Header Tool would generate, on one line so error lines still match.
        for m in re.finditer(r"class\s+(?:\w+_API\s+)?(\w+)\s*:\s*public\s+(\w+)\s*\{\s*GENERATED_BODY\(\)", text):
            body = f"public: using Super = {m[2]}; using ThisClass = {m[1]}; static UClass* StaticClass(); private:"
            text = text.replace(m[0], m[0].replace("GENERATED_BODY()", body))
        text = text.replace("GENERATED_BODY()", "")
        (src / p.name).write_text(text, encoding="utf-8")
        for inc in re.findall(r'#include "([^"]+)"', text):
            if inc not in own and not inc.endswith(".inl"):
                f = stubs / inc
                f.parent.mkdir(parents=True, exist_ok=True)
                f.write_text("#pragma once\n" + ("" if inc.endswith(".generated.h") else '#include "UE.h"\n'))
    # One combined unit, as Unreal's unity build does, which also catches clashing helper names.
    names = [p.name for p in sorted(src.glob("*.cpp"))]
    unit = src / "_all.cpp"
    unit.write_text("".join(f'#include "{n}"\n' for n in names))
    quiet = [f"-Wno-{w}" for w in ("unused-parameter", "undefined-internal", "undefined-inline", "undefined-var-template", "overloaded-virtual", "unused-function")]
    code = subprocess.run([*compiler(), "-std=c++20", "-c", "-Wall", "-Wextra", "-Wshadow", *quiet, "-ferror-limit=100",
                           f"-I{src}", f"-I{stubs}", f"-I{ROOT / 'Tests/engine_stubs'}", str(unit), "-o", str(OUT / "all.obj")]).returncode
    print(f"{len(names)} files, {'FAILED' if code else 'no type errors'}")
    return bool(code)


if __name__ == "__main__":
    sys.exit(main())
