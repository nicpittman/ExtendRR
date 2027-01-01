/* host_testsongs_test.c -- ExtendRR: a test on the player looks after its songs (src/mods/tests/songs.c), with the player as numbers and
 * a clock that is turned by hand: two songs that would end, none at all, one that is stopped, sticks that are gone, others that work the
 * decks, and an end at any moment. What must always hold: nothing starts without a PUSH, a deck that plays is not loaded, and afterwards
 * Master Tempo and the tempo are as they were.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/core/xrr.h"
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
static void *t_at(uint32_t a);
#undef CALL
#define CALL(t, a) ((t)t_at(a))
#include "../src/mods/tests/songs.c"
#include "../src/ui/ui.h"

static int checks, fails;
static char t_log[1 << 16]; static size_t t_len;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL %s\n%s", what, getenv("TS_LOG") ? t_log : ""); } } while (0)
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); if (t_len < sizeof t_log - 400) { t_len += (size_t)vsnprintf(t_log + t_len, 300, f, a); t_len = strlen(t_log); t_log[t_len++] = '\n'; t_log[t_len] = 0; } va_end(a); }
static int logged(const char *s) { return strstr(t_log, s) != NULL; }

/* ---- the player ---- */
static long t_now = 1000;
long xrr_now_ms(void) { return t_now; }
static struct deck { int state, kind; uint32_t id; long total, pos; int play, mt, rate, loop, slip, q; long ready; } T[2];
static int n_jump, n_play, n_pause, n_load, n_master, n_glide, n_free, n_wrong, t_blind, t_refuse, t_noload, t_auto, t_mix, t_game, t_beat, t_grv, t_xd, t_stock = 1, t_push, t_unlucky;      /* t_unlucky: this deck cannot be read just now */
static int t_stick[2] = { RRP_STICK_LIBRARY, RRP_STICK_NONE };
static long len_of(uint32_t id);
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { *seen = 0; memset(o, 0, sizeof *o); if (t_blind) return RRP_TR_CODE; if (t_unlucky == d + 1) return *seen = 2, RRP_TR_MOVING; int on = T[d].state == 18; o->total_ms = on ? (int32_t)T[d].total : 0; o->elapsed_ms = on ? (int32_t)T[d].pos : 0; o->playing = T[d].play; return 0; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { if (t_blind) return RRP_TR_CODE; *st = (uint32_t)T[d].state; *kind = T[d].kind; *id = T[d].id; return 0; }
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); if (t_blind) return RRP_TR_CODE; o->master_tempo = (uint8_t)T[d].mt; o->rate_x100 = (int16_t)T[d].rate; o->looping = (uint8_t)T[d].loop; return 0; }
int rrp_deck_tempo(int d, struct rrp_tempo *o) { memset(o, 0, sizeof *o); o->own = (uint32_t)T[d].q; return 0; }
int rrp_peek(uint32_t a, void *o, size_t n) { uint32_t one = 1; (void)a; memset(o, 0, n); memcpy(o, &one, n < 4 ? n : 4); return 0; }
int rrp_media_state(int kind) { return t_stick[kind - 2]; }
int rrp_load_id(int d, int kind, uint32_t id, const char *title)
{
    (void)title; n_load++;
    if (T[d].play) n_wrong++;
    if (T[d].state == 7) return -4;
    if (t_noload || t_refuse == (int)id) return 0;
    T[d].state = 7; T[d].kind = kind; T[d].id = id; T[d].ready = t_now + 1200; T[d].pos = 0; T[d].total = len_of(id); T[d].loop = 0;
    return 1;
}
int rrp_load_result(int d, uint32_t *id) { (void)d; (void)id; return 0; }
int xrr_radio_press(int d, int on) { if (T[d].play == on) return 0; /* the real one asks the player first, too (autoplay/radio) */ if (on) { n_play++; if (!t_push) n_wrong++; if (T[d].state != 18) n_wrong++; } else n_pause++; T[d].play = on; return 0; }
int xrr_glide_use(void) { return 1; }
int xrr_glide_reach(int d) { (void)d; return 1000; }
int xrr_glide_to(int d, int ppm) { n_glide++; T[d].rate = ppm / 100; return 0; }
void xrr_glide_free(int d) { n_free++; T[d].rate = 0; }
int xrr_autoplay_get(void) { return t_auto; }
int xrr_automix_on(void) { return t_mix; }
int xrr_practice_on(void) { return t_beat; }
int xrr_arcade_on(void) { return t_game; }
int xrr_groove_on(void) { return t_grv; }
int xrr_xd_in_use(void) { return t_xd; }
void *hotcue_player(int d) { return &T[d]; }
int hotcue_words(const uint32_t (*c)[2], int n, const char *tag) { (void)c; (void)n; if (!t_stock) xrr_log("%s_REFUSED", tag); return t_stock; }
void *xrr_dj(void) { return T; }
static long p_pos(void *pe, int d) { (void)pe; return (long)((double)T[d].pos * 44.1); }
static long p_slip(void *pe, int d) { (void)pe; return T[d].slip; }
static long p_len(void *pl) { return (long)((double)((struct deck *)pl)->total * 44.1); }
static long p_bpm(void *pl) { return ((struct deck *)pl)->q; }
static double t_beats;                           /* how far the last jump went */
static void p_set(void *pl, long at, int f) { struct deck *k = pl; double to = (double)at / 44.1; (void)f; n_jump++; if (at < 0 || to > (double)k->pos) n_wrong++; t_beats = ((double)k->pos - to) * k->q / 6000000.0; k->pos = (long)to; }
static int p_master(void *dj, int d, int on) { (void)dj; n_master++; T[d].mt = on; return 0; }
int rrp_ask(const char *who, void *(*fn)(void *), void *a, int wait_ms) { (void)who; (void)wait_ms; fn(a); return RRP_DONE; }
static void *t_at(uint32_t a)
{
    return a == A_PE_GETPOS ? (void *)p_pos : a == A_PE_ISSLIPON ? (void *)p_slip : a == A_PL_SETPOS ? (void *)p_set : a == A_PL_TOTLEN ? (void *)p_len :
           a == A_PL_QBPM ? (void *)p_bpm : a == A_DJ_SETMASTER ? (void *)p_master : (abort(), NULL);
}
/* ---- the stick ---- */
static struct trk L_[6] = { { .id = 11, .bpm_x100 = 12000, .secs = 100 }, { .id = 12, .bpm_x100 = 12600, .secs = 330 }, { .id = 13, .bpm_x100 = 17400, .secs = 400 }, { .id = 14, .bpm_x100 = 12800, .secs = 360 }, { .id = 15, .bpm_x100 = 12500, .secs = 300 }, { .id = 16, .bpm_x100 = 12500, .secs = 20 } };
static char POOL[] = "\0/a.mp3\0/a.flac";
static struct lib LIB = { .kind = 2, .n = 6, .t = L_, .pool = POOL };
pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; static int t_lib = 1;
const struct lib *brw_lib_of(int kind) { return kind == 2 && t_lib ? &LIB : NULL; }
static int t_short;                              /* the songs are shorter than the list says */
static long len_of(uint32_t id) { if (t_short) return 15000; for (int i = 0; i < 6; i++) if (L_[i].id == id) return L_[i].secs * 1000L; return 60000; }

