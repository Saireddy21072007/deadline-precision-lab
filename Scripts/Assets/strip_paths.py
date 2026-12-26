"""Replace this computer's project path inside exported FBX files.

Blender writes the full path of each texture into the file. The replacement has the
same length, because FBX stores string lengths and offsets.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def strip(path, root=ROOT):
    data = path.read_bytes()
    clean = data
    for text in {str(root), root.as_posix()}:
        old = text.encode()
        clean = clean.replace(old, b"C:/Deadline".ljust(len(old), b"_")[:len(old)])
    if clean != data:
        path.write_bytes(clean)
    return clean != data


if __name__ == "__main__":
    files = sorted((ROOT / "RawAssets").rglob("*.fbx"))
    changed = sum(strip(f) for f in files)
    left = [f.name for f in files if str(Path.home()).encode().lower() in f.read_bytes().lower()]
    print(f"{len(files)} files, {changed} cleaned, {len(left)} still hold a home path {left}")
    sys.exit(bool(left))
