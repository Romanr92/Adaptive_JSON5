#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Write an SPDX 2.3 SBOM for each release archive (#131, CS-04, REPO-05).

For AdaptiveJSON5-<tag>-<profile>.tar.gz and its .json manifest from tools/package_release.py,
writes AdaptiveJSON5-<tag>-<profile>.tar.gz.spdx.json next to it. The SBOM names the library
package (archive checksum, source commit, licenses), every file in the archive with its
SHA-256, and the Unicode Character Database versions the generated tables come from (exact
source hashes from tools/unicode-data/sources.json). The output is deterministic: its creation
time is the archive's source-commit timestamp, not the wall clock.

A generic scanner cannot see this: a static library and headers carry no package metadata.
"""

import argparse
import datetime
import hashlib
import json
from pathlib import Path
import sys
import tarfile


REPOSITORY = Path(__file__).resolve().parents[1]
UNICODE_SOURCES = REPOSITORY / "tools" / "unicode-data" / "sources.json"
REPOSITORY_URL = "https://github.com/Romanr92/Adaptive_JSON5"
LIBRARY_LICENSE = "Apache-2.0 AND Unicode-3.0"
COPYRIGHT = "Copyright 2026 Razvan-Stefan Roman; Unicode data copyright 1991-2026 Unicode, Inc."
# The parser's generated identifier tables combine these UCD versions (tools/generate_unicode_tables.py).
UNICODE_VERSIONS = ("17.0.0", "3.0.0")


def spdx_id(text):
    """Return an SPDX element ID part: letters, digits, '.' and '-' only."""
    return "".join(c if (c.isalnum() or c in ".-") else "-" for c in text)


def archive_files(archive):
    """Return [(path inside the archive, sha256, sha1)] for every regular file, sorted, and the newest mtime."""
    files, newest = [], 0
    with tarfile.open(archive, "r:gz") as bundle:
        for member in bundle.getmembers():
            newest = max(newest, int(member.mtime))
            if member.isfile():
                data = bundle.extractfile(member).read()
                files.append((member.name, hashlib.sha256(data).hexdigest(), hashlib.sha1(data).hexdigest()))
    return sorted(files), newest


def verification_code(files):
    """SPDX 2.3 package verification code: SHA-1 of the sorted, concatenated file SHA-1 values."""
    return hashlib.sha1("".join(sorted(sha1 for _, _, sha1 in files)).encode("ascii")).hexdigest()


def unicode_packages(sources):
    packages = []
    for version in UNICODE_VERSIONS:
        entry = sources[f"{version}/UnicodeData.txt"]
        packages.append({
            "SPDXID": f"SPDXRef-Package-UCD-{spdx_id(version)}",
            "name": "Unicode Character Database",
            "versionInfo": version,
            "supplier": "Organization: Unicode, Inc.",
            "downloadLocation": entry["url"],
            "filesAnalyzed": False,
            "checksums": [{"algorithm": "SHA256", "checksumValue": entry["sha256"]}],
            "licenseConcluded": "Unicode-3.0",
            "licenseDeclared": "Unicode-3.0",
            "copyrightText": "Copyright 1991-2026 Unicode, Inc.",
            "comment": "UnicodeData.txt; the library's identifier tables are generated from it.",
        })
    return packages


def sbom(archive, manifest, sources):
    """Return the SPDX document (a dict) for one archive."""
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if manifest.get("sha256") != digest:
        raise ValueError(f"{archive.name}: SHA-256 differs from its manifest")
    build = manifest.get("build", {})
    tag = build.get("release_tag") or "unreleased"
    files, newest = archive_files(archive)
    created = datetime.datetime.fromtimestamp(newest, datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    package_id = "SPDXRef-Package-AdaptiveJSON5"
    library = {
        "SPDXID": package_id,
        "name": "AdaptiveJSON5",
        "versionInfo": tag,
        "packageFileName": archive.name,
        "supplier": "Person: Razvan-Stefan Roman",
        "downloadLocation": f"{REPOSITORY_URL}/releases/download/{tag}/{archive.name}",
        "homepage": REPOSITORY_URL,
        "sourceInfo": f"Built from commit {build.get('source_revision', 'unknown')} of {REPOSITORY_URL}",
        "filesAnalyzed": True,
        "packageVerificationCode": {"packageVerificationCodeValue": verification_code(files)},
        "checksums": [{"algorithm": "SHA256", "checksumValue": digest}],
        "licenseConcluded": LIBRARY_LICENSE,
        "licenseDeclared": LIBRARY_LICENSE,
        "licenseInfoFromFiles": ["Apache-2.0", "Unicode-3.0"],
        "copyrightText": COPYRIGHT,
        "externalRefs": [{"referenceCategory": "PACKAGE-MANAGER", "referenceType": "purl",
                          "referenceLocator": f"pkg:github/Romanr92/Adaptive_JSON5@{tag}"}],
        "comment": (f"Static C++17 library package, profile {build.get('package_profile', 'unknown')}, "
                    f"compiler {build.get('compiler_id', '?')} {build.get('compiler_version', '?')}, "
                    f"target {build.get('target_triple', '?')}."),
    }
    file_entries, relationships = [], [
        {"spdxElementId": "SPDXRef-DOCUMENT", "relationshipType": "DESCRIBES", "relatedSpdxElement": package_id}]
    for index, (path, sha256, sha1) in enumerate(files, 1):
        file_id = f"SPDXRef-File-{index}"
        file_entries.append({"SPDXID": file_id, "fileName": f"./{path}",
                             "checksums": [{"algorithm": "SHA1", "checksumValue": sha1},
                                           {"algorithm": "SHA256", "checksumValue": sha256}],
                             "licenseConcluded": "NOASSERTION", "copyrightText": "NOASSERTION"})
        relationships.append({"spdxElementId": package_id, "relationshipType": "CONTAINS",
                              "relatedSpdxElement": file_id})
    data = unicode_packages(sources)
    relationships += [{"spdxElementId": package_id, "relationshipType": "GENERATED_FROM",
                       "relatedSpdxElement": p["SPDXID"]} for p in data]
    return {
        "spdxVersion": "SPDX-2.3",
        "dataLicense": "CC0-1.0",
        "SPDXID": "SPDXRef-DOCUMENT",
        "name": f"{archive.name} SBOM",
        "documentNamespace": f"{REPOSITORY_URL}/spdx/{archive.name}-{digest}",
        "creationInfo": {"created": created,
                         "creators": ["Tool: Adaptive_JSON5 tools/release_sbom.py", "Person: Razvan-Stefan Roman"]},
        "packages": [library, *data],
        "files": file_entries,
        "relationships": relationships,
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("archives", type=Path, nargs="+", help="AdaptiveJSON5-*.tar.gz release archives")
    args = parser.parse_args(argv)
    sources = json.loads(UNICODE_SOURCES.read_text(encoding="utf-8"))
    for archive in args.archives:
        manifest_path = archive.with_suffix(archive.suffix + ".json")
        if not manifest_path.is_file():
            print(f"{archive}: manifest {manifest_path.name} is missing")
            return 1
        document = sbom(archive, json.loads(manifest_path.read_text(encoding="utf-8")), sources)
        output = archive.with_suffix(archive.suffix + ".spdx.json")
        output.write_text(json.dumps(document, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        print(f"SBOM: {output} ({len(document['files'])} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
