#!/usr/bin/env python3
# Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
"""One sheet of the stills of looks.sh: python3 tools/looks_sheet.py double|radio <folder with the .ppm>. Writes each as .png, and sheet.png."""
import sys, os, glob
from PIL import Image, ImageDraw, ImageFont
SHEETS = {
 "double": ("CDJ VIEW, DOUBLE, WITH 3 AND 4 DECKS", [
  ("3-today-rows", "TODAY, 3 decks: rows. 31 beats, all beats line up. The BPM is small."),
  ("4-today-rows", "THE SAME WITH 4 (not on the player yet). 31 beats, the waveforms get thin."),
  ("3-A-columns", "A: a small CDJ for each deck. 16 beats. All there, only long names are cut."),
  ("4-A-columns", "A with 4: 16 beats, close together. Without artist, tempo range, Q and MT."),
  ("3-B-columns-upwards", "B: waveforms upwards. 16 beats, red lines line up. Close to VERTICAL."),
  ("4-B-columns-upwards", "B with 4: 16 beats, the waveforms look pressed together."),
  ("3-C-columns-tall", "C: tall waveform, largest numbers. Without artist, tempo %, EQ and volume."),
  ("4-C-columns-tall", "C with 4: tall waveform, tidy. Without artist, tempo %, EQ and volume.")]),
 "radio": ("RADIO: PLAYER IN TWO VARIANTS, MINIMISED, FLOATING", [
  ("A-player-1-most-of-the-time", "A, most of the time: your two decks, with Radio in a band between them."),
  ("B-player-1-most-of-the-time", "B, most of the time: large titles, both songs on one line of time."),
  ("A-player-2-four-bars-before", "A, 4 bars before: MIX, BASS and OUT on the waveforms and on the line."),
  ("B-player-2-four-bars-before", "B, 4 bars before: bright = you will hear it, dark = you will not."),
  ("A-player-3-in-the-mix", "A, in the mix: the white bars with an arrow are what Radio moves now."),
  ("B-player-3-in-the-mix", "B, in the mix: deck 2 has no blue yet, its bass is still off."),
  ("A-player-4-you-mix", "A, you took over: MANUAL is lit. PUSH gives it back to Radio."),
  ("B-player-4-you-mix", "B, you took over: MANUAL is lit. PUSH gives it back to Radio."),
  ("minimised", "MINIMISED over CDJ View: only the sign and the next song, in the last line."),
  ("floating-right", "FLOATING at RIGHT: the only place with room for both mixers."),
  ("floating-center", "FLOATING at CENTER: narrower, and it hides half of what comes next."),
  ("floating-left", "FLOATING at LEFT: narrowest, but it only hides what has been played.")])}
which, folder = sys.argv[1:3]; title, items = SHEETS[which]
def font(px):
    for f in ("/System/Library/Fonts/HelveticaNeue.ttc", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"):
        if os.path.exists(f): return ImageFont.truetype(f, px)
    return ImageFont.load_default()
for f in glob.glob(os.path.join(folder, "*.ppm")): Image.open(f).save(f[:-4] + ".png", optimize=True); os.remove(f)
W, H, G, T, TOP = 800, 480, 24, 46, 64; n = (len(items) + 1) // 2
im = Image.new("RGB", (2 * W + 3 * G, TOP + n * (H + T + G // 2) + G // 2), (52, 56, 64)); d = ImageDraw.Draw(im)
d.text((G, 18), title, font=font(30), fill=(255, 255, 255))
for i, (name, text) in enumerate(items):
    x, y = G + i % 2 * (W + G), TOP + i // 2 * (H + T + G // 2)
    im.paste(Image.open(os.path.join(folder, name + ".png")), (x, y)); f = font(23)
    assert d.textlength(text, font=f) <= W, (name, d.textlength(text, font=f)); d.text((x, y + H + 9), text, font=f, fill=(232, 236, 240))
im.save(os.path.join(folder, "sheet.png"), optimize=True); print(im.size)
