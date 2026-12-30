# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Consumer checks of the schema-enabled package (J5-092, issue #220).

A small consumer program registers a schema, compiles it, parses two instances, validates
them and compares <adaptive_json5/version.hpp> with library_version(). It is built and run
twice: against an install found with find_package, and with this repository added through
add_subdirectory. Both need CMake 3.25+, a GNU g++ and Ninja (or MinGW Makefiles on Windows).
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
GXX = shutil.which("g++")
PROJECT_VERSION = re.search(r"project\(AdaptiveJSON5 VERSION ([0-9.]+)",
                            (REPOSITORY / "CMakeLists.txt").read_text(encoding="utf-8"))[1]

# Library-only build options shared by both consumers: no tests, no tool, schema ON.
LIBRARY_OPTIONS = ("-DADAPTIVE_JSON5_BUILD_TESTS=OFF", "-DADAPTIVE_JSON5_BUILD_VALIDATION_TESTS=OFF",
                   "-DADAPTIVE_JSON5_BUILD_EXECUTABLE=OFF", "-DADAPTIVE_JSON5_BUILD_LIBRARY=ON",
                   "-DADAPTIVE_JSON5_BUILD_SCHEMA=ON")

CONSUMER_SOURCE = r"""
#include <adaptive_json5/memory/accounted_storage.hpp>
#include <adaptive_json5/memory/buffer_arena.hpp>
#include <adaptive_json5/options.hpp>
#include <adaptive_json5/parser.hpp>
#include <adaptive_json5/schema.hpp>
#include <adaptive_json5/version.hpp>

#include <cstddef>
#include <cstdio>
#include <string_view>

namespace
{
  constexpr std::size_t c_space = std::size_t{1} << 22U;
  alignas(std::max_align_t) unsigned char g_space[6][c_space];

  // 1 valid, 0 invalid, -1 an operational error.
  int check(const adaptive_json5::compiled_schema& schema, std::string_view text, unsigned char* instance_space,
            unsigned char* work_space, unsigned char* report_space)
  {
    using namespace adaptive_json5;
    buffer_arena instance_arena{instance_space, c_space};
    buffer_arena work_arena{work_space, c_space};
    buffer_arena report_arena{report_space, c_space};
    accounted_storage instance_storage{instance_arena.callbacks(), parse_options{}.limits.max_owned_bytes};
    auto parsed = parse_document({text.data(), text.size()}, parse_options{}, instance_storage);
    if (!parsed.has_value())
    {
      return -1;
    }
    validation_options options{};
    options.work_storage = work_arena.callbacks();
    options.report_storage = report_arena.callbacks();
    const auto report = validate(schema, parsed.value_if()->values, options);
    if (!report.has_value())
    {
      return -1;
    }
    return report.value_if()->valid() ? 1 : 0;
  }
} // namespace

int main()
{
  using namespace adaptive_json5;
  buffer_arena registry_arena{g_space[0], c_space};
  buffer_arena result_arena{g_space[1], c_space};
  buffer_arena scratch_arena{g_space[2], c_space};
  accounted_storage registry_storage{registry_arena.callbacks(), c_space};
  auto registry = schema_registry::create(registry_storage, 1U);
  constexpr std::string_view schema_text{R"({"type": "object", "required": ["id"]})"};
  if (!registry.has_value() || !registry.value_if()->add({schema_text.data(), schema_text.size()}).has_value())
  {
    std::puts("registration failed");
    return 1;
  }
  compile_options options{};
  options.result_storage = result_arena.callbacks();
  options.scratch_storage = scratch_arena.callbacks();
  auto compiled = compile_schema(*registry.value_if(), c_default_schema_base_uri, schema_dialect::draft_07, options);
  if (!compiled.has_value())
  {
    std::puts("compilation failed");
    return 1;
  }
  const int valid = check(*compiled.value_if(), "{id: 1}", g_space[3], g_space[4], g_space[5]);
  const int invalid = check(*compiled.value_if(), "{name: 'x'}", g_space[3], g_space[4], g_space[5]);
  const version_info library = library_version();
  const bool same = (library.text == c_header_version.text) && (library.major == c_header_version.major) &&
                    (library.minor == c_header_version.minor) && (library.patch == c_header_version.patch) &&
                    (library.exceptions == c_header_version.exceptions) && (library.rtti == c_header_version.rtti) &&
                    (library.eisel_lemire == c_header_version.eisel_lemire);
  std::printf("valid=%d invalid=%d version=%.*s same=%d\n", valid, invalid, static_cast<int>(library.text.size()),
              library.text.data(), same ? 1 : 0);
  return 0;
}
"""


def generator_arguments():
    """Prefer Ninja; on Windows without it use MinGW Makefiles; else the platform default."""
    if shutil.which("ninja"):
        return ["-G", "Ninja"]
    if os.name == "nt":
        return ["-G", "MinGW Makefiles"] if shutil.which("mingw32-make") else None
    return []


