/* arc_shell.c -- ExtendRR: RR Arcade, what happens around the games (see arc_shell.h; drawn in arc_shell_draw.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "arc_small.h"
#include <string.h>
#include "arc_shell.h"

_Static_assert(sizeof(struct arc_shell) < 101 * 1024, "with the canvas it stays under 1 MB (arc_gfx.c counts the rest)");

#define NOTCH 40                          /* wheel steps from one choice to the next: once round is 720 */
#define DEAF_MS 700                       /* a new page does not hear the keys a game was still being played with */

const struct arc_game *arc_shell_game(const struct arc_shell *s) { const struct arc_game *g = s->games[s->pick]; return s->other && g->other ? g->other : g; }
#define chosen arc_shell_game
static void to(struct arc_shell *s, int state) { s->state = state; s->since = s->ms; s->turned = 0; }
static int heard(const struct arc_deck *d) { return d->playing && d->level >= SH_AIR; }
static int readable(const struct arc_deck *d) { return d->loaded && d->bands && d->nbands > 150 && d->beats && d->nbeats > 16; }      /* what notes are made from */

void arc_shell_open(struct arc_shell *s, const struct arc_game *const *games, int n, uint32_t seed, struct arc_scores *scores)
{
    memset(s, 0, sizeof *s);
    s->games = games; s->ngames = n; s->seed = seed; s->scores = scores; s->own = s->lead = -1; s->choice = s->lev = ARC_NORMAL; s->low = 1;
}

/* ---- the music ---- */
static void music(struct arc_shell *s, const struct arc_deck d[2], uint32_t ago)
{
    int lead = s->lead;
    if (s->own >= 0) lead = s->own;
    else {
        if (lead >= 0 && !heard(&d[lead])) lead = -1;
        for (int k = 0; k < 2; k++) if (heard(&d[k]) && (lead < 0 || d[k].level > 2 * d[lead].level)) lead = k;
    }
    s->lead = lead;
    if (lead < 0 || !d[lead].loaded) { arc_music_none(&s->m, s->ms); return; }
    const struct arc_deck *k = &d[lead]; uint32_t back = 0;
    if (s->read_gen != k->gen || s->read_bands != k->nbands || s->read_beats != k->nbeats) {
        s->read_gen = k->gen; s->read_bands = k->nbands; s->read_beats = k->nbeats; s->read.ready = 0;
        if (k->bands && k->nbands) arc_song_read(&s->read, k->bands, k->nbands, k->beats, k->beats ? k->nbeats : 0);
    }
    if (k->playing) back = (uint32_t)((uint64_t)ago * 441 * k->rate_q16 / 655360);
    memset(&s->m, 0, sizeof s->m);
    s->m.real = 1; s->m.deck = (uint8_t)lead; s->m.bpm_x100 = k->bpm_x100 > 100000 ? 0 : k->bpm_x100 /* over 1000 BPM: read wrong, so not known */; s->m.left_ms = k->left_known ? k->left_ms + ago : 0xffffffffu; s->m.title = k->title; s->m.key = k->key;
    arc_music_at(&s->m, s->read.ready ? &s->read : NULL, k->bands, k->nbands, k->pos_smp > back ? k->pos_smp - back : 0);
}
static void ending(struct arc_shell *s, const struct arc_deck d[2])
{
    int soon = 0, safe = 0;
    for (int k = 0; k < 2; k++) {
        if (!heard(&d[k])) continue;
        if (d[k].left_known && d[k].left_ms <= (k == s->own ? SH_END_OWN_MS : SH_END_MS)) soon = 1; else safe = 1;
    }
    s->last = soon; s->ends_soon = soon && !safe && !s->goes_on;
}
/* its number for the scores: length, beats and a hundred of its waveform's entries. The same song on another stick is the same */
static uint32_t mix(uint32_t h, const char *t) { while (t && *t) h = (h ^ (uint8_t)*t++) * 16777619u; return (h ^ 0xff) * 16777619u; }
/* A number for a song: title, artist and length in seconds, so that it is the same on another stick or after a new export. Until
 * those are known, and for good if they never are, one made from its waveform: *named = 0, only good until power off */
