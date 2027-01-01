#!/usr/bin/env python3
"""Make src/mods/menu/licence_text.c: LICENSE and THIRD_PARTY_NOTICES.md for the menu's Credits page.

The words stay as they are. Only the line breaks go, as the page sets the text for its own width: a break stays where the line had room for
the next word, so where its author meant it. Rows of - or = and the marks of Markdown go too.
Use: python3 tools/gen_licence.py          (after a change of one of the two files; studio/tests/sim-credits.test.js notices an old one)

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
OUT = ROOT / "source/src/mods/menu/licence_text.c"


def paragraphs(block):
    """Lists of lines between the empty ones, joined where the text was only broken to fit."""
    wide = max((len(line) for line in block), default=0)
    now = ""
    for i, line in enumerate([*block, ""]):
        text = " ".join(line.split())
        if re.fullmatch(r"[-=]{5,}", text):
            text = ""
        if not text:
            if now:
                yield now
            now = ""
            continue
        before = block[i - 1] if i else ""
        if now and ((not text[0].islower() and len(before) + 1 + len(text.split()[0]) < wide - 10) or text.startswith("Copyright (C) <")):
            yield now
            now = ""
        now = f"{now} {text}" if now else text


def is_heading(text, line):
    return (len(line) - len(line.lstrip()) >= 8 and len(text) < 70) or re.fullmatch(r"\d+\. [A-Z][^.]*\.", text) or re.fullmatch(r"[A-Z][A-Z0-9 &,()-]{6,60}", text)


def gpl():
    lines = (ROOT / "LICENSE").read_text().splitlines()
    starts = {" ".join(line.split()): line for line in lines}
    return [("H" if is_heading(p, starts.get(p, p)) else "T", p) for p in paragraphs(lines)]


def others():
    out, block, fenced = [], [], False

    def flush():
        out.extend(("S" if is_heading(p, p) else "T", p) for p in paragraphs(block))
        block.clear()

    for line in (ROOT / "THIRD_PARTY_NOTICES.md").read_text().splitlines():
        if line.startswith("```"):
            flush()
            fenced = not fenced
        elif not fenced and line.startswith("# "):
            continue                             # the title of the file: the page has its own
        elif not fenced and line.startswith("#"):
            flush()
            out.append(("H", line.lstrip("# ")))
        else:
            block.append(line if fenced else line.replace("`", ""))
    flush()
    return out


def table(name, rows):
    yield f"const licence_part {name}[] = {{"
    for kind, text in rows:
        text = text.replace("\\", "\\\\").replace('"', '\\"')
        pieces, now = [], ""
        for word in text.split(" "):
            if len(now) + len(word) > 130:
                pieces.append(now)
                now = ""
            now += word + " "
        pieces.append(now[:-1])
        yield f"    {{ '{kind}', " + "\n        ".join(f'"{piece}"' for piece in pieces) + " },"
    yield "    { 0, 0 }"
    yield "};"


def main():
    head = ["/* licence_text.c -- ExtendRR: the licences, for the menu's Credits page. Made by tools/gen_licence.py from LICENSE and",
            " * THIRD_PARTY_NOTICES.md: change those, never this. 'H' a heading, 'S' a smaller one, 'T' a paragraph.", " *",
            " * Copyright (C) 2026 Nic Pittman. The texts are their authors'.",
            " * License: GPL-3.0-or-later (see LICENSE).", " */", '#include "licence_text.h"', ""]
    text = "\n".join([*head, *table("xrr_licence", gpl()), "", *table("xrr_licences_other", others())]) + "\n"
    if not text.isascii():
        raise SystemExit("the letters of the menu are ASCII: put the text right first")
    OUT.write_text(text)
    print(OUT, len(text), "bytes")


if __name__ == "__main__":
    main()
