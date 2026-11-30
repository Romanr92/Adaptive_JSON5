# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Units for tools/release_sbom.py (issue #131)."""

import hashlib
import io
import json
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import release_sbom  # noqa: E402

TAG = "0.2.1"
NAME = f"AdaptiveJSON5-{TAG}-linux-x86_64-gcc"
FILES = {f"{NAME}/libadaptive_json5_parser.a": b"!<arch>\n", f"{NAME}/include/adaptive_json5/error.hpp": b"// h\n"}
MTIME = 1764000000


def write_package(directory):
    archive = directory / f"{NAME}.tar.gz"
    with tarfile.open(archive, "w:gz") as bundle:
        for path, data in FILES.items():
            info = tarfile.TarInfo(path)
            info.size, info.mtime = len(data), MTIME
            bundle.addfile(info, io.BytesIO(data))
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    manifest = {"schema_version": 1, "asset": archive.name, "sha256": digest,
                "build": {"release_tag": TAG, "source_revision": "a" * 40, "package_profile": "linux-x86_64-gcc",
                          "compiler_id": "GNU", "compiler_version": "13.3.0", "target_triple": "x86_64-linux-gnu"}}
    archive.with_suffix(".gz.json").write_text(json.dumps(manifest), encoding="utf-8")
    return archive, manifest


class SbomTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="aj5-sbom-")
        self.directory = Path(self.temporary.name)
        self.archive, self.manifest = write_package(self.directory)
        self.sources = json.loads(release_sbom.UNICODE_SOURCES.read_text(encoding="utf-8"))

    def tearDown(self):
        self.temporary.cleanup()

    def document(self):
        return release_sbom.sbom(self.archive, self.manifest, self.sources)

    def test_document_has_the_required_spdx_fields(self):
        document = self.document()
        for key in ("spdxVersion", "dataLicense", "SPDXID", "name", "documentNamespace", "creationInfo", "packages"):
            self.assertIn(key, document)
        self.assertEqual(document["spdxVersion"], "SPDX-2.3")
        self.assertEqual(document["dataLicense"], "CC0-1.0")
        self.assertEqual(document["creationInfo"]["created"], "2025-11-24T16:00:00Z")

    def test_library_package_names_the_archive_and_its_checksum(self):
        library = self.document()["packages"][0]
        self.assertEqual((library["name"], library["versionInfo"], library["packageFileName"]),
                         ("AdaptiveJSON5", TAG, self.archive.name))
        self.assertEqual(library["checksums"], [{"algorithm": "SHA256", "checksumValue": self.manifest["sha256"]}])
        self.assertIn("a" * 40, library["sourceInfo"])
        self.assertEqual(library["licenseDeclared"], "Apache-2.0 AND Unicode-3.0")

    def test_every_file_is_listed_with_sha1_and_sha256(self):
        document = self.document()
        listed = {f["fileName"]: {c["algorithm"]: c["checksumValue"] for c in f["checksums"]} for f in document["files"]}
        self.assertEqual(listed, {f"./{path}": {"SHA1": hashlib.sha1(data).hexdigest(),
                                                "SHA256": hashlib.sha256(data).hexdigest()}
                                  for path, data in FILES.items()})
        contains = [r for r in document["relationships"] if r["relationshipType"] == "CONTAINS"]
        self.assertEqual(len(contains), len(FILES))

    def test_verification_code_follows_the_spdx_definition(self):
        expected = hashlib.sha1("".join(sorted(hashlib.sha1(d).hexdigest() for d in FILES.values())).encode()).hexdigest()
        code = self.document()["packages"][0]["packageVerificationCode"]["packageVerificationCodeValue"]
        self.assertEqual(code, expected)

    def test_unicode_data_is_recorded_with_its_source_hashes(self):
        document = self.document()
        data = {p["versionInfo"]: p for p in document["packages"][1:]}
        self.assertEqual(set(data), {"17.0.0", "3.0.0"})
        self.assertEqual(data["17.0.0"]["checksums"][0]["checksumValue"],
                         self.sources["17.0.0/UnicodeData.txt"]["sha256"])
        generated = [r for r in document["relationships"] if r["relationshipType"] == "GENERATED_FROM"]
        self.assertEqual(len(generated), 2)

    def test_output_is_deterministic(self):
        self.assertEqual(json.dumps(self.document(), sort_keys=True), json.dumps(self.document(), sort_keys=True))

    def test_a_manifest_with_another_checksum_is_rejected(self):
        self.manifest["sha256"] = "0" * 64
        with self.assertRaises(ValueError):
            self.document()

    def test_command_writes_the_sbom_next_to_the_archive(self):
        self.assertEqual(release_sbom.main([str(self.archive)]), 0)
        written = json.loads(self.archive.with_suffix(".gz.spdx.json").read_text(encoding="utf-8"))
        self.assertEqual(written["packages"][0]["packageFileName"], self.archive.name)


if __name__ == "__main__":
    unittest.main()
