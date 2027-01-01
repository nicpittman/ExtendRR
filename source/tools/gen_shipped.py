#!/usr/bin/env python3
"""gen_shipped.py -- ExtendRR: what each setting is when its line is not in ExtendRR.txt. config/defaults.txt is the one list of it. From here the
core has it (xrr_cfg), and the menu for its line "Default: ...".

    python3 -I tools/gen_shipped.py            writes src/core/shipped.h
    python3 -I tools/gen_shipped.py --check    1 = the header is not what config/defaults.txt says, or the page we ship says something else

Copyright (C) 2026 Nic Pittman and contributors.
License: GPL-3.0-or-later (see LICENSE).
"""
import os, re, sys
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
read = lambda p: open(os.path.join(here, p), encoding="utf-8").read()
def settings(path):
    found = re.findall(r"^([a-z0-9_]+) = ([^\n#]*?)[ \t]*(?:#.*)?$", read(path), re.M)
    twice = sorted({k for k, _ in found if [n for n, _ in found].count(k) > 1})
    if twice: sys.exit(f"FAIL {path} has two lines for {', '.join(twice)}")
    return dict(found)
all_, page = settings("config/defaults.txt"), settings("config/ExtendRR.txt")
for k, v in all_.items():
    if '"' in v or "\\" in v or v != v.lower() or not v: sys.exit(f"FAIL config/defaults.txt: {k} = {v}: small letters, no quotes, and not empty")
other = [f"{k} = {v}" for k, v in page.items() if all_.get(k) != v]
if other: sys.exit(f"FAIL config/ExtendRR.txt says something else than config/defaults.txt: {'; '.join(other)}")
lines = [f'    {{ "{k}", "{v}" }},' for k, v in sorted(all_.items())]      # in order: the core looks for a key by halves
out = ("/* shipped.h -- ExtendRR: every setting, and what it is without a line in ExtendRR.txt. Made by tools/gen_shipped.py from config/defaults.txt. Do not\n"
       " * change it by hand.\n *\n * Copyright (C) 2026 Nic Pittman and contributors.\n * License: GPL-3.0-or-later (see LICENSE).\n */\n"
       "#ifndef XRR_SHIPPED_H\n#define XRR_SHIPPED_H\nstatic const struct { const char *key, *is; } SHIPPED[] = {\n" + "\n".join(lines) + "\n};\n#endif\n")
to = os.path.join(here, "src/core/shipped.h")
if "--check" in sys.argv:
    same = os.path.exists(to) and open(to, encoding="utf-8").read() == out
    print(f"PASS the built-in defaults: {len(lines)} settings, {len(page)} of them on the page we ship" if same else "FAIL src/core/shipped.h is old: python3 -I tools/gen_shipped.py")
    sys.exit(not same)
open(to, "w", encoding="utf-8").write(out)
