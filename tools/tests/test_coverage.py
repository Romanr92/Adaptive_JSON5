# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for the gcovr version check of tools/coverage.py (issue #158, R2-FS-06)."""

import importlib.metadata
from pathlib import Path
import re
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import coverage  # noqa: E402

REPOSITORY = Path(__file__).resolve().parents[2]


def installed(version):
    """Return a version lookup reporting the given gcovr version."""
    def lookup(name):
        assert name == "gcovr"
        return version
    return lookup


def missing(name):
    raise importlib.metadata.PackageNotFoundError(name)


class GcovrVersionTests(unittest.TestCase):
    def test_pinned_version_is_accepted(self):
        self.assertIsNone(coverage.gcovr_version_problem(installed(coverage.GCOVR_VERSION)))

    def test_other_versions_fail_with_both_versions_named(self):
        for version in ("8.5", "8.6.1", "9.0", "7.2"):
            with self.subTest(version=version):
                problem = coverage.gcovr_version_problem(installed(version))
                self.assertIsNotNone(problem)
                self.assertIn(f"gcovr {version} is installed", problem)
                self.assertIn(f"requires gcovr {coverage.GCOVR_VERSION}", problem)
                self.assertIn(f"pip install gcovr=={coverage.GCOVR_VERSION}", problem)

    def test_missing_gcovr_fails_with_install_hint(self):
        problem = coverage.gcovr_version_problem(missing)
        self.assertIn("gcovr is missing", problem)
        self.assertIn(f"gcovr=={coverage.GCOVR_VERSION}", problem)

    def test_workflow_installs_the_pinned_version(self):
        # Both coverage workflows install from the hashed requirements file (#131), which pins this version.
        requirements = (REPOSITORY / "tools/coverage-requirements.txt").read_text(encoding="utf-8")
        self.assertEqual(re.findall(r"^gcovr==([0-9.]+)", requirements, re.M), [coverage.GCOVR_VERSION])
        for name in ("unit-test-coverage.yml", "coverage-self-check.yml"):
            with self.subTest(workflow=name):
                workflow = (REPOSITORY / ".github/workflows" / name).read_text(encoding="utf-8")
                self.assertIn("pip install --require-hashes -r tools/coverage-requirements.txt", workflow)
                self.assertNotIn("gcovr==", workflow)

    def test_script_rejects_a_mismatch_before_building(self):
        # Run the real entry point with a stub gcovr distribution of another version.
        stub = f"""
import importlib.metadata, runpy, sys
real = importlib.metadata.version
importlib.metadata.version = lambda name: "0.1" if name == "gcovr" else real(name)
sys.argv = ["coverage.py"]
runpy.run_path({str(REPOSITORY / 'tools' / 'coverage.py')!r}, run_name="__main__")
"""
        completed = subprocess.run([sys.executable, "-c", stub], capture_output=True, text=True)
        self.assertEqual(completed.returncode, 2, completed.stderr)
        self.assertIn(f"gcovr 0.1 is installed, but the coverage evidence requires gcovr {coverage.GCOVR_VERSION}",
                      completed.stderr)


if __name__ == "__main__":
    unittest.main()
