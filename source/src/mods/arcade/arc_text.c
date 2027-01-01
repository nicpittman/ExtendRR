/* arc_text.c -- ExtendRR: RR Arcade, text in our own letters over any ground.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Small text: Inter, the menu's letters (src/ui/ui_font.c), capitals 11, 16 and 21 high. Scores and big words: the
 * angular lettering below, strokes on a field 4 wide and 6 high with cut corners, drawn at any size.
 */
#include "arc_int.h"

static const ui_font *const FONT[] = { &UI_S, &UI_M, &UI_L };
#define FONTS (int)(sizeof FONT / sizeof *FONT)
static float word_h(int size) { return size == ARC_T44 ? 22 : 33; }

/* ---------------------------------- small text ------------------------------ */
/* U+00C0 .. U+017F without their marks */
static const char PLAIN[] =
    "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy"
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiJjJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
_Static_assert(sizeof PLAIN == 193, "192 letters");
static unsigned next(const char **t)                            /* one character of UTF-8 as ASCII; 0 at the end */
{
    const unsigned char *s = (const unsigned char *)*t; uint32_t u = *s;
    if (!u) return 0;
    int more = u >= 0xf0 ? 3 : u >= 0xe0 ? 2 : u >= 0xc0 ? 1 : 0;
    s++;
    if (more) u &= 0x3fu >> more;
    while (more-- && (*s & 0xc0) == 0x80) u = u << 6 | (*s++ & 63u);
    *t = (const char *)s;
    if (u >= 0xc0 && u < 0x180) return (unsigned char)PLAIN[u - 0xc0];
    if (u == 0x2018 || u == 0x2019) return '\'';
    if (u >= 0x2010 && u <= 0x2015) return '-';
    return u < 32 || u > 126 ? '?' : u;
}
static int glyph(const ui_font *f, unsigned ch) { return ch >= f->first && ch <= f->last ? (int)ch - f->first : '?' - f->first; }
static int width(const ui_font *f, const char *t)               /* pixels */
{
    int w = 0; unsigned ch;
    while ((ch = next(&t))) w += f->w[glyph(f, ch)] + f->gap;
    return w ? w - f->gap : 0;
}
float arc_text_w(int size, const char *t)
{
    if (!t || size < 0) return 0;
    return size < FONTS ? (float)width(FONT[size], t) / 2 : arc_word_w(word_h(size), t);
}
static void letter(struct arc_canvas *c, const ui_font *f, int g, int x, int y, uint32_t ink, const uint8_t lv[16])
{
    const int8_t *b = f->box[g]; x += b[0]; y += b[1];          /* only the part with ink */
    int w = b[2], stride = (w + 1) / 2, i0 = imax(c->x0 - x, 0), i1 = imin(c->x1 - x, w);
    for (int j = imax(c->y0 - y, 0), e = imin(c->y1 - y, b[3]); j < e; j++) {
        const uint8_t *px = f->ink + f->at[g] + j * stride; uint16_t *o = c->to + (y + j) * c->w + x;
        for (int i = i0; i < i1; i++) { unsigned v = lv[px[i >> 1] >> (i & 1 ? 0 : 4) & 15]; if (v) dab(c, o + i, ink, v); }
    }
}
void arc_say(struct arc_canvas *c, const struct arc_said *s)
{
    if (s->size >= FONTS) { arc_word(c, s->x, s->y, word_h(s->size), s->align, s->t, s->col, s->alpha, 0); return; }
    const ui_font *f = FONT[s->size]; int w = width(f, s->t); const char *t = s->t; unsigned ch, a = alpha32(s->alpha);
    uint8_t lv[16]; for (unsigned i = 0; i < 16; i++) lv[i] = (uint8_t)((i * a * 2 + 15) / 30);
    int x = down(s->x * c->k + 0.5f) - (s->align == ARC_MID ? w / 2 : s->align == ARC_RIGHT ? w : 0), y = down(s->y * c->k + 0.5f) - f->cap / 2;
    while ((ch = next(&t))) { int g = glyph(f, ch); letter(c, f, g, x, y, spread(to565(s->col)), lv); x += f->w[g] + f->gap; }
}
float arc_text(struct arc_canvas *c, float x, float y, int size, int align, const char *t, arc_rgb col, int alpha)
{
    if (size < 0 || size > ARC_T66 || !t) return 0;
    struct arc_said s = { x, y, col, (uint8_t)size, (uint8_t)align, (uint8_t)(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha), { 0 } };
    size_t n = 0;
    while (t[n] && n < sizeof s.t - 1) { s.t[n] = t[n]; n++; }
    if ((t[n] & 0xc0) == 0x80) {                                /* too long, and cut inside a letter: without that one */
        while (n && (s.t[n - 1] & 0xc0) == 0x80) s.t[--n] = 0;
        if (n) s.t[--n] = 0;
    }
    if (sane(x) && sane(y) && s.alpha) {
        if (c->k == 2) arc_say(c, &s);
        else if (!c->al && c->nsaid < ARC_SAID) c->said[c->nsaid++] = s;
    }
    return arc_text_w(size, s.t);
}

/* ------------------------------- angular lettering --------------------------
 * A stroke is pairs of digits, x 0 .. 4 and y 0 .. 6 from the top; a letter after a digit adds: a .2, b .4,
 * c .6, d .8. '|' starts the next stroke. */
