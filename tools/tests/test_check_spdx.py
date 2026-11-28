# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for tools/check_spdx.py (issue #133, REPO-10)."""

from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import check_spdx  # noqa: E402


class CommentPrefixTests(unittest.TestCase):
    def test_source_kinds_get_their_comment_syntax(self):
        cases = {"core/src/a.cpp": "//", "includes/x/a.hpp": "//", "cli/cli_version.hpp.in": "//",
                 "tools/a.py": "#", "cmake/A.cmake": "#", "cmake/A.cmake.in": "#",
                 "tests/CMakeLists.txt": "#", ".github/workflows/a.yml": "#"}
        for path, prefix in cases.items():
            with self.subTest(path=path):
                self.assertEqual(check_spdx.comment_prefix(path), prefix)

    def test_data_docs_and_third_party_are_out_of_scope(self):
        for path in ("README.md", "docs/requirements-registry.json", "tests/fixtures/third_party/a.cpp",
                     "tools/unicode-data/a.txt", "cli/test/expected/a.out", "docs/reviews/a.py",
                     "LICENSES/a.txt", "examples/data/a.json5"):
            with self.subTest(path=path):
                self.assertIsNone(check_spdx.comment_prefix(path))


class HeaderTests(unittest.TestCase):
    def test_header_is_inserted_at_the_top(self):
        result = check_spdx.with_header(b"#include <a>\n", "//", "Apache-2.0")
        self.assertEqual(result, b"// SPDX-License-Identifier: Apache-2.0\n"
                                 b"// Copyright 2026 Razvan-Stefan Roman\n#include <a>\n")

    def test_header_follows_a_shebang_and_keeps_crlf(self):
        result = check_spdx.with_header(b"#!/usr/bin/env python3\r\nprint()\r\n", "#", "Apache-2.0")
        self.assertEqual(result, b"#!/usr/bin/env python3\r\n# SPDX-License-Identifier: Apache-2.0\r\n"
                                 b"# Copyright 2026 Razvan-Stefan Roman\r\nprint()\r\n")

    def test_existing_identifier_is_recognized_in_the_first_lines(self):
        self.assertTrue(check_spdx.has_header(b"# Adapted.\n# See NOTICE. SPDX-License-Identifier: Apache-2.0.\n"))
        late = b"\n" * check_spdx.HEADER_SEARCH_LINES + b"// SPDX-License-Identifier: Apache-2.0\n"
        self.assertFalse(check_spdx.has_header(late))


class RepositoryTests(unittest.TestCase):
    def test_repository_has_no_file_without_a_header(self):
        self.assertEqual(check_spdx.check(check_spdx.REPOSITORY, fix=False), [])

    def test_fix_adds_the_header_once(self):
        with tempfile.TemporaryDirectory(prefix="aj5-spdx-") as temporary:
            root = Path(temporary)
            subprocess.run(["git", "init", "-q"], cwd=root, check=True)
            (root / "a.cpp").write_bytes(b"int a;\n")
            (root / "notes.md").write_bytes(b"text\n")
            subprocess.run(["git", "add", "."], cwd=root, check=True)
            self.assertEqual(check_spdx.check(root, fix=False), ["a.cpp"])
            self.assertEqual(check_spdx.check(root, fix=True), [])
            self.assertEqual(check_spdx.check(root, fix=True), [])
            self.assertEqual((root / "a.cpp").read_bytes().count(b"SPDX-License-Identifier"), 1)
            self.assertEqual((root / "notes.md").read_bytes(), b"text\n")


if __name__ == "__main__":
    unittest.main()
