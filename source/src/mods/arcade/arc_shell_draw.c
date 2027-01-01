/* arc_shell_draw.c -- ExtendRR: RR Arcade, the pages around the games.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "arc_small.h"
#include <string.h>
#include "arc_int.h"
#include "arc_shell.h"

#define DIM  0x606a8au                    /* what is not chosen */
#define GREY 0x96a4c8u
#define ALARM 0xc41420u
static const arc_rgb DECK[2] = { ARC_DECK1, ARC_DECK2 };

/* "KEY what   KEY what": each pair is two strings; NULL ends it */
void arc_key_line(struct arc_canvas *c, const char *const *t)
{
    float w, gap; int n, size = ARC_T16 + 1;
    do { size--; gap = size == ARC_T16 ? 14 : 10; w = -gap; for (n = 0; t[n]; n++) w += arc_text_w(size, t[n]) + (n & 1 ? gap : 4); } while (w > 388 && size > ARC_T11);
    float x = 200 - w / 2;
    for (int i = 0; i < n; i++) { arc_text(c, x, 224, size, ARC_LEFT, t[i], i & 1 ? GREY : ARC_INK, 255); x += arc_text_w(size, t[i]) + (i & 1 ? gap : 4); }
}
static void title(struct arc_canvas *c, const char *t, float y, float h) { arc_glow(c, 200, y, arc_word_w(h, t) * 0.62f, h * 1.1f, 0x2a3a66, 90); arc_word(c, 200, y, h, ARC_MID, t, ARC_INK, 255, 0); }
char *arc_clock(char *o, long ms)      /* "1:23.45" */
{
    if (ms < 0) ms = -ms;
    if (ms >= 60000) { o = arc_num(o, ms / 60000); *o++ = ':'; *o++ = (char)('0' + ms / 10000 % 6); } else if (ms >= 10000) *o++ = (char)('0' + ms / 10000);
    *o++ = (char)('0' + ms / 1000 % 10); *o++ = '.'; *o++ = (char)('0' + ms / 100 % 10); *o++ = (char)('0' + ms / 10 % 10); *o = 0;
    return o;
}

