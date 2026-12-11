# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Workflow supply-chain rules (issue #131, CS-04): pinned actions and fixed runner images."""

from pathlib import Path
import re
import unittest

WORKFLOWS = Path(__file__).resolve().parents[2] / ".github" / "workflows"
USES = re.compile(r"^\s*-?\s*uses:\s*(?P<ref>\S+)(?P<rest>.*)$")
PINNED = re.compile(r"^[\w.\-]+/[\w.\-/]+@[0-9a-f]{40}$")
VERSION_COMMENT = re.compile(r"^\s*#\s*v\d+(\.\d+)*\s*$")


def workflow_lines():
    for path in sorted(WORKFLOWS.glob("*.yml")):
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            yield path.name, number, line


class WorkflowPinTests(unittest.TestCase):
    def test_every_action_is_pinned_by_full_sha_with_a_version_comment(self):
        problems = []
        for name, number, line in workflow_lines():
            match = USES.match(line)
            if not match or match["ref"].startswith("./"):
                continue  # Local reusable workflows are part of this repository.
            if not PINNED.match(match["ref"]):
                problems.append(f"{name}:{number}: not pinned to a 40-character SHA: {match['ref']}")
            elif not VERSION_COMMENT.match(match["rest"]):
                problems.append(f"{name}:{number}: missing '# vX.Y.Z' version comment")
        self.assertEqual(problems, [])

    def test_runners_use_fixed_images(self):
        problems = [f"{name}:{number}: {line.strip()}" for name, number, line in workflow_lines()
                    if re.search(r"runs-on:.*-latest\b", line)]
        self.assertEqual(problems, [])

    def test_the_check_finds_workflows(self):
        self.assertGreater(len(list(WORKFLOWS.glob("*.yml"))), 10)


if __name__ == "__main__":
    unittest.main()
