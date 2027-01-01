#!/usr/bin/env python3
"""gen_kart_car.py -- makes src/mods/arcade/kart_car_px.c, the race car of RACERR.

One car from behind, drawn here with curves and gradients, four times too large, in three layers: body, cabin,
wing. The game moves the layers against each other, and that turns the car. All cars share one picture:
each pixel is a number in a table of 63 colours, and every car has its own table. The tables are found
together, from what each pixel looks like on the first six cars, so soft edges stay right on each of them. The cars in
MORE, colours a player may choose, change nothing about the picture: they only get a table of their own.
A pixel is one byte: 2 bits how solid, 6 bits which colour. Run it after changing the shape or a colour:
    python3 tools/gen_kart_car.py [picture.png]         (needs Pillow and numpy; the picture is only to look at)

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import os
import sys
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

K, W, H = 4, 320, 210                     # times too large; the drawing's own units
CARS = [((30, 205, 245), (250, 250, 255)), ((255, 62, 165), (255, 240, 250)), ((60, 220, 150), (10, 40, 40)),      # deck 1, deck 2, DJ Sync Button,
        ((255, 150, 40), (40, 24, 20)), ((240, 58, 62), (255, 214, 70)), ((96, 120, 255), (230, 236, 255))]          # Vinyl Vince, MC Feedback, Laptop Larry
MORE = [((250, 232, 40), (36, 60, 200)), ((176, 58, 250), (255, 240, 170)), ((226, 230, 246), (86, 40, 170)), ((160, 240, 40), (20, 44, 60))]      # lemon, purple, white, lime
PARTS = [(0, 6, 80, 314, 194), (1, 86, 36, 234, 98), (2, 30, 34, 290, 78), (3, 6, 34, 314, 194)]     # layer (3 = all in one), and its box
LEVELS = [(0, .66), (1, .66), (2, .66), (0, .33), (1, .33), (2, .33), (3, .165), (3, .0825)]


def bez(p, n=18):                         # points; (x, y, 'c') bends the line between its neighbours
    out, i = [], 0
    while i < len(p):
        if i + 1 < len(p) and len(p[i + 1]) == 3:
            a, c, b = p[i], p[i + 1], p[(i + 2) % len(p)]
            out += [((1 - t) ** 2 * a[0] + 2 * t * (1 - t) * c[0] + t * t * b[0], (1 - t) ** 2 * a[1] + 2 * t * (1 - t) * c[1] + t * t * b[1]) for t in (j / n for j in range(n))]
            i += 2
        else:
            out.append(p[i][:2])
            i += 1
    return out


def sym(half): return half + [tuple([W - q[0], q[1]] + list(q[2:])) for q in reversed(half)]
def mix(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def drawn(what):
    m = Image.new('L', (W * K, H * K), 0)
    what(ImageDraw.Draw(m))
    return m


def mask(pts): return drawn(lambda d: d.polygon([(x * K, y * K) for x, y in bez(pts)], fill=255))
def ell(x0, y0, x1, y1): return drawn(lambda d: d.ellipse([x0 * K, y0 * K, x1 * K, y1 * K], fill=255))
def rr(x0, y0, x1, y1, r): return drawn(lambda d: d.rounded_rectangle([x0 * K, y0 * K, x1 * K, y1 * K], r * K, fill=255))
def either(*m): return m[0] if len(m) == 1 else ImageChops.lighter(m[0], either(*m[1:]))


def grad(y0, y1, a, b):
    t = np.clip((np.arange(H * K) / K - y0) / (y1 - y0), 0, 1)[:, None]
    row = np.array(a)[None] * (1 - t) + np.array(b)[None] * t
    return Image.fromarray(np.repeat(row[:, None], W * K, 1).astype(np.uint8))


class Layer:
    def __init__(self): self.im = Image.new('RGB', (W * K, H * K)); self.a = Image.new('L', (W * K, H * K), 0)

    def put(self, m, fill, new=True):
        self.im.paste(fill if isinstance(fill, Image.Image) else Image.new('RGB', self.im.size, tuple(int(v) for v in fill)), (0, 0), m)
        if new:
            self.a = ImageChops.lighter(self.a, m)

    def rim(self, m, dy, c, s):           # light along the edges that look up (dy > 0), shade along those that look down
        e = ImageChops.subtract(m, ImageChops.offset(m, 0, int(dy * K)))
        self.put(e.filter(ImageFilter.GaussianBlur(K * .5)).point(lambda v: int(v * s)), c, False)


def car(c, c2, brake):
    dark, hi, lo = (12, 14, 22), mix(c, (255, 255, 255), .26), mix(c, (10, 6, 30), .66)
    plate = c2 if sum(c2) > 300 else (250, 250, 255)
    b, g, w = Layer(), Layer(), Layer()
    for x in (14, W - 72):                                                  # the rear tyres
        m = rr(x, 108, x + 58, 190, 18)
        b.put(m, grad(108, 190, (74, 80, 102), (10, 11, 18)))
        for k in range(4):
            b.put(rr(x + 7 + k * 11, 118, x + 9 + k * 11, 182, 1), (16, 18, 26))
        b.rim(m, 3, (120, 130, 160), .5)
    b.put(mask(sym([(78, 150), (74, 178), (92, 186), (130, 188)])), grad(150, 188, (26, 28, 40), (6, 7, 12)))
    for k in range(-3, 4):
        b.put(rr(159 + k * 18, 164, 161 + k * 18, 186, 1), (48, 52, 70))
    body = either(mask(sym([(34, 146), (24, 122), (28, 112), (36, 96, 'c'), (74, 93), (102, 88), (160, 86)])), mask(sym([(34, 146), (40, 168, 'c'), (84, 168), (160, 170)])))
    b.put(body, grad(84, 168, hi, lo))
    b.rim(body, 2.6, (255, 255, 255), .8)
    b.rim(body, -3, (0, 0, 0), .5)
    for x, a0, a1 in ((20, 205, 272), (W - 96, 268, 335)):                   # a dark line over each wheel: wide hips
        b.put(drawn(lambda d: d.arc([x * K, 96 * K, (x + 76) * K, 196 * K], a0, a1, fill=140, width=int(2.4 * K))), lo, False)
    stripe = mask(sym([(149, 34), (146, 84), (145, 150), (148, 166)]))
    b.put(ImageChops.multiply(stripe, body), c2, False)
    b.put(rr(52, 118, 268, 136, 8), (10, 11, 18))                          # the light bar
    for x0, x1 in ((58, 120), (200, 262)):
        if brake:
            b.put(rr(x0 - 1, 121.5, x1 + 1, 132.5, 5), (255, 60, 84))
        b.put(rr(x0, 123, x1, 131, 4), (255, 150, 150) if brake else (236, 40, 64))
        b.put(rr(x0 + 4, 125, x1 - 4, 127.5, 1), (255, 240, 236) if brake else (255, 150, 166))
    b.put(ell(143, 110, 177, 144), (14, 15, 24))
    b.put(ell(146, 113, 174, 141), plate)
    for x in (122, 185):
        b.put(ell(x, 158, x + 13, 171), (150, 156, 176))
        b.put(ell(x + 2.5, 160.5, x + 10.5, 168.5), dark)
    roof = mask(sym([(94, 98), (96, 88), (108, 46, 'c'), (134, 42), (160, 41)]))     # the cabin reaches down behind the body
    win = mask(sym([(108, 90), (108, 86), (117, 54, 'c'), (138, 51), (160, 50)]))
    g.put(roof, grad(40, 90, mix(c, (255, 255, 255), .12), mix(c, (6, 8, 20), .45)))
    g.put(ImageChops.multiply(stripe, roof), c2, False)
    g.rim(roof, 1.6, (255, 255, 255), .5)
    g.put(win, grad(50, 88, (70, 96, 140), (8, 10, 20)))
    g.put(ImageChops.multiply(win, mask([(118, 90), (136, 50), (150, 50), (132, 90)])).point(lambda v: int(v * .35)), (210, 235, 255), False)
    for x in (92, W - 98):
        g.put(mask([(x, 56), (x + 6, 56), (x + 9, 96), (x + 1, 96)]), (24, 26, 38))       # what the wing stands on: with the cabin, where there is room for it anyway
    m = either(mask(sym([(44, 54), (46, 46, 'c'), (60, 45), (160, 43)])), mask(sym([(44, 54), (46, 64), (60, 60, 'c'), (160, 58)])))
    w.put(m, grad(43, 64, hi, mix(c, (6, 8, 20), .45)))
    w.rim(m, 1.8, (255, 255, 255), .6)
    for x in (36, W - 46):
        w.put(rr(x, 38, x + 10, 74, 4), grad(38, 74, c2, mix(c2, (0, 0, 0), .4)))
    out = []
    for l in (b, g, w):
        a = np.asarray(l.a, np.float32)[..., None] / 255
        out.append(np.concatenate([np.asarray(l.im, np.float32) * a, a], 2))
    whole = out[1]
    for top in (out[0], out[2]):
        whole = top + whole * (1 - top[..., 3:])
    return out + [whole]


def small(im, box, scale):                # colour and solidity of the smaller picture, with an empty pixel all around
    x0, y0, x1, y1 = box
    w, h = round((x1 - x0) * scale), round((y1 - y0) * scale)
    p = np.stack([np.asarray(Image.fromarray(im[..., i]).resize((w, h), Image.BOX if scale < .2 else Image.LANCZOS, (x0 * K, y0 * K, x1 * K, y1 * K))) for i in range(4)], 2)
    a = np.clip(p[..., 3], 0, 1)
    return np.pad(np.clip(p[..., :3] / np.maximum(a, .02)[..., None], 0, 255), ((1, 1), (1, 1), (0, 0))), np.pad(np.round(a * 3).astype(int), 1)


def main():
    looks = [car(*c, brake) for brake in (0, 1) for c in CARS]
    shots, many = [], []
    for part, scale in LEVELS:
        s = [small(l[part], PARTS[part][1:], scale) for l in looks]
        shots.append((np.concatenate([v[0] for v in s], 2), s[0][1]))
        many.append(shots[-1][0][shots[-1][1] > 0])
    v = np.concatenate(many)
    r = np.random.default_rng(1)
    mid = v[r.choice(len(v), 63, False)]
    for _ in range(60):                   # the 63 colours that fit all six cars best, lit brakes or not
        d = ((v[:, None] - mid[None]) ** 2).sum(2)
        near = d.argmin(1)
        for k in range(63):
            mid[k] = v[near == k].mean(0) if (near == k).any() else v[d.min(1).argmax()]
    order = np.argsort(mid[:, :3].sum(1))
    mid = mid[order]
    print('colours: off by %.1f of 255 on average' % np.sqrt(((v - mid[((v[:, None] - mid[None]) ** 2).sum(2).argmin(1)]) ** 2).mean()))
    p = np.concatenate([np.concatenate([small(l[part], PARTS[part][1:], scale)[0] for l in (car(*c, brake) for brake in (0, 1) for c in MORE)], 2)[shot[1] > 0] for (part, scale), shot in zip(LEVELS, shots)])
    near = ((v[:, None] - mid[None]) ** 2).sum(2).argmin(1)
    more = np.stack([p[near == k].mean(0) if (near == k).any() else np.zeros(p.shape[1]) for k in range(63)])
    px, table = [], []
    for (part, scale), (col, a) in zip(LEVELS, shots):
        idx = ((col[:, :, None] - mid[None, None]) ** 2).sum(3).argmin(2) + 1
        b = np.where(a > 0, a << 6 | idx, 0)
        x0, y0 = PARTS[part][1:3]
        table.append('{ %d, %d, %d, %d, %d }' % (len(px), b.shape[1], b.shape[0], round((x0 - 1 / scale) * 16), round((y0 - 1 / scale) * 16)))
        px += b.ravel().tolist()
    pal = np.concatenate([np.clip(np.round(m), 0, 255).astype(int).reshape(63, 2, -1, 3) for m in (mid, more)], 2).transpose(1, 2, 0, 3)
    pal = (pal[..., 0] >> 3) << 11 | (pal[..., 1] >> 2) << 5 | pal[..., 2] >> 3
    o = ['/* kart_car_px.c -- ExtendRR: RR Arcade, RACERR: the pixels of the race car. Made by tools/gen_kart_car.py: change it there.', ' *',
         ' * Copyright (C) 2026 Nic Pittman.', ' * License: GPL-3.0-or-later (see LICENSE).', ' */', '#include "kart_look.h"', '',
         '/* where it starts, width, height, and where its corner is on the drawing, in 1/16 of its units */',
         'const struct ka_shot ka_shots[%d] = {' % len(table), '    ' + ', '.join(table) + ' };',
         'const uint16_t ka_paint[2][%d][64] = {        /* brakes off, on; each car, then the colours to choose from; RGB565 */' % pal.shape[1]]
    for br in pal:
        o.append('    {')
        o += ['        { 0,' + ','.join(str(x) for x in car_) + ' },' for car_ in br]
        o.append('    },')
    o += ['};', 'const uint8_t ka_car_px[%d] = {' % len(px)]
    line = ''
    for x in px:
        line += '%d,' % x
        if len(line) > 150:
            o.append(line)
            line = ''
    o += [line, '};', '']
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, '..', 'src', 'mods', 'arcade', 'kart_car_px.c'), 'w') as f:
        f.write('\n'.join(o))
    print('%d bytes of pixels, %d of colours' % (len(px), 2 * pal.size + 2 * 12))
    if len(sys.argv) > 1:
        im = Image.new('RGB', (900, 420), (12, 13, 24))
        for n in range(12):
            for (part, scale), (col, a) in list(zip(LEVELS, shots))[:3]:
                if part == 3:
                    continue
            for part in (1, 0, 2):
                col, a = shots[part]
                q = mid[((col[:, :, None] - mid[None, None]) ** 2).sum(3).argmin(2)][..., n * 3:n * 3 + 3]
                x0, y0 = PARTS[part][1:3]
                im.paste(Image.fromarray(np.clip(q, 0, 255).astype(np.uint8)), (10 + n % 4 * 222 + int(x0 * .66), n // 4 * 138 - 15 + int(y0 * .66)), Image.fromarray((a * 85).astype(np.uint8)))
        im.save(sys.argv[1])


main()