static const char *const STROKE[59] = {
    [' ' - 32] = "", ['!' - 32] = "2024|25c26", ['\'' - 32] = "2022", ['+' - 32] = "0343|2125", [',' - 32] = "05c07", ['-' - 32] = "0343", ['.' - 32] = "05c06",
    ['/' - 32] = "4006", ['%' - 32] = "001c01c1c01c00|4006|2b4b44b462b62b4b", [':' - 32] = "0202b|04b04d", ['?' - 32] = "003041422324|25c26",
    ['0' - 32] = "103041453616050110", ['1' - 32] = "112026", ['2' - 32] = "00304142050646", ['3' - 32] = "003041423344453606|1333", ['4' - 32] = "36300444",
    ['5' - 32] = "400002c32c43c453606", ['6' - 32] = "4010010516364543c32c02c", ['7' - 32] = "00401b6", ['8' - 32] = "103041423313020110|1304051636454433", ['9' - 32] = "0636454130100102b13b43b",
    ['A' - 32] = "060110304146|03c43c", ['B' - 32] = "00304142334445360600|0333", ['C' - 32] = "401001051646", ['D' - 32] = "00304145360600", ['E' - 32] = "40000646|0333", ['F' - 32] = "400006|0333",
    ['G' - 32] = "401001051646432b3", ['H' - 32] = "0006|4046|0343", ['I' - 32] = "2026", ['J' - 32] = "4045361605", ['K' - 32] = "0006|4003b|1b2b46", ['L' - 32] = "000646", ['M' - 32] = "060022c4046",
    ['N' - 32] = "06004640", ['O' - 32] = "103041453616050110", ['P' - 32] = "0600304142c33c03c", ['Q' - 32] = "103041453616050110|2b4b46", ['R' - 32] = "0600304142b33b03b|23b46", ['S' - 32] = "40100102133344453606",
    ['T' - 32] = "0040|2026", ['U' - 32] = "000516364540", ['V' - 32] = "002640", ['W' - 32] = "000d6233a640", ['X' - 32] = "0046|4006", ['Y' - 32] = "002340|2326", ['Z' - 32] = "00400646",
};
static float number(const char **s)
{
    float v = (float)(*(*s)++ - '0');
    if (**s >= 'a' && **s <= 'd') v += 0.2f * (float)(*(*s)++ - 'a' + 1);
    return v;
}
static unsigned cap(unsigned ch) { if (ch >= 'a' && ch <= 'z') ch -= 32; return ch < 32 || ch > 'Z' || !STROKE[ch - 32] ? '?' : ch; }
static float advance(unsigned ch) { return ch == ' ' ? 2.6f : ch == '.' || ch == ',' || ch == ':' ? 1.3f : ch == '1' || ch == 'I' || ch == '!' || ch == '\'' ? 2.9f : 5.4f; }
static float shift(unsigned ch) { return ch == '1' || ch == 'I' ? -1 : ch == '!' || ch == '\'' ? -1.4f : 0; }
float arc_word_w(float h, const char *t)
{
    float w = 0; unsigned ch;
    if (!t || !(h > 0 && h < 1000)) return 0;
    while ((ch = next(&t))) w += advance(cap(ch));
    return w > 0 ? (w - 1.4f) * h / 6 : 0;
}
float arc_word(struct arc_canvas *c, float x, float y, float h, int align, const char *t, arc_rgb col, int alpha, float slant)
{
    float w = arc_word_w(h, t), s = h / 6 * c->k, px = (x - (align == ARC_MID ? w / 2 : align == ARC_RIGHT ? w : 0)) * c->k, py = (y - h / 2) * c->k, pen = h * 0.15f * c->k; unsigned ch, a = alpha32(alpha);
    if (!(w > 0) || !sane(px) || !sane(py) || !(slant > -2 && slant < 2) || !a) return w;
    if (pen < 1.6f) pen = 1.6f;
    while ((ch = next(&t))) {
        ch = cap(ch);
        for (const char *q = STROKE[ch - 32]; *q;) {
            float p[60]; int n = 0;
            while (*q && *q != '|' && n < 30) { float gx = number(&q) + shift(ch), gy = number(&q); p[2 * n] = px + (gx + (6 - gy) * slant) * s; p[2 * n + 1] = py + gy * s; n++; }
            if (*q == '|') q++;
            arc_stroke(c, p, n, pen, col, a);
        }
        px += advance(ch) * s;
    }
    return w;
}

/* ---------------------------------- numbers --------------------------------- */
char *arc_cat(char *o, const char *t) { while (*t) *o++ = *t++; *o = 0; return o; }
char *arc_num(char *o, long v)
{
    char t[24]; int n = 0; unsigned long u = v < 0 ? 0ul - (unsigned long)v : (unsigned long)v;
    do { if (n % 4 == 3) t[n++] = ' '; t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 20);
    if (v < 0) *o++ = '-';
    while (n) *o++ = t[--n];
    *o = 0;
    return o;
}
void arc_fit(struct arc_canvas *c, float x, float y, int size, int align, const char *t, float w, arc_rgb col)      /* cut to w, never in the middle of a letter */
{
    char b[100]; size_t n = 0;
    while (t[n] && n < sizeof b - 4) { b[n] = t[n]; n++; }
    if (t[n]) while (n && ((unsigned char)t[n] & 0xc0) == 0x80) n--;
    b[n] = 0;
    while (n && arc_text_w(size, b) > w) { do n--; while (n && ((unsigned char)b[n] & 0xc0) == 0x80); b[n] = 0; }
    arc_text(c, x, y, size, align, b, col, 255);
}
