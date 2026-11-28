# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Parent-project probe for the GoogleTest dependency scope (issue #133, ARC-08).

Enabling this project's tests as a subproject must not change the parent's GoogleTest
cache options or FetchContent update mode. The probe configures a parent project that
adds this repository with add_subdirectory; it needs CMake 3.25+, a C++ compiler and
network access or ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR / tools/gtest for GoogleTest.
"""

import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest


REPOSITORY = Path(__file__).resolve().parents[2]
CMAKE = shutil.which("cmake")
GXX = shutil.which("g++")  # Like the other packaging tests; the platform default otherwise.
OFFLINE_GTEST = os.environ.get("ADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR") or (
    str(REPOSITORY / "tools" / "gtest") if (REPOSITORY / "tools" / "gtest" / "CMakeLists.txt").is_file() else "")

# Parent cache values chosen to differ from what this project wants for itself.
PARENT_CACHE = {"BUILD_GMOCK": "ON", "INSTALL_GTEST": "ON", "gtest_force_shared_crt": "OFF"}


def generator_arguments():
    """Prefer Ninja; on Windows without it use MinGW Makefiles; else the platform default."""
    if shutil.which("ninja"):
        return ["-G", "Ninja"]
    if os.name == "nt":
        return ["-G", "MinGW Makefiles"] if shutil.which("mingw32-make") else None
    return []


GENERATOR = generator_arguments()


def read_cache(build):
    """Return the CMake cache of a build directory as {name: value}."""
    entries = {}
    for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        match = re.match(r"^([^#/][^:=]*):[A-Z_]+=(.*)$", line)
        if match:
            entries[match[1]] = match[2]
    return entries


@unittest.skipUnless(CMAKE and GENERATOR is not None, "needs cmake and Ninja (or MinGW Makefiles on Windows)")
class ParentProjectProbeTests(unittest.TestCase):
    """The subproject keeps its GoogleTest settings to itself."""

    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="aj5-parent-")
        work = Path(cls.temporary.name)
        parent = work / "parent"
        parent.mkdir()
        cache_lines = "".join(f'set({name} {value} CACHE BOOL "parent choice")\n'
                              for name, value in PARENT_CACHE.items())
        (parent / "CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 3.25)\n"
            "project(parent LANGUAGES CXX)\n"
            + cache_lines +
            'set(ADAPTIVE_JSON5_BUILD_TESTS ON CACHE BOOL "" FORCE)\n'
            f'add_subdirectory("{REPOSITORY.as_posix()}" adaptive_json5)\n'
            'message(STATUS "PARENT_DISCONNECTED=[${FETCHCONTENT_UPDATES_DISCONNECTED}]")\n',
            encoding="utf-8")
        cls.build = work / "build"
        command = [CMAKE, "-S", str(parent), "-B", str(cls.build), *GENERATOR]
        if GXX:
            command.append(f"-DCMAKE_CXX_COMPILER={GXX}")
        if OFFLINE_GTEST:
            command.append(f"-DADAPTIVE_JSON5_GOOGLETEST_SOURCE_DIR={OFFLINE_GTEST}")
        completed = subprocess.run(command, capture_output=True, text=True)
        cls.output = completed.stdout + completed.stderr
        cls.succeeded = completed.returncode == 0

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def test_parent_configures(self):
        self.assertTrue(self.succeeded, self.output)

    def test_parent_googletest_cache_options_are_unchanged(self):
        self.assertTrue(self.succeeded, self.output)
        cache = read_cache(self.build)
        for name, value in PARENT_CACHE.items():
            with self.subTest(option=name):
                self.assertEqual(cache.get(name), value)

    def test_parent_fetchcontent_update_mode_is_unchanged(self):
        self.assertTrue(self.succeeded, self.output)
        # Including FetchContent creates this cache option with CMake's default OFF; the
        # subproject must not switch it ON for every dependency of the parent.
        self.assertNotIn("PARENT_DISCONNECTED=[ON]", self.output)
        self.assertIn(read_cache(self.build).get("FETCHCONTENT_UPDATES_DISCONNECTED", "OFF"), ("OFF", ""))


if __name__ == "__main__":
    unittest.main()
