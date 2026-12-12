# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for the call-graph analysis of tools/stack_usage.py (issue #136)."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import stack_usage  # noqa: E402


def graph(*items):
    """Return .ci text from ('node', symbol, name, bytes|None) and ('edge', source, target) items."""
    lines = ['graph: { title: "t.cpp"']
    for item in items:
        if item[0] == "node":
            _, symbol, name, size = item
            frame = f"\\nfile.cpp:1:1\\n{size} bytes (static)" if size is not None else "\\n<built-in>"
            lines.append(f'node: {{ title: "{symbol}" label: "{name}{frame}" }}')
        else:
            lines.append(f'edge: {{ sourcename: "{item[1]}" targetname: "{item[2]}" }}')
    return "\n".join(lines + ["}"]) + "\n"


class StackUsageTests(unittest.TestCase):
    def analyse(self, *texts):
        with tempfile.TemporaryDirectory() as temporary:
            files = []
            for index, text in enumerate(texts):
                path = Path(temporary) / f"{index}.ci"
                path.write_text(text, encoding="utf-8")
                files.append(path)
            return stack_usage.parse_graphs(files)

    def test_deepest_chain_is_summed(self):
        nodes, edges = self.analyse(graph(
            ("node", "a", "a()", 100), ("node", "b", "b()", 50), ("node", "c", "c()", 300), ("node", "d", "d()", 10),
            ("edge", "a", "b"), ("edge", "a", "c"), ("edge", "b", "d")))
        total, path, notes = stack_usage.worst_case("a", nodes, edges, {})
        self.assertEqual((total, path, notes), (400, ["a", "c"], set()))

    def test_frames_merge_across_files(self):
        # A function is an external ellipse in one file and defined in another.
        nodes, edges = self.analyse(graph(("node", "a", "a()", 16), ("node", "b", "b()", None), ("edge", "a", "b")),
                                    graph(("node", "b", "b()", 64)))
        self.assertEqual(stack_usage.worst_case("a", nodes, edges, {})[0], 80)

    def test_callbacks_and_external_functions_are_reported(self):
        nodes, edges = self.analyse(graph(
            ("node", "a", "a()", 32), ("node", stack_usage.INDIRECT, "Indirect Call Placeholder", None),
            ("node", "memcpy", "memcpy", None), ("edge", "a", stack_usage.INDIRECT), ("edge", "a", "memcpy")))
        total, _, notes = stack_usage.worst_case("a", nodes, edges, {})
        self.assertEqual(total, 32)
        self.assertEqual(notes, {"callback", "external"})

    def test_recursion_fails(self):
        nodes, edges = self.analyse(graph(
            ("node", "a", "a()", 8), ("node", "b", "b()", 8), ("edge", "a", "b"), ("edge", "b", "a")))
        with self.assertRaisesRegex(ValueError, "recursion: a\\(\\) -> b\\(\\) -> a\\(\\)"):
            stack_usage.worst_case("a", nodes, edges, {})


if __name__ == "__main__":
    unittest.main()
