/* looks_decks.c -- CDJ View with two, three and four decks (dc_three.c), as it is: stills, and what a picture costs. Not part of the mod.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * sh tools/looks.sh decks <folder>. Deck 1 is MASTER, deck 2 plays a tenth of a beat late, deck 3 is in hand and in time, deck 4 stands. Songs, names and numbers are invented.
 */
#define main looks_double_main
#include "looks_double.c"
#undef main

static struct cdjv_deck more[2]; static struct cdjv_canvas fresh_c;
static void go(int n, int lay, int extra)
{
    scene(4); lk_at(1, 164.2); lk_at(2, 68.3); s.deck[1] = lk[1].k; more[0] = lk[2].k; more[1] = lk[3].k; more[0].third = more[1].third = 1;
    memset(&k, 0, sizeof k); k.decks = (uint8_t)n; for (int i = 0; i < 4; i++) k.d[i] = four[i];
    k.left = 3; k.act = 1; snprintf(k.next, sizeof k.next, "%s", "Push the CROSSFADER right: mix in deck 3");
    s.layout = (uint8_t)lay; s.extra = (uint8_t)(CDJV_X_AIR | extra); lk_zoom(&s, 748, 8, 12800); memset(c.priv, 0, sizeof c.priv); memset(c.px, 0, sizeof c.px);
}
int main(int argc, char **a)
{
    static const char *const LN[] = { "double", "single", "stacked", "vertical" }; static const int L[] = { CDJV_DOUBLE, CDJV_SINGLE, CDJV_STACKED, CDJV_VERTICAL };
    static const struct { const char *t; int x; } X[] = { { "meter", CDJV_X_METER }, { "step", CDJV_X_METER | CDJV_X_STEP }, { "no-meter", 0 }, { "classic", CDJV_X_METER | CDJV_X_CLASSIC } };
    if (argc < 2) return 1;
    for (int n = 2; n < 5; n++) for (int x = 0; x < 4; x++) for (int l = 0; l < 4; l++) {
        char name[64]; uint64_t drawn = 0; uint32_t most = 0; int off = 0; go(n, L[l], X[x].x); for (int q = 0; q < 4; q++) three_draw(&s, more, &k, 0, &c);
        snprintf(name, sizeof name, "%d-%s-%s", n, X[x].t, LN[l]); lk_save(a[1], name, c.px);
        for (int f = 0; f < 400; f++) {
            for (int i = 0; i < n; i++) { struct cdjv_deck *d = i < 2 ? &s.deck[i] : &more[i - 2]; if (!d->playing) continue; d->pos_smp += (uint32_t)(2205ull * d->bpm_x100 / d->bpm_own_x100); d->elapsed_ms = (uint32_t)((uint64_t)d->pos_smp * 10 / 441); }
            s.share = lane_share(&s, 0); three_draw(&s, more, &k, 0, &c); drawn += c.px_drawn; if (c.px_drawn > most) most = c.px_drawn;
            if (f % 40 == 39) { memset(fresh_c.priv, 0, sizeof fresh_c.priv); for (int q = 0; q < 4; q++) three_draw(&s, more, &k, 0, &fresh_c);          /* red comes after three pictures */
                off += memcmp(c.px, fresh_c.px, sizeof c.px) != 0; }
        }
        printf("%d decks, %-9s %-9s %7llu px a picture, at most %6u%s\n", n, X[x].t, LN[l], (unsigned long long)(drawn / 400), most, off ? "   NOT THE SAME AS DRAWN ANEW" : "");
    }
    return 0;
}
