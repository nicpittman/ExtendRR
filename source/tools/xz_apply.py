#!/usr/bin/env python3
"""Apply a unified diff strictly after converting prepared CRLF files to LF.

Usage: xz_apply.py <patch-file> <directory>. Only the prepared tree changes.
Unlike patch -l, an extra or missing space in a context line is a failure.
"""
import re
import sys
from pathlib import Path


def read(path):
    return path.read_text().replace("\r\n", "\n").replace("\r", "\n").splitlines(keepends=True)


def apply(patch, root):
    lines = read(patch)
    file_path = None
    source = None
    hunks = []

    def finish():
        for start, body in reversed(hunks):
            old = [line[1:] for line in body if line[:1] in (" ", "-") and not line.startswith("---")]
            new = [line[1:] for line in body if line[:1] in (" ", "+") and not line.startswith("+++")]
            if source[start:start + len(old)] != old:
                raise ValueError(f"{patch}: context does not match at line {start + 1}")
            source[start:start + len(old)] = new
        file_path.write_text("".join(source), newline="\n")

    at = 0
    while at < len(lines):
        if lines[at].startswith("--- a/"):
            if file_path is not None:
                finish()
                hunks.clear()
            file_path = root / lines[at][6:].strip().split("\t", 1)[0].split("  ", 1)[0]
            if not file_path.is_file():
                raise ValueError(f"missing source {file_path}")
            source = read(file_path)
        elif lines[at].startswith("@@ "):
            match = re.match(r"@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@", lines[at])
            if not match or source is None:
                raise ValueError("not a unified source diff")
            start = max(0, int(match[1]) - 1)
            body = []
            at += 1
            while at < len(lines) and not lines[at].startswith("@@ ") and not lines[at].startswith("--- a/"):
                body.append(lines[at])
                at += 1
            hunks.append((start, body))
            continue
        at += 1
    if file_path is not None:
        finish()


if __name__ == "__main__":
    try:
        apply(Path(sys.argv[1]), Path(sys.argv[2]))
    except (ValueError, OSError) as error:
        sys.exit(f"xz_apply: {error}")