static void song(const struct arc_shell *s, struct arc_canvas *c, const struct arc_deck d[2])
{
    title(c, "CHOOSE A SONG", 36, 17);
    arc_text(c, 200, 66, ARC_T22, ARC_MID, "Press BROWSE, LOAD a song, then PLAY it", ARC_INK, 255);
    arc_text(c, 200, 82, ARC_T16, ARC_MID, "The game starts with the song. All keys are the decks' now.", GREY, 255);
    for (int k = 0; k < 2; k++) {
        float x = k ? 206 : 24; const struct arc_deck *q = &d[k]; int ready = q->loaded && q->bands && q->beats, again = ready && q->playing && s->was_playing >> k & 1;
        arc_round(c, x, 102, 170, 82, 4, 0x0d1020, 255);
        arc_rect(c, x, 106, 2, 74, DECK[k], ready ? 255 : 70);
        arc_word(c, x + 12, 118, 9, ARC_LEFT, k ? "DECK 2" : "DECK 1", DECK[k], 255, 0);
        arc_fit(c, x + 12, 140, ARC_T16, ARC_LEFT, !q->loaded ? "no song" : q->title ? q->title : "a song", 148, q->loaded ? ARC_INK : DIM);
        const char *t = !q->loaded ? "" : !q->bands ? "no 3-band waveform (yet)" : !q->beats ? "no beat grid: not for this game" : again ? "plays: go back to its start," : "ready: PLAY";
        arc_text(c, x + 12, 158, ARC_T16, ARC_LEFT, t, ready && !q->playing ? ARC_MINT : GREY, 255);
        if (again) arc_text(c, x + 12, 171, ARC_T16, ARC_LEFT, "or take the other deck", GREY, 255);
    }
    arc_key_line(c, (const char *const[]){ "BACK", "back", "SHIFT + BACK", "out", NULL });
}
static void over_game(const struct arc_shell *s, struct arc_canvas *c)      /* the count or the pause, over the game that stands still */
{
    arc_rect(c, 0, 0, 400, 240, ARC_NIGHT, s->state == SH_PAUSE ? 190 : 110);
    if (s->state == SH_COUNT) {
        uint32_t t = (s->ms - s->since) * 3 / SH_COUNT_MS; char n[2] = { (char)('3' - (t > 2 ? 2 : t)), 0 };
        arc_word(c, 200, 120, 52, ARC_MID, n, ARC_INK, 255, 0);
        return;
    }
    if (s->ends_soon) return;             /* the band says it */
    arc_rect(c, 0, 208, 400, 32, ARC_NIGHT, 255);
    arc_word(c, 200, 104, 26, ARC_MID, "PAUSE", ARC_INK, 255, 0);
    if (s->waits) { arc_text(c, 200, 140, ARC_T16, ARC_MID, "It goes on by itself with the next song. The decks are yours", ARC_INK, 255); arc_key_line(c, (const char *const[]){ "PLAY", "the next song", "BACK", "wait here", "SHIFT + BACK", "leave", NULL }); return; }
    arc_key_line(c, (const char *const[]){ "PUSH or PLAY", "go on", "BACK", "end this game", "SHIFT + BACK", "out", NULL });
}
static void result(const struct arc_shell *s, struct arc_canvas *c)
{
    const struct arc_game *g = arc_shell_game(s); const struct arc_final *f = &s->fin; char t[48]; int less = g->less_is_better;
    if (g->summary) g->summary(s->game, c, f);
    else {
        int w = f->r.winner, two = f->players == 2; float up = less ? 1 : arc_ease((float)f->ms / 900);
        if (w == 0 || w == 1) arc_glow(c, w ? 330 : 70, 120, 190, 150, DECK[w], 70);
        const char *head = w < 0 ? "A DRAW" : two ? w ? "DECK 2 WINS" : "DECK 1 WINS" : w ? "COMPUTER WINS" : "YOU WIN";
        arc_word(c, 200, 44, 21, ARC_MID, head, w < 0 || w > 1 ? ARC_INK : DECK[w], 255, 0);
        for (int p = 0; p < 2; p++) {
            float x = p ? 292 : 108; int32_t v = f->r.score[p];
            if (less && v <= 0) t[0] = '-', t[1] = 0; else if (less) arc_clock(t, v); else arc_num(t, (long)((float)v * up + (v < 0 ? -0.5f : 0.5f)));
            arc_word(c, x, 106, less ? p == w ? 26 : 20 : p == w ? 36 : 26, ARC_MID, t, DECK[p], p == w || w < 0 ? 255 : 150, 0);
            arc_text(c, x, 138, ARC_T16, ARC_MID, p ? two ? "DECK 2" : "COMPUTER" : "DECK 1", GREY, 255);
            if (!s->newbest[p] || f->ms < 900) continue;
            char *e = arc_cat(t, less ? "NEW BEST  -" : "NEW BEST  +"); long by = (long)v - f->best[p]; if (less) arc_clock(e, by); else arc_num(e, by);
            arc_text(c, x, 154, ARC_T16, ARC_MID, t, ARC_GOLD, 255);
        }
        if (f->r.line) arc_text(c, 200, 184, ARC_T22, ARC_MID, f->r.line, ARC_INK, 255);
    }
    static const char *const SAVE[] = { "left or right: save scores", "saving ...", "saved", "not saved: again", "no stick with the mods: again", "two sticks with the mods" };
    const char *k[9]; int n = 0;
    k[n++] = "PUSH"; k[n++] = s->own >= 0 ? "another song" : "again"; k[n++] = "BACK"; k[n++] = "start page";
    if (s->scores->unsaved || s->saved) { k[n++] = "PAD 4"; k[n++] = SAVE[s->saved < 6 ? s->saved : 3]; }
    k[n] = NULL; arc_key_line(c, k);
}
static void bands(const struct arc_shell *s, struct arc_canvas *c, const struct arc_deck d[2])      /* what must be read: over everything, in every game */
{
    int bad = (d[0].alarm != NULL) + (d[1].alarm != NULL);
    for (int k = 0; k < 2; k++) {
        if (!d[k].alarm) continue;
        float x = bad == 2 && k ? 201 : 0, w = bad == 2 ? 199 : 400;
        arc_rect(c, x, 0, w, 20, ALARM, 255); arc_text(c, x + 6, 10, ARC_T16, ARC_LEFT, k ? "DECK 2" : "DECK 1", 0xffffff, 255);
        arc_fit(c, x + w / 2 + 16, 10, bad == 2 ? ARC_T16 : ARC_T22, ARC_MID, d[k].alarm, w - 84, 0xffffff);
    }
    if (!s->ends_soon) return;
    uint32_t left = 0xffffffffu; char t[48];
    for (int k = 0; k < 2; k++) if (d[k].playing && d[k].level >= SH_AIR && d[k].left_known && d[k].left_ms < left) left = d[k].left_ms;
    float y = bad ? 20 : 0; arc_rect(c, 0, y, 400, 34, ARC_GOLD, 255);
    char *e = arc_num(arc_cat(t, "SONG ENDS IN "), (long)(left / 1000)); *e = 0;
    arc_word(c, 200, y + 12, 11, ARC_MID, t, 0x101010, 255, 0);
    arc_text(c, 200, y + 26, ARC_T16, ARC_MID, s->game_on ? "The game waits and the decks are yours. SHIFT + BACK: out" : "The decks are yours. SHIFT + BACK: out", 0x101010, 255);
}

