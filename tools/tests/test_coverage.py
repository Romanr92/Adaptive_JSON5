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

    def test_from_report_rejects_a_threshold_it_cannot_check(self):
        # branches.json has no line or function totals, so --fail-under must not pass silently.
        completed = subprocess.run([sys.executable, str(REPOSITORY / "tools" / "coverage.py"),
                                    "--from-report", "missing.json", "--fail-under", "100"],
                                   capture_output=True, text=True)
        self.assertEqual(completed.returncode, 2, completed.stderr)
        self.assertIn("--fail-under needs line and function totals", completed.stderr)


def fake_report(files):
    """Build a gcovr JSON report from {path: {line: [branch counts]}}."""
    return {"files": [{"file": path, "lines": [{"line_number": number, "branches": [{"count": c} for c in counts]}
                                               for number, counts in lines.items()]}
                      for path, lines in files.items()]}


class ComponentTests(unittest.TestCase):
    """Branch coverage per component and the parser branch gate (#220)."""

    def setUp(self):
        import tempfile
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        source = self.root / "core" / "src" / "parser"
        source.mkdir(parents=True)
        (source / "a.cpp").write_text("int f(int x)\n{\n  if (x) { return 1; }\n  if (x) { return 1; }\n}\n",
                                      encoding="utf-8")

    def tearDown(self):
        self.temporary.cleanup()

    def test_paths_map_to_components(self):
        cases = {"core/src/parser/parser_engine.cpp": "parser", "includes/adaptive_json5/parser.hpp": "parser",
                 "core/includes/value/big_unsigned.hpp": "parser", "core/src/schema/validate.cpp": "schema",
                 "includes/adaptive_json5/schema.hpp": "schema", "includes/adaptive_json5/schema/validate.hpp": "schema",
                 "core/includes/schema/schema_graph.hpp": "schema", "core/src/hosted/parse.cpp": "hosted",
                 "includes/adaptive_json5/hosted/parse.hpp": "hosted", "cli/src/report.cpp": "cli"}
        for path, component in cases.items():
            with self.subTest(path=path):
                self.assertEqual(coverage.component_of(path), component)

    def test_totals_are_counted_per_component(self):
        report = fake_report({"core/src/parser/a.cpp": {3: [1, 0]}, "cli/src/b.cpp": {1: [2, 3]}})
        self.assertEqual(coverage.component_totals(report), {"parser": [1, 2], "cli": [2, 2]})

    def test_uncovered_branches_name_code_and_occurrence(self):
        report = fake_report({"core/src/parser/a.cpp": {3: [1, 0], 4: [0, 1]}})
        found = list(coverage.uncovered_branches(report, self.root))
        self.assertEqual(found, [("parser", "core/src/parser/a.cpp", 3, 1, 1, "if (x) { return 1; }"),
                                 ("parser", "core/src/parser/a.cpp", 4, 0, 2, "if (x) { return 1; }")])

    def check(self, report, justifications):
        return coverage.check_parser_branches(report, justifications, self.root)

    def entry(self, occurrence, branch, status):
        return {"file": "core/src/parser/a.cpp", "code": "if (x) { return 1; }", "occurrence": occurrence,
                "branch": branch, "status": status, "reason": "test"}

    def test_full_coverage_passes(self):
        self.assertEqual(self.check(fake_report({"core/src/parser/a.cpp": {3: [1, 1]}}), []), ([], 0, 0))

    def test_unjustified_branch_fails(self):
        problems, _, _ = self.check(fake_report({"core/src/parser/a.cpp": {3: [1, 0]}}), [])
        self.assertEqual(len(problems), 1)
        self.assertIn("uncovered: core/src/parser/a.cpp:3 branch 1", problems[0])

    def test_only_an_approved_justification_passes(self):
        report = fake_report({"core/src/parser/a.cpp": {3: [1, 0]}})
        self.assertEqual(self.check(report, [self.entry(1, 1, "Approved")]), ([], 1, 0))
        problems, approved, proposed = self.check(report, [self.entry(1, 1, "Proposed")])
        self.assertEqual((approved, proposed), (0, 1))
        self.assertIn("not approved", problems[0])

    def test_occurrence_distinguishes_identical_lines(self):
        report = fake_report({"core/src/parser/a.cpp": {4: [0, 1]}})
        problems, _, _ = self.check(report, [self.entry(1, 0, "Approved")])
        self.assertEqual(len(problems), 2)  # Line 4 is unjustified and the entry for line 3 is stale.
        self.assertEqual(self.check(report, [self.entry(2, 0, "Approved")]), ([], 1, 0))

    def test_stale_and_duplicate_justifications_fail(self):
        report = fake_report({"core/src/parser/a.cpp": {3: [1, 1]}})
        problems, _, _ = self.check(report, [self.entry(1, 1, "Approved"), self.entry(1, 1, "Approved")])
        self.assertTrue(any("duplicate" in p for p in problems))
        self.assertTrue(any("stale" in p for p in problems))

    def copies_report(self, float_counts, double_counts):
        """Two template copies of line 3, as gcovr reports instantiations."""
        lines = [{"line_number": 3, "function_name": name, "branches": [{"count": c} for c in counts]}
                 for name, counts in (("f<float>", float_counts), ("f<double>", double_counts))]
        return {"files": [{"file": "core/src/parser/a.cpp", "lines": lines}]}

    def test_a_copy_losing_coverage_is_not_hidden_by_another_copys_entry(self):
        # The entry covers branch 1 of the float copy only; the double copy is covered.
        entry = self.entry(1, 1, "Approved")
        self.assertEqual(self.check(self.copies_report([1, 0], [1, 1]), [entry]), ([], 1, 0))
        # The reachable double copy loses coverage: the same key now matches two copies.
        problems, _, _ = self.check(self.copies_report([1, 0], [1, 0]), [entry])
        self.assertEqual(len(problems), 1)
        self.assertIn("uncovered copies changed", problems[0])

    def test_copies_records_every_uncovered_copy(self):
        entry = dict(self.entry(1, 1, "Approved"), copies=2)
        self.assertEqual(self.check(self.copies_report([1, 0], [1, 0]), [entry]), ([], 2, 0))
        problems, _, _ = self.check(self.copies_report([1, 0], [1, 1]), [entry])
        self.assertIn("uncovered copies changed", problems[0])

    def test_other_components_are_not_gated(self):
        report = fake_report({"cli/src/b.cpp": {1: [0, 0]}, "core/src/schema/c.cpp": {1: [0]}})
        self.assertEqual(self.check(report, []), ([], 0, 0))

    def test_committed_justifications_are_well_formed(self):
        import json
        data = json.loads(coverage.JUSTIFICATIONS.read_text(encoding="utf-8"))
        for item in data["branches"]:
            with self.subTest(item=item):
                self.assertEqual(coverage.component_of(item["file"]), "parser")
                self.assertIn(item["status"], ("Proposed", "Approved"))
                self.assertTrue(item["reason"].strip())
                self.assertIsInstance(item["branch"], int)
                self.assertGreaterEqual(item.get("copies", 1), 1)
                self.assertTrue(item["code"])


if __name__ == "__main__":
    unittest.main()
