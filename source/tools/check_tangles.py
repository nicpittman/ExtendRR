#!/usr/bin/env python3
"""check_tangles.py -- ExtendRR: seven numbers about how entangled the code is. They may fall, never rise.

  python3 -I source/tools/check_tangles.py            fails when one of them has risen
  python3 -I source/tools/check_tangles.py --lower    writes down the new, lower numbers
  python3 -I source/tools/check_tangles.py --list     which files they are in

copies    declarations of another module's function written by hand in a .c file. The compiler never compares them with the function. Include its header.
menu      modules outside mods/menu that name the menu's functions. What is only said on the screen belongs in platform/ or ui/.
base      files of core/, platform/, ui/, abi/ and ask/ that include something of mods/. The base stands below the features. What both need goes down into the base; what only a
          feature can answer it hands to the base, or the base asks for it in a header of its own (core/xrr.h, xrr_at_ready).
private   uses of another module's private header (name_int.h, name_in.h, name_own.h). What others need goes into a header of its own without that ending.
long      files of more than 800 lines. Split them where one part has little to do with the other. Fonts, tables and the guide's text are left out.
wide      lines of more than 200 characters.
ring      the most modules that need each other in a circle, by their includes: none of them can be read or changed alone. What a module only asks of
          others belongs in src/ask/, a header that the other one fills.
Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
"""
import json
import re
import sys
from collections import Counter
from os.path import normpath
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEPT = ROOT / "tools" / "tangles.json"
COPY = re.compile(r"^(?!static)(?:extern\s+)?[A-Za-z_][\w\s*]*?\b\w+\s*\([^;{}]*\)\s*__attribute__\(\((?:__)?weak(?:__)?\)\)\s*;", re.M)


BASE = {"core", "platform", "ui", "abi", "ask"}
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)
PRIVATE = re.compile(r'^#include "\.\./([a-z0-9]+)/(\w+_(?:int|in|own)\.h)"', re.M)
LONG = 800
DATA = {"rr108.h", "cdjview_inter.c", "visual_inter.c", "ui_font.c", "guide_text.c"}          # addresses, pictures of letters, and text


def ring(needs):
    """the largest set of modules in which each one includes each other one, straight or by way of others"""
    def reach(start):
        seen, todo = set(), [start]
        while todo:
            new = needs.get(todo.pop(), set()) - seen
            seen |= new
            todo += new
        return seen
    far = {module: reach(module) for module in needs}
    return max(({b for b in far[a] if a in far.get(b, ())} for a in far), key=lambda r: (len(r), sorted(r)), default=set())


def measure():
    copies, menu, wide, base, private, long = Counter(), set(), 0, Counter(), Counter(), Counter()
    needs = {}
    for path in sorted((ROOT / "src").rglob("*.[ch]")):
        text, name = path.read_text(errors="replace"), path.relative_to(ROOT / "src")
        wide += sum(len(line) > 200 for line in text.splitlines())
        if path.suffix == ".c" and (n := len(COPY.findall(text))):
            copies[str(name)] = n
        if (n := len(text.splitlines())) > LONG and name.name not in DATA:
            long[str(name)] = n
        if name.parts[0] in BASE and (n := sum(normpath(name.parent / to).startswith("mods/") for to in INCLUDE.findall(text))):
            base[str(name)] = n
        if name.parts[0] == "mods":
            to = {tuple(normpath(name.parent / to).split("/")[:2]) for to in INCLUDE.findall(text)}
            needs.setdefault(name.parts[1], set()).update(module for top, module in (t for t in to if len(t) == 2) if top == "mods" and module != name.parts[1])
        if name.parts[0] == "mods" and (n := sum(module != name.parts[1] for module, _ in PRIVATE.findall(text))):
            private[str(name)] = n
        if name.parts[0] == "mods" and name.parts[1] != "menu" and re.search(r"\bxrr_menu_\w+\s*\(", text):
            menu.add(name.parts[1])
    circle = ring(needs)
    return {"copies": sum(copies.values()), "menu": len(menu), "wide": wide, "base": len(base), "private": sum(private.values()), "long": len(long), "ring": len(circle)}, {"copies": copies, "base": base, "private": private, "long": long,
                                             "ring": Counter({module: len(needs[module] & circle) for module in circle})}


def main():
    now, where = measure()
    if "--list" in sys.argv:
        for key, files in where.items():
            for name, n in files.most_common():
                print(f"{key:8}{n:5} {name}")
        return 0
    if "--lower" in sys.argv:
        before = json.loads(KEPT.read_text()) if KEPT.exists() else now
        KEPT.write_text(json.dumps({key: min(now[key], before.get(key, now[key])) for key in now}, indent=2) + "\n")
    kept, risen = json.loads(KEPT.read_text()), 0
    for key, n in now.items():
        word = "FAIL" if n > kept[key] else "PASS"
        risen += n > kept[key]
        print(f"{word} {key}: {n}, at most {kept[key]}" + ("  (lower it: --lower)" if n < kept[key] else ""))
    return risen > 0


if __name__ == "__main__":
    sys.exit(main())