static uint32_t song_of(const struct arc_deck *d, int *named)
{
    uint32_t h = arc_hash(d->nbands ^ d->nbeats << 20);
    *named = d->title && d->title[0] && d->left_known;
    if (*named) h = arc_hash(mix(mix(2166136261u, d->title), d->artist) ^ d->total_ms / 1000 * 2654435761u);
    else for (uint32_t i = 1; i <= 100 && d->bands; i++) { const uint8_t *b = d->bands + (uint64_t)d->nbands * i / 101 * 3; h = arc_hash(h ^ (uint32_t)(b[0] | b[1] << 8 | b[2] << 16)); }
    return h ? h : 1;
}

/* ---- from page to page ---- */
static int levels(const struct arc_game *g, int two) { return !two || g->level2 ? ARC_LEVELS : g->two[0] ? 2 + (g->two[2] != NULL) : 1; }
int arc_shell_song(const struct arc_shell *s, const struct arc_deck d[2]) { return s->lead >= 0 && readable(&d[s->lead]) ? s->lead : -1; }
int arc_shell_asks(const struct arc_shell *s, int ask)
{
    const struct arc_game *g = chosen(s);
    return ask == ASK_KIND ? s->games[s->pick]->other != NULL : ask == ASK_LEVEL ? levels(g, s->choice >= 3) > 1 : ask == ASK_SONG ? g->song != ARC_SONG_ANY : 1;
}
int arc_shell_options(const struct arc_shell *s, int *at)
{
    int two = s->choice >= 3;
    *at = s->ask == ASK_KIND ? s->other : s->ask == ASK_PLAYERS ? two : s->ask == ASK_LEVEL ? s->choice % 3 : s->ask == ASK_SONG ? s->another : 0;
    return s->ask == ASK_LEVEL ? levels(chosen(s), two) : s->ask == ASK_READY ? 1 : 2;
}
static void choose(struct arc_shell *s, int at)
{
    int two = s->choice >= 3, n;
    if (s->ask == ASK_KIND) { if (s->other != at) s->option = 0; s->other = at; } else if (s->ask == ASK_PLAYERS) two = at; else if (s->ask == ASK_LEVEL) s->lev = at; else if (s->ask == ASK_SONG) s->another = at;
    n = levels(chosen(s), two); s->choice = 3 * two + (s->lev < n ? s->lev : n - 1);
}
static void ask(struct arc_shell *s, const struct arc_deck d[2], int at, int way)      /* that step or the next one there is, this way; before the first: the list */
{
    while (at >= 0 && !arc_shell_asks(s, at)) at += way;
    if (at < 0) { to(s, SH_LIST); return; }
    if (at == ASK_SONG && way > 0) s->another = arc_shell_song(s, d) < 0;
    to(s, SH_START); s->ask = at;
}
/* A new game, at this step's music. It takes its first step here, so that nothing ever draws a game that has not had one: pictures come
 * between any two steps, and a song race has no road before its first (it divided by zero: test9 died on the count's "1") */