GENERATOR = generator_arguments()
HAVE_TOOLS = bool(CMAKE and GXX and GENERATOR is not None)


def run(command):
    """Run a command; return (succeeded, combined output)."""
    completed = subprocess.run(command, capture_output=True, text=True)
    return completed.returncode == 0, completed.stdout + completed.stderr


def configure_and_build(source, build, *definitions):
    """Configure and build a project with the GNU compiler; return (succeeded, output)."""
    succeeded, output = run([CMAKE, "-S", str(source), "-B", str(build), *GENERATOR,
                             f"-DCMAKE_CXX_COMPILER={GXX}", "-DCMAKE_BUILD_TYPE=Release", *definitions])
    if not succeeded:
        return False, output
    return run([CMAKE, "--build", str(build)])


def write_consumer(directory, lookup):
    """Write the consumer project; lookup is the CMake code that provides AdaptiveJSON5::schema."""
    directory.mkdir(parents=True)
    (directory / "main.cpp").write_text(CONSUMER_SOURCE, encoding="utf-8")
    (directory / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.25)\n"
        "project(consumer LANGUAGES CXX)\n"
        "set(CMAKE_CXX_STANDARD 17)\n"
        "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"
        + lookup +
        "add_executable(consumer main.cpp)\n"
        "target_link_libraries(consumer PRIVATE AdaptiveJSON5::schema)\n", encoding="utf-8")


def run_consumer(build):
    """Run the built consumer; return (succeeded, output)."""
    executable = next(p for p in (build / "consumer.exe", build / "consumer") if p.is_file())
    return run([str(executable)])


EXPECTED_OUTPUT = f"valid=1 invalid=0 version={PROJECT_VERSION} same=1"


@unittest.skipUnless(HAVE_TOOLS, "needs cmake, a GNU g++ and Ninja (or MinGW Makefiles on Windows) on PATH")
class SchemaPackageFindPackageTests(unittest.TestCase):
    """An install with the schema component is found and used through find_package."""

    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="aj5-schema-pkg-")
        work = Path(cls.temporary.name)
        cls.prefix = work / "prefix"
        succeeded, output = configure_and_build(REPOSITORY, work / "library", *LIBRARY_OPTIONS)
        if succeeded:
            succeeded, output = run([CMAKE, "--install", str(work / "library"), "--prefix", str(cls.prefix)])
        cls.install_output = output
        cls.installed = succeeded
        consumer = work / "consumer"
        write_consumer(consumer, f"find_package(AdaptiveJSON5 {PROJECT_VERSION} EXACT CONFIG REQUIRED "
                                 "COMPONENTS parser schema)\n")
        cls.build = work / "consumer-build"
        cls.built, cls.build_output = (configure_and_build(consumer, cls.build,
                                                           f"-DCMAKE_PREFIX_PATH={cls.prefix.as_posix()}")
                                       if succeeded else (False, output))

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def test_install_contains_the_schema_and_version_headers(self):
        self.assertTrue(self.installed, self.install_output)
        include = self.prefix / "include" / "adaptive_json5"
        self.assertTrue((include / "schema.hpp").is_file())
        self.assertTrue((include / "schema" / "compiled_schema.hpp").is_file())
        self.assertTrue((include / "version.hpp").is_file())
        self.assertFalse((include / "version.hpp.in").exists())

    def test_consumer_builds_and_validates(self):
        self.assertTrue(self.built, self.build_output)
        succeeded, output = run_consumer(self.build)
        self.assertTrue(succeeded, output)
        self.assertIn(EXPECTED_OUTPUT, output)


@unittest.skipUnless(HAVE_TOOLS, "needs cmake, a GNU g++ and Ninja (or MinGW Makefiles on Windows) on PATH")
class SchemaPackageSubdirectoryTests(unittest.TestCase):
    """A parent project adds this repository with add_subdirectory and links the schema target."""

    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="aj5-schema-sub-")
        work = Path(cls.temporary.name)
        options = "".join(f'set({d[2:].split("=")[0]} {d.split("=")[1]} CACHE BOOL "" FORCE)\n'
                          for d in LIBRARY_OPTIONS)
        consumer = work / "parent"
        write_consumer(consumer, options + f'add_subdirectory("{REPOSITORY.as_posix()}" adaptive_json5)\n')
        cls.build = work / "parent-build"
        cls.built, cls.build_output = configure_and_build(consumer, cls.build)

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def test_consumer_builds_and_validates(self):
        self.assertTrue(self.built, self.build_output)
        succeeded, output = run_consumer(self.build)
        self.assertTrue(succeeded, output)
        self.assertIn(EXPECTED_OUTPUT, output)


if __name__ == "__main__":
    unittest.main()
