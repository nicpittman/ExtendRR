#!/usr/bin/env python3
"""gen_cdj_inter.py -- makes src/mods/cdjview/cdjview_inter.c: CDJ View's lettering, from Inter.

The same Inter as the menu's (gen_ui_font.py: where the file comes from, its version and licence), at CDJ View's
sizes. The result is committed:

    python3 tools/gen_cdj_inter.py <Inter[opsz,wght].ttf>

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import hashlib, os, sys
from PIL import Image, ImageDraw, ImageFont
from gen_ui_font import SHA256, VERSION, letter

ASCII, KEYS, CAPS, NUMBERS = (32, 127), (32, 109), (32, 90), (43, 58)      # 127: three dots
# name, letters, pixels per em, weight (300 Light, 400 Regular, 500 Medium, 600 SemiBold), how wide (1 = as Inter has it)
SIZES = [("CHIP", CAPS, 14, 600), ("S", ASCII, 18, 500), ("M", ASCII, 23, 600), ("KEY", KEYS, 34, 600),
         ("BIG", NUMBERS, 42, 600), ("LOW", NUMBERS, 29, 600), ("BIG2", NUMBERS, 50, 600), ("LOW2", NUMBERS, 34, 600)]
SIZES = [(*size, 1) for size in SIZES]
# decks 3 and 4 on the player's own screen (deckc/dc_stock.c), whose letters are lighter and its digits narrow: the small words, a song's title, its key, the time and what is after its point, the tempo
SIZES += [("TINY", ASCII, 12, 600, 0.93), ("SONG", ASCII, 23, 450, 0.95), ("LIST", KEYS, 27, 400, 0.9), ("THIN", NUMBERS, 44, 300, 0.85), ("THIN_LOW", NUMBERS, 30, 300, 0.85), ("THIN_S", NUMBERS, 25, 300, 0.85)]
FINE = 8                                  # a narrow letter is drawn so many times larger first


def narrow(font, ch, size, share):
    """as letter(), but only share of its width. font: FINE times size"""
    wide, x0 = font.getlength(ch, features=["tnum"]) * share / FINE, size // 2
    img = Image.new("L", (3 * size * FINE, 3 * size * FINE))
    ImageDraw.Draw(img).text((size * FINE, 2 * size * FINE), ch, fill=255, font=font, anchor="ls", features=["tnum"])
    left = size * FINE - x0 * FINE / share
    img = img.resize((2 * size, 3 * size), Image.BOX, box=(left, 0, left + 2 * size * FINE / share, 3 * size * FINE)).point(lambda v: (v * 15 + 127) // 255)
    box = img.getbbox()
    if not box:
        return round(wide), 0, 0, 0, 0, []
    ink = img.crop(box)
    w, h = ink.size
    data = list(ink.getdata())
    return round(wide), box[0] - x0, box[1] - 2 * size, w, h, [data[k * w:k * w + w] for k in range(h)]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        if hashlib.sha256(f.read()).hexdigest() != SHA256:
            sys.exit(f"{sys.argv[1]}: not the Inter {VERSION} this table is made from (see gen_ui_font.py)")
    out = ["/* cdjview_inter.c -- ExtendRR: CDJ View's lettering. Made by tools/gen_cdj_inter.py: change that, not this.",
           " *", f" * The letters are Inter {VERSION}, Copyright 2020 The Inter Project Authors (https://github.com/rsms/inter), turned",
           " * into pixels. They stay under the SIL Open Font License, Version 1.1: see THIRD_PARTY_NOTICES.md.", " *",
           " * Four bits per pixel (0 empty .. 15 full), whole bytes per row, only the part of a letter that has ink.", " */", '#include "cdjview_int.h"', ""]
    table, total = [], 0
    for name, (first, last), size, weight, share in SIZES:
        font = ImageFont.truetype(sys.argv[1], size if share == 1 else size * FINE, layout_engine=ImageFont.Layout.RAQM)
        font.set_variation_by_axes([min(max(size, 14), 32), weight])
        draw = letter if share == 1 else lambda font, ch, size: narrow(font, ch, size, share)
        cap = -draw(font, "8" if first > 32 else "H", size)[2]
        ink, at, widths, boxes = [], [], [], []
        for code in range(first, last + 1):
            wide, x, y, w, h, rows = draw(font, "\u2026" if code == 127 else chr(code), size)
            at.append(len(ink)); widths.append(wide - 1); boxes.append("{%d,%d,%d,%d}" % (x, y + cap if h else 0, w, h))
            for r in rows:
                r = r + [0] * (len(r) % 2)
                ink += [r[k] << 4 | r[k + 1] for k in range(0, len(r), 2)]
        total += len(ink) + 7 * len(at)
        part = name.lower()
        for kind, what, values in (("uint8_t", "w", widths), ("uint16_t", "at", at), ("int8_t", "box", boxes), ("uint8_t", "ink", ink)):
            line = 12 if what == "box" else 32
            out += [f"static const {kind} {part}_{what}[{len(values)}]{'[4]' * (what == 'box')} = {{", *(" " + ",".join(map(str, values[k:k + line])) + "," for k in range(0, len(values), line)), "};"]
        table.append(f"    [T_{name}] = {{ {first}, {last}, {cap}, 1, {part}_w, {part}_at, {part}_ink, {part}_box }},")
        print(f"T_{name}: Inter {weight}, {size} px, capitals {cap} high, {len(ink) + 7 * len(at)} bytes")
    out += ["", "const struct cv_font cv_inter[T_FONTS] = {", *table, "};", ""]
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/mods/cdjview/cdjview_inter.c")
    with open(path, "w") as f:
        f.write("\n".join(out))
    print(f"{os.path.relpath(path)}: {total} bytes of letters")


if __name__ == "__main__":
    main()
