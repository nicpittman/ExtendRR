/* arc_home.c -- ExtendRR: RR Arcade, its first page and the way from there into a game.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The first page is a row of game covers that move with the music; the one in the middle is chosen. Then one question at a
 * time: how many players, how hard, which song; the answers so far stand above. What may be chosen comes from arc_shell.c.
 */
#include "arc_small.h"
#include "arc_int.h"
#include "arc_shell.h"

#define F(v) ((float)(v))
#define COVER_W 176
#define COVER_H 112
static const char *const LEVEL[] = { "EASY", "NORMAL", "HARD" };

/* The ground of both pages: night with a floor of light in the game's colour. Flat shapes only */
static void room(struct arc_canvas *c, arc_rgb tint, float floor)
{
    arc_ground(c, arc_mix(tint, 0x070814, 0.93f), arc_mix(tint, 0x05060d, 0.80f));
    arc_rgb line = arc_mix(tint, 0x05060d, 0.45f);
    for (int i = 0; i < 5; i++) { float f = F(i) / 5; arc_rect(c, 0, floor + f * f * (240 - floor) , 400, 0.5f, line, 70 + 20 * i); }
    for (int i = -6; i <= 6; i++) arc_beam(c, 200 + F(i) * 22, floor, 200 + F(i) * 74, 240, 0.6f, line, 90);
}
static void cover(struct arc_canvas *c, const struct arc_game *g, float x, float y, float z, float beat, int dark)
{
    float w = COVER_W * z, h = COVER_H * z, l = x - w / 2, t = y - h / 2; arc_rgb edge = dark > 60 ? arc_mix(g->tint, ARC_NIGHT, 0.6f) : g->tint;
    if (dark < 60) for (float r = 4; r > 0.6f; r -= 0.7f) arc_round(c, l - r, t - r, w + 2 * r, h + 2 * r, 2 + r, g->tint, 20);
    arc_clip(c, l, t, w, h);
    if (g->cover) g->cover(c, x, y, z, beat); else { arc_rect(c, l, t, w, h, 0x10142a, 255); arc_word(c, x, y, 16 * z, ARC_MID, g->name, ARC_INK, 255, 0); }
    if (dark > 0) arc_rect(c, l, t, w, h, ARC_NIGHT, dark);
    arc_unclip(c);
    arc_rect(c, l, t, w, 1, edge, 255); arc_rect(c, l, t + h - 1, w, 1, edge, 255); arc_rect(c, l, t, 1, h, edge, 255); arc_rect(c, l + w - 1, t, 1, h, edge, 255);
}
static float beat_of(const struct arc_shell *s) { return s->m.real ? F(s->m.beat & 1023) + F(s->m.beat_q8) / 256 : F(s->ms % 512000) / 500; }

void arc_home_draw(const struct arc_shell *s, struct arc_canvas *c)
{
    const struct arc_game *g = s->games[s->pick]; float beat = beat_of(s);
    room(c, g->tint, 166);
    arc_word(c, 200, 17, 10, ARC_MID, "RR ARCADE", ARC_INK, 255, 0);
    for (int way = 1; way >= 0; way--) for (int i = 0; i < s->ngames; i++) {      /* those at the sides first */
        float off = F(i) - s->slide, far = off < 0 ? -off : off, z = far > 1 ? 0.70f : 1 - 0.30f * arc_ease(far);
        if (far > 1.9f || (far < 0.5f) == way) continue;
        cover(c, s->games[i], 200 + off * 162, 93, z, i == s->pick ? beat : 0, (int)(150 * arc_clamp(far, 0, 1)));
    }
    arc_word(c, 200, 169, 16, ARC_MID, g->name, ARC_INK, 255, 0);
    arc_text(c, 200, 188, ARC_T16, ARC_MID, g->how, ARC_SOFT, 255);
    for (int i = 0; i < s->ngames; i++) arc_disc(c, 200 + (F(i) - F(s->ngames - 1) / 2) * 11, 204, i == s->pick ? 2.6f : 1.7f, i == s->pick ? g->tint : 0x606a8a, 255);
    arc_key_line(c, (const char *const[]){ "TURN", "choose", "PUSH", "open", "BACK", "back", NULL });
}