/* ---- a test that runs ---- */
static int t_wants = SO_TWO | SO_MASTER; static int32_t t_need;      /* t_need: it asks for its next step all the time; 0 = it is in the middle of one */
static void run(long ms)
{
    for (; ms > 0; ms -= 50) {
        t_now += 50;
        for (int d = 0; d < 2; d++) {
            struct deck *k = &T[d];
            if (k->state == 7 && t_now >= k->ready) { k->state = 18; for (int i = 0; i < 6; i++) if (L_[i].id == k->id) k->q = (int)L_[i].bpm_x100; }
            if (k->play && k->state == 18) { k->pos += 50 * (10000 + k->rate) / 10000; if (k->loop && k->pos > k->loop) k->pos = k->loop - 2000; if (k->pos >= k->total) { k->pos = k->total; k->play = 0; } }
        }
        if (t_now % 250 == 0) { if (t_need) so_need(t_need); so_hold(SO_ALL, t_wants); }
    }
}
static int push(void) { if (!(wants() & SO_MASTER)) run(250); t_push = 1; return so_push(); }        /* the box was up before */
static void song(int d, uint32_t id, long left_s, int play) { memset(&T[d], 0, sizeof T[d]); T[d].state = id ? 18 : 1; T[d].kind = id ? 2 : 0; T[d].id = id; T[d].total = id ? len_of(id) : 0; T[d].pos = id ? T[d].total - left_s * 1000 : 0; T[d].play = play; T[d].mt = 1; T[d].q = 12600; }
static void fresh(void)
{
    so_hold(SO_ALL, 0); so_hold(SO_ROOM, 0); t_now += 10000; t_now -= t_now % 250;
    n_jump = n_play = n_pause = n_load = n_master = n_glide = n_free = n_wrong = t_blind = t_refuse = t_noload = t_auto = t_mix = t_game = t_beat = t_grv = t_xd = t_push = t_short = t_unlucky = 0;
    t_lib = 1; t_stick[0] = RRP_STICK_LIBRARY; t_stick[1] = RRP_STICK_NONE; t_wants = SO_TWO | SO_MASTER; t_need = 20000; t_len = 0; t_log[0] = 0;
    song(0, 12, 200, 1); song(1, 14, 200, 1);
}
static int both(void) { return T[0].play && T[1].play && so_need(20000) == 1; }
static struct so_say S;
/* every test box is as wide (look.h, 660 less its edges): the heading may be a size smaller, never cut; PUSH's word stands beside "BACK: stop" */
static int fits(const struct so_say *s) { int ok = ui_text_w(&UI_M, s->head) <= 624 && ui_text_w(&UI_R, s->line) <= 624 && ui_text_w(&UI_S, s->push) <= 200; if (!ok) printf("     too wide: %d '%s' / %d '%s' / %d\n", ui_text_w(&UI_M, s->head), s->head, ui_text_w(&UI_R, s->line), s->line, ui_text_w(&UI_S, s->push)); return ok; }
static int says(const char *head, const char *line, const char *button) { memset(&S, 0, sizeof S); int up = so_say(&S, t_wants) && fits(&S), ok = up && strstr(S.head, head) && strstr(S.line, line) && !strcmp(S.push, button); if (!ok) printf("     it says %d '%s' / '%s' / '%s'\n", up, S.head, S.line, S.push); return ok; }

