#!/usr/bin/env python3
"""gen_mono_font.py -- makes src/mods/terminal/term_font.c, the letters of one width of the terminal, from JetBrains Mono.

JetBrains Mono is by The JetBrains Mono Project Authors, under the SIL Open Font License 1.1 (both
THIRD_PARTY_NOTICES.md). The font file is not in this project; its path is given:

    python3 -I tools/gen_mono_font.py <JetBrainsMono[wght].ttf>

It is the variable font of Google Fonts, https://github.com/google/fonts/tree/main/ofl/jetbrainsmono, SHA256
below; another file is refused, so the table can always be made again. Needs Pillow with Raqm. Made with
Pillow 9.5.0, FreeType 2.13.0. The result is committed.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import hashlib, os, sys
from PIL import Image, ImageDraw, ImageFont

SHA256 = "48715a42ec242c21e9f02692891e147d022299a52e48d5e413e1a942193ffeda"
SIZE, WEIGHT, WIDE, HIGH, BASE = 17, 500, 10, 19, 14      # pixels per em, Medium, the cell, and where the letters stand in it


def letter(font, ch):
    """the cell as rows of 0..15; what would stand over its edge is cut"""
    img = Image.new("L", (WIDE, HIGH))
    if ch != " ":
        ImageDraw.Draw(img).text((0, BASE), ch, fill=255, font=font, anchor="ls", features=["-liga", "-calt"])
    data = [(v * 15 + 127) // 255 for v in img.getdata()]
    return [data[k * WIDE:(k + 1) * WIDE] for k in range(HIGH)]


def main():
    path = next((a for a in sys.argv[1:] if not a.startswith("-")), None)
    if not path:
        sys.exit(__doc__)
    with open(path, "rb") as f:
        if hashlib.sha256(f.read()).hexdigest() != SHA256:
            sys.exit(f"{path}: not the file this table is made from (see the top of this file)")
    font = ImageFont.truetype(path, SIZE, layout_engine=ImageFont.Layout.RAQM)
    font.set_variation_by_axes([WEIGHT])
    out = ["/* term_font.c -- ExtendRR: the letters of the terminal, all of one width. Made by tools/gen_mono_font.py: change that, not this.",
           " *", " * The letters are JetBrains Mono, Copyright 2020 The JetBrains Mono Project Authors (https://github.com/JetBrains/JetBrainsMono),",
           " * turned into pixels. They stay under the SIL Open Font License, Version 1.1: see THIRD_PARTY_NOTICES.md.", " *",
           f" * Letters 32 to 126, a cell of {WIDE} x {HIGH} each, four bits per pixel (0 empty .. 15 full).", " */",
           '#include "term.h"', "", f"const uint8_t tt_font[95][{HIGH}][{WIDE // 2}] = {{"]
    for code in range(32, 127):
        rows = letter(font, chr(code))
        out.append(" {" + ",".join("{" + ",".join(str(r[k] << 4 | r[k + 1]) for k in range(0, WIDE, 2)) + "}" for r in rows) + "},")
    out += ["};", ""]
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/mods/terminal/term_font.c")
    with open(path, "w") as f:
        f.write("\n".join(out))
    print(f"{os.path.relpath(path)}: {95 * HIGH * WIDE // 2} bytes of letters")


if __name__ == "__main__":
    main()
