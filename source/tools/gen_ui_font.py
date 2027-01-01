#!/usr/bin/env python3
"""gen_ui_font.py -- makes src/ui/ui_font.c, the lettering of the Professional look, from Inter.

Inter is by The Inter Project Authors, under the SIL Open Font License 1.1 (both
THIRD_PARTY_NOTICES.md). The font file is not in this project; its path is given:

    python3 -I tools/gen_ui_font.py <Inter[opsz,wght].ttf>      (add --preview to print the letters)

It is the variable font of Google Fonts, https://github.com/google/fonts/tree/main/ofl/inter,
VERSION and SHA256 below; another file is refused, so the table can always be made again. Needs
Pillow with Raqm. Made with Pillow 9.5.0, FreeType 2.13.0, HarfBuzz 7.1.0: another FreeType may
shade an edge differently. The result is committed.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import hashlib, os, sys
from PIL import Image, ImageDraw, ImageFont

VERSION = "4.001"
SHA256 = "29160a80ff49ddcab2c97711247e08b1fab27a484a329ce8b813d820dc559031"
# name, pixels per em, weight (500 Medium, 600 SemiBold), first and last character
SIZES = [("S", 15, 500, 32, 127), ("R", 17, 500, 32, 127), ("B", 16, 600, 32, 127), ("M", 21, 500, 32, 127),
         ("L", 28, 600, 32, 127), ("LOGO", 72, 800, 69, 120)]      # LOGO: the letters of ExtendRR only, 800 ExtraBold and set tight
LOGO_TIGHT = 2                                # px less from letter to letter
GAP = 1                                       # part of every letter's own width, left off after the last one


def letter(font, ch, size):
    """(width, left edge of the ink, its top below the cap line, ink width, ink height, rows of 0..15)"""
    digits = ["tnum"]                         # every digit as wide as the next
    wide = round(font.getlength(ch, features=digits))
    img = Image.new("L", (3 * size, 3 * size))
    ImageDraw.Draw(img).text((size, 2 * size), ch, fill=255, font=font, anchor="ls", features=digits)
    img = img.point(lambda v: (v * 15 + 127) // 255)
    box = img.getbbox()
    if not box:
        return wide, 0, 0, 0, 0, []
    ink = img.crop(box)
    w, h = ink.size
    data = list(ink.getdata())
    return wide, box[0] - size, box[1] - 2 * size, w, h, [data[k * w:k * w + w] for k in range(h)]


def main():
    path = next((a for a in sys.argv[1:] if not a.startswith("-")), None)
    if not path:
        sys.exit(__doc__)
    with open(path, "rb") as f:
        if hashlib.sha256(f.read()).hexdigest() != SHA256:
            sys.exit(f"{path}: not the Inter {VERSION} this table is made from (see the top of this file)")
    out = ["/* ui_font.c -- ExtendRR: the lettering of the Professional look. Made by tools/gen_ui_font.py: change that, not this.",
           " *", f" * The letters are Inter {VERSION}, Copyright 2020 The Inter Project Authors (https://github.com/rsms/inter), turned",
           " * into pixels. They stay under the SIL Open Font License, Version 1.1: see THIRD_PARTY_NOTICES.md.", " *",
           " * Four bits per pixel (0 empty .. 15 full), whole bytes per row, only the part of a letter that has ink.", " */",
           '#include "ui.h"', ""]
    total = 0
    for name, size, weight, first, last in SIZES:
        font = ImageFont.truetype(path, size, layout_engine=ImageFont.Layout.RAQM)
        font.set_variation_by_axes([min(max(size, 14), 32), weight])
        cap = -letter(font, "H", size)[2]
        ink, at, widths, boxes, low = [], [], [], [], 0
        for code in range(first, last + 1):
            ch = "\u2026" if code == 127 else chr(code)      # 127: three dots, the text goes on
            wide, x, y, w, h, rows = letter(font, ch, size) if name != "LOGO" or ch in "EXtendRR".replace("X", "x") else (GAP, 0, 0, 0, 0, [])
            at.append(len(ink)); widths.append(max(wide - GAP - (LOGO_TIGHT if name == "LOGO" else 0), 0)); boxes.append("{%d,%d,%d,%d}" % (x, y + cap if h else 0, w, h))
            low = max(low, y + h)
            if "--preview" in sys.argv:
                print(f"{name} {chr(code)!r}\n" + "\n".join("".join(" .:-=+*#%@"[v * 9 // 15] for v in r) for r in rows))
            for r in rows:
                r = r + [0] * (len(r) % 2)
                ink += [r[k] << 4 | r[k + 1] for k in range(0, len(r), 2)]
        total += len(ink) + 7 * len(at)
        part = name.lower()
        for kind, what, values in (("uint8_t", "w", widths), ("uint16_t", "at", at), ("int8_t", "box", boxes), ("uint8_t", "ink", ink)):
            out.append(f"static const {kind} {part}_{what}[{len(values)}]{'[4]' * (what == 'box')} = {{")
            line = 12 if what == "box" else 32
            out += [" " + ",".join(map(str, values[k:k + line])) + "," for k in range(0, len(values), line)] + ["};"]
        out.append(f"const ui_font UI_{name} = {{ {first}, {last}, {cap}, {cap + low}, {GAP}, {part}_w, {part}_at, {part}_box, {part}_ink }};\n")
        print(f"UI_{name}: Inter {weight}, {size} px, capitals {cap} high, {len(ink) + 7 * len(at)} bytes")
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/ui/ui_font.c")
    with open(path, "w") as f:
        f.write("\n".join(out))
    print(f"{os.path.relpath(path)}: {total} bytes of letters")


if __name__ == "__main__":
    main()