static void begin(struct arc_shell *s)
{
    static const struct arc_input NONE[2]; const struct arc_game *g = chosen(s);
    s->seed = arc_hash(s->seed + s->ms);
    memset(s->game, 0, sizeof s->game);
    s->fin = (struct arc_final){ .players = s->choice < 3 ? 1 : 2, .level = g->level2 || g->two[0] || s->choice < 3 ? s->choice % 3 : ARC_NORMAL };
    g->start(s->game, s->fin.players, s->fin.level | (g->option && s->option ? ARC_OPTION : 0), s->seed);
    g->step(s->game, NONE, &s->m);
    s->game_on = 1; s->newbest[0] = s->newbest[1] = 0;
    to(s, SH_PLAY);
}
static void wait_song(struct arc_shell *s, const struct arc_deck d[2])
{
    s->game_on = 0; s->own = -1; s->was_playing = (uint32_t)(d[0].playing | d[1].playing << 1);
    to(s, SH_SONG);
}
static void take_song(struct arc_shell *s, const struct arc_deck d[2], int k) { int named; s->own = k; s->own_gen = d[k].gen; s->song = song_of(&d[k], &named); }
static void go(struct arc_shell *s, const struct arc_deck d[2])
{
    s->own = -1; s->song = 0; s->game_on = 0;
    if (chosen(s)->song == ARC_SONG_MUST) {
        int k = s->lead;
        if (k < 0 || !readable(&d[k])) { wait_song(s, d); return; }
        take_song(s, d, k);
    }
    to(s, SH_COUNT);
}
/* The best so far of what is chosen on the start page, for that page. 1 = there is one. What was played to a song is not counted: it has one for each */
int arc_shell_best(const struct arc_shell *s, int32_t *v)
{
    const struct arc_game *g = arc_shell_game(s); struct arc_best b; int less = g->less_is_better, level = g->level2 || g->two[0] || s->choice < 3 ? s->choice % 3 : ARC_NORMAL;
    memset(&b, 0, sizeof b);
    for (size_t i = 0; i + 1 < sizeof b.game && g->id[i]; i++) b.game[i] = g->id[i];
    b.less = less != 0; b.who = less ? 0 : s->choice < 3 ? 1 : 2; b.level = (uint8_t)(level + (g->option && s->option ? ARC_LEVELS : 0));
    return arc_score_top(s->scores, &b, v);
}
static void finish(struct arc_shell *s, const struct arc_deck d[2])
{
    const struct arc_game *g = chosen(s); struct arc_final *f = &s->fin; struct arc_best b; int named = 0, less = g->less_is_better;
    f->r = (struct arc_result){ .winner = -1 }; g->result(s->game, &f->r);
    if (s->own >= 0 && d[s->own].loaded) s->song = song_of(&d[s->own], &named);          /* its texts are there by now */
    memset(&b, 0, sizeof b);
    for (size_t i = 0; i + 1 < sizeof b.game && g->id[i]; i++) b.game[i] = g->id[i];
    b.song = s->song; b.record = f->r.record > 99 ? 99 : f->r.record; b.less = less != 0; b.keep = !b.song || (named && g->keep_song);
    b.who = less ? 0 : (uint8_t)f->players;                    /* a time is a time, whoever drove beside it */
    b.level = (uint8_t)(f->level + (g->option && s->option ? ARC_LEVELS : 0));          /* with the switch on it is another game */
    for (int p = 0; p < f->players; p++) f->known[p] = (uint8_t)arc_score_best(s->scores, &b, &f->best[p]);
    for (int p = 0; p < f->players; p++) {
        b.score = f->r.score[p]; s->newbest[p] = 0;
        if (b.score > 0) s->newbest[p] = (uint8_t)(arc_score_add(s->scores, &b) && f->known[p]);      /* 0: no points, a duel, or never reached the finish */
    }
    if (f->players == 2 && s->newbest[0] && s->newbest[1]) s->newbest[0] = 0;     /* both beat the old one, deck 2 then deck 1's too: it is deck 2's */
    s->saved = 0;
    to(s, SH_RESULT);
}
static void turn(struct arc_shell *s, int32_t steps, int clicks, int *what, int n)      /* a wheel, or the browse knob: each click is one */
{
    for (; clicks > 0; clicks--) if (*what < n - 1) ++*what;
    for (; clicks < 0; clicks++) if (*what > 0) --*what;
    if (steps) s->turned_at = s->ms; else if (s->ms - s->turned_at > 400) s->turned = 0;
    s->turned += steps > 720 ? 720 : steps < -720 ? -720 : steps;
    while (s->turned >= NOTCH) { s->turned -= NOTCH; if (*what < n - 1) ++*what; }
    while (s->turned <= -NOTCH) { s->turned += NOTCH; if (*what > 0) --*what; }
}
/* The TEMPO sliders, for a game that uses them (arcade.h). in[].tempo_is comes as FREE once a slider was moved */
static void sliders(struct arc_shell *s, struct arc_input k[2], int uses, int players)
{
    for (int p = 0; p < 2; p++) if (k[p].tempo != s->slid[p]) { s->slid[p] = k[p].tempo; s->slid_by = (uint8_t)p; }
    if (!uses) for (int p = 0; p < 2; p++) k[p].tempo = 0, k[p].tempo_is = ARC_TEMPO_STILL;
    else if (players == 1 && k[s->slid_by].tempo_is == ARC_TEMPO_FREE) { k[0].tempo = k[s->slid_by].tempo; k[0].tempo_is = ARC_TEMPO_FREE; }
}
int arc_shell_slider(const struct arc_shell *s) { return s->game_on && (s->state == SH_COUNT || s->state == SH_PLAY || s->state == SH_PAUSE) && arc_shell_game(s)->slider; }
void arc_shell_step(struct arc_shell *s, const struct arc_input in[2], const struct arc_deck d[2], uint32_t ago)
{
    s->ms += ARC_STEP_MS;
    if (s->own >= 0 && (!d[s->own].loaded || d[s->own].gen != s->own_gen)) {          /* another song on the game's deck: that game is over */
        s->own = -1;
        if (s->goes_on && s->state == SH_PLAY) finish(s, d);                       /* the next song came by itself: what was reached counts */
        else if (s->state == SH_PLAY || s->state == SH_PAUSE || s->state == SH_COUNT) { s->game_on = 0; ask(s, d, ASK_READY, 1); }
    }
    music(s, d, ago); ending(s, d);
    const struct arc_game *g = chosen(s);
    uint8_t down = in[0].down | in[1].down; int back = in[0].panel & ARC_BACK, at, n; int32_t wheel = (int32_t)((uint32_t)in[0].jog + (uint32_t)in[1].jog);
    if (in[0].panel & ARC_PUSH && s->state != SH_PLAY) down |= ARC_PLAY;
    switch (s->state) {
    case SH_LIST:
        turn(s, wheel, in[0].knob, &s->pick, s->ngames);
        s->slide += ((float)s->pick - s->slide) * 0.09f; if (s->slide > (float)s->pick - 0.002f && s->slide < (float)s->pick + 0.002f) s->slide = (float)s->pick;      /* half a pixel: there */
        if (back) s->leaves = 1;
        else if (down & ARC_PLAY) { s->other = s->option = 0; s->ask = ASK_KIND; choose(s, 0); ask(s, d, ASK_KIND, 1); }
        break;
    case SH_START:                        /* one question after the other: turn, PLAY; CUE or BACK: the one before */
        n = arc_shell_options(s, &at);
        if (s->ask == ASK_SONG && arc_shell_song(s, d) < 0) { at = s->another = 1; n = 1; } else { int was = at; turn(s, wheel, in[0].knob, &at, n); if (at != was) choose(s, at); }
        { const char *no = g->missing ? g->missing() : NULL; if (no != s->no) { s->no = no; s->moved_at = s->ms; } }
        if (down & ARC_PAD1 && g->option && s->ask == ASK_READY) s->option = !s->option;
        if (back || down & ARC_CUE) ask(s, d, s->ask - 1, -1);
        else if (down & ARC_PLAY) { if (s->ask == ASK_READY) { if (!s->no) go(s, d); } else if (s->ask == ASK_SONG && s->another) wait_song(s, d); else ask(s, d, s->ask + 1, 1); }
        break;
    case SH_SONG:                         /* the decks' keys are the player's: a song that begins to play is the one */
        if (back) { ask(s, d, ASK_SONG, 1); break; }
        for (int k = 0; k < 2; k++) {
            int again = !(s->was_playing >> k & 1) || d[k].pos_smp < 44100 / 2;
            if (!d[k].playing) s->was_playing &= ~(1u << k);
            else if (again && readable(&d[k])) { take_song(s, d, k); music(s, d, ago); begin(s); break; }
        }
        break;
    case SH_COUNT:
        if (s->ends_soon || back) { s->waits = s->ends_soon; if (s->game_on) to(s, SH_PAUSE); else ask(s, d, ASK_READY, 1); }
        else if (s->waits = 0, s->ms - s->since >= SH_COUNT_MS) { if (s->game_on) to(s, SH_PLAY); else begin(s); }
        break;
    case SH_PLAY:
        if (s->ends_soon || back) { s->waits = s->ends_soon; to(s, SH_PAUSE); }
        else {
            struct arc_input k[2] = { in[0], in[1] }; int64_t rate = s->lead >= 0 && s->m.real ? d[s->lead].playing ? d[s->lead].rate_q16 : 0 : 65536;
            for (int p = 0; p < 2; p++) { int32_t j = k[p].jog; k[p].jog = j > ARC_JOG_MAX ? ARC_JOG_MAX : j < -ARC_JOG_MAX ? -ARC_JOG_MAX : j; }
            for (int p = 0; p < 2; p++) for (int b = 0; b < 6; b++) k[p].at_smp[b] = in[p].down >> b & 1 ? (int32_t)((int64_t)s->m.pos_smp - (int64_t)in[p].at_smp[b] * 441 * rate / 655360) : 0;
            sliders(s, k, g->slider, s->fin.players);
            if (g->step(s->game, k, &s->m) == ARC_OVER) finish(s, d);
        }
        break;
    case SH_PAUSE:
        if (s->ends_soon) { s->waits = 1; if (back) s->leaves = 1; break; }
        if (s->waits) {                   /* it comes back by itself, once the old song is out and another is heard; one with its own song has its result */
            if (back) s->waits = 0;
            else if (s->own >= 0) { if (!d[s->own].playing) finish(s, d); else if (!s->last) to(s, SH_COUNT); }
            else if (!s->last && (heard(&d[0]) || heard(&d[1]))) to(s, SH_COUNT);
            break;
        }
        if (down & ARC_PLAY) to(s, SH_COUNT);
        else if (back || down & ARC_CUE) { s->game_on = 0; s->own = -1; ask(s, d, ASK_READY, 1); }
        break;
    case SH_RESULT:
        s->fin.ms = s->ms - s->since;
        if (s->fin.ms < DEAF_MS) break;
        if (down & ARC_PLAY) { if (s->own >= 0) wait_song(s, d); else go(s, d); }
        else if (down & ARC_CUE && s->own >= 0) wait_song(s, d);
        else if (back || down & ARC_CUE) { s->game_on = 0; s->own = -1; ask(s, d, ASK_READY, 1); }
        else if (down & ARC_PAD4 && s->scores->unsaved && s->saved != 1 && s->saved != 2) s->saved = 1;          /* either side's */
        break;
    }
    ending(s, d);                         /* the game may have let go of its song */
}
static int djs(const struct arc_shell *s) { return s->state == SH_SONG || s->ends_soon || (s->waits && s->state == SH_PAUSE); }      /* the decks are the DJ's */
int arc_shell_wants(const struct arc_shell *s) { return !djs(s); }
int arc_shell_loads(const struct arc_shell *s) { return djs(s) && (s->state == SH_SONG || s->game_on); }
void arc_shell_away(struct arc_shell *s) { if (s->state == SH_PLAY || s->state == SH_COUNT) { to(s, s->game_on ? SH_PAUSE : SH_START); s->ask = ASK_READY; } }

/* A flash is a rise and a fall of the mean brightness; a rise of 7 % of white or more counts. A picture that would
 * start a fourth within 1.1 s is shown darker until there is room for it. The same rule as VJ View's */
int arc_shell_dim(struct arc_shell *s, float now)
{
    float show = now;
    if (s->rising) { if (now > s->low) s->low = now; else if (now <= s->low - 0.07f) { s->rising = 0; s->low = now; } }
    else if (now < s->low) s->low = now;
    else if (now >= s->low + 0.07f) {
        int busy = 0;
        for (int i = 0; i < s->rises; i++) if (s->ms - s->rise_at[i] < 1100) busy++;
        if (busy < 3) { s->rise_at[2] = s->rise_at[1]; s->rise_at[1] = s->rise_at[0]; s->rise_at[0] = s->ms; if (s->rises < 3) s->rises++; s->rising = 1; s->low = now; }
        else show = s->low + 0.063f;
    }
    return show < now && now > 0 ? (int)(256 * show / now) : 256;
}
