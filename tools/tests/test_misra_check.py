# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for the source-deviation matching in tools/misra_check.py (issues #146, #220)."""

import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import misra_check  # noqa: E402

QUERY = "cpp/misra/improperly-provided-special-member-functions-audit"
GENERATED = "build/misra/generated/includes/adaptive_json5/version.hpp"


def report(uri, line):
    """Return a one-result SARIF document for the Rule 15.0.1 audit query."""
    rule = {"id": QUERY, "properties": {"tags": ["external/misra/id/rule-15-0-1"]}}
    result = {"ruleId": QUERY, "message": {"text": "audit"},
              "locations": [{"physicalLocation": {"artifactLocation": {"uri": uri},
                                                  "region": {"startLine": line}}}]}
    return {"runs": [{"tool": {"driver": {"name": "CodeQL", "rules": [rule]}}, "results": [result]}]}


def open_results(document):
    with tempfile.TemporaryDirectory() as directory:
        sarif = Path(directory) / "misra.sarif"
        upload = Path(directory) / "open" / "misra.sarif"
        sarif.write_text(json.dumps(document), encoding="utf-8")
        misra_check.apply_deviations(sarif, upload)
        return json.loads(upload.read_text(encoding="utf-8"))["runs"][0]["results"]


class GeneratedHeaderDeviations(unittest.TestCase):
    def test_generated_paths_map_to_the_template_name(self):
        self.assertEqual(misra_check.deviation_path(GENERATED), "includes/adaptive_json5/version.hpp")
        self.assertEqual(misra_check.deviation_path("./" + GENERATED), "includes/adaptive_json5/version.hpp")
        self.assertEqual(misra_check.deviation_path("core/src/value/number_analysis.cpp"),
                         "core/src/value/number_analysis.cpp")

    def test_template_markers_are_keyed_by_the_generated_header(self):
        template = misra_check.ROOT / "includes/adaptive_json5/version.hpp.in"
        lines = template.read_text(encoding="utf-8").splitlines()
        code_line = lines.index("  struct version_info") + 1
        deviation = misra_check.source_deviations().get(("includes/adaptive_json5/version.hpp", code_line, QUERY))
        self.assertIsNotNone(deviation)
        self.assertEqual(deviation[:2], ("RULE-15-0-1", "DEV-020.62"))

    def test_a_result_in_the_generated_header_is_justified(self):
        template = misra_check.ROOT / "includes/adaptive_json5/version.hpp.in"
        code_line = template.read_text(encoding="utf-8").splitlines().index("  struct version_info") + 1
        self.assertEqual(open_results(report(GENERATED, code_line)), [])

    def test_a_result_on_another_line_stays_open(self):
        template = misra_check.ROOT / "includes/adaptive_json5/version.hpp.in"
        code_line = template.read_text(encoding="utf-8").splitlines().index("  struct version_info") + 1
        self.assertEqual(len(open_results(report(GENERATED, code_line + 1))), 1)


if __name__ == "__main__":
    unittest.main()
