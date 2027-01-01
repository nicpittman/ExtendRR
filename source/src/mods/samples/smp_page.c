/* smp_page.c -- ExtendRR: MODS menu > More > Sample pad: the eight sounds, what each pad does, and what is missing.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h, in the Professional letters whatever menu_style says.
 *   TURN   the next field: on or off, pads 1 to 4 (deck 1), 5 to 8 (deck 2), volume, the button that opens it, a new song, CATCH and its lows
 *   PUSH   changes it: a switch at once; else TURN chooses, PUSH takes it, BACK leaves it
 *   BACK   leaves
 * A file that is not used says why in its place; files without a pad are named at the foot, and so is what is missing on the stick.
 * It plays nothing: what is heard here is heard by the whole room.
 */
#include "../../core/xrr.h"
#include "../../ui/theme.h"
#include "../../ask/page.h"
#include "smp_int.h"
#include "ctc_int.h"

enum { AT_ON, AT_PAD, AT_VOL = AT_PAD + SMP_PADS, AT_KEY, AT_SONG, AT_CATCH, AT_LOWS, AT_N };
XRR_MAY_LACK(ctc_lows_mode);               /* catch.c */
static const char *const LOWS[] = { "auto", "cut", "full" };
static int g_at, g_edit, g_cand;          /* the field; it is being changed, and this is offered */
static unsigned g_drawn;

