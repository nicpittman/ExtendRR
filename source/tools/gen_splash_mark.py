#!/usr/bin/env python3
"""gen_splash_mark.py -- makes src/mods/splash/splash_mark.c, the ExtendRR wordmark, and the same as an SVG.

"Extend" is Inter, weight 730, set tight (The Inter Project Authors, SIL Open Font License 1.1, both in
THIRD_PARTY_NOTICES.md). The R is drawn here, in units of the capitals' height: one slant (CUT) runs through all of it.
The band from the stem to the foot, the counter's edge and the gap that cuts the stem are parallel; the bowl is two circles.

    python3 -I tools/gen_splash_mark.py <Inter[opsz,wght].ttf> [--svg <file>] [--png <file>]

The same font file as gen_ui_font.py; another one is refused. Needs Pillow (made with 9.5.0), and fontTools for --svg: the same
letters at the same places, as outlines, for a page or a print. The result is committed.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import hashlib, math, os, sys
from PIL import Image, ImageDraw, ImageFont

SHA256 = "29160a80ff49ddcab2c97711247e08b1fab27a484a329ce8b813d820dc559031"
CAP = 96                                      # pixels, the capitals
OVER = 8                                      # drawn so much larger, then made smaller
WEIGHT = 730
TIGHT = -0.012                                # of CAP, from letter to letter
KERN = {"E": 0.018}                           # the foot of the E and that of the x
# the R, in units of CAP
CUT = 0.684                                   # to the right for each one down
BAND = 0.226                                  # the band's width, level
TOP_AT = 0.165                                # the band's lower edge leaves the stem here
GAP = 0.236                                   # and so far below it the stem goes on
STEM = 0.212
BOWL = (0.462, 0.320, 0.320)                  # centre and radius of the outer circle; it touches the top
EYE = (0.424, 0.322, 0.146)                   # of the counter's
R_STEP = 0.905                                # from one R to the next
R_FROM = 0.132                                # from the d to the first


def arc(cx, cy, r, a0, a1, n=64):
    return [(cx + r * math.cos(a), cy + r * math.sin(a)) for a in (a0 + (a1 - a0) * i / n for i in range(n + 1))]


def meets(cx, cy, r, x0):
    """The angle at which that circle crosses the line x = x0 + CUT * y, its lower crossing"""
    a = 1 + CUT * CUT; b = 2 * (CUT * (x0 - cx) - cy); c = (x0 - cx) ** 2 + cy * cy - r * r
    y = (-b + math.sqrt(b * b - 4 * a * c)) / (2 * a)
    return math.atan2(y - cy, x0 + CUT * y - cx)


def letter_r():
    left = lambda y: (y - TOP_AT) * CUT
    edge = BAND - TOP_AT * CUT                # the band's other edge, at y = 0
    outer = [(0, 0)] + arc(*BOWL, -math.pi / 2, meets(*BOWL, edge)) + [(left(1) + BAND, 1), (left(1), 1), (0, TOP_AT)]
    top = EYE[1] - EYE[2]
    eye = [(edge + CUT * top, top)] + arc(*EYE, -math.pi / 2, meets(*EYE, edge))
    stem = [(0, TOP_AT + GAP), (STEM, TOP_AT + GAP + STEM / CUT), (STEM, 1), (0, 1)]
    return outer, eye, stem


def svg(path, file, letters, r_at, w, h, up):
    """The outlines. letters: (name, where its origin is, in pixels); r_at: where the two R begin"""
    from fontTools.ttLib import TTFont
    from fontTools.varLib.instancer import instantiateVariableFont
    from fontTools.pens.svgPathPen import SVGPathPen
    from fontTools.pens.transformPen import TransformPen
    font = instantiateVariableFont(TTFont(path), {"wght": WEIGHT, "opsz": 32}); glyphs = font.getGlyphSet(); k = CAP / font["OS/2"].sCapHeight
    num = lambda v: f"{v:.2f}".rstrip("0").rstrip(".")
    white = []
    for ch, x in letters:
        pen = SVGPathPen(glyphs, ntos=num); glyphs[font.getBestCmap()[ord(ch)]].draw(TransformPen(pen, (k, 0, 0, -k, x, up + CAP))); white.append(pen.getCommands())
    shape = lambda pts, x: "M" + "L".join(f"{num(x + a * CAP)} {num(up + b * CAP)}" for a, b in pts) + "Z"
    blue = ["".join(shape(part, x) for part in letter_r()) for x in r_at]
    with open(file, "w") as f:
        f.write(f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" role="img" aria-label="ExtendRR">
  <!-- Made by source/tools/gen_splash_mark.py. "Extend" is Inter, Copyright 2020 The Inter Project Authors, SIL Open Font License 1.1 -->
  <defs><linearGradient id="rr" gradientUnits="userSpaceOnUse" x1="0" y1="{up}" x2="0" y2="{up + CAP}"><stop stop-color="#4fc3ff"/><stop offset="1" stop-color="#2e9bff"/></linearGradient></defs>
  <path fill="#fff" d="{''.join(white)}"/>
  <path fill="url(#rr)" fill-rule="evenodd" d="{''.join(blue)}"/>
</svg>
""")


