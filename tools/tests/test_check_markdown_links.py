# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for tools/check_markdown_links.py (issue #134, DOC-04)."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import check_markdown_links as check  # noqa: E402


class SlugTests(unittest.TestCase):
    def test_github_slug_rules(self):
        cases = {"Minimum unit regression checklist": "minimum-unit-regression-checklist",
                 "P030 — Owned value/container model": "p030--owned-valuecontainer-model",
                 "`json5_document` API": "json5_document-api",
                 "4. Reflections on Trusting Trust": "4-reflections-on-trusting-trust",
                 "CA-04.1 Assumption: integrators verify": "ca-041-assumption-integrators-verify"}
        for heading, expected in cases.items():
            with self.subTest(heading=heading):
                self.assertEqual(check.slug(heading), expected)


class CheckFileTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="aj5-links-")
        self.root = Path(self.temporary.name)
        (self.root / "docs").mkdir()
        (self.root / "docs" / "target.md").write_text(
            "# Title\n\n## Section\n\n## Section\n\n<a id=\"custom\"></a>\n", encoding="utf-8")

    def tearDown(self):
        self.temporary.cleanup()

    def problems(self, text):
        source = self.root / "docs" / "source.md"
        source.write_text(text, encoding="utf-8")
        return check.check_file(source, self.root)

    def test_valid_links_and_anchors_pass(self):
        text = ("[a](target.md) [b](target.md#section) [c](target.md#section-1) [d](target.md#custom)\n"
                "[e](#local) [f](https://example.com/missing.md) [g](../docs)\n\n## Local\n")
        self.assertEqual(self.problems(text), [])

    def test_missing_file_and_anchor_are_reported(self):
        problems = self.problems("[a](missing.md)\n[b](target.md#nowhere)\n")
        self.assertEqual(len(problems), 2)
        self.assertIn("missing target missing.md", problems[0])
        self.assertIn("missing anchor #nowhere", problems[1])

    def test_code_is_ignored(self):
        self.assertEqual(self.problems("```\n[a](missing.md)\n```\n`[b](missing.md)`\n"), [])


class RepositoryTests(unittest.TestCase):
    def test_repository_has_no_broken_links(self):
        problems = [p for f in check.markdown_files(check.REPOSITORY) for p in check.check_file(f)]
        self.assertEqual(problems, [])


if __name__ == "__main__":
    unittest.main()
