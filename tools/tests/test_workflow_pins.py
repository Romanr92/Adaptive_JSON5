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

    def test_every_published_metric_is_accepted_by_the_publisher(self):
        # publish-metric-badge.yml rejects unknown metric names; a caller that passes a new one
        # fails only after merging, when the badge is published (#136: "stack" was missing).
        publisher = (WORKFLOWS / "publish-metric-badge.yml").read_text(encoding="utf-8")
        allowed = set(re.findall(r"'([a-z0-9-]+)'", re.search(r"if \(!\[([^\]]*)\]\.includes\(metric\)\)", publisher)[1]))
        used = {}
        for name, number, line in workflow_lines():
            match = re.match(r"^\s+metric:\s*([a-z0-9-]+)\s*$", line)
            if match and name != "publish-metric-badge.yml":
                used[f"{name}:{number}"] = match[1]
        self.assertTrue(used, "no workflow publishes a metric badge")
        self.assertEqual({where: metric for where, metric in used.items() if metric not in allowed}, {})

    def test_readme_workflow_badges_show_main_push_runs(self):
        # Without the filter a badge shows the newest run of any branch or event, so a failing
        # pull request or release dry run turns a README badge red (#135).
        readme = (WORKFLOWS.parents[1] / "README.md").read_text(encoding="utf-8")
        badges = re.findall(r"actions/workflows/([\w.-]+\.yml)/badge\.svg([^)\s]*)", readme)
        self.assertTrue(badges, "README has no workflow badges")
        problems = [f"{name}: badge query '{query}'" for name, query in badges
                    if query != "?branch=main&event=push"]
        for name, _ in badges:
            on_block = re.search(r"^on:\n((?:[ \t]+.*\n|\n)*)", (WORKFLOWS / name).read_text(encoding="utf-8"), re.M)
            if not on_block or not re.search(r"^  push:\n    branches: \[main\]", on_block[1], re.M):
                problems.append(f"{name}: no push trigger on main, so its badge has no status")
        self.assertEqual(problems, [])

    def test_the_check_finds_workflows(self):
        self.assertGreater(len(list(WORKFLOWS.glob("*.yml"))), 10)


if __name__ == "__main__":
    unittest.main()
