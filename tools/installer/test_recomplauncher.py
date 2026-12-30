#!/usr/bin/env python3
"""Tests of RecompLauncher's setup step (no game files, no network): python3 test_recomplauncher.py"""
import json
import os
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import recomplauncher  # noqa: E402
import setup  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")


class Lines(recomplauncher.StepOutput):
    def __init__(self):
        self.lines = []
        super().__init__(self.lines.append)


class StepOutputTest(unittest.TestCase):
    def test_every_step_has_a_place_and_the_bar_only_grows(self):
        self.assertEqual(set(recomplauncher.STEP_STARTS), set(setup.STEP_TITLES))
        out = Lines()
        for sid in ("archive", "compiler", "extract", "translate", "compile", "app", "shaders"):
            out.emit({"event": "step", "id": sid, "title": sid, "n": 1, "total": 7})
            for done in (0, 1, 2, 0, 1):
                out.emit({"event": "progress", "label": "", "done": done, "total": 2, "detail": ""})
        fractions = [float(line.split()[1]) for line in out.lines]
        self.assertEqual(fractions, sorted(fractions))
        self.assertLessEqual(fractions[-1], 1.0)

    def test_the_same_line_is_not_repeated(self):
        out = Lines()
        out.emit({"event": "step", "id": "compile", "title": "Compiling", "n": 1, "total": 1})
        for done in range(1000):
            out.emit({"event": "progress", "label": "", "done": done, "total": 1000, "detail": str(done)})
        self.assertLess(len(out.lines), 60)


class PlanTest(unittest.TestCase):
    def test_a_picked_folder_is_copied_under_the_launcher_and_the_copy_is_a_step(self):
        with mock.patch.multiple(setup, PORTABLE=True, LAUNCHER_DATA="data"):
            self.assertIn("copy", setup.plan_steps("folder"))
        with mock.patch.multiple(setup, PORTABLE=True, LAUNCHER_DATA=""):
            self.assertNotIn("copy", setup.plan_steps("folder"))


class PrepareTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.data = os.path.join(self.temp.name, "Łukasz", "recompdata")
        os.makedirs(self.data)
        self.copy = os.path.join(self.temp.name, "game.wua")
        with open(self.copy, "wb") as f:
            f.write(b"x")
        self.out = Lines()
        self.state = {}
        self.installed = False
        self.ctx = SimpleNamespace(version="v2", data_dir=self.data, game_dir=os.path.join(self.data, "game"),
                                   state=lambda: dict(self.state), installed=lambda: self.installed)

    def run_step(self, copy=None, install=None, game_there=False, sources=(None, [])):
        args = SimpleNamespace(copy=copy, disc_key=None, common_key=None)
        self.install = mock.Mock(side_effect=install or (lambda *a: {"version": "v2"}))
        self.imported = mock.Mock()
        with mock.patch.multiple(setup, Ctx=lambda a: self.ctx, install=self.install, have_save=lambda d: False,
                                 valid_game_folder=lambda p: game_there, import_sources=lambda: sources,
                                 import_existing=self.imported):
            return recomplauncher.prepare(setup, args, self.out)

    def written(self):
        with open(os.path.join(self.data, "install.json")) as f:
            return json.load(f)

    def test_first_build_remembers_the_copy(self):
        self.assertEqual(self.run_step(self.copy), 0)
        self.assertEqual(self.install.call_args.args[1], ("archive", self.copy))
        self.assertEqual(self.written()["picked_copy"], recomplauncher.copy_identity(self.copy))

    def test_current_build_is_kept(self):
        self.installed = True
        self.state = {"version": "v2", "picked_copy": recomplauncher.copy_identity(self.copy)}
        for copy in (self.copy, None):
            self.assertEqual(self.run_step(copy), 0)
            self.assertEqual(self.out.lines[-1], "progress 1 Already built")
            self.install.assert_not_called()

    def test_new_release_builds_from_the_kept_game(self):
        self.installed = True
        self.state = {"version": "v1", "picked_copy": ["game.wua", 1, 2]}
        self.assertEqual(self.run_step(None, game_there=True), 0)
        self.assertEqual(self.install.call_args.args[1][0], "installed")
        self.assertEqual(self.written()["picked_copy"], ["game.wua", 1, 2])

    def test_another_copy_is_built_from(self):
        self.installed = True
        self.state = {"version": "v2", "picked_copy": ["other.wua", 9, 9]}
        self.assertEqual(self.run_step(self.copy, game_there=True), 0)
        self.assertEqual(self.install.call_args.args[1], ("archive", self.copy))

    def test_refused_copy_names_its_input(self):
        def refuse(*a):
            self.out.emit({"event": "step", "id": "archive", "title": "", "n": 1, "total": 1})
            raise setup.SetupError("this archive contains only the update")
        self.assertEqual(self.run_step(self.copy, refuse), 1)
        self.assertEqual(self.out.lines[-1], "wrong-input game This archive contains only the update")

    def test_full_drive_and_build_errors_do_not_blame_the_copy(self):
        for step, error in (("extract", setup.NoSpace("not enough free disk space")), ("compile", setup.SetupError("compiler"))):
            def fail(*a):
                self.out.emit({"event": "step", "id": step, "title": "", "n": 1, "total": 1})
                raise error
            self.assertEqual(self.run_step(self.copy, fail), 1)
            self.assertFalse(self.out.lines[-1].startswith("wrong-input"))

    def test_missing_disc_key(self):
        image = os.path.join(self.temp.name, "game.wux")
        open(image, "wb").close()
        self.assertEqual(self.run_step(image), 1)
        self.assertTrue(self.out.lines[-1].startswith("wrong-input disc-key "), self.out.lines[-1])

    def test_no_copy_and_nothing_kept(self):
        self.assertEqual(self.run_step(None), 1)
        self.install.assert_not_called()

    def test_earlier_saves_are_copied(self):
        self.assertEqual(self.run_step(self.copy, sources=("/somewhere/save", [])), 0)
        self.imported.assert_called_once_with(self.data)


