"""VERSION is the one place the version is set; tools/version.py derives the rest."""
import os
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import version  # noqa: E402


class Version(unittest.TestCase):
    def test_every_copy_matches_VERSION(self):
        self.assertEqual(version.stale(), [], "run: make version")

    def test_no_hand_written_version_left_in_the_firmware(self):
        with open(os.path.join(ROOT, "src", "config.h")) as f:
            self.assertNotIn("#define FB_VERSION", f.read())


if __name__ == "__main__":
    unittest.main()
