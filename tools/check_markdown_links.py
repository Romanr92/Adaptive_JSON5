#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Razvan-Stefan Roman
"""Check relative links and anchors in the repository's Markdown files (#134, DOC-04).

Every [text](target) link whose target is not a URL must point to an existing file or
directory, and a #anchor must match a heading (GitHub slug rules) or an explicit
<a id="..."> / <a name="..."> anchor in the target file. Links inside fenced code blocks
and inline code are ignored. Pinned third-party material and historical review records
(docs/reviews/) are not checked: they describe the tree as it was.
"""

import argparse
from pathlib import Path
import re
import subprocess
import sys
import urllib.parse


REPOSITORY = Path(__file__).resolve().parents[1]
EXCLUDED = ("tests/fixtures/", "tools/unicode-data/", "docs/reviews/", "LICENSES/")
LINK = re.compile(r"(?<!!)\[(?:[^\]\\]|\\.)*\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)")
IMAGE = re.compile(r"!\[(?:[^\]\\]|\\.)*\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)")
HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
HTML_ANCHOR = re.compile(r"<a\s+(?:id|name)\s*=\s*\"([^\"]+)\"", re.I)
FENCE = re.compile(r"^\s*(```|~~~)")
INLINE_CODE = re.compile(r"(`+)(?:(?!\1).)+?\1")


def slug(heading):
    """Return GitHub's anchor for a heading text."""
    text = re.sub(r"<[^>]+>", "", heading)                    # HTML tags
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", text)    # links keep their text
    text = text.replace("`", "").lower()
    text = re.sub(r"[^\w\- ]", "", text, flags=re.UNICODE)    # drop punctuation
    return text.replace(" ", "-")


def prose_lines(text):
    """Yield (line number, line) outside fenced code blocks, with inline code removed."""
    fenced = False
    for number, line in enumerate(text.splitlines(), 1):
        if FENCE.match(line):
            fenced = not fenced
            continue
        if not fenced:
            yield number, INLINE_CODE.sub("", line)


def anchors(path, cache={}):
    if path not in cache:
        found, seen = set(), {}
        text = path.read_text(encoding="utf-8", errors="replace")
        fenced = False
        for line in text.splitlines():
            if FENCE.match(line):
                fenced = not fenced
                continue
            if fenced:
                continue
            found.update(HTML_ANCHOR.findall(line))
            match = HEADING.match(line)
            if match:
                base = slug(match[2])
                count = seen.get(base, 0)
                found.add(base if count == 0 else f"{base}-{count}")
                seen[base] = count + 1
        cache[path] = found
    return cache[path]


def markdown_files(root):
    listed = subprocess.run(["git", "ls-files", "-z", "*.md"], cwd=root, check=True,
                            capture_output=True).stdout.decode("utf-8").split("\0")
    return sorted(root / p for p in listed if p and not p.startswith(EXCLUDED))


def check_file(path, root=REPOSITORY):
    """Return the broken links of one Markdown file as 'file:line: message' strings."""
    problems = []
    relative = path.relative_to(root).as_posix()
    for number, line in prose_lines(path.read_text(encoding="utf-8", errors="replace")):
        for pattern in (LINK, IMAGE):
            for target in pattern.findall(line):
                if re.match(r"^[a-z][a-z0-9+.\-]*:", target, re.I):
                    continue  # http:, https:, mailto: and other schemes
                file_part, _, anchor = target.partition("#")
                file_part = urllib.parse.unquote(file_part)
                destination = (path.parent / file_part).resolve() if file_part else path
                if file_part and file_part.startswith("/"):
                    destination = (root / file_part.lstrip("/")).resolve()
                if not destination.exists():
                    problems.append(f"{relative}:{number}: missing target {target}")
                    continue
                if anchor and destination.is_file() and destination.suffix.lower() == ".md":
                    if urllib.parse.unquote(anchor).lower() not in anchors(destination):
                        problems.append(f"{relative}:{number}: missing anchor #{anchor} in "
                                        f"{destination.relative_to(root).as_posix()}")
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.parse_args(argv)
    problems = [p for f in markdown_files(REPOSITORY) for p in check_file(f)]
    for problem in problems:
        print(problem)
    print(f"{len(problems)} broken link(s) in {len(markdown_files(REPOSITORY))} Markdown files.")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