/* ---- values ---- */
static int choices(int at) { return at == AT_LOWS ? 3 : at == AT_VOL ? SMP_VOLUMES : at == AT_KEY ? (int)SMP_KEYS : at >= AT_PAD && at < AT_VOL ? (int)SMP_MODES : 2; }
static int now(int at)
{
    if (at == AT_ON) return xrr_cfg_on("sample_pad", 0);
    if (at == AT_SONG) return smp_load_ends();
    if (at == AT_KEY) return smp_key();
    if (at == AT_CATCH) return xrr_cfg_on("catch", 1);
    if (at == AT_LOWS) return ctc_lows_mode ? ctc_lows_mode() : 0;
    if (at < AT_VOL) return smp_mode(at - AT_PAD);
    for (int i = 0; i < SMP_VOLUMES; i++) if (SMP_VOLUME[i] == smp_volume()) return i;
    return 2;
}
static void words(int at, int k, char o[16])      /* choice k, as it stands on the page */
{
    if (at == AT_VOL) { snprintf(o, 16, "%d %%", SMP_VOLUME[k]); return; }
    snprintf(o, 16, "%s", at == AT_LOWS ? LOWS[k] : at == AT_CATCH ? (k ? "CATCH" : "NOTHING") : at == AT_ON ? (k ? "ON" : "OFF") : at == AT_SONG ? (k ? "ENDS IT" : "STAYS") : at == AT_KEY ? SMP_KEY_NAME[k] : SMP_MODE_NAME[k]);
    for (char *c = o; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
}
static int take(int at, int k)
{
    char key[12] = "sample_1", v[8];
    int rc;
    if (at == AT_ON) rc = xrr_cfg_set("sample_pad", k ? "on" : "off");
    else if (at == AT_SONG) rc = xrr_cfg_set("sample_load_ends", k ? "on" : "off");
    else if (at == AT_CATCH) rc = xrr_cfg_set("catch", k ? "on" : "off");
    else if (at == AT_LOWS) rc = xrr_cfg_set("catch_lows", LOWS[k]);
    else if (at == AT_KEY) rc = xrr_cfg_set("sample_key", SMP_KEY_NAME[k]);
    else if (at == AT_VOL) { snprintf(v, sizeof v, "%d", SMP_VOLUME[k]); rc = xrr_cfg_set("sample_volume", v); }
    else { key[7] = (char)('1' + at - AT_PAD); rc = xrr_cfg_set(key, SMP_MODE_NAME[k]); }
    smp_options();
    return rc;
}

/* ---- drawing ---- */
static void cut(const page_pen *p, int size, const char *t, int w, char *o, size_t n)      /* t, short enough for w */
{
    size_t l = strlen(t); if (l > n - 4) l = n - 4;
    memcpy(o, t, l); o[l] = 0;
    if (l == strlen(t) && p->text_w(size, o) <= w) return;
    do { while (l && ((unsigned char)o[l - 1] & 0xc0) == 0x80) l--; if (l) l--; strcpy(o + l, "..."); } while (l && p->text_w(size, o) > w);
}
/* t in two lines of w at most: there is no room for more */
static void wrap(const page_pen *p, int x, int y, int w, const char *t, uint16_t c)
{
    for (int lines = 0; *t && lines < 2; lines++) {
        char o[80]; int n = 0, end = 0;
        for (; t[n] && n < (int)sizeof o - 1; n++) {
            o[n] = t[n]; o[n + 1] = 0;
            if (p->text_w(PEN_SMALL, o) > w) break;
            if (!t[n + 1] || t[n + 1] == ' ') end = n + 1;
        }
        if (!end) end = n ? n : 1;
        o[end] = 0;
        p->text(x, y, PEN_SMALL, o, c, p->c[PC_BG]);
        y += p->cap(PEN_SMALL) + 6;
        for (t += end; *t == ' '; t++) { }
    }
}
/* a value: as it is, or, while it is changed, black on amber. right: where it ends */
static void value(const page_pen *p, int right, int y, int at, uint16_t fg, uint16_t bg)
{
    int ed = g_edit && g_at == at, w; char t[16];
    words(at, ed ? g_cand : now(at), t);
    w = p->text_w(PEN_SMALL, t);
    if (ed) { p->fill(right - w - 6, y - 3, w + 12, p->cap(PEN_SMALL) + 6, p->c[PC_OFFER]); fg = p->c[PC_BG]; bg = p->c[PC_OFFER]; }
    p->text(right - w, y, PEN_SMALL, t, fg, bg);
}
static uint16_t ground(const page_pen *p, int x, int y, int w, int h, int at)      /* of a field: a light bar under the cursor, an amber frame while it changes */
{
    uint16_t bg = g_at == at && !g_edit ? UI_SELECT : p->c[PC_BG];
    if (g_at == at && g_edit) p->fill(x, y, w, h, p->c[PC_OFFER]);
    p->fill(x + 2, y + 2, w - 4, h - 4, bg);
    if (g_at == at && !g_edit) p->fill(x, y, w, h, bg);
    return bg;
}
static void field(const page_pen *p, int x, int y, int w, int at, const char *label)
{
    uint16_t bg = ground(p, x, y, w, 24, at), dark = bg == UI_SELECT; int k = now(at), on = at == AT_ON && k;
    int ty = y + (24 - p->cap(PEN_SMALL)) / 2;
    p->text(x + 6, ty, PEN_SMALL, label, dark ? p->c[PC_BG] : p->c[PC_DIM], bg);
    if (on && !dark) { int tw = p->text_w(PEN_SMALL, "ON"); p->fill(x + w - 8 - tw - 6, y + 3, tw + 12, 18, p->c[PC_ON]); value(p, x + w - 8, ty, at, p->c[PC_BG], p->c[PC_ON]); }
    else value(p, x + w - 8, ty, at, dark ? p->c[PC_BG] : p->c[PC_TEXT], bg);
}
static void pad(const page_pen *p, int x, int y, int w, int n)
{
    int at = AT_PAD + n, st = smp_st(n), right = x + w - 8; uint16_t bg = ground(p, x, y, w, 35, at), dark = bg == UI_SELECT;
    uint16_t text = p->c[dark ? PC_BG : st == SMP_GOOD ? PC_TEXT : PC_DIM], low = p->c[dark ? PC_BG : PC_DIM]; char t[40], no[2] = { (char)('1' + n), 0 };
    int y2 = y + 20, lx = x + 28, line = p->h >= 300;          /* line: all in one, the full screen has the width for it */
    if (line) {
        int ty = y + (35 - p->cap(PEN_TEXT)) / 2, sy = y + (35 - p->cap(PEN_SMALL)) / 2, sounds = smp_sounding() >> n & 1; const char *says = st == SMP_BAD ? smp_pad[n].why : st == SMP_NAMED ? "reading" : NULL;
        lx = x + 34; p->text(x + 9, y + (35 - p->cap(PEN_VALUE)) / 2, PEN_VALUE, no, dark ? p->c[PC_BG] : p->c[n < 4 ? PC_DECK1 : PC_DECK2], bg);
        if (says) { right -= p->text_w(PEN_SMALL, says); p->text(right, sy, PEN_SMALL, says, st == SMP_BAD && !dark ? p->c[PC_WARN] : low, bg); }
        else if (st == SMP_GOOD || g_at == at) { value(p, right, sy, at, dark ? p->c[PC_BG] : sounds ? p->c[PC_ON] : p->c[PC_DIM], bg); right -= p->text_w(PEN_SMALL, "ONE SHOT") + 14; }
        if (st == SMP_NONE) { p->text(lx, ty, PEN_TEXT, smp_folder() >= SMP_READING ? "empty" : "-", low, bg); return; }
        if (st == SMP_GOOD) {
            snprintf(t, sizeof t, "%u.%u s", (unsigned)((smp_pad[n].ms + 50) / 1000), (unsigned)((smp_pad[n].ms + 50) % 1000 / 100)); if (sounds) strcpy(t, "plays");
            p->text(right - p->text_w(PEN_SMALL, t), sy, PEN_SMALL, t, sounds && !dark ? p->c[PC_ON] : low, bg); right -= p->text_w(PEN_SMALL, "88.8 s");
        }
        cut(p, PEN_TEXT, smp_pad[n].name, right - 12 - lx, t, sizeof t); p->text(lx, ty, PEN_TEXT, t, text, bg);
        return;
    }
    p->text(x + 7, y + 5, PEN_VALUE, no, dark ? p->c[PC_BG] : p->c[n < 4 ? PC_DECK1 : PC_DECK2], bg);
    if (st == SMP_NONE) { p->text(lx, y + 6, PEN_SMALL, smp_folder() >= SMP_READING ? "empty" : "-", low, bg); if (g_at == at) value(p, right, y2, at, low, bg); return; }
    if (st == SMP_GOOD) { snprintf(t, sizeof t, "%u.%u s", (unsigned)((smp_pad[n].ms + 50) / 1000), (unsigned)((smp_pad[n].ms + 50) % 1000 / 100)); right -= p->text_w(PEN_SMALL, t); p->text(right, y + 6, PEN_SMALL, t, low, bg); right -= 8; }
    cut(p, PEN_TEXT, smp_pad[n].name, right - lx, t, sizeof t);
    p->text(lx, y + 5, PEN_TEXT, t, text, bg);
    right = x + w - 8;
    if (st == SMP_BAD) { cut(p, PEN_SMALL, smp_pad[n].why, right - lx, t, sizeof t); p->text(lx, y2, PEN_SMALL, t, dark ? p->c[PC_BG] : p->c[PC_WARN], bg); return; }
    if (st == SMP_NAMED) { p->text(lx, y2, PEN_SMALL, "reading", low, bg); return; }
    if (smp_sounding() >> n & 1) p->text(lx, y2, PEN_SMALL, "plays", dark ? p->c[PC_BG] : p->c[PC_ON], bg);
    value(p, right, y2, at, dark ? p->c[PC_BG] : smp_sounding() >> n & 1 ? p->c[PC_ON] : p->c[PC_DIM], bg);
}
static unsigned state(void)
{
    unsigned h = smp_sounding() * 31u + (unsigned)(xrr_samples_pads(0) + 2 * xrr_samples_pads(1) + 4 * smp_folder() + 32 * smp_on());
    for (int i = 0; i < SMP_PADS; i++) h = h * 31u + (unsigned)smp_st(i);
    for (int i = 0; i < AT_N; i++) h = h * 31u + (unsigned)now(i);
    return h;
}
static void draw(const page_pen *p)
{
    int half = p->w / 2 - 2, x2 = p->x + p->w - half, y = p->y; char t[32], foot[160];
    const char *miss = xrr_samples_help(); int left = __atomic_load_n(&smp_n_left, __ATOMIC_ACQUIRE);
    g_drawn = state();
    field(p, p->x, y, half, AT_ON, "Sample pad"); field(p, x2, y, half, AT_VOL, "Volume");
    for (int d = 0; d < 2; d++) {
        int x = d ? x2 : p->x, on = xrr_samples_pads(d);
        snprintf(t, sizeof t, on ? "DECK %d: SAMPLES NOW" : "DECK %d", d + 1);
        p->text(x + 6, y + 31, PEN_SMALL, t, on ? p->c[PC_OFFER] : p->c[d ? PC_DECK2 : PC_DECK1], p->c[PC_BG]);
        for (int n = 0; n < 4; n++) { p->fill(x, y + 47 + n * 36, half, 1, p->c[PC_LINE]); pad(p, x, y + 48 + n * 36, half, 4 * d + n); }
    }
    y += 48 + 4 * 36;
    p->fill(p->x, y - 1, p->w, 1, p->c[PC_LINE]);
    int room = p->h >= 300;                                    /* the small menu has a place for one of these two lines: the one with the cursor */
    if (room || g_at < AT_CATCH) { field(p, p->x, y + 1, half, AT_KEY, "Hold key"); field(p, x2, y + 1, half, AT_SONG, "New song"); }
    if (room) y += 26;
    if (room || g_at >= AT_CATCH) { field(p, p->x, y + 1, half, AT_CATCH, "Empty pads"); field(p, x2, y + 1, half, AT_LOWS, "Lows of loops"); }
    y += 31;
    if (!g_edit && g_at == AT_CATCH) miss = NULL, left = -1;
    if (g_at == AT_LOWS) miss = NULL, left = -2;
    if (left < 0) { wrap(p, p->x + 6, y, p->w - 12, left == -1 ? "CATCH: an empty pad loops the last bars of its deck. Hold the button again: eight more pads" : "AUTO: loops leave their bass out while a deck plays bass, so that two bass lines do not clash", p->c[PC_DIM]); return; }
    if (miss && smp_folder() == SMP_READ) miss = "No file can play. Use WAV or MP3 with 44.1 or 48 kHz";
    if (miss) { wrap(p, p->x + 6, y, p->w - 12, miss, p->c[PC_WARN]); return; }
    if (left) {
        int n = snprintf(foot, sizeof foot, "No pad for ");
        for (int i = 0; i < left && i < 3; i++) n += snprintf(foot + n, sizeof foot - (size_t)n, i ? ", %s" : "%s", smp_left[i]);
        if (left > 3) n += snprintf(foot + n, sizeof foot - (size_t)n, " and %d more", left - 3);
        snprintf(foot + n, sizeof foot - (size_t)n, ": only 8 sounds can load");
        wrap(p, p->x + 6, y, p->w - 12, foot, p->c[PC_OFFER]);
        return;
    }
    words(AT_KEY, smp_key(), t);
    if (!now(AT_ON) && smp_folder() == SMP_NOT_READ) snprintf(foot, sizeof foot, "Switch on to load the sounds in the folder SAMPLES next to ExtendRR.txt");
    else snprintf(foot, sizeof foot, "Hold %s: the pads of that deck play these sounds. Any pad mode button: stock pads", t);
    wrap(p, p->x + 6, y, p->w - 12, foot, p->c[PC_DIM]);
}

/* ---- keys ---- */
static void page_open(void) { g_edit = 0; }
static int page_turn(int d, int fast)
{
    int *v = g_edit ? &g_cand : &g_at, n = g_edit ? choices(g_at) : AT_N, was = *v;
    (void)fast;
    *v = was + d < 0 ? 0 : was + d >= n ? n - 1 : was + d;      /* it stops at the ends */
    return *v != was;
}
static int page_push(void)
{
    if (g_edit) { g_edit = 0; take(g_at, g_cand); return 1; }
    if (choices(g_at) == 2) { take(g_at, !now(g_at)); return 1; }
    g_edit = 1; g_cand = now(g_at);
    return 1;
}
static int page_back(void) { int was = g_edit; g_edit = 0; return was; }
static int page_tick(long t) { (void)t; return state() != g_drawn; }
static void page_keys(const char *w[3])
{
    w[0] = g_edit ? "change" : "move"; w[1] = g_edit ? "set" : choices(g_at) == 2 ? "switch" : "change"; w[2] = g_edit ? "cancel" : "back";
}
const menu_page xrr_samples_page = { "Sample pad", page_open, NULL, page_turn, page_push, page_back, page_tick, page_keys, draw, NULL, NULL };
