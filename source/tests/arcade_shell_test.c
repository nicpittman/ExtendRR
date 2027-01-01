/* arcade_shell_test.c -- ExtendRR: RR Arcade, the pages around the games: who has the keys when, which song, what counts.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/arcade/arc_shell.h"
#include "../tools/arcade_song.h"

static int g_bad; static long g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c) && g_bad++ < 15) { printf("  BAD line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* a game that says what it was given: over when CUE is pressed, or after so many steps */
struct toy { int players, level, steps, presses, jog, at, over_at, tempo[2], is[2]; uint32_t beats, last; };
static void t_start(void *g, int p, int l, uint32_t s) { struct toy *t = g; (void)s; t->players = p; t->level = l; }
static int t_step(void *g, const struct arc_input in[2], const struct arc_music *m)
{
    struct toy *t = g; t->steps++; t->jog += in[0].jog + in[1].jog; if (m->beat != t->last) { t->beats++; t->last = m->beat; }
    for (int p = 0; p < 2; p++) { t->tempo[p] = in[p].tempo; t->is[p] = in[p].tempo_is; }
    for (int p = 0; p < 2; p++) if (in[p].down & ARC_PAD1) { t->presses++; t->at = in[p].at_smp[2]; }
    return (in[0].down | in[1].down) & ARC_CUE || (t->over_at && t->steps >= t->over_at) ? ARC_OVER : ARC_RUNS;
}
static void t_draw(const void *g, struct arc_canvas *c, const struct arc_music *m) { const struct toy *t = g; (void)m; arc_ground(c, t->steps / 5 & 1 ? 0xffffff : 0, 0); }
static int g_score[2], g_record;
static void t_result(const void *g, struct arc_result *r) { (void)g; r->score[0] = g_score[0]; r->score[1] = g_score[1]; r->winner = g_score[0] > g_score[1] ? 0 : 1; r->line = "Well."; r->record = (uint8_t)g_record; }
static const struct arc_game song_race = { .id = "race-song", .name = "RACE", .how = "h", .state_bytes = sizeof(struct toy), .full = 1, .start = t_start, .step = t_step, .draw = t_draw, .result = t_result, .less_is_better = 1, .kind = "SONG RACE", .song = ARC_SONG_MUST, .level2 = 1 };
static const struct arc_game any = { .id = "any", .name = "ANY", .how = "h", .state_bytes = sizeof(struct toy), .full = 1, .start = t_start, .step = t_step, .draw = t_draw, .result = t_result, .option = "EXTRAS", .says = { "a", "b", "c" } },
    must = { .id = "must", .name = "MUST", .how = "h", .state_bytes = sizeof(struct toy), .full = 0, .start = t_start, .step = t_step, .draw = t_draw, .result = t_result, .song = ARC_SONG_MUST, .level2 = 1, .keep_song = 1 },
    race = { .id = "race", .name = "RACE", .how = "h", .state_bytes = sizeof(struct toy), .full = 1, .start = t_start, .step = t_step, .draw = t_draw, .result = t_result, .less_is_better = 1, .kind = "QUICK RACE", .other = &song_race };
static const struct arc_game *const LIST[] = { &any, &must, &race };
static struct arc_shell s; static struct arc_scores best; static struct made_song made[2]; static struct arc_deck d[2]; static uint64_t mem[(1 << 20) / 8];
#define C ((struct arc_canvas *)(void *)mem)
static int kept(const char *game, int who, int level, int record, uint32_t song, int32_t *v) { struct arc_best b; memset(&b, 0, sizeof b); strcpy(b.game, game); b.who = (uint8_t)who; b.level = (uint8_t)level; b.record = (uint8_t)record; b.song = song; return arc_score_best(&best, &b, v); }
static struct toy *toy(void) { void *p = s.game; return p; }
#define TOY toy()

