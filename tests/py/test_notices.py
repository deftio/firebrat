"""tools/notices.py and THIRD_PARTY_NOTICES.md: every dependency has its licence listed and shipped."""
import os
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import deps_snapshot  # noqa: E402
import notices  # noqa: E402


class Notices(unittest.TestCase):
    def test_every_dependency_has_a_licence_entry(self):
        names = {c[0] for c in notices.COMPONENTS}
        for dep in deps_snapshot.versions():
            self.assertIn(dep, names, "add %s to tools/notices.py and THIRD_PARTY_NOTICES.md" % dep)

    def test_the_notices_file_lists_every_component(self):
        text = open(os.path.join(ROOT, "THIRD_PARTY_NOTICES.md"), encoding="utf-8").read()
        for c in notices.COMPONENTS:
            self.assertIn(c[0], text)

    def test_vendored_licence_files_exist(self):
        for name, _, _, files in notices.COMPONENTS:
            for f in files or []:
                if not f.startswith(notices.LIBDEPS):
                    self.assertTrue(os.path.exists(os.path.join(ROOT, f)), f)

    def test_licence_names_firebrat(self):
        self.assertIn("Firebrat\nCopyright (c)", open(os.path.join(ROOT, "LICENSE")).read())


if __name__ == "__main__":
    unittest.main()