static void lasting(void)
{
    fresh(); run(5000); CHECK(so_need(20000) == 1 && !so_say(&S, t_wants) && !n_jump && !n_load && !n_play && !n_master, "L1 two songs of the DJ's with time left: nothing is touched, nothing is said");
    fresh(); T[0].pos = T[0].total - 9000; T[1].pos = T[1].total - 15000; CHECK(so_need(20000) == 0, "L2 both would end during the next step: not yet");
    run(500); CHECK(both() && n_jump == 2 && !n_pause && !n_load && !n_wrong && fabs(t_beats / 32 - round(t_beats / 32)) < .01, "L3 each goes back by whole phrases, without a stop");
    CHECK(!g_yes, "L4 and that is no permission to load anything");
    fresh(); T[0].q = 0; T[0].pos = T[0].total - 3000; run(500); CHECK(both() && n_jump == 1, "L5 a song without BPM too");
    fresh(); int ended = 0, asked = 0; for (int i = 0; i < 60; i++) { t_need = 20000; for (int k = 0; k < 20 && so_need(20000) != 1; k++) run(250); asked += so_need(20000) == 1; t_need = 0; run(17000); ended += !T[0].play || !T[1].play; }
    CHECK(!ended && asked == 60 && n_jump && !n_load && !n_wrong, "L6 17 minutes in steps of 17 s: no song ends, none is loaded");
    fresh(); T[0].rate = 1600; T[1].rate = -1600; T[0].pos = T[0].total - 21000; T[1].pos = T[1].total - 18000; run(500); CHECK(both() && n_jump == 1 && T[1].pos > T[1].total - 19000, "L7 a faster song ends sooner, a slower one later");
    fresh(); T[0].loop = (int)T[0].total - 5000; T[0].pos = T[0].loop - 1000; run(30000); CHECK(both() && !n_jump, "L8 a loop does not end");
    fresh(); T[0].slip = 1; T[0].pos = T[0].total - 9000; run(2000); CHECK(!n_jump && says("PUSH loads a longer song on deck 1", "Its song ends too soon. It is stopped for that.", "next song"), "L9 SLIP is on: no jump, it says so");
    fresh(); t_mix = 1; T[0].pos = T[0].total - 9000; run(2000); CHECK(!n_jump && !push() && says("Switch Automix or Radio off", "It works the decks", ""), "L10 Automix has the decks: hands off");
    fresh(); t_grv = 1; T[0].pos = T[0].total - 9000; run(1000); CHECK(both() && n_jump == 1, "L11 the groovebox does not mind a jump");
    fresh(); t_blind = 1; CHECK(so_need(20000) == -1 && !so_say(&S, t_wants), "L12 a player that does not say what its decks do: known as such");
    fresh(); song(0, 16, 15, 1); run(1000); CHECK(!n_jump && says("PUSH loads a longer song on deck 1", "ends too soon", "next song"), "L13 a song shorter than the step");
    push(); run(8000); CHECK(both() && T[0].id != 16 && n_pause == 1 && n_load == 1 && !n_wrong && T[1].id == 14, "L14 PUSH: it gets another one, the other deck plays on");
    fresh(); t_need = 0; T[0].pos = T[0].total - 9000; run(8000); CHECK(!n_jump && T[0].play, "L15 in the middle of a step it never jumps");
}
static void starting(void)
{
    char line[80];
    fresh(); song(0, 0, 0, 0); song(1, 0, 0, 0); T[0].mt = T[1].mt = 0; run(60000);
    CHECK(!n_load && !n_play && says("PUSH starts two songs", "No song plays. MASTER TEMPO comes on.", "start two songs"), "S1 nothing plays: it only says so, for a minute");
    CHECK(push() && (run(300), says("Hands off. A song loads on deck ", "The test does it.", "")), "S2 PUSH: it is at it"); run(9000);
    CHECK(both() && n_load == 2 && n_play == 2 && !n_wrong && T[0].id != T[1].id && T[0].mt && T[1].mt, "S3 two songs play, with Master Tempo");
    CHECK(T[0].id == 15 && T[1].id == 12, "S4 long ones, near each other in tempo"); snprintf(line, sizeof line, "%u %u", T[0].id, T[1].id);
    t_wants = 0; run(500); CHECK(T[0].play && T[1].play && !T[0].mt && !T[1].mt && n_master == 4, "S5 the end: they play on, MASTER TEMPO is off again");
    run(60000); CHECK(n_load == 2 && n_play == 2 && n_jump == 0, "S6 and nobody looks after them any more");
    fresh(); T[0].play = T[1].play = 0; CHECK((run(500), says("PUSH starts both songs", "Both decks are stopped.", "start both")) && push(), "S7 loaded, but they stand"); run(1000); CHECK(both() && !n_load && n_play == 2 && T[0].id == 12, "S8 PUSH only starts them");
    fresh(); song(1, 0, 0, 0); run(500); CHECK(says("PUSH starts a song on deck 2", "Deck 2 is empty.", "start a song") && push(), "S9 one is empty"); run(5000); CHECK(both() && n_load == 1 && T[0].id == 12 && T[1].id != 12 && T[1].id, "S10 it gets one, the other is left alone");
    fresh(); T[0].mt = 0; run(500); CHECK(says("PUSH switches MASTER TEMPO on", "It is off on deck 1.", "switch it on") && !n_master && push(), "S11 Master Tempo off: it asks"); run(500); CHECK(T[0].mt && n_master == 1, "S12 PUSH: on"); t_wants = 0; run(500); CHECK(!T[0].mt, "S13 and off again afterwards");
    fresh(); T[0].mt = 0; t_wants = SO_TWO; run(500); CHECK(!so_say(&S, t_wants) && !push(), "S14 a test that does not need it says nothing");
    fresh(); t_wants |= SO_TEMPO; run(500); CHECK(says("PUSH sets the tempo to +6 %", "This test needs it on both decks.", "set the tempo") && push(), "S15 the deck test wants +6 %"); run(500); CHECK(T[0].rate == 600 && T[1].rate == 600 && !so_say(&S, t_wants), "S16 PUSH: set"); t_wants = 0; run(500); CHECK(!T[0].rate && !T[1].rate && n_free == 2, "S17 and the slider counts again afterwards");
    fresh(); t_lib = 0; t_stick[0] = RRP_STICK_NONE; song(0, 0, 0, 0); song(1, 0, 0, 0); run(500); CHECK(says("Insert a stick with songs", "Deck 1 is empty. No stick inserted.", "") && !push(), "S18 no stick: said, and nothing is promised");
    t_stick[0] = RRP_STICK_BARE; CHECK(says("Load a song on deck 1", "No rekordbox songs on the stick.", ""), "S19 a stick without a library");
    fresh(); t_lib = 0; song(1, 0, 0, 0); run(500); CHECK(push(), "S20 no list, but a song on deck 1"); run(5000); CHECK(both() && T[1].id == 12, "S21 deck 2 gets the same one");
    fresh(); song(0, 0, 0, 0); song(1, 0, 0, 0); t_refuse = 15; push(); run(15000); CHECK(both() && T[0].id != 15 && T[1].id != 15, "S22 a song the player does not take: another one");
    fresh(); song(0, 0, 0, 0); t_noload = 1; push(); run(15000); CHECK(!T[0].play && n_load == TRIES && says("Load a song on deck 1", "Deck 1 is empty. The test tried, and could not.", ""), "S23 none is taken: it gives up and says what to do");
    song(0, 13, 300, 1); run(1000); CHECK(both() && !so_say(&S, t_wants), "S24 the DJ does it: the test goes on");
    fresh(); song(0, 0, 0, 0); t_short = 1; push(); run(60000); CHECK(!n_play && n_load == TRIES && says("Load a longer song on deck 1", "too short", ""), "S24b every song is shorter than the list says: it does not go on for ever");
    static struct { int *on; const char *name; } R[] = { { &t_mix, "Switch Automix or Radio off" }, { &t_game, "Leave the game" }, { &t_beat, "Switch Beatmatching off" }, { &t_grv, "Switch the Groovebox off" } };
    for (int i = 0; i < 4; i++) { fresh(); song(0, 0, 0, 0); *R[i].on = 1; run(500); int p = push(); run(9000); CHECK(!p && !n_load && !n_play && says(R[i].name, "It works the decks. The test waits for you.", ""), R[i].name); }
    fresh(); song(0, 0, 0, 0); t_xd = 1; run(500); { int p = push(); run(9000); CHECK(!p && !n_load && !n_play && says("Load a song on deck 1", "Deck 1 is empty. Deck 3 plays, so the test loads nothing.", ""), "S24c Deck 3 plays on in this test (the performance profile): it is not sent away, the DJ loads the song"); }
    fresh(); t_xd = 1; run(2000); CHECK(!so_say(&S, t_wants) && T[0].play && T[1].play, "S24d with two songs playing Deck 3 is no matter: nothing is asked");
    fresh(); T[0].play = 0; t_xd = 1; run(500); { int p = push(); run(3000); CHECK(!p && !n_play && says("Press PLAY on deck 1", "Deck 1 is stopped. Deck 3 plays", ""), "S24e and nothing is pressed for the DJ beside it"); }
    fresh(); song(0, 0, 0, 0); t_xd = 1; t_wants |= SO_EXTRA; run(500); CHECK(push(), "S25 decks 3 and 4 are this test's own: no matter"); run(5000); CHECK(both(), "S26");
}
static int asked(int what) { int rc = so_place(what); for (int i = 0; i < 10 && !rc; i++) { run(250); rc = so_place(what); } return rc; }
/* a test that needs both decks stopped, and two songs later (the graphics chip, the injector audit) */
static void silence(void)
{
    const int FIRST = SO_STILL | SO_LATER;
    fresh(); t_wants = FIRST; t_need = 0; run(60000); CHECK(T[0].play && T[1].play && !n_pause && says("PUSH stops both decks", "Two songs start later, automatically.", "stop both decks"), "Q1 two songs play: nothing is stopped without a PUSH, and it says what PUSH does");
    CHECK(push(), "Q2 PUSH"); run(1000); CHECK(!T[0].play && !T[1].play && n_pause == 2 && !so_say(&S, t_wants) && !so_still(), "Q3 both stand, and nothing is asked for any more");
    run(120000); CHECK(!T[0].play && !T[1].play && !n_play && !n_load, "Q4 as long as it needs them stopped nothing starts"); long a = T[0].pos;
    t_wants = SO_TWO | SO_MASTER; CHECK(says("Hands off. The next song follows on deck 1.", "The test does it.", ""), "Q5 now two songs: the PUSH said that they start by themselves"); t_need = 20000; run(1500); CHECK(both() && n_play == 2 && !n_load && !n_wrong && T[0].pos >= a, "Q6 and they do, from where they were");
    T[0].play = 0; run(30000); CHECK(!T[0].play && n_play == 2 && says("PUSH starts deck 1", "Deck 1 is stopped.", "start deck 1"), "Q7 that counts once: stopped by hand it stays stopped");
    fresh(); t_wants = FIRST | SO_ANEW; t_need = 0; run(500); push(); run(1000); t_wants = SO_TWO; t_need = 20000; run(9000); CHECK(both() && n_load == 2 && T[0].id == 12 && T[1].id == 14 && !n_wrong, "Q8 a test that has to see a load: the same songs, loaded anew");
    fresh(); T[0].play = 0; song(1, 0, 0, 0); t_wants = FIRST; t_need = 0; run(500); CHECK(!so_say(&S, t_wants), "Q9 nothing plays: nothing to stop"); push(); run(2000); CHECK(!n_play && !n_load, "Q10 PUSH starts the test, and no song yet"); t_wants = SO_TWO; t_need = 20000; run(9000); CHECK(both() && n_load == 1 && n_play == 2, "Q11 later one is started, and the empty deck gets one");
    fresh(); t_wants = FIRST; t_need = 0; run(500); push(); run(1000); t_wants = 0; run(60000); CHECK(!T[0].play && !T[1].play && !n_play && !n_load, "Q12 BACK before that: nothing starts any more"); t_wants = SO_TWO; t_need = 20000; run(9000); CHECK(!n_play, "Q13 also not for the next test");
    fresh(); t_wants = FIRST; t_need = 0; t_mix = 1; run(500); { int p = push(); run(3000); CHECK(!p && !n_pause && says("Switch Automix or Radio off", "It works the decks", ""), "Q14 Automix has the decks: it is not worked against"); }
    fresh(); t_wants = FIRST; t_need = 0; t_xd = 1; run(500); CHECK(push(), "Q15 Deck 3 is no reason against stopping"); run(1000); CHECK(n_pause == 2, "Q16");
    fresh(); t_wants = FIRST; t_need = 0; t_stock = 0; memset(code_known, 0, sizeof code_known); run(500); CHECK(!push() || (run(1000), 1), "Q17 a player where nothing can be pressed"); CHECK(says("Stop both decks", "The test waits for you.", "") && !n_pause, "Q18 the DJ is asked for it, and PUSH promises nothing"); t_stock = 1; memset(code_known, 0, sizeof code_known);
}
/* one deck cannot be read for a moment (test16: one look in 600) */
static void unlucky(void)
{
    fresh(); run(1000); t_unlucky = 1; run(250); CHECK(!so_say(&S, t_wants), "U1 nobody is told to press PLAY for it"); run(500); t_unlucky = 0; run(500); CHECK(both() && !n_play && !n_load && !n_pause && !n_jump, "U2 and nothing is done to a deck that plays");
    CHECK(asked(SO_NOTE) == 1, "U3"); t_unlucky = 2; run(200); int rc = so_place(SO_BACK); for (int i = 0; i < 2 && !rc; i++) { run(250); rc = so_place(SO_BACK); } t_unlucky = 0; CHECK(rc != -1, "U4 the way back is not given up for it");
    fresh(); T[0].play = 0; run(500); push(); t_unlucky = 1; run(2000); t_unlucky = 0; run(3000); CHECK(both() && !n_load && T[0].id == 12, "U5 while it starts a song: that song starts, and no other is loaded for it");
    fresh(); t_wants = SO_STILL; t_need = 0; run(500); push(); t_unlucky = 1; CHECK(so_still() >= 1, "U6 a test that needs silence never takes it for a deck that stands"); run(1000); t_unlucky = 0; run(1000); CHECK(!so_still() && n_pause == 2, "U7 and it is stopped as soon as it can be read");
}
static void lost(void)
{
    fresh(); run(1000); T[0].play = 0; long at = T[0].pos; run(60000); CHECK(!n_play && !n_load && T[0].pos == at && says("PUSH starts deck 1", "Deck 1 is stopped.", "start deck 1"), "E1 stopped by hand: it stays stopped");
    push(); run(1000); CHECK(both() && !n_load && T[0].pos >= at, "E2 PUSH starts it again from there");
    T[0].play = 0; run(30000); CHECK(!T[0].play && n_play == 1, "E3 stopped again: again only with PUSH");
    fresh(); T[0].pos = T[0].total; T[0].play = 0; run(30000); CHECK(!n_play && !n_load && says("PUSH starts a song on deck 1", "The song on deck 1 has ended.", "start a song"), "E4 a song is over, nobody has pushed: it asks");
    push(); run(6000); CHECK(both() && n_load == 1 && T[0].id == 12, "E5 PUSH: it starts again");
    T[1].pos = T[1].total; T[1].play = 0; t_need = 0; run(20000); CHECK(n_load == 1, "E6 in the middle of a step nothing is loaded"); t_need = 20000; run(9000); CHECK(both() && n_load == 2 && T[1].id == 14, "E7 the next one that ends: by itself, between two steps");
    fresh(); push(); song(1, 0, 0, 0); push(); run(6000); n_load = 0; t_auto = 1; T[0].pos = T[0].total; T[0].play = 0; run(6000); CHECK(!n_load, "E8 AUTO PLAY MODE is on: the player goes first"); song(0, 13, 300, 1); run(9000); CHECK(both() && !n_load && T[0].id == 13, "E9 it brought one: that is used");
    fresh(); song(0, 0, 0, 0); push(); run(800); T[0].state = 18; T[0].id = 13; T[0].total = 400000; T[0].q = 17400; T[0].play = 1; run(6000); CHECK(both() && T[0].id == 13 && n_load == 1, "E10 the DJ loads another one meanwhile: that one stays");
    fresh(); song(0, 0, 0, 0); song(1, 0, 0, 0); push(); run(700); t_lib = 0; t_noload = 1; t_stick[0] = RRP_STICK_NONE; song(0, 0, 0, 0); run(20000); CHECK(!T[0].play && !T[1].play && !n_wrong && says("Insert a stick with songs", "The test tried, and could not.", ""), "E11 the stick is pulled while it loads: it says so, and nothing hangs");
}
static void nested(void)
{
    fresh(); T[0].mt = 0; so_hold(SO_ROOM, SO_TWO); push(); run(1000); so_hold(SO_ROOM, 0); CHECK(T[0].mt, "N1 a test inside another one ends: the songs are still held"); t_wants = 0; run(500); CHECK(!T[0].mt, "N2 the outer one ends: given back");
    fresh(); t_wants = 0; run(500); song(0, 0, 0, 0); so_page(); t_push = 1; run(500); t_wants = SO_TWO; run(6000); CHECK(both() && n_load == 1, "N3 PUSH on the page counts for the test that begins then");
    fresh(); t_wants = 0; run(500); song(0, 0, 0, 0); so_page(); run(5000); t_wants = SO_TWO; run(6000); CHECK(!n_load, "N4 but not much later");
    t_stock = 0; memset((void *)&g_need, 0, sizeof g_need);
    for (int i = 0; i < 80; i++) {               /* BACK at any moment of a start */
        t_stock = 1; fresh(); song(0, 0, 0, 0); T[1].play = 0; T[0].mt = T[1].mt = 0; t_wants |= SO_TEMPO; run(500); push(); run(i * 100); t_wants = 0; run(250);
        int plays = n_play, loads = n_load; run(20000);
        CHECK(n_play == plays && n_load == loads && !T[0].mt && !T[1].mt && !T[0].rate && !T[1].rate && !n_wrong, "N5 BACK while it starts them: nothing starts any more, nothing stays changed");
    }
}
static void same_place(void)                     /* two steps are compared at the same place of the same songs */
{
    fresh(); song(0, 12, 200, 1); song(1, 13, 200, 1); T[0].mt = T[1].mt = 1; t_wants = SO_TWO; run(500);
    CHECK(asked(SO_NOTE) == 1 && !n_jump, "P1 where both are is noted, nothing jumps"); long a = T[0].pos, b = T[1].pos;
    run(20000); CHECK(asked(SO_BACK) == 1 && n_jump == 2 && T[0].pos <= a + 300 && T[1].pos <= b + 300 && (T[0].pos - a) - (T[1].pos - b) < 20 && (T[1].pos - b) - (T[0].pos - a) < 20, "P2 20 s later both are back there, at the same moment");
    run(20000); CHECK(asked(SO_BACK) == 1 && n_jump == 4 && T[0].pos <= a + 300, "P3 and again");
    T[1].slip = 1; run(250); CHECK(asked(SO_BACK) == -1 && n_jump == 4, "P4 SLIP is on: nothing jumps, and it says so"); T[1].slip = 0;
    T[0].play = 0; run(250); CHECK(asked(SO_BACK) == -1 && n_jump == 4, "P5 one stands: the same"); T[0].play = 1;
    song(1, 14, 200, 1); run(250); CHECK(asked(SO_BACK) == -1 && n_jump == 4, "P6 another song: the same"); CHECK(asked(SO_NOTE) == 1, "P7 until its place is noted");
    t_mix = 1; run(250); CHECK(asked(SO_BACK) == -1 && n_jump == 4, "P8 Auto Mix has the decks: the same"); t_mix = 0; t_wants = 0; run(500); t_wants = SO_TWO | SO_MASTER;
}
static void any(int rounds)                      /* the DJ does anything at any time */
{
    for (int r = 0; r < rounds; r++) {
        fresh(); int mt[2] = { rand() & 1, rand() & 1 };
        for (int d = 0; d < 2; d++) { song(d, rand() % 3 ? 11 + (uint32_t)(rand() % 6) : 0, 10 + rand() % 60, 0); T[d].play = T[d].id && rand() % 3; T[d].mt = mt[d]; if (T[d].pos < 0) T[d].pos = 0; }
        for (int i = 0; i < 40; i++) {
            int d = rand() & 1;
            t_need = rand() % 3 ? 5000 + rand() % 40000 : 0;
            switch (rand() % 12) {
            case 0: push(); break;
            case 1: if (T[d].state == 18) T[d].play = 0; break;
            case 2: if (T[d].state == 18) T[d].play = 1; break;
            case 3: T[d].pos = T[d].total > 3000 ? T[d].total - 3000 : 0; break;
            case 4: t_lib = rand() & 1; t_stick[0] = t_lib ? RRP_STICK_LIBRARY : RRP_STICK_NONE; break;
            case 5: t_mix = rand() % 4 == 0; break;
            case 6: T[d].slip = rand() & 1; break;
            case 7: t_noload = rand() % 3 == 0; break;
            default: break;
            }
            struct so_say s; so_say(&s, t_wants);
            CHECK(fits(&s) && strlen(s.head) < sizeof s.head - 1 && strlen(s.line) < sizeof s.line - 1 && strlen(s.push) < sizeof s.push - 1, "A0 no words are cut off");
            run(250 * (1 + rand() % 20));
        }
        t_wants = 0; run(500);
        CHECK(!n_wrong && T[0].mt == mt[0] && T[1].mt == mt[1], "A1 no deck was loaded while it played, none started without a PUSH, Master Tempo is the DJ's");
        if (fails > 5) break;
    }
}
int main(int argc, char **argv)
{
    srand(argc > 2 ? (unsigned)atoi(argv[2]) : 5);
    lasting(); starting(); silence(); unlucky(); lost(); nested(); same_place(); any(argc > 1 ? atoi(argv[1]) : 300);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
