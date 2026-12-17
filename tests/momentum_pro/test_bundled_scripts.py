#!/usr/bin/env python3
"""Every bundled prank script must run cleanly through the production DuckyScript 3 interpreter
and emit only commands, keys and media keys that BadKB accepts."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import badkb_tools  # noqa: E402

FOLDERS = ("Android", "Windows", "iOS", "Ghost_Texter")


class BundledPrankScripts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runner = badkb_tools.Runner()

    @classmethod
    def tearDownClass(cls):
        cls.runner.close()

    def test_library_is_present(self):
        for folder in FOLDERS:
            scripts = list((badkb_tools.SCRIPTS / "Pranks" / folder).glob("*.txt"))
            self.assertGreaterEqual(len(scripts), 10, folder)

    def test_scripts_run_and_emit_valid_commands(self):
        scripts = badkb_tools.bundled_scripts("Pranks")
        self.assertTrue(scripts)
        for path in scripts:
            with self.subTest(script=str(path.relative_to(badkb_tools.SCRIPTS))):
                commands, problems = badkb_tools.check_script(self.runner, path)
                self.assertEqual(problems, [])
                self.assertTrue(commands, "script emits nothing")

    def test_scripts_are_documented(self):
        for path in badkb_tools.bundled_scripts("Pranks"):
            with self.subTest(script=path.name):
                lines = path.read_text(encoding="utf-8").splitlines()
                self.assertEqual(lines[0], "REM DUCKY3")
                self.assertTrue(lines[1].startswith("REM ") and len(lines[1]) > 6, "title line")
                self.assertTrue(any(l.startswith("REM Undo:") for l in lines), "say how to undo it")

    def test_random_scripts_also_valid_with_real_randomness(self):
        for path in badkb_tools.bundled_scripts("Pranks"):
            if "_RANDOM" not in path.read_text(encoding="utf-8"):
                continue
            with self.subTest(script=path.name):
                for _ in range(3):
                    _, problems = badkb_tools.check_script(self.runner, path, random=True)
                    self.assertEqual(problems, [])


class CheckerCatchesMistakes(unittest.TestCase):
    def test_accepts_known_lines(self):
        for line in ("GUI r", "CTRL ALT DELETE", "CTRL-SHIFT ESC", "MEDIA VOLUME_UP", "STRING hi",
                     "DELAY 10", "ENTER", "GUI", "MOUSE_MOVE -127 127", "HOLD ALT", "GLOBE h",
                     "LEFTCLICK", "ALT SHIFT PRINTSCREEN"):
            self.assertIsNone(badkb_tools.check_command(line), line)

    def test_rejects_bad_lines(self):
        for line in ("MEDIA VOLUME_MAX", "MOUSE_MOVE 200 0", "MOUSE_SCROLL 300", "GUI RUN",
                     "OPEN_BROWSER", "DELAY 0", "STRING café"):
            self.assertIsNotNone(badkb_tools.check_command(line), line)


if __name__ == "__main__":
    unittest.main()