static void deck(int k, int which, uint32_t ms, int playing)
{
    struct made_song *m = &made[k]; song_make(m, which); uint32_t end = (uint32_t)((uint64_t)m->nbands * 20 / 3);
    d[k] = (struct arc_deck){ .loaded = 1, .playing = (uint8_t)playing, .level = 256, .gen = (uint32_t)(which + 1 + k * 10), .pos_smp = (uint32_t)((uint64_t)ms * 441 / 10), .bpm_x100 = m->bpm_x100, .rate_q16 = 65536, .left_ms = end - ms, .total_ms = end, .left_known = 1, .title = m->title, .bands = m->bands, .nbands = m->nbands, .beats = m->beats, .nbeats = m->nbeats };
}
static int g_knob, g_panel;
static void step(int n, int p, uint8_t down, int jog)
{
    struct arc_input in[2] = { { 0 } }; in[p].down = down; in[p].jog = jog; in[0].knob = (int8_t)g_knob; in[0].panel = (uint8_t)g_panel; g_knob = g_panel = 0;
    for (int i = 0; i < n; i++) { arc_shell_step(&s, in, d, 0); in[p].down = 0; in[p].jog = 0; in[0].knob = 0; in[0].panel = 0; for (int k = 0; k < 2; k++) if (d[k].playing) { d[k].pos_smp += 441; d[k].left_ms = d[k].left_ms > 10 ? d[k].left_ms - 10 : 0; } }
}
static void back(void) { g_panel = ARC_BACK; step(1, 0, 0, 0); }
static void push(void) { g_panel = ARC_PUSH; step(1, 0, 0, 0); }
static void turn_(int n) { g_knob = n; step(1, 0, 0, 0); }
static void open_(int game_) { memset(d, 0, sizeof d); arc_shell_open(&s, LIST, 3, 5, &best); step(5, 0, 0, 0); for (int i = 0; i < game_; i++) step(1, 0, 0, 40); step(1, 0, ARC_PLAY, 0); }
static void go_(void) { s.ask = ASK_READY; step(1, 0, ARC_PLAY, 0); }      /* START, whatever was asked before */

