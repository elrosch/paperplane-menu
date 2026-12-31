#!/usr/bin/env python3
"""PLATFORM=a133p's frontend folder (the TrimUI Brick): what it takes from where. Nothing is built or packed here.

  PAPERPLANE_BASE=/path/to/paperplane python3 -I tests/test_a133p_package.py"""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = os.environ.get("PAPERPLANE_BASE")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import build_previews  # noqa: E402
import build_theme  # noqa: E402
import buildstamp  # noqa: E402
import make_frontend  # noqa: E402
import stage_packages  # noqa: E402


class A133P(unittest.TestCase):
    def test_every_core_but_the_two_it_leaves_out(self):
        self.assertEqual([c for c in stage_packages.cores_of("h700") if c not in stage_packages.cores_of("a133p")],
                         list(stage_packages.LEFT_OUT["a133p"]))

    def test_no_standalone_emulator(self):
        self.assertEqual(stage_packages.standalone_archives("a133p"), [])
        self.assertEqual([t for _p, t, _o in stage_packages.wanted("a133p") if t.startswith("ppsspp-standalone")], [])
        self.assertTrue(stage_packages.standalone_archives("h700"))

    def test_the_menu_and_its_media_helper_are_the_h700s(self):
        a, h = make_frontend.CHIPS["a133p"], make_frontend.CHIPS["h700"]
        for key in ("binary", "media", "themec", "scrape", "raproxy", "romm"):
            self.assertEqual(a[key], h[key], key)
        self.assertEqual(buildstamp.frontend_outputs("a133p"), ["menu", "media-h700", "assets", "ra-defaults-a133p", "previews-a133p"])

    def test_the_vulkan_drivers_shaders(self):
        """Each core's slang preset names a shader that the folder has."""
        c = make_frontend.CHIPS["a133p"]
        have = {**make_frontend.shader_files(), **make_frontend.shader_files(c["shaders"])}
        for core in stage_packages.cores_of("a133p"):
            for arc, text in make_frontend.slang_presets(stage_packages.CORE_LIBRARY_NAME[core]).items():
                name = text.decode().split('"')[1]
                self.assertIn(name[len("../"):], have, arc)

    def test_the_game_boys_frames(self):
        """Each has its picture at the panel's size with a hole in it, its overlay and its settings, and their origin is
        named."""
        files = make_frontend.bezel_files(make_frontend.CHIPS["a133p"]["bezels"])
        self.assertIn("bezels/README.txt", files)
        for system in ("gb", "gbc", "gba"):
            base = f"bezels/{system}-1024x768"
            with open(os.path.join(make_frontend.ROOT, files[base + ".png"]), "rb") as fh:
                head = fh.read(33)
            self.assertEqual((int.from_bytes(head[16:20], "big"), int.from_bytes(head[20:24], "big")), (1024, 768))
            self.assertEqual(head[25], 6)  # with transparency
            with open(os.path.join(make_frontend.ROOT, files[base + ".cfg"])) as fh:
                self.assertIn(f'input_overlay = "/frontend/paperplane/{base}.ovl"', fh.read())
            with open(os.path.join(make_frontend.ROOT, files[base + ".ovl"])) as fh:
                self.assertIn(f'overlay0_overlay = "{system}-1024x768.png"', fh.read())

    def test_its_screen(self):
        self.assertEqual(build_previews.sizes_of("a133p"), ["1024x768"])
        self.assertEqual(build_theme.SIZES["a133p"], [(1024, 768)])

    @unittest.skipUnless(BASE, "PAPERPLANE_BASE is not set")
    def test_every_package_has_a_build_for_the_chip(self):
        pkg = stage_packages.pkg()
        for _path, target, output in stage_packages.wanted("a133p"):
            build = pkg.load(target, BASE)["build"]
            self.assertIn("a133p", build["chips"], target)
            self.assertIn(output, build["outputs"], target)


if __name__ == "__main__":
    unittest.main()