def main():
    args = sys.argv[1:]
    path = next((a for a in args if a.endswith(".ttf")), None)
    if not path:
        sys.exit(__doc__)
    with open(path, "rb") as f:
        if hashlib.sha256(f.read()).hexdigest() != SHA256:
            sys.exit(f"{path}: not the Inter this mark is made from (see gen_ui_font.py)")
    big = CAP * OVER
    em = 1000
    font = ImageFont.truetype(path, em, layout_engine=ImageFont.Layout.BASIC)
    font.set_variation_by_axes([32, WEIGHT])
    box = font.getbbox("E", anchor="ls")
    em = round(em * big / -box[1])
    font = ImageFont.truetype(path, em, layout_engine=ImageFont.Layout.BASIC)
    font.set_variation_by_axes([32, WEIGHT])
    pad = 8 * OVER
    img = Image.new("L", (9 * big, big + 2 * pad))
    d = ImageDraw.Draw(img)
    x = pad - font.getbbox("E", anchor="ls")[0]
    letters = []
    for ch in "Extend":
        x0 = round(x / OVER) * OVER if ch in "En" else x             # their stems on whole pixels
        letters.append((ch, (x0 - pad) / OVER))
        d.text((x0, pad + big), ch, fill=255, font=font, anchor="ls")
        x = x0 + font.getlength(ch) + (TIGHT + KERN.get(ch, 0)) * big
    ink = img.getbbox()
    x = math.ceil((ink[2] + R_FROM * big) / OVER) * OVER
    split = (x - pad) // OVER
    step = round(R_STEP * CAP) * OVER
    outer, eye, stem = letter_r()
    for n in range(2):
        at = lambda pts: [(x + n * step + px * big, pad + py * big) for px, py in pts]
        d.polygon(at(outer), fill=255); d.polygon(at(eye), fill=0); d.polygon(at(stem), fill=255)
    ink = img.getbbox()
    w = (math.ceil((ink[2] - pad) / OVER) + 1) // 2 * 2
    h = CAP + 4                               # the round letters go a little over both lines
    up = 2
    img = img.crop((pad, pad - up * OVER, pad + w * OVER, pad + (h - up) * OVER))
    small = img.resize((w, h), Image.BOX)
    q = [(v * 15 + 127) // 255 for v in small.getdata()]
    print(f"{w} x {h}, RR from {split}, cap line {up}")
    if "--svg" in args:
        svg(path, args[args.index("--svg") + 1], letters, [(x + n * step - pad) / OVER for n in range(2)], w, h, up)
    if "--png" in args:
        out = Image.new("RGB", (w + 80, h + 80))
        for j in range(h):
            for i in range(w):
                v = q[j * w + i] / 15
                k = min(max((j - up) / CAP, 0), 1)
                c = (255, 255, 255) if i < split - 4 else (79 + (46 - 79) * k, 195 + (155 - 195) * k, 255)
                out.putpixel((i + 40, j + 40), tuple(round(a * v) for a in c))
        out.save(args[args.index("--png") + 1])
    # runs along each row: a count and a level, so a table a fifth as large
    data = []
    for j in range(h):
        i = 0
        while i < w:
            v = q[j * w + i]; n = 1
            while i + n < w and q[j * w + i + n] == v and n < 16 * 16 - 1 + 15:
                n += 1
            if n < 15: data.append(n << 4 | v)
            else: data += [15 << 4 | v, n - 15]
            i += n
    out = ["/* splash_mark.c -- ExtendRR: the ExtendRR wordmark. Made by tools/gen_splash_mark.py: change that, not this.", " *",
           " * \"Extend\" is Inter 4.001, Copyright 2020 The Inter Project Authors (https://github.com/rsms/inter), under the SIL Open Font",
           " * License, Version 1.1: see THIRD_PARTY_NOTICES.md. The two R are drawn by that tool.", " *",
           " * Row by row, in runs: the high half of a byte is how many pixels, 15 = 15 and the next byte more; the low half how much ink, 0..15. */",
           '#include "splash_mark.h"', "", f"const uint8_t splash_mark_runs[{len(data)}] = {{"]
    out += [" " + ",".join(map(str, data[k:k + 40])) + "," for k in range(0, len(data), 40)] + ["};"]
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "mods", "splash")
    with open(os.path.join(here, "splash_mark.c"), "w") as f:
        f.write("\n".join(out) + "\n")
    with open(os.path.join(here, "splash_mark.h"), "w") as f:
        f.write(f"""/* splash_mark.h -- ExtendRR: the ExtendRR wordmark, as pixels (made by tools/gen_splash_mark.py).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SPLASH_MARK_H
#define XRR_SPLASH_MARK_H
#include <stdint.h>
#define MARK_W   {w}
#define MARK_H   {h}
#define MARK_RR  {split}                     /* the first R begins here: blue from now on */
#define MARK_CAP {CAP}                      /* the capitals, from row {up} on */
#define MARK_TOP {up}
extern const uint8_t splash_mark_runs[{len(data)}];
#endif
""")
    print(f"{len(data)} bytes")


main()