static void pages(void)
{
    /* one question after the other; the wheels and the knob turn, PLAY and a push go on, CUE and BACK go one step back */
    open_(0); CHECK(s.state == SH_START && s.pick == 0 && s.choice == 1 && s.ask == ASK_PLAYERS, "state %d, game %d, choice %d, question %d", s.state, s.pick, s.choice, s.ask);
    step(1, 1, 0, 39); CHECK(s.choice == 1, "39 steps turned it"); step(1, 1, 0, 1); CHECK(s.choice == 3, "40 steps did not: %d", s.choice); step(1, 0, 0, 5000); CHECK(s.choice == 3, "past the end: %d", s.choice); step(60, 0, 0, 0); push(); CHECK(s.ask == ASK_READY, "two players of this game have no level, and it asks %d", s.ask);
    back(); CHECK(s.state == SH_START && s.ask == ASK_PLAYERS, "BACK from READY: question %d", s.ask); turn_(-1); CHECK(s.choice == 1, "one player: %d, NORMAL is forgotten", s.choice); push(); CHECK(s.ask == ASK_LEVEL, "no level: %d", s.ask);
    int at, n = arc_shell_options(&s, &at); CHECK(n == 3 && at == 1, "%d levels, at %d", n, at); turn_(5); CHECK(s.choice == 2, "HARD: %d", s.choice); turn_(-100); CHECK(s.choice == 0, "EASY: %d", s.choice); step(1, 0, ARC_PLAY, 0); CHECK(s.ask == ASK_READY, "not READY: %d", s.ask);
    step(1, 0, ARC_CUE, 0); CHECK(s.ask == ASK_LEVEL && s.choice == 0, "CUE goes one step back: %d", s.ask); back(); back(); CHECK(s.state == SH_LIST && !s.leaves, "and then to the list"); push(); CHECK(s.choice == 0 && s.ask == ASK_PLAYERS, "the choice is forgotten: %d", s.choice); push(); push();
    step(1, 0, ARC_PAD1, 0); step(1, 0, ARC_PLAY, 0); CHECK(s.state == SH_COUNT, "no count"); step(SH_COUNT_MS / 10 + 1, 0, 0, 0); CHECK(s.state == SH_PLAY && TOY->players == 1 && TOY->level == ARC_OPTION, "one player, EASY, extras: %d players, level %x", TOY->players, TOY->level);
    back(); CHECK(s.state == SH_PAUSE, "BACK in a game: %d", s.state); push(); CHECK(s.state == SH_COUNT, "a push does not go on"); back(); CHECK(s.state == SH_PAUSE && s.game_on, "BACK in the count of a game that waits: %d", s.state); back(); CHECK(s.state == SH_START && s.ask == ASK_READY && !s.game_on, "BACK in the pause: %d", s.state);
    push(); CHECK(s.state == SH_COUNT, "?"); back(); CHECK(s.state == SH_START && s.ask == ASK_READY, "BACK in the first count: %d", s.state); push(); step(SH_COUNT_MS / 10 + 1, 0, 0, 0); CHECK(s.state == SH_PLAY, "no game");
    step(1, 1, ARC_PAD1, 7); CHECK(TOY->presses == 1 && TOY->jog == 7, "keys do not arrive"); step(200, 0, 0, 0); CHECK(TOY->beats >= 3 && TOY->beats <= 5, "without music %u beats in 2 s", TOY->beats);
    g_score[0] = 50; g_score[1] = 20; step(1, 0, ARC_CUE, 0); CHECK(s.state == SH_RESULT && !s.newbest[0] && !s.fin.known[0], "the first score is no NEW BEST"); step(1, 0, ARC_PLAY, 0); CHECK(s.state == SH_RESULT, "a key meant for the game closed the results");
    step(80, 0, 0, 0); step(1, 0, ARC_PLAY, 0); CHECK(s.state == SH_COUNT, "no rematch"); step(190, 0, 0, 0); g_score[0] = 65; step(1, 0, ARC_CUE, 0); CHECK(s.newbest[0] && s.fin.best[0] == 50 && !s.newbest[1], "NEW BEST of 15 is not said");
    { int32_t top = 0; CHECK(arc_shell_best(&s, &top) && top == 65, "the start page does not know the best: %d", top); }
    step(80, 0, 0, 0); CHECK(best.unsaved, "nothing to save"); step(1, 0, ARC_PAD4, 0); CHECK(s.saved == 1, "SAVE SCORES does nothing"); s.saved = 4; step(1, 1, ARC_PAD4, 0); CHECK(s.saved == 1, "no stick: a second press, on the other side, does not try again"); s.saved = 2; step(1, 0, ARC_PAD4, 0); CHECK(s.saved == 2, "saved, and it saves once more"); step(1, 0, ARC_CUE, 0); CHECK(s.state == SH_START, "no way back"); back(); back(); back(); CHECK(s.state == SH_LIST && !s.leaves, "no way back to the list"); back(); CHECK(s.leaves == 1, "BACK in the list does not close the arcade");
    /* less is better; two games as one entry; a race nobody finished */
    open_(2); CHECK(arc_shell_game(&s) == &race, "not the first of the two"); g_score[0] = 90000; g_score[1] = 95000; CHECK(s.ask == ASK_KIND, "it does not ask which race: %d", s.ask); s.choice = 3; go_(); step(190, 0, 0, 0); CHECK(TOY->players == 2, "not two"); step(1, 0, ARC_CUE, 0); step(80, 0, 0, 0);
    step(1, 0, ARC_PLAY, 0); step(190, 0, 0, 0); g_score[0] = 91000; g_score[1] = 88500; step(1, 0, ARC_CUE, 0); CHECK(!s.newbest[0] && s.newbest[1] && s.fin.best[1] == 90000, "less is not better: %d %d", s.newbest[0], s.newbest[1]);
    step(80, 0, 0, 0); step(1, 0, ARC_PLAY, 0); step(190, 0, 0, 0); g_score[0] = 0; g_score[1] = -1; step(1, 0, ARC_CUE, 0); CHECK(!s.newbest[0] && !s.newbest[1], "no time at all is the best time"); int32_t v; CHECK(kept("race", 0, 1, 0, 0, &v) && v == 88500, "best %d", v);
    step(80, 0, 0, 0); step(1, 0, ARC_CUE, 0); while (s.ask != ASK_KIND && s.state == SH_START) back(); turn_(1); CHECK(arc_shell_game(&s) == &song_race, "the other race is not chosen"); push(); turn_(1); push(); CHECK(s.ask == ASK_LEVEL && s.choice >= 3, "two players and a level: %d", s.ask); push(); CHECK(s.ask == ASK_SONG && s.another, "which song: %d", s.ask); push(); CHECK(s.state == SH_SONG, "SONG RACE without a song"); CHECK(!kept("race-song", 0, 1, 0, 0, &v), "the two share their scores");
    /* a record of its own for each track (track 1 has one from above); what is played to a song is not saved */
    best.unsaved = 0; open_(2); g_score[0] = 70000; g_score[1] = 0; s.choice = 1; s.ask = ASK_READY;
    for (int k = 0; k < 4; k++) { g_record = k & 1; g_score[0] = 70000 - k * 1000; step(1, 0, ARC_PLAY, 0); step(190, 0, 0, 0); step(1, 0, ARC_CUE, 0); CHECK(s.newbest[0] == (k != 1) && s.fin.known[0] == (k != 1), "race %d: record %d is mixed up", k, k & 1); step(80, 0, 0, 0); }
    g_record = 0; CHECK(best.unsaved && kept("race", 0, 1, 1, 0, &v) && v == 67000, "track 2: %d", v);
    printf("%s S1 from page to page\n", g_bad ? "FAIL" : "PASS");
}
static void songs(void)
{
    int bad = g_bad; open_(1); push(); push(); CHECK(s.ask == ASK_SONG && s.another == 1, "no song plays: another one"); turn_(-1); CHECK(s.another == 1, "a song that is not there was chosen"); push(); back(); CHECK(s.state == SH_START && s.ask == ASK_SONG, "BACK from CHOOSE A SONG: %d", s.state); push(); CHECK(s.state == SH_SONG && !arc_shell_wants(&s) && arc_shell_loads(&s), "choosing a song, and the keys are not the player's");
    deck(1, 1, 0, 0); step(100, 0, 0, 0); CHECK(s.state == SH_SONG, "it began without PLAY"); d[1].playing = 1; step(1, 0, 0, 0); CHECK(s.state == SH_PLAY && s.own == 1 && arc_shell_wants(&s), "the song plays and the game does not"); uint32_t song = s.song;
    step(300, 0, 0, 0); CHECK(s.m.real && s.m.deck == 1 && s.m.notes && TOY->beats >= 7 && TOY->beats <= 10, "%u beats in 3 s at 174", TOY->beats);
    struct arc_input in[2] = { { 0 } }; in[0].down = ARC_PAD1; in[0].at_smp[2] = 8; uint32_t at = d[1].pos_smp; d[1].rate_q16 = 65536 * 11 / 10; arc_shell_step(&s, in, d, 20); int32_t want = (int32_t)at - (int32_t)((20 + 8) * 44.1 * 1.1);
    CHECK(abs(TOY->at - want) <= 3, "a press 8 ms before a step that is 20 ms old: at %d, not %d", TOY->at, want);
    deck(0, 0, 60000, 1); step(50, 0, 0, 0); CHECK(s.m.deck == 1, "another deck took the game's song"); d[0].playing = 0;
    d[1].gen++; step(1, 0, 0, 0); CHECK(s.state == SH_START, "another song on the game's deck, and it goes on");
    open_(1); deck(0, 0, 30000, 1); step(5, 0, 0, 0); push(); push(); CHECK(s.ask == ASK_SONG && !s.another && arc_shell_song(&s, d) == 0, "the song that plays is not offered first"); push(); CHECK(s.ask == ASK_READY, "?"); push(); CHECK(s.state == SH_COUNT && s.own == 0, "the song that plays is not taken"); CHECK(s.song && s.song != song, "two songs, one number");
    /* a best for each song, saved as a number: the same from another stick, not the same for another artist or length */
    static char text[ARC_SCORE_TEXT]; best.unsaved = 0; step(190, 0, 0, 0); d[0].artist = "Made Up"; g_score[0] = 4321; step(1, 0, ARC_CUE, 0); arc_score_text(&best, text, sizeof text); uint32_t num = s.song; int32_t v = 0;
    CHECK(best.unsaved && strstr(text, "must 1 1 0 ") && strstr(text, " 4321\n"), "a song's best is not in the text"); CHECK(!strstr(text, "Ferry") && !strstr(text, "Made Up"), "a name is in the text"); CHECK(kept("must", 1, 1, 0, num, &v) && v == 4321, "not kept"); CHECK(!kept("must", 2, 1, 0, num, &v), "two players share it with one");
    for (int k = 0; k < 6; k++) {                              /* 0 the same from another stick, 1 another artist, 2 longer, 3 without a length, 4 without a title (both go by the waveform, so 4 knows 3), 5 the same again */
        static char title[40]; open_(1); deck(0, 0, 30000, 1); strcpy(title, d[0].title); d[0].title = title; d[0].artist = k == 1 ? "Somebody" : "Made Up"; if (k == 0) { d[0].gen = 991; d[0].nbeats -= 3; d[0].bands += 3; } if (k == 2) d[0].total_ms += 1000; if (k == 3) d[0].left_known = 0; if (k == 4) d[0].title = NULL;
        step(5, 0, 0, 0); go_(); step(190, 0, 0, 0); best.unsaved = 0; g_score[0] = 4000 + k; step(1, 0, ARC_CUE, 0); CHECK(s.state == SH_RESULT && (s.song == num) == (k == 0 || k == 5), "case %d: song %08x, not %08x", k, s.song, num); CHECK(best.unsaved == (k == 1 || k == 2), "case %d: %s", k, best.unsaved ? "would be saved" : "would not be saved"); CHECK(s.fin.known[0] == (k == 0 || k >= 4), "case %d: known %d", k, s.fin.known[0]);
    }
    step(80, 0, 0, 0); CHECK(d[0].playing, "?");
    step(1, 0, ARC_PLAY, 0); CHECK(s.state == SH_SONG, "rematch: the song has to start again"); step(100, 0, 0, 0); CHECK(s.state == SH_SONG, "it took the song from the middle"); d[0].pos_smp = 0; step(1, 0, 0, 0); CHECK(s.state == SH_PLAY, "back at its start, and nothing happens");
    open_(1); deck(1, 1, 0, 1); step(2, 0, 0, 0); go_(); CHECK(s.song == song, "the same song has another number"); open_(1); deck(0, 0, 0, 1); d[0].beats = NULL; step(2, 0, 0, 0); go_(); CHECK(s.state == SH_SONG, "a song without a grid was taken");
    printf("%s S2 the song\n", g_bad > bad ? "FAIL" : "PASS");
}
static void ends(void)
{
    int bad = g_bad; open_(0); deck(0, 0, 60000, 1); go_(); step(200, 0, 0, 0); CHECK(s.state == SH_PLAY, "no game"); d[0].left_ms = SH_END_MS + 50; step(4, 0, 0, 0); CHECK(s.state == SH_PLAY && arc_shell_wants(&s), "too early"); step(8, 0, 0, 0); CHECK(s.state == SH_PAUSE && !arc_shell_wants(&s), "the song ends and the keys are not the player's");
    step(1, 0, ARC_PLAY, 0); CHECK(s.state == SH_PAUSE, "a key went on with it"); deck(1, 1, 0, 1); step(1, 0, 0, 0); CHECK(s.state == SH_PAUSE, "the old one is still heard"); d[0].playing = 0; step(200, 0, 0, 0); CHECK(s.state == SH_PLAY, "it does not go on");
    d[0].playing = 1; d[0].left_ms = 20000; d[1].level = 0; step(1, 0, 0, 0); CHECK(!arc_shell_wants(&s), "a song nobody hears does not count"); d[0].playing = 0; step(1, 0, 0, 0); CHECK(!arc_shell_wants(&s) && s.waits, "it is over, no other is heard: the keys are the DJ's");
    g_panel = ARC_BACK; step(1, 0, 0, 0); step(1, 0, ARC_PLAY, 0); step(190, 0, 0, 0); arc_shell_away(&s); CHECK(s.state == SH_PAUSE, "covered, and it runs on"); int n = TOY->steps; step(100, 0, 0, 0); CHECK(TOY->steps == n, "it runs in the pause"); step(1, 0, ARC_PLAY, 0); step(190, 0, 0, 0); CHECK(TOY->steps > n && TOY->steps < n + 12, "it began anew");
    /* the flash limit: a game that goes black and white ten times a second */
    float seen[400]; int k = 0, rises = 0; for (int i = 0; i < 400; i++) { float v = i & 1 ? 0.9f : 0.02f; seen[k++] = v * (float)arc_shell_dim(&s, v) / 256; s.ms += 50; }
    uint32_t at[400]; float low = seen[0]; int up = 0; for (int i = 1; i < k; i++) { if (up) { if (seen[i] > low) low = seen[i]; else if (seen[i] <= low - 0.07f) { up = 0; low = seen[i]; } } else if (seen[i] < low) low = seen[i]; else if (seen[i] >= low + 0.07f) { at[rises++] = (uint32_t)i * 50; up = 1; low = seen[i]; } }
    for (int i = 3; i < rises; i++) CHECK(at[i] - at[i - 3] >= 1050, "four flashes within %u ms", at[i] - at[i - 3]);
    CHECK(rises > 20, "it is dark for good: %d", rises);
    printf("%s S3 the end of a song, the pause, flashes (%d in 20 s of 200 asked for)\n", g_bad > bad ? "FAIL" : "PASS", rises);
    bad = g_bad; open_(0); deck(0, 0, 60000, 1); go_(); step(200, 0, 0, 0); n = TOY->steps; d[0].left_ms = SH_END_MS - 50; step(4, 0, 0, 0);
    CHECK(s.state == SH_PAUSE && !arc_shell_wants(&s) && arc_shell_loads(&s), "LOAD or BROWSE for the next song closes the game");
    deck(1, 1, 0, 1); step(100, 0, 0, 0); CHECK(s.state == SH_PAUSE && !arc_shell_wants(&s), "the next song is mixed in, and the game takes the keys");
    d[0].playing = 0; step(20, 0, 0, 0); CHECK(s.state == SH_COUNT, "the old song is out and the game does not come back"); step(190, 0, 0, 0); CHECK(s.state == SH_PLAY && TOY->steps > n && arc_shell_wants(&s) && !arc_shell_loads(&s), "it does not go on"); arc_shell_away(&s); step(300, 0, 0, 0); CHECK(s.state == SH_PAUSE && arc_shell_wants(&s), "covered: it goes on without PLAY"); step(1, 0, ARC_PLAY, 0); step(190, 0, 0, 0);
    d[1].left_ms = 5000; step(4, 0, 0, 0); d[1].playing = 0; step(300, 0, 0, 0); CHECK(s.state == SH_PAUSE && !arc_shell_wants(&s) && arc_shell_loads(&s) && s.game_on, "silence: the decks stay the DJ's, the game stays");
    g_panel = ARC_BACK; step(1, 0, 0, 0); CHECK(!s.leaves && s.state == SH_PAUSE && arc_shell_wants(&s), "BACK: an ordinary pause"); step(1, 0, ARC_PLAY, 0); step(190, 0, 0, 0); CHECK(s.state == SH_PLAY, "PLAY goes on without a song");
    open_(0); deck(0, 0, 60000, 1); s.goes_on = 1; go_(); step(200, 0, 0, 0); d[0].left_ms = 20000; step(500, 0, 0, 0); d[0].playing = 0; step(100, 0, 0, 0); deck(1, 1, 0, 1); step(100, 0, 0, 0); CHECK(s.state == SH_PLAY && arc_shell_wants(&s), "Radio has the next song and the game stops");
    d[1].left_ms = 9000; s.goes_on = 0; step(4, 0, 0, 0); CHECK(s.state == SH_PAUSE && !arc_shell_wants(&s), "Radio has none any more: the decks are the DJ's");
    open_(1); deck(0, 0, 0, 1); step(2, 0, 0, 0); go_(); step(200, 0, 0, 0); CHECK(s.state == SH_PLAY && s.own == 0, "no game with a song"); s.goes_on = 1; d[0].left_ms = 5000; step(100, 0, 0, 0); CHECK(s.state == SH_PLAY, "its own song's last seconds"); deck(0, 1, 0, 1); step(2, 0, 0, 0); CHECK(s.state == SH_RESULT, "the next song comes on its deck: no result (%d)", s.state);
    open_(1); deck(0, 0, 0, 1); step(2, 0, 0, 0); go_(); step(200, 0, 0, 0); d[0].left_ms = 9000; step(4, 0, 0, 0); CHECK(s.state == SH_PAUSE, "its own song ends"); d[0].playing = 0; step(4, 0, 0, 0); CHECK(s.state == SH_RESULT, "its song is over: no result (%d)", s.state);
    printf("%s S3b a song's end never takes a game away\n", g_bad > bad ? "FAIL" : "PASS");
}
/* The TEMPO sliders, in all 2 x 2 x 2 x 2 x 2 x 2 cases: a game's that uses them, whatever plays */
static void sliders_(void)
{
    int bad = g_bad; static struct arc_game uses;
    for (int i = 0; i < 64; i++) {
        int two = i & 1, plays[2] = { i >> 1 & 1, i >> 2 & 1 }, moved[2] = { i >> 3 & 1, i >> 4 & 1 }, takes = i >> 5; open_(0); uses = *s.games[s.pick]; uses.slider = (uint8_t)takes; static const struct arc_game *one[1]; one[0] = &uses; s.games = one; s.ngames = 1; s.pick = 0;
        s.choice = two ? 3 : 1; CHECK(!arc_shell_slider(&s), "case %d: borrowed before it runs", i); go_(); step(190, 0, 0, 0); for (int k = 0; k < 2; k++) if (plays[k]) deck(k, k, 60000, 1);
        struct arc_input in[2] = { { 0 } }; for (int p = 0; p < 2; p++) if (moved[p]) { in[p].tempo = (int16_t)(p ? -700 : 300); in[p].tempo_is = ARC_TEMPO_FREE; }
        arc_shell_step(&s, in, d, 0); const struct toy *t = TOY; CHECK(arc_shell_slider(&s) == takes, "case %d: whose is it", i);
        if (two) for (int p = 0; p < 2; p++) CHECK(t->is[p] == (takes && moved[p] ? ARC_TEMPO_FREE : ARC_TEMPO_STILL) && t->tempo[p] == (!takes || !moved[p] ? 0 : p ? -700 : 300), "case %d, player %d: %d", i, p, t->is[p]);
        else CHECK(t->is[0] == (takes && (moved[0] || moved[1]) ? ARC_TEMPO_FREE : ARC_TEMPO_STILL) && t->tempo[0] == (!takes ? 0 : moved[1] ? -700 : moved[0] ? 300 : 0), "case %d, one player: %d, %d", i, t->is[0], t->tempo[0]);
    }
    printf("%s S5 whose the TEMPO sliders are\n", g_bad > bad ? "FAIL" : "PASS");
}
static void anything(int rounds)
{
    static const char *const T[] = { NULL, "", "Night Ferry", "\xc3\xa9\xc3\xbc\xe6\x97\xa5\xe6\x9c\xac\xf0\x9f\x8e\xb5 a very long title that never ends and never ends and never ends and never ends and goes on for some more \xe6\x97\xa5\xe6\x9c\xac", "\xff\xfe\x80\x80" };
    int bad = g_bad, seen[7] = { 0 }; uint32_t r = 3, pics = 0; arc_canvas_clear(C); memset(&best, 0, sizeof best);
    for (int i = 0; i < rounds && g_bad == bad; i++) {
        if (i % 20000 == 0) { memset(d, 0, sizeof d); arc_shell_open(&s, LIST, 3, r, &best); deck(0, (int)(r % 4), 0, 1); deck(1, (int)(r / 4 % 4), 90000, 0); }
        struct arc_input in[2]; memset(in, 0, sizeof in);
        for (int p = 0; p < 2; p++) { if (!(arc_rand(&r) % 40)) in[p].down = (uint8_t)(1 << arc_rand(&r) % 7); if (!(arc_rand(&r) % 5)) in[p].jog = arc_rand(&r) % 50 ? (int)(arc_rand(&r) % 60) - 30 : (int32_t)arc_rand(&r); for (int b = 0; b < 6; b++) in[p].at_smp[b] = (int32_t)(arc_rand(&r) % 60); }
        if (!(arc_rand(&r) % 60)) in[0].knob = arc_rand(&r) % 9 ? (int8_t)(arc_rand(&r) % 3) - 1 : (int8_t)arc_rand(&r);
        if (!(arc_rand(&r) % 90)) in[0].panel = (uint8_t)(1 + arc_rand(&r) % 3);
        s.leaves = 0;
        struct arc_deck *k = &d[arc_rand(&r) % 2];
        switch (arc_rand(&r) % 500) { case 0: k->playing = !k->playing; break; case 1: k->level = (uint16_t)(arc_rand(&r) % 257); break; case 2: k->left_ms = arc_rand(&r) % 40000; break; case 3: k->pos_smp = arc_rand(&r) % 3 ? 0 : arc_rand(&r); break;
            case 4: k->alarm = k->alarm ? NULL : "E-8302 SONG IS NOT READY"; break; case 5: k->title = T[arc_rand(&r) % 5]; break; case 6: k->loaded = !k->loaded; k->gen++; break; case 7: arc_shell_away(&s); break; case 8: k->left_known = !k->left_known; k->left_ms = 90000; break; case 9: k->rate_q16 = arc_rand(&r) % 131072; break;
            case 10: if (k->beats) k->beats = NULL; else k->beats = made[k - d].beats; break; case 11: if (k->bands) { k->bands = NULL; k->nbands = 0; } else { k->bands = made[k - d].bands; k->nbands = made[k - d].nbands; } break; case 12: s.scores->unsaved = 1; break; case 13: if (s.saved == 1) s.saved = 2 + (int)(arc_rand(&r) % 2); break; default: break; }
        for (int q = 0; q < 2; q++) if (d[q].playing) d[q].pos_smp += 441;
        g_score[0] = (int)(arc_rand(&r) % 300000) - 1000; g_score[1] = (int)(arc_rand(&r) % 300000) - 1000;
        arc_shell_step(&s, in, d, arc_rand(&r) % 50); seen[s.state]++;
        int soon = 0, safe = 0; for (int q = 0; q < 2; q++) if (d[q].playing && d[q].level >= SH_AIR) { if (d[q].left_known && d[q].left_ms <= (q == s.own ? SH_END_OWN_MS : SH_END_MS)) soon = 1; else safe = 1; }
        CHECK(!(soon && !safe && arc_shell_wants(&s)), "round %d: a song ends and the keys are kept", i); CHECK(s.state != SH_PLAY || s.game_on, "round %d: no game in play", i); CHECK(s.pick >= 0 && s.pick < 3 && s.choice >= 0 && s.choice < 6, "round %d: choice %d", i, s.choice); CHECK(s.ask >= 0 && s.ask <= ASK_READY && (s.state != SH_START || arc_shell_asks(&s, s.ask)), "round %d: question %d of a game without it", i, s.ask); int at_, n_ = arc_shell_options(&s, &at_); CHECK(at_ >= 0 && at_ < n_, "round %d: question %d: %d of %d", i, s.ask, at_, n_);
        if (i % 97 == 0) { arc_shell_draw(&s, C, d); pics++; }
    }
    for (int i = 0; i < 7; i++) CHECK(seen[i] > 50, "page %d was hardly ever seen: %d", i, seen[i]);
    printf("%s S4 anything, %d steps, %u pictures\n", g_bad > bad ? "FAIL" : "PASS", rounds, pics);
}
/* The screen gets only what arc_shell_rows names, as on the player: 20 pictures a second. After each it has to be what a fresh picture is, but
 * for the cover, which moves with the beat and is there ten times a second */
