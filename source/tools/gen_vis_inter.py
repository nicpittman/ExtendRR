#!/usr/bin/env python3
"""gen_vis_inter.py -- makes src/mods/visual/visual_inter.c: VJ View's lettering in the Professional look, from Inter.

The same Inter as the menu's (gen_ui_font.py: where the file comes from, its version and licence), at VJ View's sizes.
The Original look keeps the dots of the 5 x 7 font, and so do title and artist. The result is committed:

    python3 tools/gen_vis_inter.py <Inter[opsz,wght].ttf>

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import hashlib, os, sys
from PIL import ImageFont
from gen_ui_font import SHA256, VERSION, letter

# as many dots from line to line as in the dot font, letters, pixels per em, weight (500 Medium, 600 SemiBold)
SIZES = [(2, (32, 126), 19, 500), (3, (32, 126), 26, 600), (4, (32, 126), 36, 600), (6, (48, 57), 52, 600), (8, (48, 57), 72, 600)]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        if hashlib.sha256(f.read()).hexdigest() != SHA256:
            sys.exit(f"{sys.argv[1]}: not the Inter {VERSION} this table is made from (see gen_ui_font.py)")
    out = ["/* visual_inter.c -- ExtendRR: VJ View's lettering in the Professional look. Made by tools/gen_vis_inter.py: change that, not this.",
           " *", f" * The letters are Inter {VERSION}, Copyright 2020 The Inter Project Authors (https://github.com/rsms/inter), turned",
           " * into pixels. They stay under the SIL Open Font License, Version 1.1: see THIRD_PARTY_NOTICES.md.", " *",
           " * Four bits per pixel (0 empty .. 15 full), whole bytes per row, only the part of a letter that has ink.", " */", '#include "visual_int.h"', ""]
    table, total = [], 0
    for cell, (first, last), size, weight in SIZES:
        font = ImageFont.truetype(sys.argv[1], size, layout_engine=ImageFont.Layout.RAQM)
        font.set_variation_by_axes([min(max(size, 14), 32), weight])
        cap = -letter(font, "8" if first > 32 else "H", size)[2]
        ink, at, widths, boxes = [], [], [], []
        for code in range(first, last + 1):
            wide, x, y, w, h, rows = letter(font, chr(code), size)
            at.append(len(ink)); widths.append(wide); boxes.append("{%d,%d,%d,%d}" % (x, y + cap if h else 0, w, h))
            for r in rows:
                r = r + [0] * (len(r) % 2)
                ink += [r[k] << 4 | r[k + 1] for k in range(0, len(r), 2)]
        assert len(ink) < 65536 and max(widths) < 128
        total += len(ink) + 7 * len(at)
        part = f"n{cell}"
        for kind, what, values in (("uint8_t", "w", widths), ("uint16_t", "at", at), ("int8_t", "box", boxes), ("uint8_t", "ink", ink)):
            line = 12 if what == "box" else 32
            out += [f"static const {kind} {part}_{what}[{len(values)}]{'[4]' * (what == 'box')} = {{", *(" " + ",".join(map(str, values[k:k + line])) + "," for k in range(0, len(values), line)), "};"]
        table.append(f"    [{cell}] = {{ {first}, {last}, {cap}, {part}_w, {part}_at, {part}_box, {part}_ink }},")
        print(f"{cell}: Inter {weight}, {size} px, capitals {cap} high, {len(ink) + 7 * len(at)} bytes")
    out += ["", "const struct vis_font vis_inter[VIS_CELLS] = {", *table, "};", ""]
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/mods/visual/visual_inter.c")
    with open(path, "w") as f:
        f.write("\n".join(out))
    print(f"{os.path.relpath(path)}: {total} bytes of letters")


if __name__ == "__main__":
    main()
