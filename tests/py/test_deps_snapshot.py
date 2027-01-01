"""tools/deps_snapshot.py: the dependency list CI sends to GitHub's dependency graph."""
import os
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import deps_snapshot  # noqa: E402


class DepsSnapshot(unittest.TestCase):
    def test_lists_the_libraries_firebrat_is_built_with(self):
        v = deps_snapshot.versions()
        for name in ("bitwrench", "xelp", "quikdown", "esptool-js", "pako", "Adafruit_MLX90640", "Adafruit_BusIO", "AsyncTCP", "ESPAsyncWebServer", "LovyanGFX"):
            self.assertIn(name, v)
        self.assertTrue(v["bitwrench"][1].startswith("pkg:npm/bitwrench@"))
        self.assertTrue(v["xelp"][1].startswith("pkg:github/deftio/xelp@"))

    def test_snapshot_has_the_submission_api_shape(self):
        s = deps_snapshot.snapshot("a" * 40, "refs/heads/main")
        self.assertEqual(s["version"], 0)
        for key in ("sha", "ref", "job", "detector", "scanned", "manifests"):
            self.assertIn(key, s)
        purls = [d["package_url"] for m in s["manifests"].values() for d in m["resolved"].values()]
        self.assertEqual(len(purls), 10)
        self.assertTrue(all("@" in p for p in purls))


if __name__ == "__main__":
    unittest.main()