static void standing(int pictures)
{
    static uint64_t mem2[(1 << 20) / 8]; static uint16_t screen[ARC_PX_W * ARC_PX_H]; static struct arc_shell t; struct arc_canvas *c2 = (struct arc_canvas *)(void *)mem2;
    static const char *const NAME[] = { "list", "start page", "song", "count", "plays", "pause", "result" };
    int bad = g_bad, all[7] = { 0 }, some[7] = { 0 }, none[7] = { 0 }; uint32_t r = 11; arc_canvas_clear(C); arc_canvas_clear(c2); memset(&best, 0, sizeof best);
    for (int i = 0; i < pictures && g_bad == bad; i++) {
        if (i % 500 == 0) { memset(d, 0, sizeof d); arc_shell_open(&s, LIST, 3, r, &best); if (i % 1000) deck(0, 0, 90000, 1); else { turn_(1); push(); go_(); } }      /* or: a game that must have a song, and none plays */
        for (int k = 0; k < 5; k++) {
            struct arc_input in[2]; memset(in, 0, sizeof in); int rare = arc_rand(&r) % 60 == 0;
            if (rare) switch (arc_rand(&r) % 8) { case 0: case 1: case 2: in[0].panel = ARC_PUSH; break; case 3: case 4: in[0].panel = ARC_BACK; break; case 5: case 6: in[0].knob = arc_rand(&r) % 3 ? 1 : -1; break; default: in[0].down = (uint8_t)(1 << arc_rand(&r) % 7); }
            if (s.state == SH_PLAY && arc_rand(&r) % 150 == 0) { if (arc_rand(&r) % 3) in[0].panel = ARC_BACK; else in[0].down = ARC_CUE; }      /* pause; over */
            struct arc_deck *q = &d[arc_rand(&r) % 2];
            switch (arc_rand(&r) % 1500) { case 0: q->playing = !q->playing; break; case 1: q->alarm = q->alarm ? NULL : "E-8302 SONG IS NOT READY"; break; case 2: q->title = q->title ? NULL : "Night Ferry"; break; case 3: q->left_known = 1; q->left_ms = arc_rand(&r) % 40000; break; case 4: q->left_known = 0; break; case 5: q->level = (uint16_t)(arc_rand(&r) % 2 * 256); break; default: break; }
            for (int w = 0; w < 2; w++) if (d[w].playing) { d[w].pos_smp += 441; if (d[w].left_ms >= 10) d[w].left_ms -= 10; }
            g_score[0] = (int)(arc_rand(&r) % 3000); g_score[1] = 40; s.leaves = 0; arc_shell_step(&s, in, d, 0);
        }
        uint32_t rows = arc_shell_rows(&s, d); int st = s.state; t = s; arc_shell_draw(&t, c2, d);
        if (rows) { arc_shell_draw(&s, C, d); for (int k = 0; k < 8; k++) if (rows >> k & 1) memcpy(screen + k * ARC_STRIP * ARC_PX_W, arc_canvas_px(C) + k * ARC_STRIP * ARC_PX_W, ARC_STRIP * ARC_PX_W * 2); }
        if (rows == 0xffffffffu) all[st]++; else if (rows) some[st]++; else none[st]++;
        uint32_t moves = rows == 0xffffffffu ? 0 : st == SH_LIST ? 0x1e : st == SH_START ? 0x3e : st == SH_PAUSE ? 0xff : 0;
        if (rows != 0xffffffffu && rows) moves &= ~rows;      /* what was just made anew is new */
        for (int k = 0; k < 8; k++) CHECK(moves >> k & 1 || !memcmp(screen + k * ARC_STRIP * ARC_PX_W, arc_canvas_px(c2) + k * ARC_STRIP * ARC_PX_W, ARC_STRIP * ARC_PX_W * 2), "picture %d, %s: strip %d on the screen is old (rows %02x)", i, NAME[st], k, rows & 0xff);
        CHECK((st != SH_PLAY && st != SH_COUNT) || rows == 0xffffffffu, "a game was not drawn");
    }
    for (int i = 0; i < 7; i++) CHECK(all[i] + some[i] + none[i] > 20, "page %s was hardly ever seen", NAME[i]);
    printf("%s S6 only what is new, %d pictures: whole / some strips / none:", g_bad > bad ? "FAIL" : "PASS", pictures);
    for (int i = 0; i < 7; i++) printf(" %s %d/%d/%d%s", NAME[i], all[i], some[i], none[i], i < 6 ? "," : "\n");
}
int main(int argc, char **argv)
{
    if (arc_canvas_bytes() > sizeof mem) return 2;
    pages(); songs(); ends(); sliders_(); standing(argc > 1 && atoi(argv[1]) < 100000 ? 6000 : 20000); anything(argc > 1 ? atoi(argv[1]) : 400000);
    printf("%ld checks\n", g_checks);
    return g_bad != 0;
}
