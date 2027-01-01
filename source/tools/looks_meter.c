/* looks_meter.c -- stills for a choice: the phase meter with a row for each of three or four decks. Not part of the mod.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * sh tools/looks.sh meter <folder>. A: small, at each deck, all rows in each. B: one, larger, at the end of the last line. C: as A, and twice as wide: the whole
 * song beside it is shorter. STACKED, for any number of decks up to four. Deck 2 is a tenth of a beat late. Songs, names and numbers are invented.
 */
#define main looks_double_main
#include "looks_double.c"
#undef main

enum { AT_EACH, ONE, WIDE };
/* the rows, 1 2 3 4 from the top. A cell stands as far beside the lead's as its beats are apart; what it leaves open of that place is red */
static void rows_meter(struct cv *v, struct cdjv_rect r, int n)
{
    const int gap = r.h >= 14 ? 2 : 1, h = (r.h - (n - 1) * gap) / n, step = r.w / 4; int64_t at[4]; uint8_t beat[4];
    struct cv in = { v->px, r.x, r.y, r.x + r.w, r.y + r.h, 0 };
    cv_rect(&in, r.x, r.y, r.w, r.h, T_BG);
    for (int i = 0; i < n; i++) if (!lk[i].k.loaded || !grid_at(&lk[i].k, lk[i].k.pos_smp, &at[i], &beat[i])) beat[i] = 0;
    for (int i = 0; i < n; i++) {
        const int y = r.y + i * (h + gap), run = beat[i] && lk[i].k.playing; int off = 0, first = 0;
        for (int q = 0; q < 4; q++) cv_rect(&in, r.x + q * step, y, step - 2, h, T_PANEL);
        if (!beat[i]) continue;
        const uint16_t c = lk[i].k.master ? T_MASTER : four[i].chosen ? T_TEXT : T_BEAT;
        if (run && i) { int64_t d = (at[i] - at[0]) & 65535; if (d > 32767) d -= 65536; off = (int)(d * step / 65536); first = ((at[0] >> 16) + ((at[i] - at[0] + 32768) >> 16) - (at[i] >> 16)) & 3; }
        const int x = r.x + ((beat[i] - 1 + first) & 3) * step;
        for (int q = -4; q <= 4; q += 4) {
            cv_rect(&in, x + off + q * step, y, step - 2, h, run ? c : cv_mix(T_BG, c, 90));
            if (off > 1) cv_rect(&in, x + q * step, y, off, h, T_MEM); else if (off < -1) cv_rect(&in, x + q * step + step - 2 + off, y, -off, h, T_MEM);
        }
    }
    v->n += in.n;
}
static void row(struct cv *v, int i, int n, int kind)
{
    const struct desk_deck *d = &four[i]; const int H = 435 / n, y = i * H, big = n == 3, low = big ? 40 : 30, block = kind == WIDE ? 200 : 100, lane_h = H - (big ? 26 : 24) - low - 4; struct lane_geom g;
    if (i) cv_rect(v, 0, y - 2, CDJV_W, 1, F_LINE);
    face_tab(v, 0, y, 42, H - 3, d); cv_rect(v, 43, y, 5, H - 3, d->level > 0 && d->play == 2 ? T_AIR : F_REST);
    face_title(v, 52, y, 282, 23, d); face_cue(v, 339, y + 5, d); face_state(v, 468, y + 3, 18, d); face_time(v, 476, y + 2, T_M, d); face_play(v, 566, y + 4, d->play);
    cv_text(v, 592, y + 5, d->pitch, T_S, T_DIM); face_bpm(v, 668, y, 70, 24, T_M, d); right(v, 798, y + 2, d->key, T_M, d->fits ? T_OK : T_TEXT);
    g = ly_geom(52, y + (big ? 26 : 24), 748, lane_h, 1); g.how = how_of(d); lane(v, i, &g);
    const int wy = y + H - low - 2; whole(v, i, R(52, wy, 744 - block, low));
    if (kind == AT_EACH) rows_meter(v, R(700, wy + (big ? 8 : 0), 100, big ? 14 : 11), n);
    if (kind == WIDE) rows_meter(v, R(600, wy, 200, big ? 22 : 15), n);
    const int sy = wy + low - 14; cv_rect(v, 700, sy, 31, 14, T_PANEL); cv_text(v, 714, sy + 2, "10", T_CHIP, T_TEXT); cv_chip(v, 746, sy - 1, 15, "Q", T_MEM, 0); cv_chip(v, 768, sy - 1, 15, "MT", T_MEM, 0);
}
static void still(const char *name, int n, int kind, int clocks)
{
    struct cv v = { c.px, 0, 0, CDJV_W, CDJV_H, 0 }; const struct cdjv_rect all = R(0, 458, CDJV_W, 22), rest = R(0, 458, 560, 22); struct cdjv_state f;
    lk_zoom(&s, 748, 8, 12800); memset(c.px, 0, sizeof c.px);
    for (int i = 0; i < n; i++) row(&v, i, n, kind);
    v.x0 = 0; face_next(&v, 0, 434, CDJV_W, 22, &k);
    memset(&f, 0, sizeof f); f.have = s.have; memcpy(f.fx_name, s.fx_name, sizeof f.fx_name); memcpy(f.fx_ch, s.fx_ch, sizeof f.fx_ch); memcpy(f.fx_value, s.fx_value, sizeof f.fx_value);
    if (clocks) { f.have |= CDJV_REC | CDJV_SET; f.rec_s = 4980; f.set_s = 5210; }
    cdjv_fx_line(&f, &c, kind == ONE ? &rest : &all);
    if (kind == ONE) { cv_rect(&v, 560, 458, 240, 22, T_BG); rows_meter(&v, R(564, 458, 236, 22), n); }
    lk_save(g_dir, name, c.px);
}
int main(int argc, char **a)
{
    if (argc < 2) return 1;
    g_dir = a[1]; scene(4); lk[3].k.playing = 1; four[3].play = 2;
    lk_at(1, 164.2); lk_at(2, 68.3);
    still("3-A-at-each-deck", 3, AT_EACH, 0); still("3-B-one-in-the-last-line", 3, ONE, 0); still("3-B-with-both-clocks", 3, ONE, 1);
    still("4-A-at-each-deck", 4, AT_EACH, 0); still("4-B-one-in-the-last-line", 4, ONE, 0); still("4-B-with-both-clocks", 4, ONE, 1);
    still("3-C-at-each-deck-wide", 3, WIDE, 0); still("4-C-at-each-deck-wide", 4, WIDE, 0);
    return 0;
}