static const char *level(const struct arc_shell *s, int i) { const struct arc_game *g = arc_shell_game(s); const char *t = s->choice >= 3 && g->two[0] ? g->two[i] : LEVEL[i]; return t ? t : ""; }
/* what the questions are called, and the words to choose from */
static const char *asked(const struct arc_shell *s, const char **w)
{
    const struct arc_game *g = arc_shell_game(s), *a = s->games[s->pick]; int two = s->choice >= 3;
    switch (s->ask) {
    case ASK_KIND: w[0] = a->kind; w[1] = a->other ? a->other->kind : NULL; return "WHICH RACE?";
    case ASK_PLAYERS: w[0] = "1 PLAYER"; w[1] = "2 PLAYERS"; return "HOW MANY PLAYERS?";
    case ASK_LEVEL: for (int i = 0; i < 3; i++) w[i] = level(s, i); return two && g->two[0] ? "WHICH GAME?" : "HOW HARD?";
    case ASK_SONG: w[0] = "THIS SONG"; w[1] = "ANOTHER SONG"; return "WHICH SONG?";
    default: w[0] = "START"; return "READY?";
    }
}
static void answers(const struct arc_shell *s, struct arc_canvas *c)      /* what was chosen so far, in one line */
{
    const struct arc_game *g = arc_shell_game(s); char t[80], *e = t; int two = s->choice >= 3; *e = 0;
    if (s->ask > ASK_KIND && g->kind) e = arc_cat(e, g->kind);
    if (s->ask > ASK_PLAYERS) { if (e != t) e = arc_cat(e, "  /  "); e = arc_cat(e, two ? "2 PLAYERS" : "1 PLAYER"); }
    if (s->ask > ASK_LEVEL && arc_shell_asks(s, ASK_LEVEL)) { e = arc_cat(e, "  /  "); e = arc_cat(e, level(s, s->choice % 3)); }
    if (e != t) arc_text(c, 292, 49, arc_text_w(ARC_T16, t) > 176 ? ARC_T11 : ARC_T16, ARC_MID, t, arc_mix(g->tint, ARC_INK, 0.25f), 255);
}
void arc_start_draw(const struct arc_shell *s, struct arc_canvas *c, const struct arc_deck d[2])
{
    const struct arc_game *g = arc_shell_game(s); const char *w[4] = { 0 }, *q = asked(s, w), *say = NULL; int at, n = arc_shell_options(s, &at), two = s->choice >= 3, lev = s->choice % 3, k = arc_shell_song(s, d); float beat = beat_of(s);
    room(c, g->tint, 184);
    arc_word(c, 200, 21, 15, ARC_MID, g->name, ARC_INK, 255, 0);
    cover(c, g, 104, 108, 0.94f, beat, 0);
    answers(s, c);
    arc_word(c, 292, 66, 9, ARC_MID, q, ARC_INK, 255, 0);
    float gap = 28, top = n > 2 ? 91 : n > 1 ? 98 : 102;
    for (int i = 0; i < n && w[i]; i++) {
        float y = top + F(i) * gap; int on = i == at, off = s->ask == ASK_SONG && !i && k < 0;
        if (on) { arc_round(c, 207, y - 12, 170, 24, 3, g->tint, 255); arc_word(c, 292, y, 12, ARC_MID, w[i], 0x05060d, 255, 0); }
        else { arc_round(c, 207, y - 12, 170, 24, 3, 0x161a30, 255); arc_word(c, 292, y, 11, ARC_MID, w[i], off ? 0x464e68 : ARC_SOFT, 255, 0); }
    }
    if (s->ask == ASK_LEVEL) say = two ? g->two_says[lev] : g->says[lev];
    else if (s->ask == ASK_PLAYERS) say = two ? "One on deck 1, one on deck 2" : "You play on deck 1";
    else if (s->ask == ASK_KIND) say = g->how;
    else if (s->ask == ASK_SONG) say = at ? "Load it and press PLAY: the game starts with it" : NULL;
    if (s->ask == ASK_SONG || (s->ask == ASK_READY && g->song != ARC_SONG_ANY)) {       /* which song: always by its name */
        float y = s->ask == ASK_SONG ? 160 : 132;
        if (k >= 0) { arc_text(c, 292, y, ARC_T16, ARC_MID, k ? "DECK 2 plays" : "DECK 1 plays", k ? ARC_DECK2 : ARC_DECK1, 255); arc_fit(c, 292, y + 13, ARC_T16, ARC_MID, d[k].title && d[k].title[0] ? d[k].title : "a song without a name", 184, ARC_INK); }
        else arc_text(c, 292, y + 6, ARC_T16, ARC_MID, "No song with a beat grid plays now", ARC_GOLD, 255);
    }
    if (s->ask == ASK_READY && g->option) {
        char t[48]; arc_cat(arc_cat(arc_cat(t, "PAD 1: "), g->option), s->option ? " ON" : " OFF");
        arc_text(c, 292, 165, ARC_T16, ARC_MID, t, s->option ? ARC_MINT : ARC_SOFT, 255);
    }
    int32_t top_is;
    if (s->ask == ASK_READY && arc_shell_best(s, &top_is)) {           /* whether it is safe, too: nothing else on the screens says so later */
        char t[64], *e = arc_cat(t, "BEST "); e = g->less_is_better ? arc_clock(e, top_is) : arc_num(e, top_is); *e = 0;
        if (s->scores->unsaved) arc_cat(e, ", not on the stick yet");
        arc_text(c, 292, g->song == ARC_SONG_ANY && !g->option ? 146 : 179, ARC_T16, ARC_MID, t, ARC_GOLD, 255);
    }
    if (s->ask == ASK_READY && g->keys) say = g->keys;
    if (s->no) arc_fit(c, 200, 193, ARC_T16, ARC_MID, s->no, 380, ARC_GOLD); else if (say) arc_text(c, 200, 193, ARC_T16, ARC_MID, say, ARC_INK, 255);
    if (s->ask == ASK_READY) arc_key_line(c, (const char *const[]){ "PUSH", "start", "BACK", "back", "SHIFT + BACK", "out", NULL });
    else arc_key_line(c, (const char *const[]){ "TURN", "choose", "PUSH", "next", "BACK", s->ask == ASK_PLAYERS && !arc_shell_asks(s, ASK_KIND) ? "all games" : s->ask == ASK_KIND ? "all games" : "back", NULL });
}
