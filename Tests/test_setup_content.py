"""Run the editor import script against a recording stand-in for the unreal module.

This proves the script's own logic, file names and cross-references. It cannot prove
that the real editor accepts the calls.
"""
import json
import pathlib
import runpy
import sys
import types
import unittest
from unittest import mock

ROOT = pathlib.Path(__file__).resolve().parents[1]


class SetupContent(unittest.TestCase):
    def test_everything_referenced_exists(self):
        u = mock.MagicMock(name="unreal")
        assets, spawned, fills = {}, [], []
        u.Paths.convert_relative_path_to_full.return_value = str(ROOT)

        def add(path):
            stem = path.rsplit("/", 1)[1]
            a = assets.setdefault(path, mock.MagicMock(name=stem))
            if stem.startswith("SM_"):
                a.get_editor_property.side_effect = lambda k: [] if k == "static_materials" else mock.MagicMock()
                box = a.get_bounding_box.return_value
                box.min.y, box.max.y = -50, 50
                if stem[-2:].isdigit():
                    tx, ty = int(stem[-2]), int(stem[-1])
                    box.min.x, box.max.x = -60000 + tx * 40000, -20000 + tx * 40000
                    box.min.y, box.max.y = -100000 + ty * 40000, -60000 + ty * 40000
            return a

        def import_tasks(tasks):
            for t in tasks:
                p = {c.args[0]: c.args[1] for c in t.set_editor_property.call_args_list}
                self.assertTrue(pathlib.Path(p["filename"]).is_file())
                add(f"{p['destination_path']}/{p['destination_name']}")
        u.AssetImportTask.side_effect = lambda: mock.MagicMock()
        tools = u.AssetToolsHelpers.get_asset_tools.return_value
        tools.import_asset_tasks.side_effect = import_tasks
        tools.create_asset.side_effect = lambda name, folder, *a: add(f"{folder}/{name}")
        u.EditorAssetLibrary.does_asset_exist.side_effect = lambda p: p in assets
        u.load_asset.side_effect = assets.get
        u.DeadlineWindMast, u.DeadlineScatter = type("WindMast", (), {}), type("Scatter", (), {})
        u.DeadlineEnvironment, u.PlayerStart = type("Environment", (), {}), type("PlayerStart", (), {})
        systems = {}
        u.get_editor_subsystem.side_effect = lambda c: systems.setdefault(id(c), mock.MagicMock())
        actors = u.get_editor_subsystem(u.EditorActorSubsystem)
        meshes = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        meshes.set_lod_from_static_mesh.return_value = 1
        far_slot = {}
        meshes.set_lod_material_slot.side_effect = lambda mesh, slot, lod, section: far_slot.update({id(mesh): slot})
        meshes.get_lod_material_slot.side_effect = lambda mesh, lod, section: far_slot.get(id(mesh))

        def spawn(what, at, turn):
            a = mock.MagicMock()
            a.fill.side_effect = lambda mesh, spots, *r: fills.append(len(spots))
            spawned.append(what)
            return a
        actors.spawn_actor_from_class.side_effect = spawn
        actors.spawn_actor_from_object.side_effect = spawn
        with mock.patch.dict(sys.modules, unreal=u), mock.patch("pathlib.Path.write_text") as ready, mock.patch("pathlib.Path.unlink"):
            runpy.run_path(str(ROOT / "Scripts/Automation/setup_content.py"), run_name="__main__")
        ready.assert_called_once()
        layout = json.loads((ROOT / "RawAssets/Terrain/layout.json").read_text())
        self.assertEqual(sorted(fills), sorted(len(v) for v in layout["foliage"].values()))
        self.assertEqual(spawned.count(u.DeadlineWindMast), 4)
        self.assertEqual(spawned.count(u.PlayerStart), 1)
        header = (ROOT / "Source/Deadline/Public/DeadlineAssets.h").read_text()
        import re
        wanted = {p.split(".")[0] for p in re.findall(r'TEXT\("(/Game/[^"]+\.[^"]+)"\)', header)}
        made = set(assets) | {"/Game/Levels/L_MountainValley"}
        self.assertEqual(wanted - made, set(), "C++ refers to assets the importer does not make")

    def test_blender_slots_have_materials(self):
        script = (ROOT / "Scripts/Automation/setup_content.py").read_text()
        import re
        used = set(re.findall(r'(?:box|rod|lathe|card|absorb)\((?:p, )?"(\w+)"', "".join(
            (ROOT / f"Scripts/Blender/{n}.py").read_text() for n in ("make_props", "make_nature"))))
        self.assertTrue(used)
        for name in used:
            self.assertIn(f'"{name}"' if f'"{name}"' in script else f'"M_{name}"', script)


if __name__ == "__main__":
    unittest.main()
