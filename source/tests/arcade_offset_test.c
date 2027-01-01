/* arcade_offset_test.c -- ExtendRR: RR Arcade, TAPRR: does what is seen and pressed fit what is heard? In ms.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real shell, the real game and its real pictures, on a clock of our own: songs of four minutes that play, pictures that take
 * their time to draw and to reach the screen. In each picture the notes are looked for, pixel by pixel, and compared with where the
 * song is at the moment that picture is seen (the middle of the time it stands). Then hands that press exactly when a beat is heard.
 * What this can not know is how much later than the player's own position the sound leaves the speakers: that is TIMING.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../tools/arcade_song.h"
#include "../src/mods/arcade/arc_int.h"
#include "../src/mods/arcade/arc_shell.h"
#include "../src/mods/arcade/taptap_draw.c"

static int g_bad; static long g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c) && ++g_bad < 20) { printf("  BAD line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct arc_canvas g_c; static struct arc_shell g_s; static struct arc_scores g_best; static struct made_song g_song; static struct arc_deck g_d[2];
static const struct arc_game *const LIST[] = { &arc_taptap };
static uint32_t g_r = 9; static unsigned r(unsigned n) { return arc_rand(&g_r) % n; }

struct player { const char *name; int draw, more, copy, every; };      /* ms: drawing, up to so much more, to the plane, from picture to picture */
struct found { float v[30000]; int n; double mid, least, most; };      /* every note in every picture: the median, and what 5 % are below and above. (A note half under another one is misread: those are few and far off) */
static int cmp(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static void sum_up(struct found *f) { qsort(f->v, (size_t)f->n, sizeof f->v[0], cmp); f->mid = f->n ? (double)f->v[f->n / 2] : 999; f->least = f->n ? (double)f->v[f->n / 20] : 999; f->most = f->n ? (double)f->v[f->n - 1 - f->n / 20] : 999; }
/* The middle of a note is an oval of a colour of its own: the longest run of it in the note's column, for the bright line on its far
 * edge can have that colour too. y in lane u near where the note is expected, -1 = not all of it is there */
static float note_at(int u, float x, float y0, float y1)
{
    const uint16_t *px = arc_canvas_px(&g_c); uint16_t eye = to565(arc_mix(LANE[u], ARC_INK, 0.35f)); int run = 0, best = 0, at = 0, X = (int)(x * 2), a = (int)(y0 * 2), b = (int)(y1 * 2);
    if (a < 0 || b > 480) return -1;
    for (int y = a; y < b; y++) { run = px[y * 800 + X] == eye ? run + 1 : 0; if (run > best) { best = run; at = y; } }
    return best < 3 || at > b - 3 || at - best < a + 2 ? -1 : (float)(2 * at - best + 2) / 4;
}
static void look(double seen_ms, float ahead, struct found *f)      /* seen_ms: where the song is, in its own ms, when this picture is seen */
{
    const struct taptap *t = (const struct taptap *)g_s.game; const struct view w = { 200, 46, 0 };
    for (uint32_t i = t->side[0].next; i < t->last; i++) {
        double due = t->note[i].smp / 44.1 - seen_ms; if (due > ahead * 0.45) break;
        if (t->side[0].did[i] || due < ahead * 0.12 || t->note[i].hold_ms) continue;      /* the head of a long one looks different */
        int alone = 1; for (uint32_t j = i ? i - 1 : 0; j < t->last && j <= i + 1; j++) if (j != i && t->note[j].lane == t->note[i].lane && abs((int)(t->note[j].smp - t->note[i].smp)) < 44100 / 3) alone = 0;
        if (!alone) continue;
        float v = 1 - (float)due / ahead, y = at_y(v), x = lane_x(&w, t->note[i].lane, v), got = note_at(t->note[i].lane, x, y - 14, y + 14); if (got < 0) continue;
        float lo = 0, hi = 1.2f; for (int k = 0; k < 24; k++) { float m = (lo + hi) / 2; if (at_y(m) < got) lo = m; else hi = m; }      /* the place as a time again */
        if (f->n < 30000) f->v[f->n++] = (1 - lo) * ahead - (float)due;
    }
}
/* One game. old: as it was drawn before (always 25 ms ahead). Returns what the hands' presses came to, ms late on average */
static double game(const struct player *p, int song, double rate, int old, int hands_ms, struct found *f)
{
    static const float AHEAD[] = TAP_AHEAD; double t = 1000, pos0 = 8000, base = t; uint32_t hit = 0; double lag = 60, every = p->every, was = 0;
    song_make(&g_song, song); memset(f, 0, sizeof *f); memset(&g_best, 0, sizeof g_best); arc_canvas_clear(&g_c); arc_shell_open(&g_s, LIST, 1, 3, &g_best);
    uint32_t total = (uint32_t)((uint64_t)g_song.nbands * 20 / 3); double clock = t; struct arc_input in[2];
    for (int pic = 0; t < base + 100000; pic++) {
        double pos = pos0 + (t - base) * rate;
        g_d[0] = (struct arc_deck){ .loaded = 1, .playing = 1, .level = 256, .gen = 5, .pos_smp = (uint32_t)(pos * 44.1), .bpm_x100 = (uint32_t)(g_song.bpm_x100 * rate), .rate_q16 = (uint32_t)(65536 * rate), .left_ms = total - (uint32_t)pos, .total_ms = total, .left_known = 1,
            .title = g_song.title, .bands = g_song.bands, .nbands = g_song.nbands, .beats = g_song.beats, .nbeats = g_song.nbeats };
        while (clock + ARC_STEP_MS <= t) {
            clock += ARC_STEP_MS; memset(in, 0, sizeof in);
            if (g_s.state != SH_PLAY && !(pic % 3) && t - clock < ARC_STEP_MS && g_s.state < SH_COUNT) in[0].panel = ARC_PUSH;      /* through the questions into the game */
            const struct taptap *g = (const struct taptap *)g_s.game;
            if (g_s.state == SH_PLAY && g->started) {
                while (hit < g->last && g->side[0].did[hit]) hit++;
                double when = hit < g->last ? base + (g->note[hit].smp / 44.1 + hands_ms * rate - pos0) / rate : 1e18; long ms = (long)(when + 0.5);
                if (ms <= clock && ms > clock - 1000) { int b = 2 + g->note[hit].lane; in[0].down = (uint8_t)(1 << b); in[0].at_smp[b] = (int32_t)(clock - ms); hit++; }
            }
            arc_shell_step(&g_s, in, g_d, (uint32_t)(t - clock));
        }
        int draw = p->draw + (p->more ? (int)r((unsigned)p->more) : 0), took = draw + p->copy, next = took + 1 > p->every ? took + 1 : p->every;
        lag += (took - lag) / 8; if (was > 0) every += (t - was - every) / 8; was = t;                       /* as cdjview.c measures it */
        g_s.seen_ms = old ? 25 : (int)(lag + every / 2) + 8 + (int)(t - clock);
        arc_shell_draw(&g_s, &g_c, g_d);
        double mid = t + took + next / 2.0 + 8.3;                 /* in the plane, half the time it stands, half of the screen's own way from top to bottom */
        if (g_s.state == SH_PLAY && pic > 40) look(pos0 + (mid - base) * rate, AHEAD[((struct taptap *)g_s.game)->level], f);
        t += next;
    }
    sum_up(f);
    const struct tap_side *s = &((struct taptap *)g_s.game)->side[0]; CHECK(g_s.state == SH_PLAY || g_s.state == SH_RESULT, "state %d", g_s.state);
    CHECK(s->late_n > 60, "only %d presses", s->late_n); if (!old && !hands_ms) CHECK(s->perfect > 20 * (s->good + s->missed + s->stray), "hands that are exact: %d perfect, %d good, %d missed, %d stray", s->perfect, s->good, s->missed, s->stray);
    return s->late_n ? (double)s->late_sum / s->late_n : 999;
}
int main(void)
{
    static const struct player P[] = { { "as in the log of test9: 11 ms, some 32, 20 a second", 11, 6, 6, 50 }, { "slow: 28 to 40 ms", 28, 12, 9, 50 }, { "very slow: 70 to 95 ms, 10 a second", 70, 25, 12, 80 } }; static struct found a, b;
    printf("what is seen, against what is heard (+ = the picture is late), and exact hands\n");
    for (int i = 0; i < 3; i++) for (int song = 0; song < 2; song++) for (int k = 0; k < 3; k++) {
        double rate = k == 0 ? 1 : k == 1 ? 1.06 : 0.92; game(&P[i], song, rate, 1, 0, &a); double hands = game(&P[i], song, rate, 0, 0, &b), before = a.mid, now = b.mid;
        printf("  %-52s %-28s tempo %+3.0f %%   before %+5.1f ms   now %+5.1f ms (%+.0f .. %+.0f, %d notes)   hands %+.1f ms\n", P[i].name, g_song.title, (rate - 1) * 100, before, now, b.least, b.most, b.n, hands);
        CHECK(b.n > 200, "only %d notes were found", b.n); CHECK(now > -6 && now < 6, "the picture is %.1f ms late", now); CHECK(b.least > -25 && b.most < 25, "nine in ten are from %.0f to %.0f ms", b.least, b.most); CHECK(hands > -3 && hands < 3, "exact hands count as %.1f ms late", hands);
    }
    /* TIMING +40: the song is heard 40 ms later than the player says. Then the picture waits 40 ms, and hands that follow the ear are exact */
    tap_timing = 40; double hands = game(&P[0], 0, 1, 0, 40, &b), now = b.mid; printf("  TIMING +40, and it is heard 40 ms late: picture %+.1f ms, hands %+.1f ms\n", now - 40, hands - 0);
    CHECK(now > 34 && now < 46, "TIMING moves the picture by %.1f", now); CHECK(hands > -3 && hands < 3, "TIMING: hands %.1f", hands); tap_timing = 0;
    printf("%s O1 picture, pads and music (%ld checks)\n", g_bad ? "FAIL" : "PASS", g_checks);
    return g_bad != 0;
}