/* mean light of the picture, 0 .. 1, from every 8th pixel of every 8th row */
static float mean(const struct arc_canvas *c, const uint16_t *px)
{
    const int film = arc_film_waits(c);
    uint32_t sum = 0;
    for (int y = 4; y < ARC_PX_H; y += 8) for (int x = 4; x < ARC_PX_W; x += 8) { unsigned p = film ? arc_film_at(c, x, y) : px[y * ARC_PX_W + x], r = p >> 11, g = p >> 5 & 63, b = p & 31; sum += (r * r * 54 * 4 + g * g * 183 + b * b * 19 * 4) >> 8; }
    return (float)sum / (6000.0f * 3969);
}
static void darker(uint16_t *px, unsigned f)      /* brightness is the square of the value: f is of the light */
{
    f = (unsigned)(arc_sqrt((float)f / 256) * 32);
    for (int i = 0; i < ARC_PX_W * ARC_PX_H; i++) { unsigned p = px[i]; px[i] = (uint16_t)(((p & 0xf81f) * f >> 5 & 0xf81f) | ((p & 0x07e0) * f >> 5 & 0x07e0)); }
}
/* ---- what has to be drawn ---- */
static uint32_t mix(uint32_t h, const void *p, size_t n) { for (const uint8_t *b = p; n--; b++) h = (h ^ *b) * 16777619u; return h; }
static uint32_t word(uint32_t h, uint32_t v) { return mix(h, &v, sizeof v); }
#define ALL   0xffffffffu
#define COVER_LIST  0x1eu                 /* the strips the chosen cover is in, on the first page and on the start page: all that moves there by itself */
#define COVER_START 0x3eu
uint32_t arc_shell_rows(struct arc_shell *s, const struct arc_deck d[2])
{
    int st = s->state, summary = st == SH_RESULT && arc_shell_game(s)->summary; uint32_t h = 2166136261u, was = s->still, rows = 0;
    const int now[] = { st, s->pick, s->other, s->choice, s->option, s->ask, s->lev, s->another, s->own, s->saved, s->ends_soon | s->waits << 1, (int)s->was_playing, s->scores->unsaved, s->game_on, s->newbest[0], s->newbest[1], arc_shell_song(s, d) };
    h = mix(mix(h, now, sizeof now), &s->slide, sizeof s->slide);
    for (int k = 0; k < 2; k++) {
        h = word(h, (uint32_t)(d[k].loaded | d[k].playing << 1 | (d[k].bands != NULL) << 2 | (d[k].beats != NULL) << 3 | (d[k].title != NULL) << 4 | (d[k].alarm != NULL) << 5 | (d[k].level >= SH_AIR) << 6));
        if (d[k].title) h = mix(h, d[k].title, strlen(d[k].title));
        if (d[k].alarm) h = mix(h, d[k].alarm, strlen(d[k].alarm));
        if (s->ends_soon && d[k].left_known) h = word(h, d[k].left_ms / 1000);
    }
    s->still = h |= 1;
    if (h != was) s->moved_at = s->ms;
    uint32_t age = s->ms - s->drawn_at;
    if (h != was || s->dimmed || st == SH_PLAY || st == SH_COUNT || s->ms - s->whole_at >= 500) rows = ALL;      /* twice a second in any case: a box that closed over a half drawn picture leaves no trace */
    else if (st == SH_LIST || st == SH_START) rows = s->ms - s->moved_at < 300 ? ALL : age >= 100 ? st == SH_LIST ? COVER_LIST : COVER_START : 0;
    else if (st == SH_RESULT && s->fin.ms < (summary ? 3000u : 1000u)) rows = ALL;      /* the numbers run up */
    else if (summary || st == SH_PAUSE) rows = age >= 100 ? ALL : 0;      /* something on it goes on moving */
    if (rows) s->drawn_at = s->ms;
    if (rows == ALL) s->whole_at = s->ms;
    return rows;
}
void arc_shell_draw(struct arc_shell *s, struct arc_canvas *c, const struct arc_deck d[2])
{
    const struct arc_game *g = arc_shell_game(s);
    int own = s->game_on && (s->state == SH_PLAY || s->state == SH_PAUSE || s->state == SH_COUNT);
    s->m.seen_smp = s->m.real && d[s->m.deck].playing ? (int32_t)((int64_t)s->seen_ms * 441 * d[s->m.deck].rate_q16 / 655360) : 0;
    if (s->state <= SH_START && !s->game_on) arc_canvas_clear(c);        /* no game's sprites are left for the next one: together they do not fit */
    arc_canvas_begin(c, own || (s->state == SH_RESULT && g->summary) ? g->full : 1);
    if (s->state != SH_PLAY || s->ends_soon || d[0].alarm || d[1].alarm) arc_canvas_far(c, NULL);      /* something comes over the game */
    if (own) g->draw(s->game, c, &s->m); else if (s->state > SH_START) arc_ground(c, ARC_NIGHT, ARC_DUSK);
    arc_unclip(c);
    if (s->state == SH_LIST) arc_home_draw(s, c);
    else if (s->state == SH_START) arc_start_draw(s, c, d);
    else if (s->state == SH_SONG) song(s, c, d);
    else if (s->state == SH_COUNT || s->state == SH_PAUSE) over_game(s, c);
    else if (s->state == SH_RESULT) result(s, c);
    bands(s, c, d);
    arc_canvas_end(c);
    uint16_t *px = arc_canvas_px(c); int f = arc_shell_dim(s, mean(c, px));
    arc_film_out(c, f >= 256);
    s->dimmed = f < 256; if (f < 256) darker(px, (unsigned)f);
}
