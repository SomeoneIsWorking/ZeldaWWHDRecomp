#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""What a finished release build leaves behind (release_inputs.cleared)."""
from pathlib import Path
import tempfile
import unittest

import release_inputs


class Cleared(unittest.TestCase):
    def test_downloads_kept_names_and_archives_stay(self):
        with tempfile.TemporaryDirectory() as folder:
            work, out, elsewhere = (Path(folder) / n for n in ("work", "dist", "elsewhere"))
            package = out / "Game-v1"
            for d in (work / "rel/obj", work / "zig-cache", work / "sdl3/lib", package / "tools", elsewhere):
                d.mkdir(parents=True)
            for f in (work / "source.tar.gz", work / "rel/obj/a.o", out / "Game-v1.zip", elsewhere / "mine"):
                f.write_text("x")
            (work / "link").symlink_to(elsewhere)
            release_inputs.cleared(work, package, keep=("sdl3",))
            self.assertEqual(sorted(p.name for p in work.iterdir()), ["link", "sdl3", "source.tar.gz"])
            self.assertEqual([p.name for p in out.iterdir()], ["Game-v1.zip"])
            self.assertTrue((elsewhere / "mine").exists())


if __name__ == "__main__":
    unittest.main()
