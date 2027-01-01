#!/usr/bin/env python3
"""join_manual.py <README.md> : the manual as one text, on standard output: README.md with the parts of the FEATURES.md beside it in their place.
A package has one file to read. Studio does the same: studio/js/manual-text.js. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later."""
import os, re, sys
HOME = "https://github.com/nicpittman/ExtendRR"      # as in studio/js/project.js
FROM, BEFORE = "## The features in detail\n", "## Good to know\n"
readme = open(sys.argv[1], encoding="utf8").read(); beside = os.path.join(os.path.dirname(os.path.abspath(sys.argv[1])), "FEATURES.md")
if os.path.exists(beside) and FROM not in readme:
    more = open(beside, encoding="utf8").read()
    if FROM not in more or BEFORE not in readme: sys.exit("join_manual: README.md needs the heading 'Good to know', FEATURES.md 'The features in detail'")
    link = lambda s: s.replace("](README.md#", "](#").replace("](FEATURES.md#", "](#").replace("](FEATURES.md)", "](#the-features-in-detail)")
    at = readme.index(BEFORE); readme = link(readme[:at]) + link(more[more.index(FROM):]).rstrip() + "\n\n---\n\n" + link(readme[at:])
def whole(m):                                      # in a package the other files are not beside it: their address on GitHub instead
    mark, to = m.group(1), m.group(2)
    if re.match(r"[a-z]+:|#", to): return m.group(0)
    if to.startswith("../../"): return f"{mark}({HOME}/{to[6:]})"
    return f"{mark}({HOME}/{'raw' if mark.startswith('!') else 'blob'}/main/{to})"
readme = re.sub(r"(!?\[[^\]\n]*\])\(([^)\s]+)\)", whole, readme)
sys.stdout.write(readme)