class EnvironmentTest(unittest.TestCase):
    def test_programs_started_by_setup_get_none_of_it(self):
        environ = {"RECOMPLAUNCHER": "1", "RECOMPLAUNCHER_DATA": "/d", "PATH": "/bin"}
        self.assertEqual(recomplauncher.take_environment(environ), {"RECOMPLAUNCHER": "1", "RECOMPLAUNCHER_DATA": "/d"})
        self.assertEqual(environ, {"PATH": "/bin"})


class ManifestTest(unittest.TestCase):
    def setUp(self):
        with open(os.path.join(ROOT, "recomplauncher.json"), encoding="utf-8") as f:
            self.manifest = json.load(f)

    def test_it_names_what_setup_reads(self):
        ids = {i["id"] for i in self.manifest["inputs"]}
        self.assertLessEqual({recomplauncher.COPY_INPUT, recomplauncher.DISC_KEY_INPUT}, ids)
        self.assertEqual(set(self.manifest["inputs"][0]["check"]["ids"]), set(setup.SUPPORTED_BUILDS))
        self.assertEqual(self.manifest["prepare"]["args"][0], "--prepare")

    def test_it_names_this_product(self):
        with open(os.path.join(ROOT, "tools", "product.json"), encoding="utf-8") as f:
            product = json.load(f)
        self.assertEqual((self.manifest["name"], self.manifest["repo"]), (product["name"], product["repository"]))
        programs = self.manifest["start"]["program"]
        self.assertEqual(programs, self.manifest["prepare"]["program"])
        self.assertIn(product["name"] + ".exe", programs)
        self.assertTrue(programs[0].startswith(product["package"]))

    def test_the_launcher_offers_to_delete_only_a_copied_game(self):
        """folders.game is what the launcher takes for a whole copy; it then offers to delete the player's own file."""
        def counts(data):
            return any("if" not in place or os.path.exists(place["if"].replace("{data}", data))
                       for place in self.manifest["folders"]["game"])
        with tempfile.TemporaryDirectory() as data:
            os.makedirs(os.path.join(data, "game", "code"))
            open(os.path.join(data, "game", "content.txt"), "w").close()  # the disc image is read where it is
            self.assertFalse(counts(data))
            os.makedirs(os.path.join(data, "game", "content"))
            self.assertTrue(counts(data))


if __name__ == "__main__":
    unittest.main()
