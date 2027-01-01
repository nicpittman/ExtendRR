/* host_automixmod_test.c -- ExtendRR: host test of AUTOMIX as a module (automix.c, automix_keys.c, automix_win.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player is tests/automix_sim.h again, but this time the module looks at it through the functions of src/platform and the
 * other mods, gets real key events, and everything it writes in its window is measured with the menu's own fonts. At the end
 * the same with threads: keys, menu and settings at any moment (run by the race checker too).
 */
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int checks, fails;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
#include "../src/mods/practice/bm_grid.c"
#define see sim_see
#include "automix_sim.h"
#undef see
#undef W
#include "../src/mods/automix/automix_win.c"
#undef W
#undef H
#undef X
#include "../src/mods/automix/automix_keys.c"
#include "../src/mods/automix/automix.c"

/* ---- the core ---- */
static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER; static long t_now = 5000; static char t_log[4000][320]; static int t_logs;
static struct { const char *key; char val[12]; } CFG[] = { { "automix", "off" }, { "automix_style", "smooth" }, { "automix_next", "list" }, { "automix_key", "on" }, { "radio", "off" }, { "auto_change", "mix" } };
long xrr_now_ms(void) { return __atomic_load_n(&t_now, __ATOMIC_ACQUIRE); }
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); pthread_mutex_lock(&t_mx); if (t_logs < 4000) vsnprintf(t_log[t_logs++], sizeof *t_log, f, a); pthread_mutex_unlock(&t_mx); va_end(a); }
int xrr_cfg(const char *k, char *o, size_t n) { int r = 0; pthread_mutex_lock(&t_mx); for (unsigned i = 0; i < sizeof CFG / sizeof *CFG; i++) if (!strcmp(CFG[i].key, k)) { snprintf(o, n, "%s", CFG[i].val); r = 1; } pthread_mutex_unlock(&t_mx); return r; }
int xrr_cfg_on(const char *k, int def) { char v[12]; return xrr_cfg(k, v, sizeof v) ? !strcmp(v, "on") : def; }
int xrr_cfg_set(const char *k, const char *v) { int r = -1; pthread_mutex_lock(&t_mx); for (unsigned i = 0; i < sizeof CFG / sizeof *CFG; i++) if (!strcmp(CFG[i].key, k)) { snprintf(CFG[i].val, sizeof CFG[i].val, "%s", v); r = 0; } pthread_mutex_unlock(&t_mx); return r; }
static int t_mods = 1; int xrr_mods_on(void) { return __atomic_load_n(&t_mods, __ATOMIC_RELAXED); }
static uint32_t t_bad;                           /* this word of the player is another one */
int rrp_peek(uint32_t at, void *o, size_t n)
{
    static const uint32_t W[][2] = RADIO_WORDS, L[][2] = LAUNCH_WORDS; uint32_t w = 0;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (W[i][0] == at) w = W[i][1];
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++) if (L[i][0] == at) w = L[i][1];
    w += at == t_bad; memcpy(o, &w, n); return 0;
}
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
static xrr_onkey_fn t_claim, t_sub;
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn f) { t_claim = f; return 0; }
/* LISTEN has CUE/LOOP CALL > in our list (../src/ask/listen.h): 0 = the list is not there, 1 = the key is held, 2 = a short press */
static int t_listen;
int xrr_listen_waits(int *w, unsigned id, unsigned ch, unsigned op, int sh) { (void)ch; (void)sh; if (id != RRP_KEY_CALLNEXT) return 0; if (op == RRP_OP_DOWN) return *w = t_listen != 0; if (!*w) return 0; *w = 0; return t_listen; }
void xrr_onkey_subscribe(xrr_onkey_fn f) { t_sub = f; }
static int logged(const char *t) { for (int i = 0; i < t_logs; i++) if (strstr(t_log[i], t)) return 1; return 0; }

/* ---- the player and the other mods ---- */
static int t_autoplay, t_practice, t_deck3, t_browser = 1, t_songs = 1, t_menu, t_arcade, t_lent, t_screen = 1, t_view = -1, t_blind, t_other; static float t_fader[2] = { 1, 1 }, t_cross = .5f;
int xrr_autoplay_get(void) { return __atomic_load_n(&t_autoplay, __ATOMIC_RELAXED); }
static int t_hooked; int xrr_autoplay_use(void) { return t_hooked ? 0 : -1; }          /* 1: the player asks us at the end of a song, or can be made to */
int xrr_practice_on(void) { return t_practice; }
static int t_apart;
int xrr_deckc_apart(void) { return t_apart; }
int xrr_xd_in_use(void) { return t_deck3; }
int xrr_browse_running(void) { return t_browser; }
int xrr_arcade_on(void) { return __atomic_load_n(&t_arcade, __ATOMIC_RELAXED); }
int xrr_cdjview_lent(void) { return t_lent; }
int xrr_cdjview_quick_open(void) { return 0; }
int xrr_page_open(void) { return __atomic_load_n(&t_menu, __ATOMIC_RELAXED); }
int xrr_box_up(void) { return 0; }
int xrr_cdjview_shows_any(void) { return t_view >= 0; }
int xrr_cdjview_info(int *m) { *m = t_view; return 0; }
int rrp_stock_play_screen(void) { return t_screen; }
const char *rrp_stock_elsewhere(void) { return NULL; }
int rrp_stock_deck_message(int d) { (void)d; return 0; }
int xrr_wave_reader(void) { return 0; }
int xrr_wave_phrases_copy(int d, struct xrr_phrase *o, int room) { int n = S.d[d].there ? on(d)->np : 0; if (n > room) n = room; memcpy(o, on(d)->p, (size_t)n * sizeof *o); return n; }
int xrr_wave_key_copy(int d, struct xrr_phrase *o, int room) { (void)d; (void)o; (void)room; return 0; }
int xrr_fade_init(void) { return 0; }
void xrr_fade_set(int d, float v, float b, int ms) { sp_fade(0, d, v, b, ms); }
int xrr_fade_heard(int d, float *v, float *b) { return sp_heard(0, d, v, b); }
int xrr_glide_use(void) { return 1; }
int xrr_glide_reach(int d) { (void)d; return 600; }
int xrr_glide_to(int d, int ppm) { sp_tempo(0, d, ppm); return 0; }
void xrr_glide_home(int d, int beats) { (void)beats; sp_home(0, d); }
void xrr_fade_tone(int d, float mid, float high, int ms) { sp_tone(0, d, mid, high, ms); }
void xrr_fade_tones(int d, float *mid, float *high) { *mid = (float)S.d[d].mid.now; *high = (float)S.d[d].high.now; }
int xrr_fade_echoes(void) { return 1; }
void xrr_fade_echo(int d, int what, int us, float level) { sp_echo(0, d, what, us, level); }
static int t_left = 1; int xrr_screen_playhead_info(int *left) { *left = t_left; return 0; }
static int t_vjdecks; int xrr_cdjview_dj(void) { return t_vjdecks; }
static int t_classic; int cdjv_classic(void) { return t_classic; }
int xrr_radio_set(int row, int k) { return xrr_cfg_set(row ? "auto_change" : "radio", row ? k == 0 ? "manual" : k == 1 ? "just start" : "mix" : k ? "on" : "off"); }
void xrr_glide_free(int d) { sp_slider(0, d); }
static int t_syncs; int xrr_glide_sync(int d, int on) { t_syncs++; if (!on) sp_loose(0, d); else S.d[d].sync = 1; return 0; }
int xrr_radio_press(int d, int play) { return sp_play(0, d, play); }
static int ref_read(void *c, uint32_t i, struct bm_beat *o) { return grid_read(&S.song[((struct ref *)c)->beats - 1], i, o); }
int xrr_launch_ref(struct ref *r, int d) { if (!S.d[d].there || !on(d)->s.beats) return -1; r->beats = (uint32_t)S.d[d].song + 1; r->g = on(d)->s.g; r->g.read = ref_read; r->g.ctx = r; return 0; }
int64_t xrr_launch_now(void) { return (int64_t)(S.t * 1000); }
int32_t xrr_launch_pos(int d) { return (int32_t)(S.d[d].pos * 44.1); }
int xrr_launch_look(struct ref *r, int d, struct ln_sample *s)
{
    struct sdeck *k = &S.d[d]; struct bm_beat b; uint32_t i; memset(s, 0, sizeof *s);
    s->now_us = xrr_launch_now(); s->playing = k->armed; s->ok = 1;
    if (!r->beats) return 0;
    if (bm_grid_at(&r->g, (int32_t)(floor(k->pos * 44.1 / 256) * 256), &s->beat_q16, &s->bar)) { s->bar = 0; return 0; }
    i = s->beat_q16 < 0 ? 0 : (uint32_t)(s->beat_q16 >> 16); if (i >= r->g.n) i = r->g.n - 1;
    ref_read(r, i, &b); s->bpm_x100 = (uint32_t)lrint(b.bpm_x100 * (1 + k->ppm * 1e-6));
    return 0;
}
float rrp_deck_bpm_grid(int d, unsigned *raw, int *unit) { if (!S.d[d].there || !on(d)->s.beats) return 0; *raw = on(d)->s.bpm_x100; *unit = 100; return *raw / 100.f; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = S.d[d].there ? 18 : S.d[d].loading ? 7 : 6; *kind = 2; *id = (uint32_t)S.d[d].song + 1; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *w) { (void)w; o->playing = S.d[d].plays; o->elapsed_ms = (int32_t)S.d[d].pos; o->total_ms = on(d)->s.len_ms; return 0; }
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); o->sync = (uint8_t)S.d[d].sync; o->master = (uint8_t)(S.master == d); return 0; }
int rrp_deck_mix(int d, struct rrp_mix *o)
{
    if (t_blind) return RRP_TR_CODE;
    float side = d ? t_cross : 1 - t_cross, cross = side >= .5f ? 1 : side * 2, v = t_fader[d] * cross;
    S.d[d].level = (int)(v * 256); *o = (struct rrp_mix){ (uint16_t)(v * 256), 128, 128, 128, (uint16_t)(t_fader[d] * 256), (uint16_t)(cross * 256) }; return 0;
}
static int t_sounds; int xrr_keep_sounds(int d, int *kind, uint32_t *id) { if (!(t_sounds >> d & 1)) return -1; *kind = 2; *id = 5; return 90; }      /* a bit for each deck that plays on without its stick */
static int t_late; int rrp_load_by_hand(int d) { return S.d[d].hand != 0; }
int rrp_load_id(int d, int kind, uint32_t id, const char *who)
{
    struct sdeck *k = &S.d[d]; (void)kind; (void)who;
    if (k->hand) { t_late++; return -5; }
    if (k->plays) t_other++;                     /* onto a song that is heard: never */
    S.loads++; k->loading = 1; k->there = 0; k->next = (int)id - 1; k->next_rec = ++S.recs; k->load_at = S.t + rn(300, 3000); return 1;
}
/* the chooser (automix_song.c has its own test in the bench): one after the other */
static int t_by_hand, t_plays, t_nots, t_by, t_stale, t_chose[2];
void am_by(int radio) { t_by = radio; }
int am_stale(const struct am_song *s) { return t_stale && !s->hand; }
int am_songs(int kind) { (void)kind; return t_songs; }
void am_songs_free(void) { }
void am_plays(int d, int kind, uint32_t id, int reach, int by_hand) { (void)d; (void)kind; (void)id; (void)reach; t_plays++; t_by_hand += by_hand; }
void am_name(int kind, uint32_t id, struct am_song *s) { static const char *const T[] = { "Glass Signal", "Harbour Lights After Rain (Extended Version)", "Low Tide", "Paper Moon" }; s->kind = kind; s->id = id; s->bpm = S.song[id - 1].s.bpm_x100; snprintf(s->title, sizeof s->title, "%s", T[id % 4]); snprintf(s->key, sizeof s->key, "%dA", (int)id % 12 + 1); }
static uint32_t t_heard; int am_next(struct am_song *s, int reach, uint32_t heard) { (void)reach; t_heard = heard; memset(s, 0, sizeof *s); t_stale = 0; if (S.next >= S.songs) return 0; t_chose[t_by]++; am_name(2, (uint32_t)++S.next, s); snprintf(s->why, sizeof s->why, "%s", S.next & 1 ? "from the list" : "energy boost, same genre"); return 1; }
void am_not(const struct am_song *s) { (void)s; t_nots++; }

/* ---- the window, measured ---- */
static char t_said[600][64]; static int t_saids, t_cut, t_wide, t_dash, t_noted;
static void said(const char *u, size_t room)
{
    char t[80]; if (!*u) return;
    snprintf(t, sizeof t, "%s", u); for (char *p = t; *p; p++) if (*p >= '0' && *p <= '9') *p = '8';         /* 7 beats and 9 beats are one text */
    if (strlen(t) + 1 >= room && room < 60) { t_cut++; printf("INFO cut: \"%s\"\n", t); }
    if (strstr(t, "\xe2\x80\x94")) t_dash++;
    for (int i = 0; i < t_saids; i++) if (!strncmp(t_said[i], t, 63)) return;
    if (t_saids < 600) snprintf(t_said[t_saids++], 64, "%s", t);
}
static void wide(const char *a, const ui_font *fa, const char *b, const ui_font *fb, int more, int room)
{
    int w = ui_text_w(fa, a) + (*b ? ui_text_w(fb, b) + UI_GAP : 0) + more; static char last[200]; char t[200];
    if (w <= room) return;
    snprintf(t, sizeof t, "%s | %s", a, b); if (!strcmp(t, last)) return; snprintf(last, sizeof last, "%s", t);
    t_wide++; printf("INFO %d px too wide: \"%s\"\n", w - room, t);
}
static int t_there;
void xrr_menu_open_at(int page, int row) { t_there += page == PG_RADIO && row == -1; }
int xrr_note_mine(const rrp_view *v) { (void)v; return 1; }
int xrr_note(const rrp_view *v, int changed)
{
    if (!v) { __atomic_store_n(&t_noted, 0, __ATOMIC_RELAXED); return 0; }
    __atomic_store_n(&t_noted, 1, __ATOMIC_RELAXED);
    if (!changed || v->w != AMP_W) return 1;
    const struct am_win *w = &g_w; int room = AMP_W - 2 * UI_PAD, word = w->word[0] ? ui_text_w(&UI_R, w->word) + UI_GAP : 0;
    said(w->head, sizeof w->head); said(w->right, sizeof w->right); said(w->side, sizeof w->side); said(w->foot, sizeof w->foot); said(w->out, sizeof w->out); if (!w->word[0]) said(w->main, sizeof w->main);
    int text = room - (w->decks ? PIC + UI_GAP : 0), at = word + (w->from ? 2 * UI_DECK_W + ui_text_w(&UI_S, "to") + 12 + UI_GAP : 0);
    said(w->does, sizeof w->does); wide(w->head, &UI_B, "", &UI_B, 0, room); wide(w->side, &UI_S, "", &UI_S, 0, text); wide(w->does, &UI_S, "", &UI_S, 0, text);
    int all = 0; for (int i = 0; i < w->rows; i++) { all += CHIP(w->chip[i]) + 5; said(w->chip[i], sizeof w->chip[i]); wide(w->chip[i], &UI_S, "", &UI_S, 12 + 14 + 9, room); }      /* more than there is room for moves along: each one alone has to fit, with both arrows */
    if (w->rows) ; else wide(w->foot, &UI_S, w->out, &UI_S, 0, room);
    if (w->rows && !w->hold && *w->out && all + UI_GAP + ui_text_w(&UI_S, w->out) > room) wide(w->head, &UI_B, ui_text_w(&UI_B, w->head) + 2 * UI_GAP + ui_text_w(&UI_S, w->out) <= room ? w->out : w->sign, &UI_S, UI_GAP, room);      /* then it stands beside the headline, whole or RADIO alone */
    if (!w->word[0] && strncmp(w->head, "CHANGES TO", 10) && strcmp(w->main, g_next.title)) {      /* a title is cut with dots */
        int cut = w->side[0] ? 0 : split(&UI_R, w->main, text - at); char l[64]; snprintf(l, sizeof l, "%s", w->main); if (cut) { wide(l + cut + 1, &UI_R, "", &UI_R, 0, text); l[cut] = 0; }
        wide(l, &UI_R, "", &UI_R, at, text);
    }
    return 1;
}

/* the line: 260 pixels in CDJ View */
static radio_card t_line; static int t_lined, t_long;
int radio_card_hold(const ui_surface *f, int x, int y, int h, int part) { (void)f; (void)y; (void)h; (void)part; return x - 2 * ui_text_w(&UI_S, "HOLD  off"); }
int radio_card_show(const radio_card *c)
{
    t_lined = c != NULL; if (!c) return 0;
    int room = 260 - ui_text_w(&UI_S, c->sign) - 12 - UI_GAP - 6 - (c->right[0] ? ui_text_w(&UI_S, c->right) + 12 : 0), w = ui_text_w(&UI_S, c->main); static int was;
    if (w - room == was) was = 0; else if (memcmp(&t_line, c, sizeof *c) && (c->word[0] ? room < 60 : w > room)) { t_long++; printf("INFO %d px too long for the line: \"%s\" | \"%s\"\n", w - room, c->main, c->right); was = w - room; }
    if (c->key[0] && ui_text_w(&UI_S, c->key) > 260 - ui_text_w(&UI_S, c->sign) - 12 - UI_GAP) { t_long++; printf("INFO no room for the key in the line: \"%s\"\n", c->key); }
    said(c->right, sizeof c->right); if (!c->word[0]) said(c->main, sizeof c->main);
    t_line = *c; return t_screen && !xrr_page_open();
}

/* ---- time and hands ---- */
static struct ssong SET[60]; static double t_wake;
static void go(double n)                         /* the module's thread for so long; the player goes on under it */
{
    double to = S.t + n;
    while (S.t < to) {
        if (S.t >= t_wake) t_wake = S.t + automix_step() / 1000. + rf();
        ms(); __atomic_store_n(&t_now, (long)S.t, __ATOMIC_RELEASE);
    }
}
static int until(int st, double most) { for (; most > 0 && g_m.st != st; most -= 20) go(20); return g_m.st == st; }
static int key(unsigned id, unsigned ch, unsigned op) { static uint8_t b[40]; memset(b, 0, sizeof b); return t_claim(id, ch, op, b) | t_sub(id, ch, op, b); }
static int tap(unsigned id, unsigned ch, double long_ms) { int a = key(id, ch, 0); go(long_ms); return a + key(id, ch, 2); }
static int hold_shift(unsigned id, unsigned ch, double long_ms) { key(RRP_KEY_SHIFT, ch, 0); int n = tap(id, ch, long_ms); key(RRP_KEY_SHIFT, ch, 2); return n; }
static int with_shift(unsigned id, unsigned ch) { key(RRP_KEY_SHIFT, 1, 0); int n = tap(id, ch, 60); key(RRP_KEY_SHIFT, 1, 2); return n; }
static int knob_to(unsigned id, unsigned ch, float v) { uint8_t b[40] = { 0 }; memcpy(b + 16, &v, 4); return t_claim(id, ch, 5, b) | t_sub(id, ch, 5, b); }
static int turn_by(int32_t by) { uint8_t b[40] = { 0 }; memcpy(b + 12, &by, 4); return t_claim(RRP_KEY_KNOB, 0, RRP_OP_TURN, b); }
static int turn_n(int n) { int k = 0; for (int i = 0; i < abs(n); i++) k += turn_by(n > 0 ? 1 : -1); return k; }
static int jog(unsigned ch, int32_t at) { uint8_t b[40] = { 0 }; memcpy(b + 20, &at, 4); return t_claim(RRP_KEY_JOG, ch, 4, b); }
static int is(const char *k, const char *v) { char o[12]; return xrr_cfg(k, o, sizeof o) && !strcmp(o, v); }
static int own_sound(void) { int ok = 1; for (int d = 0; d < 2; d++) ok &= (S.d[d].vol.now == 1 && S.d[d].bass.now == 1) || (g_m.st == MXS_PICK && d != g_m.cur && !S.d[d].plays); return ok; }
static void begin(int songs, const char *style, double bpm)
{
    xrr_cfg_set("automix", "off"); xrr_cfg_set("radio", "off"); go(g_m.st != MXS_OFF ? 20000 : 6000);
    for (int i = 0; i < songs; i++) make_song(&SET[i], bpm * (1 + (rf() - .5) * .06), rn(56, 88), rn(0, 5) ? 0 : 1);
    double t = S.t; sim_new(SET, songs, 0); S.t = t + 10000; S.l.want = 0; t_wake = S.t; S.next = 1;
    memset(g_d, 0, sizeof g_d); t_fader[0] = t_fader[1] = 1; t_cross = .5f; t_autoplay = t_practice = t_deck3 = t_menu = t_arcade = t_blind = 0; t_songs = t_browser = 1; t_other = t_nots = t_hooked = t_stale = 0;
    xrr_cfg_set("automix_style", style); xrr_cfg_set("auto_change", "mix"); go(300);
}
static const char *main_text(void) { return g_w.main; }
static int win_up(void) { return t_noted && !t_lined; }

static void evening(void)
{
    begin(12, "smooth", 126);
    int k = with_shift(RRP_KEY_SYNC, 1); go(300);
    CHECK(k == 2 && is("automix", "on") && g_m.st >= MXS_PICK && logged("AUTOMIX on by SHIFT + SYNC"), "M1 SHIFT + SYNC while a song plays: on, both events kept from the player");
    CHECK(xrr_automix_on() && xrr_automix_deck(0) && xrr_automix_help(0) && !xrr_automix_help(1), "M2 the others are told");
    int b = until(MXS_READY, 60000) && xrr_automix_brings(); double bpm = SET[0].bpm * (1 + S.d[0].ppm * 1e-6) * 100;
    CHECK(b && fabs(t_heard - bpm) < 60, "M2b the next song stands there: it brings it; the chooser is told the tempo that is heard (%u, %.0f)", t_heard, bpm);
    for (int i = 0; i < 2400 && g_m.st; i++) { if (i == 400) xrr_cfg_set("automix_style", "quick"); if (i == 800) xrr_cfg_set("automix_style", "cut"); go(1000); }
    CHECK(S.next == 12 && S.loads == 11 && !t_other, "M3 twelve songs, eleven loads, never onto a song that is heard (%d, %d)", S.next, S.loads);
    CHECK(g_m.st == MXS_OFF && is("automix", "off") && g_gone == MXO_LAST, "M4 after the last song it is off, its setting too (state %d, %s)", g_m.st, GONE[g_gone]);
    { int plan = 0, done_ = 0, name = 0, order = 1; for (int i = 0; i < t_logs; i++) { int p = !strncmp(t_log[i], "AUTOMIX_PLAN ", 13), q = !strncmp(t_log[i], "AUTOMIX_DONE ", 13); plan += p; done_ += q; order &= plan - done_ == 0 || plan - done_ == 1; name |= (p || q) && (strstr(t_log[i], "Signal") || strstr(t_log[i], "Harbour") || strstr(t_log[i], "Tide") || strstr(t_log[i], "Moon")); }
    CHECK(plan == 11 && done_ == 11 && order && !name, "M4c each change of song has its two lines in the log, one after the other, and no name of a song (%d, %d)", plan, done_); }
    CHECK(!xrr_automix_brings(), "M4b and brings nothing: AUTO PLAY MODE and the arcade are told so");
    CHECK(S.clicks == 0 && S.slope < .06, "M5 no click, no jump (steepest %.3f a ms)", S.slope);
    printf("INFO %d mixes, %d clean changes, %d at the end; the beats %.1f ms apart at most in the last one\n", g_m.mixes, g_m.changes, g_m.ends, g_m.lock.worst / 1000.);
    CHECK(g_m.mixes >= 7, "M6 most of them are mixes"); CHECK(t_by_hand == 1, "M7 only the first song counts as chosen by hand (%d)", t_by_hand);
    CHECK(own_sound(), "M8 the sound is the player's");
}
static void loads_by_hand(void)                  /* LOAD while Automix loads its own song: kept by the platform (load_hand.h) */
{
    begin(12, "quick", 126); xrr_cfg_set("automix", "on"); for (int i = 0; i < 4000 && !S.d[1].loading; i++) go(5);
    go(400); int was = S.d[1].loading; hand_loads(1, 8); t_late = 0; go(400); int says = !strcmp(g_w.head, "LOADING YOUR SONG") && !strcmp(main_text(), "Your song is next");
    CHECK(was && says && g_m.theirs, "MH1 LOAD while it loads its own: the window says whose song comes ('%s', '%s')", g_w.head, main_text());
    int b = until(MXS_READY, 20000); go(300); CHECK(b && S.d[1].song == 8 && S.loads == 1 && g_next.hand && g_next.id == 9 && !strcmp(g_next.why, "you loaded it"), "MH2 it is the next one, and Automix loads no other (song %d, %d loads)", S.d[1].song, S.loads);
    t_stale = 1; go(5000); CHECK(S.d[1].song == 8 && S.loads == 1, "MH3 also not when a setting changes"); t_stale = 0;
    S.d[1].hand = 1; go(100); int r = do_load(NULL, 1, MXL_NEXT), l = S.loads; S.d[1].hand = 0; CHECK(!r && l == 1 && t_late == 1, "MH4 in the very moment of the press: not now");
    go(3000); CHECK(g_m.st == MXS_READY && S.d[1].song == 8 && S.loads == 1, "MH5 and the song that stands there stays");
}
static void held_on(int d, double bpm) { S.d[d].sync = 1; S.d[d].held = bpm; S.master = d; }        /* SYNC is on, and that deck is its own MASTER: the tempo of an old song stays */
static void sync_off(void)
{
    begin(6, "quick", 124); held_on(1, 137); xrr_cfg_set("automix", "on"); t_syncs = 0; t_logs = 0;
    int b = until(MXS_START, 400000); go(100); int says = !strcmp(g_w.does, "Automix syncs the beats"); b &= until(MXS_MIX, 60000); go(300); double heard = SET[S.d[1].song].bpm * (1 + S.d[1].ppm * 1e-6), old = SET[S.d[0].song].bpm * (1 + S.d[0].ppm * 1e-6);
    CHECK(b && says && !S.d[1].sync && t_syncs == 1 && fabs(heard / old - 1) < .025, "MS1 SYNC holds 137 on deck 2: it is taken off there, the window says so ('%s'), and the song comes in time (%.2f, %.2f)", g_w.does, heard, old);
    int line = 0; for (int i = 0; i < t_logs; i++) line += !strncmp(t_log[i], "AUTOMIX mix: deck 1 to 2", 24) && strstr(t_log[i], "SYNC off and taken off") != 0; CHECK(line == 1, "MS2 one line for the mix, with SYNC in it (%d)", line);
    until(MXS_PICK, 60000); go(3000); int in = g_m.cur == 1; xrr_cfg_set("automix", "off"); go(9000); int stays = g_m.st == MXS_OFF && !S.d[1].sync; S.d[1].plays = S.d[1].armed = 0; go(500);
    CHECK(in && stays && S.d[1].sync && t_syncs == 2, "MS3 Automix is off: SYNC is on again as it was, and only when deck 2 is not heard any more"); S.d[1].sync = 0; go(1000); CHECK(!S.d[1].sync, "MS3b once");
    begin(6, "quick", 124); held_on(1, 137); xrr_cfg_set("automix", "on"); b = until(MXS_MIX, 400000); until(MXS_READY, 90000); tap(RRP_KEY_SYNC, 2, 60); go(300); t_syncs = 0; xrr_cfg_set("automix", "off"); go(9000); S.d[1].plays = S.d[1].armed = 0; go(1000);
    CHECK(b && !t_syncs, "MS4 somebody pressed SYNC there meanwhile: it is the hand's, and nothing comes back"); S.d[0].sync = S.d[1].sync = 0; S.master = 0;
}
static void hands(void)
{
    static const struct { unsigned id; int op5; int what; } T[] = { { RRP_KEY_CHFADER, 1, MXT_FADER }, { RRP_KEY_CROSSFADER, 1, MXT_CROSS }, { RRP_KEY_EQHI, 1, MXT_EQ }, { RRP_KEY_EQMID, 1, MXT_EQ }, { RRP_KEY_EQLOW, 1, MXT_EQ }, { RRP_KEY_TRIM, 1, MXT_TRIM },
        { RRP_KEY_TEMPO, 1, MXT_TEMPO }, { RRP_KEY_PLAY, 0, MXT_PLAY }, { RRP_KEY_CUE, 0, MXT_CUE }, { RRP_KEY_JOGTOUCH, 0, MXT_JOG }, { RRP_KEY_JOG, 2, MXT_JOG }, { RRP_KEY_SYNC, 0, MXT_SYNC }, { RRP_KEY_PAD1, 0, MXT_DECK }, { RRP_KEY_LOOPIN, 0, MXT_DECK }, { RRP_KEY_SEARCHFWD, 0, MXT_SEARCH }, { RRP_KEY_TRACKFWD, 0, MXT_SEARCH }, { RRP_KEY_LOAD, 0, MXT_LOAD } };
    static const uint8_t TAKES[] = { MXT_PLAY, MXT_CUE, MXT_DECK, MXT_SEARCH, MXT_LOAD };        /* the others only help: the mix goes on */
    static const struct { unsigned id; int op5; } NO[] = { { RRP_KEY_HPMIX, 1 }, { RRP_KEY_HPLEVEL, 1 }, { RRP_KEY_MASTERLV, 1 }, { RRP_KEY_BFXON, 0 }, { RRP_KEY_COLOR, 1 }, { RRP_KEY_CFXFILTER, 0 }, { RRP_KEY_INFO, 0 }, { RRP_KEY_MENU, 0 }, { RRP_KEY_TAGTRACK, 0 }, { RRP_KEY_HPCUE, 0 } };
    int good = 0, took = 0, kept = 0, still = 0;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
        begin(4, "quick", 124); xrr_cfg_set("automix", "on");
        if (!until(MXS_MIX, 400000)) continue;
        go(4000); unsigned ch = T[i].id == RRP_KEY_CROSSFADER ? 0 : 2; float v = T[i].id == RRP_KEY_CHFADER ? 1 : .5f;
        if (T[i].op5 == 1) { kept += knob_to(T[i].id, ch, v); go(60); kept += knob_to(T[i].id, ch, v - .008f); go(60); still += g_m.st == MXS_MIX; kept += knob_to(T[i].id, ch, v - .1f); }
        else if (T[i].op5 == 2) { kept += jog(ch, 1000); kept += jog(ch, 1004); go(60); still += g_m.st == MXS_MIX; for (int k = 1; k < 6; k++) kept += jog(ch, 1004 + 5 * k); }
        else kept += key(T[i].id, ch, 0);
        int all = memchr(TAKES, T[i].what, sizeof TAKES) != NULL, right = g_m.st;
        double a = level(0), b = level(1); go(60); right = all ? g_m.st == MXS_YOURS && g_m.touch == T[i].what : g_m.st == MXS_MIX; took += right;
        if (!right) printf("INFO key 0x%x: state %d, touch %d\n", T[i].id, g_m.st, g_m.touch);
        if (!T[i].op5) key(T[i].id, ch, 2);
        go(500); int as = (fabs(level(0) - a) < .03 && fabs(level(1) - b) < .03) || !all || (b < .001 && level(1) < .001 && level(0) >= a);       /* only the old song is heard: it comes back up */ good += as; if (!as) printf("INFO key 0x%x: %.3f %.3f, then %.3f %.3f, plan %d\n", T[i].id, a, b, level(0), level(1), g_m.plan.kind);
    }
    int n = (int)(sizeof T / sizeof *T);
    CHECK(took == n && good == n && !kept, "H1 %d controls in the middle of a mix: PLAY, CUE, pads, loops, SEARCH and LOAD give it away at once, both songs stay as loud; with all others it goes on, and the player gets every event (%d, %d, %d kept)", n, took, good, kept);
    CHECK(still == 8, "H2 a knob that wavers, a knock against the jog: not a touch (%d of 8)", still);
    begin(4, "quick", 124); xrr_cfg_set("automix", "on"); until(MXS_MIX, 400000); go(2000);
    for (unsigned i = 0; i < sizeof NO / sizeof *NO; i++) { if (NO[i].op5) { knob_to(NO[i].id, 1, .5f); knob_to(NO[i].id, 1, .2f); } else tap(NO[i].id, 1, 20); go(60); }
    t_listen = 1; tap(RRP_KEY_CALLNEXT, 1, 20); go(60); CHECK(g_m.st == MXS_MIX, "H3b CALL > held in our list is LISTEN: the mix goes on");
    CHECK(g_m.st == MXS_MIX, "H3 headphones, MASTER, Beat FX, Color FX, INFO, MENU, TAG TRACK: the mix goes on");
    key(RRP_KEY_PLAY, 1, 0); go(100); CHECK(g_m.st == MXS_YOURS && t_noted && !strcmp(main_text(), "You used PLAY: you control the mix") && !strcmp(g_w.head, "YOUR MIX") && strstr(g_w.foot, "SHIFT + SYNC"), "H4 the window says so: %s", main_text());
    t_fader[0] = 0; go(3000); CHECK(tap(RRP_KEY_KNOB, 0, 80) == 0, "H4b a window that came by itself leaves the knob to the DJ"); with_shift(RRP_KEY_SYNC, 1); go(300); CHECK(tap(RRP_KEY_KNOB, 0, 80) == 2, "H5 PUSH is the window's"); t_fader[0] = 1; S.d[0].plays = S.d[0].armed = 0; go(300); key(RRP_KEY_KNOB, 0, 0); go(50); key(RRP_KEY_KNOB, 0, 2); go(500);
    CHECK(g_m.st == MXS_PICK || g_m.st == MXS_READY, "H6 and it carries on (state %d)", g_m.st);
    begin(4, "quick", 124); xrr_cfg_set("automix", "on"); until(MXS_MIX, 400000); go(2000); t_listen = 2; tap(RRP_KEY_CALLNEXT, 1, 20); t_listen = 0; go(100); CHECK(g_m.st == MXS_YOURS, "H7 a short press of it is a touch, as ever");
}
static int line_only(void), win_up(void);
static void keys(void)
{
    begin(6, "smooth", 128); xrr_cfg_set("automix", "on"); CHECK(until(MXS_READY, 60000), "K0 bench: it is ready"); go(1500);
    CHECK(tap(RRP_KEY_KNOB, 0, 60) == 0 && turn_by(1) == 0 && !g_w.rows, "K0b the window came by itself: PUSH and turning stay the player's"); with_shift(RRP_KEY_SYNC, 1); go(300);
    CHECK(t_noted && g_w.rows == 7 && g_w.row == 1 && turn_by(-1) == 1 && (go(200), g_w.row == 0) && turn_by(1) == 1 && (go(200), g_w.row == 1) && turn_n(5) == 5 && (go(200), g_w.row == 6) && is("radio", "off") && is("auto_change", "mix") && is("automix_style", "smooth"), "K0c SHIFT + SYNC gives the knob to it: MIX NOW, WAIT, OTHER SONG, three settings, SETTINGS, and it opens on WAIT; turning alone changes no setting");
    { uint32_t same = g_next.id; int k = tap(RRP_KEY_KNOB, 0, 60); go(300); CHECK(k == 2 && t_there == 1 && g_next.id == same && g_m.st == MXS_READY && !g_m.held, "K0d SETTINGS and PUSH: the menu opens on its page, and nothing else happens"); turn_n(-4); go(200); }
    uint32_t was = g_next.id; int n = tap(RRP_KEY_KNOB, 0, 100); go(200); CHECK(n == 2 && until(MXS_READY, 60000) && g_next.id == was + 1 && t_nots == 1, "K1 OTHER SONG and PUSH: another one (%u after %u)", (unsigned)g_next.id, (unsigned)was); go(1200);
    n = tap(RRP_KEY_KNOB, 0, 900); go(300); CHECK(n == 2 && g_m.held && !strncmp(g_w.head, "NO MIX, ENDS IN", 15) && g_next.id == was + 1, "K2 a long PUSH: it stays on this song"); go(1000);
    tap(RRP_KEY_KNOB, 0, 100); go(300); CHECK(!g_m.held && g_next.id == was + 1, "K3 PUSH: it mixes again, the same song is next");
    begin(6, "smooth", 128); S.d[0].pos = 0; xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); go(1500); with_shift(RRP_KEY_SYNC, 1); go(500); int64_t at = g_m.plan.from; tap(RRP_KEY_KNOB, 0, 60); go(300); CHECK(g_m.plan.from > at && g_m.st == MXS_READY && !g_m.held, "K3b a PUSH from habit as it opens is WAIT, never a mix: a later place (kind %d planned %d row %d; beat %d after %d)", g_m.plan.kind, g_m.planned, g_row, (int)(g_m.plan.from >> 16), (int)(at >> 16));
    turn_by(-1); go(100); tap(RRP_KEY_KNOB, 0, 60); go(300); n = g_m.secs; char head[40]; snprintf(head, sizeof head, "%s", g_w.head); CHECK(n < 7 && until(MXS_MIX, 9000), "K3c MIX NOW: it mixes within seconds (%s)", head);
    /* the three settings in it, through the menu's own */
    begin(6, "smooth", 128); make_song(&SET[0], 128, 88, 0); S.d[0].pos = 0; xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); go(1500); with_shift(RRP_KEY_SYNC, 1); go(500);
    turn_n(4); go(300); int still = !strcmp(g_w.chip[g_w.row], "MIX: SMOOTH") && is("automix_style", "smooth") && !strcmp(g_w.does, "PUSH: 8 bars"), loads = S.loads; tap(RRP_KEY_KNOB, 0, 60); go(500);
    CHECK(still && is("automix_style", "quick") && !strcmp(g_w.chip[g_w.row], "MIX: QUICK") && g_m.plan.kind == MX_BLEND && g_m.plan.bars == 8 && g_m.st == MXS_READY, "K3e Mix in the window: TURN alone changes nothing and says what PUSH would do; PUSH: QUICK, and the plan is 8 bars (%s, %d)", g_w.chip[g_w.row], g_m.plan.bars);
    turn_n(-1); go(200); tap(RRP_KEY_KNOB, 0, 60); go(500); int start_ = is("auto_change", "just start") && !strcmp(g_w.chip[g_w.row], "CHANGE: JUST START") && g_w.rows == 6; tap(RRP_KEY_KNOB, 0, 60); go(500);
    CHECK(start_ && is("auto_change", "mix") && is("automix", "on") && g_m.st == MXS_READY && g_w.rows == 7, "K3f Change: MIX, JUST START and round again; MANUAL would be off with your own songs, so it is passed over");
    turn_n(1); key(RRP_KEY_KNOB, 0, 0); go(40); key(RRP_KEY_KNOB, 0, 2); turn_n(-1); go(400); int meant = is("automix_style", "cut") && is("auto_change", "mix") && !strncmp(g_w.chip[g_w.row], "CHANGE", 6); turn_n(1); go(300); key(RRP_KEY_KNOB, 0, 0); go(30); key(RRP_KEY_KNOB, 0, 2); go(400); meant &= is("automix_style", "smooth"); turn_n(-1); go(200);
    CHECK(meant, "K3h a TURN right after a PUSH: the PUSH is for the row that was chosen as it came");
    turn_n(-1); go(200); tap(RRP_KEY_KNOB, 0, 60); go(900); int radio_ = is("radio", "on") && is("auto_change", "mix") && g_m.st >= MXS_PICK; until(MXS_READY, 60000); go(300); turn_n(1); go(200); tap(RRP_KEY_KNOB, 0, 60); go(400); radio_ &= is("auto_change", "manual");
    turn_n(-1); go(200); int off_ = !strcmp(g_w.does, "Off: hold SHIFT + SYNC"); tap(RRP_KEY_KNOB, 0, 60); go(400);
    CHECK(radio_ && off_ && is("radio", "on") && S.d[0].plays && !S.d[1].plays && S.loads - loads < 3 && S.slope < .06, "K3g Next song: RADIO comes with MIX and starts nothing; with Change on MANUAL it says how to switch off, and PUSH does nothing (%s, row %d)", g_w.does, g_w.row);
    begin(6, "smooth", 128); xrr_cfg_set("automix", "on"); until(MXS_READY, 90000); go(1500);
    S.d[!g_m.cur].rec = ++S.recs; uint32_t other = (uint32_t)(S.d[!g_m.cur].song = (S.d[!g_m.cur].song + 3) % 6) + 1; memset(&g_d[!g_m.cur].id, 0, sizeof g_d[0].id); go(1500);
    CHECK(g_next.id == other && g_next.title[0] && g_next.hand && g_m.st == MXS_READY, "K3d a hand loads another song while it waits: the window has its name, never \"?\" (%s)", g_next.title);
    t_menu = 1; go(400); CHECK(!t_noted && tap(RRP_KEY_KNOB, 0, 60) == 0 && with_shift(RRP_KEY_BACK, 0) == 0 && g_m.st, "K4 with the menu open the window is away, PUSH and BACK are the menu's"); t_menu = 0;
    t_screen = 0; go(400); CHECK(!t_noted && tap(RRP_KEY_KNOB, 0, 60) == 0, "K5 a list on the screen: PUSH is the list's"); t_screen = 1; go(400);
    __atomic_store_n(&t_arcade, 1, __ATOMIC_RELAXED); key(RRP_KEY_PLAY, 1, 0); go(100); CHECK(g_m.st == MXS_READY && with_shift(RRP_KEY_BACK, 0) == 0, "K6 RR Arcade has PLAY and BACK: no touch"); t_arcade = 0;
    CHECK(tap(RRP_KEY_SYNC, 1, 0) == 0, "K7 SYNC alone is the player's"); go(200);
    for (int sh = 0; sh < 2; sh++) {
        if (line_only()) { go(700); with_shift(RRP_KEY_SYNC, 1); go(300); } int up = win_up(), mine; uint32_t next = g_next.id;
        if (sh) key(RRP_KEY_SHIFT, 1, 0); int asked = xrr_automix_back(); mine = key(RRP_KEY_BACK, 0, 0); int after = xrr_automix_back(); go(60); mine += key(RRP_KEY_BACK, 0, 2); if (sh) key(RRP_KEY_SHIFT, 1, 2); go(300);
        CHECK(up && asked && mine == 2 && after && line_only() && panel_up() == 0 && is("automix", "on") && g_m.st == MXS_READY && g_next.id == next && !turn_by(1), "K7b %sBACK folds the window, once, and Automix goes on: the view is told, the knob is the player's again (%d %d %d %d)", sh ? "SHIFT + " : "", up, asked, mine, after);
        CHECK(!xrr_automix_back() && !tap(RRP_KEY_BACK, 0, 60) && line_only(), "K7c on the line the next BACK is the player's");
        panel_show(); go(300); CHECK(win_up(), "K7d TRACK MARK brings the window back"); go(1000);
    }
    if (win_up()) with_shift(RRP_KEY_BACK, 0); go(300); CHECK(with_shift(RRP_KEY_BACK, 0) == 0 && is("automix", "on"), "K8 with the window away SHIFT + BACK is not ours: a way out, it never stops what runs"); go(300);
    CHECK(g_m.st == MXS_READY && is("automix", "on"), "K8b Automix goes on"); hold_shift(RRP_KEY_SYNC, 1, 900); go(300);
    CHECK(g_m.st == MXS_OFF && is("automix", "off") && own_sound(), "K9 SHIFT + SYNC held: off at once"); go(6000);
    CHECK(!t_noted, "K10 the window goes");
    xrr_cfg_set("automix_key", "off"); go(300); CHECK(with_shift(RRP_KEY_SYNC, 2) == 0 && !g_m.st, "K12 automix_key = off: SHIFT + SYNC is the player's"); xrr_cfg_set("automix_key", "on");
    begin(6, "smooth", 128); xrr_cfg_set("automix", "on"); until(MXS_MIX, 400000); go(9000); with_shift(RRP_KEY_BACK, 0); go(300); int on_ = g_m.st == MXS_MIX; key(RRP_KEY_SHIFT, 1, 0); key(RRP_KEY_SYNC, 1, 0); go(780); double a = level(0), b = level(1); on_ &= g_m.st == MXS_MIX; go(120); key(RRP_KEY_SYNC, 1, 2); key(RRP_KEY_SHIFT, 1, 2); double a1 = level(0), b1 = level(1); go(12000);
    CHECK(fabs(a - a1) < .05 && fabs(b - b1) < .05 && own_sound() && S.d[0].plays && S.d[1].plays && g_m.st == MXS_OFF && S.slope < .06 && on_, "K11 SHIFT + BACK in a mix: it mixes on. SHIFT + SYNC held: no jump, then slowly the hand's own levels, both songs go on");
}
static void others(void)
{
    static const struct { int *v, on; const char *say; } P[] = { { &t_autoplay, 1, "AUTO PLAY is on: switch it off first" }, { &t_practice, 1, "Beatmatching is on: switch it off first" }, { &t_deck3, 1, "Waits until Deck 3 or 4 is faded out" }, { &t_browser, 0, "Needs the ExtendRR song list: MENU, Song list" }, { &t_songs, 0, "Waits for a stick with songs" }, { &t_blind, 1, "The faders cannot be read on this firmware" } };
    int ok = 0, back = 0;
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) {
        begin(6, "smooth", 128); *P[i].v = P[i].on; xrr_cfg_set("automix", "on"); go(3000);
        ok += g_m.st == MXS_SETUP && !strcmp(main_text(), P[i].say) && !S.loads && g_w.colour == AMW_AMBER && !strcmp(xrr_automix_help(0), P[i].say);
        *P[i].v = !P[i].on; go(1500); back += g_m.st >= MXS_PICK && S.loads == 1;
    }
    CHECK(ok == 6 && back == 6, "O3 six things that are missing: each is named, nothing is loaded; and it begins by itself once it is there (%d, %d)", ok, back);
    begin(6, "smooth", 128); t_fader[1] = .2f; xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); go(3000); int f = !strcmp(main_text(), "Push it up to hear deck 2") && !strcmp(g_w.head, "FADER 2 IS DOWN"); t_fader[1] = 1; t_cross = .1f; go(1000); f += !strcmp(main_text(), "Put it in the middle"); t_cross = .5f; go(1000);
    CHECK(f == 2 && g_m.st >= MXS_PICK, "O4 a fader down, the crossfader to one side: it says what to do");
    begin(6, "smooth", 128); t_fader[1] = 0; xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); go(1000); int was = !strcmp(g_w.brief, "Fader 2 is down"); tap(RRP_KEY_PLAY, 2, 60); go(600);
    int none = g_m.st == MXS_YOURS && !g_m.problem && !strstr(g_w.brief, "ader"); t_fader[1] = 1; go(2000); none += g_m.st == MXS_YOURS && !strstr(g_w.brief, "ader") && !strstr(main_text(), "ader");
    CHECK(was && none == 2, "O4b fader 2 is down, and the DJ starts deck 2: YOUR MIX, and no old word about the fader, also not once it is up (playtest 18c: it stayed there for minutes) (%d %d)", was, none);
    begin(6, "smooth", 128); xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); go(1000);
    t_autoplay = t_hooked = 1; go(600); int rests = g_m.st >= MXS_PICK; t_hooked = 0; go(600); CHECK(rests, "O9 AUTO PLAY that asks us at the end of a song: it rests, Automix goes on");
    CHECK(g_m.st == MXS_OFF && !strcmp(main_text(), "AUTO PLAY is on now"), "O5 AUTO PLAY switched on later: off");
    begin(6, "smooth", 128); xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); t_apart = 1;
    go(600);
    CHECK(g_m.st == MXS_READY, "O6 an extra deck is on: Automix stays ready");
    t_deck3 = 1; go(600); CHECK(g_m.st == MXS_READY, "O6 and with a song on it");
    t_apart = 0; go(600); CHECK(g_m.st == MXS_OFF && own_sound() && S.d[0].plays, "O6 a deck test takes the decks: off, the song plays on");
    begin(6, "smooth", 128); xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); S.d[1].there = 0; t_songs = 0; go(4000); CHECK(S.d[0].plays && own_sound() && S.loads <= 3, "O7 the stick is pulled while it waits: the song plays on (state %d, %d loads)", g_m.st, S.loads);
    begin(6, "smooth", 128); S.d[1].there = 0; S.d[1].plays = 1; t_sounds = 2; t_other = 0; xrr_cfg_set("automix", "on"); go(4000); { int kept = !S.loads && !t_other && S.d[0].plays && S.d[1].plays; S.d[1].plays = 0; t_sounds = 0; go(4000);
      CHECK(kept && S.loads >= 1 && !t_other, "O7b deck 2 plays on without its stick: Automix brings nothing there until it is over (%d, %d loads)", kept, S.loads); }
    static const int Y[][3] = { { -1, 1, AMP_STOCK }, { -1, 0, AMP_STOCK_CENTRE }, { 1, 1, AMP_DOUBLE }, { 2, 1, AMP_SINGLE }, { 4, 1, AMP_STACKED }, { 5, 1, AMP_VERTICAL }, { 3, 1, AMP_VJ }, { 3, 2, AMP_VJ_DECKS } }; int at = 0;
    for (int i = 0; i < 8; i++) { t_view = Y[i][0]; t_left = Y[i][1] != 0; t_vjdecks = Y[i][1] == 2; const rrp_view *v = place(); const rrp_rect *r = &AM_PLACE[Y[i][2]]; at += v && v->x == r->x && v->y == r->y && v->w == r->w && v->h == r->h; } t_view = -1; t_left = 1; t_vjdecks = 0; CHECK(at == 8, "O8 its place on each screen");
    begin(6, "smooth", 128); t_view = 1; t_classic = 1; xrr_cfg_set("automix", "on"); go(3000); int self = line_only(); with_shift(RRP_KEY_SYNC, 1); go(300); int hand = win_up(); go(500); with_shift(RRP_KEY_SYNC, 1); go(300); int away = line_only(); t_view = 4; go(600); with_shift(RRP_KEY_SYNC, 1); go(500); int room = win_up(); t_view = -1; t_classic = 0;
    CHECK(self && hand && away && room, "O8b large digits with no room beside them: by itself only the line, SHIFT + SYNC opens and closes the window as ever (%d %d %d %d)", self, hand, away, room);
}

/* ---- the bars and the marks: only what is so ---- */
static int is_mark(int d, const char *word, uint32_t *ms) { const char *w = ""; uint32_t m = 0; int r = xrr_automix_mark(d, &m, &w); if (ms) *ms = m; return word ? r && !strcmp(w, word) : !r; }
static void shows(void)
{
    uint32_t a = 0, b = 0, a2 = 0;
    begin(6, "smooth", 128); CHECK(is_mark(0, NULL, NULL) && is_mark(1, NULL, NULL), "K1 off: no mark");
    make_song(&SET[0], 128, 88, 0); S.d[0].pos = 0; xrr_cfg_set("automix", "on"); until(MXS_READY, 60000); go(1500);
    CHECK(is_mark(0, "MIX", &a) && is_mark(1, "IN", &b) && a == mx_ms(&on(0)->s, (uint32_t)(g_m.plan.from >> 16)) && b == mx_ms(&on(1)->s, g_m.plan.line), "K2 ready: MIX on the song that plays, where the mix begins, IN on the next one, where it comes in (%u, %u ms)", (unsigned)a, (unsigned)b);
    with_shift(RRP_KEY_SYNC, 1); go(400); int first = !strncmp(g_w.head, "MIXES IN", 8) && (strstr(g_w.does, "First: deck 2 without bass") || strstr(g_w.does, "beats later") || !strncmp(g_w.does, "Mix ", 4) || !strncmp(g_w.does, "Short mix: ", 11)) && !g_w.pic[0].up && !g_w.pic[0].down && !g_w.pic[1].up && !g_w.pic[1].down;
    tap(RRP_KEY_KNOB, 0, 60); go(1500); CHECK(is_mark(0, "MIX", &a2) && a2 > a, "K3 WAIT: the mark moves with the plan (%u to %u ms)", (unsigned)a, (unsigned)a2);
    CHECK(first, "K4 before the mix: nothing moves, and it says what it does first");
    t_fader[0] = 0; go(5000); int gone = is_mark(0, NULL, NULL) && is_mark(1, NULL, NULL) && !strcmp(g_w.head, "DECK 1 IS SILENT") && !strncmp(g_w.foot, "PUSH: deck 2 starts", 19); t_fader[0] = 1; go(2500);
    CHECK(gone && is_mark(0, "MIX", NULL), "K5 the only song is pulled down: no mark, the window says so and that PUSH starts the next one; up again: the mark is back");
    turn_by(-2); go(100); tap(RRP_KEY_KNOB, 0, 60); until(MXS_MIX, 40000);
    int bands = 0, calm = 1, louder = 0, wrong = 0, seen = 0, bass = 0, at_ = -1, words = 0; float was[2][20]; int n = 0;
    for (int i = 0; g_m.st == MXS_MIX && i < 2000; i++) {
        float v[2], q; for (int d = 0; d < 2; d++) { sp_heard(0, d, &v[d], &q); was[d][n % 20] = v[d]; } n++; go(100);
        const struct am_win *w = &g_w; if (!w->decks || g_m.st != MXS_MIX) continue;
        for (int d = 0; d < 2; d++) {
            const struct am_pic *k = &w->pic[d]; for (int j = 0; j < 2; j++) { struct line *r = j ? &S.d[d].mid : &S.d[d].high; if (abs(k->now[j] - (int)(k->knob[j] * r->now)) > 26) calm = 0; bands |= (k->down >> j & 1) << (d * 2 + j) | (k->up >> j & 1) << (d * 2 + j + 4); }
            for (int j = 0; j < 4; j++) louder += k->now[j] > k->knob[j] + 1;
            float then = n > 20 ? was[d][n % 20] : -1;
            if (then >= 0) { if ((k->up & 8 && v[d] < then) || (k->down & 8 && v[d] > then)) wrong++; seen |= (k->up & 8 ? 1 : 0) << d | (k->down & 8 ? 4 : 0) << d; }
        }
        if (g_m.swapped && at_ < 0) at_ = i;
        if (!strcmp(w->head, "BASS: DECK 1 OUT, DECK 2 IN") && w->pic[0].down & 4 && w->pic[1].up & 4) { bass++; if (at_ < 0 || i - at_ > 45 + 8 * 4 * 600000 / (int)g_l.d[0].bpm_x100) wrong++; }
        words |= !strcmp(w->head, "VOLUME: DECK 2 UP") ? 1 : !strcmp(w->head, "VOLUME: DECK 1 OUT, DECK 2 IN") ? 2 : 0; if (!strncmp(w->does, "Bass swaps in", 13)) words |= 4; if (!strncmp(w->does, "Deck 1 out in", 13)) words |= 8;
    }
    CHECK(calm && !louder && bands & 3 && !(bands & 12) && bands & 0xc0, "K6 in the mix: HI and MID show what is heard, back on deck 1 and in on deck 2, and no bar is over its knob (%d %d %x)", calm, louder, bands);
    CHECK(!wrong && seen == (2 | 4), "K7 the arrows say what is heard: deck 2 up, deck 1 down, never the other way (%d wrong, %d)", wrong, seen);
    CHECK(bass > 20 && words == 15, "K8 and the words: volume, the bass that goes over as it does, and what comes next (%d, %d)", bass, words);
    until(MXS_READY, 90000); go(500); until(MXS_MIX, 900000); go(4000); key(RRP_KEY_CUE, 2, 0); go(200); key(RRP_KEY_CUE, 2, 2); go(6000);
    CHECK(g_m.st == MXS_YOURS && is_mark(0, NULL, NULL) && is_mark(1, NULL, NULL) && !strcmp(g_w.does, "You control the mix") && !((g_w.pic[0].up | g_w.pic[0].down | g_w.pic[1].up | g_w.pic[1].down) & 12), "K9 the hand took over: no mark, no arrow, and it says that nothing moves by itself (%s)", g_w.does);
}

/* ---- Radio: the same engine, and nothing but its own switch ends it ---- */
static void ways(void)                           /* the two questions: auto_way.h */
{
    begin(8, "smooth", 128); make_song(&SET[0], 128, 88, 0); S.d[0].pos = 0; xrr_cfg_set("auto_change", "by hand"); xrr_cfg_set("automix", "on"); go(3000);
    CHECK(g_m.st == MXS_OFF && !xrr_automix_on(), "Y1 MANUAL twice is off, also with the old word (by hand), whatever ExtendRR.txt says of automix");
    with_shift(RRP_KEY_SYNC, 1); go(600); CHECK(xrr_automix_on() && is("auto_change", "mix") && is("automix", "on"), "Y2 SHIFT + SYNC then: MANUAL and MIX, never on without a word of what it does");
    begin(8, "smooth", 128); make_song(&SET[0], 128, 88, 0); S.d[0].pos = 0; t_fader[1] = 0; xrr_cfg_set("auto_change", "by hand"); xrr_cfg_set("radio", "on"); until(MXS_READY, 60000); go(1500);
    CHECK(g_m.st == MXS_READY && !strcmp(g_w.out, "RADIO + MANUAL") && !strcmp(g_w.head, "YOU START IT: PLAY ON DECK 2") && !g_m.problem && xrr_automix_brings() == 2 && strstr(xrr_automix_help(1), "Press PLAY on that deck"), "Y3 RADIO and MANUAL: it is loaded, a fader that is down is nobody's business, and nobody is promised the next song (%s, %s)", g_w.out, g_w.head);
    S.d[0].pos = SET[0].s.len_ms - 20000; go(40000); CHECK(!S.d[1].plays && win_up() && !strcmp(g_w.head, "SONG HAS ENDED: PLAY DECK 2") && is("radio", "on"), "Y4 the song ends: nothing starts, and the window says what to press (%s)", g_w.head);
    begin(8, "smooth", 128); make_song(&SET[0], 128, 88, 0); S.d[0].pos = 0; xrr_cfg_set("auto_change", "by hand"); xrr_cfg_set("radio", "on"); until(MXS_READY, 60000); go(1500); with_shift(RRP_KEY_SYNC, 1); go(400);
    int rows = g_w.rows, none = g_w.row == -1; uint32_t nx = g_next.id; tap(RRP_KEY_KNOB, 0, 60); go(1200); CHECK(none && g_m.st == MXS_READY && !S.d[1].plays && g_next.id == nx && g_w.row == -1, "Y4b without WAIT nothing is chosen until TURN, and a PUSH from habit does nothing");
    turn_n(6); go(200); int last = g_w.row; turn_n(-5); go(200); tap(RRP_KEY_KNOB, 0, 60); go(400);
    CHECK(rows == 6 && last == 5 && until(MXS_MIX, 20000), "Y5 MIX NOW, OTHER SONG and SETTINGS; MIX NOW mixes this once"); until(MXS_READY, 90000); go(2500); CHECK(!strncmp(g_w.head, "YOU START IT", 12) || !strncmp(t_line.right, "ENDS IN", 7) || !strncmp(t_line.right, "PLAY DECK", 9), "Y6 and then it is BY HAND again (%s)", g_w.head);
    xrr_cfg_set("auto_change", "just start"); go(1000); with_shift(RRP_KEY_SYNC, 1); go(400); int c = g_m.cur; S.d[c].pos = on(c)->s.len_ms - 9000; go(600);
    int said_ = !strcmp(g_w.out, "RADIO + START") && !strncmp(g_w.head, "NEXT SONG STARTS IN", 19) && xrr_automix_brings(); go(6000); int still = !S.d[!c].plays; go(5000);
    CHECK(said_ && still && S.d[!c].plays && !S.d[c].plays, "Y7 changed to JUST START while it runs: the next song starts when this one ends (%s, %s)", g_w.out, g_w.head);
    hold_shift(RRP_KEY_SYNC, 1, 900); go(400); CHECK(g_m.st == MXS_OFF && !auto_on(), "Y8 one switch for all of it"); with_shift(RRP_KEY_SYNC, 1); go(600); CHECK(is("radio", "on") && is("auto_change", "just start"), "Y9 and it comes back as it was");
}
static void radio(void)
{
    begin(9, "smooth", 128); make_song(&SET[0], 128, 88, 0); S.d[0].pos = 0; xrr_cfg_set("radio", "on"); go(600); t_chose[0] = t_chose[1] = 0; until(MXS_READY, 60000); go(300);
    CHECK(g_m.st == MXS_READY && t_by == 1 && !strcmp(g_w.out, "RADIO + MIX") && (strstr(g_w.head, "MIXES IN") || strstr(g_w.head, "CHANGES IN")) && xrr_automix_help(1) && !xrr_automix_help(0) && xrr_automix_deck(1), "A1 Radio on while a song plays: the next one is on the other deck, the window says RADIO, its row in the menu what it does");
    CHECK(!strncmp(g_w.foot, "SHIFT + SYNC: MIX NOW, WAIT", 27) && g_m.st == MXS_READY && is("radio", "on"), "A2 the window that came by itself says how to get the knob");
    int big = t_noted; go(14000); int far = g_m.secs > 45, one = !t_noted && t_lined, push = tap(RRP_KEY_KNOB, 0, 60), next = !strcmp(t_line.word, "Next") && !strncmp(t_line.right, "MIX IN", 6);
    CHECK(big && far && one && next && !push && !t_nots, "A3 after ten seconds it is one line, with the next song and the time to the mix, and the knob is the player's again (%s, %s)", t_line.main, t_line.right);
    for (int i = 0; i < 4000 && g_m.secs > 44; i++) go(100);
    go(300); CHECK(t_noted && !t_lined && g_m.st == MXS_READY, "A4 45 seconds before the mix the window is back");
    int mixed = until(MXS_MIX, 200000); go(5000); knob_to(RRP_KEY_CHFADER, 1, 1); go(60); knob_to(RRP_KEY_CHFADER, 1, .8f); t_fader[0] = .8f; go(1500);
    CHECK(g_m.st == MXS_MIX && !strcmp(main_text(), "Yours: fader 1") && level(0) > .78 && g_w.pic[0].mine == 8 && S.d[0].vol.now == 1, "A4b a fader is touched in its mix: that one is the hand's within a second, and it mixes on (%s)", main_text());
    key(RRP_KEY_CUE, 2, 0); go(60); key(RRP_KEY_CUE, 2, 2); go(100);
    CHECK(mixed && g_m.st == MXS_YOURS && is("radio", "on") && !strcmp(g_w.head, "YOUR MIX") && !strcmp(g_w.right, "RADIO STAYS ON"), "A5 CUE in its mix: YOUR MIX, and Radio stays on");
    for (int i = 0; i < 50; i++) { t_fader[0] = .8f - i * .016f; knob_to(RRP_KEY_CHFADER, 1, t_fader[0]); go(60); }
    t_fader[0] = 0; S.d[0].plays = S.d[0].armed = 0; key(RRP_KEY_PLAY, 1, 0); go(2000); int counts = !strncmp(g_w.right, "BACK IN", 7); t_fader[0] = 1; go(9000);
    CHECK(counts && g_m.st >= MXS_PICK && g_m.st <= MXS_READY && g_m.cur == 1 && is("radio", "on"), "A6 the old song is out: it counts down and goes on by itself (state %d)", g_m.st);
    until(MXS_READY, 60000); S.d[g_m.cur].pos = 0; go(1500); t_stale = 1; int loads = S.loads; go(1200);      /* with time enough before the mix: closer to it nothing is chosen anew */ int again = S.loads == loads + 1; until(MXS_READY, 60000); go(500);
    CHECK(again && g_m.st == MXS_READY && is("radio", "on"), "A7 a setting of its page is changed: another next song, Radio stays on");
    xrr_cfg_set("automix", "on"); go(600); int a = is("radio", "on") && g_m.st == MXS_READY && t_by == 1; xrr_cfg_set("radio", "off"); go(600); a = a && g_m.st == MXS_READY && !strcmp(g_w.out, "AUTOMIX") && t_by == 0; xrr_cfg_set("radio", "on"); xrr_cfg_set("automix", "off"); go(600);
    CHECK(a && g_m.st == MXS_READY && !strcmp(g_w.out, "RADIO + MIX") && t_by == 1, "A8 who chooses is changed while it runs, Radio, me, Radio: it runs on");
    int k = hold_shift(RRP_KEY_SYNC, 1, 900); go(400); int off = k == 2 && g_m.st == MXS_OFF && is("radio", "off") && is("automix", "off") && own_sound(); with_shift(RRP_KEY_SYNC, 1); go(400);
    CHECK(off && is("radio", "on") && is("automix", "off") && g_m.st > MXS_OFF, "A9 SHIFT + SYNC held: off, and once more: the one that was on last");
    until(MXS_READY, 60000); __atomic_store_n(&t_mods, 0, __ATOMIC_RELAXED); go(500); off = g_m.st == MXS_OFF && is("radio", "on") && !strcmp(main_text(), "All mods are off") && own_sound(); __atomic_store_n(&t_mods, 1, __ATOMIC_RELAXED); go(500);
    CHECK(off && g_m.st > MXS_OFF, "A10 both SHIFT keys (all mods off): off and it says so; with the mods it is back");
    static const unsigned ID[] = { RRP_KEY_PLAY, RRP_KEY_CUE, RRP_KEY_JOGTOUCH, RRP_KEY_SEARCHFWD, RRP_KEY_SEARCHREV, RRP_KEY_TRACKFWD, RRP_KEY_LOAD, RRP_KEY_PAD1, RRP_KEY_LOOPIN, RRP_KEY_SYNC, RRP_KEY_CUEMEMORY };
    int on = 0, went = 0, n = 0;
    for (unsigned i = 0; i < 2 * sizeof ID / sizeof *ID; i++) {
        until(MXS_READY, 90000); go(1000); for (int j = 0; j < 5 && g_m.st != MXS_READY; j++) { until(MXS_READY, 90000); go(1000); }      /* not into a mix that has just begun: that would be the hand's, A5 */
        if (S.next > 7) S.next = 1;
        unsigned ch = 1 + (i & 1); n++; tap(ID[i / 2], ch, 100); go(500); if (getenv("SHOW")) printf("INFO key 0x%x deck %u: state %d plays %d %d radio %d next %d\n", ID[i / 2], ch, g_m.st, S.d[0].plays, S.d[1].plays, is("radio", "on"), S.next); on += is("radio", "on") && g_m.st > MXS_SETUP; go(24000); went += is("radio", "on") && g_m.st != MXS_YOURS && g_m.st > MXS_SETUP;
    }
    CHECK(on == n && went == n, "A11 %d keys on either deck: Radio stays on each time, and goes on by itself (%d, %d)", n, on, went);
    begin(9, "smooth", 128); S.d[0].plays = S.d[0].armed = S.d[0].there = 0; xrr_cfg_set("radio", "on"); go(1500); int w = !strncmp(main_text(), "Press PLAY", 10) && !S.loads && g_m.problem == MXP_PLAY; key(RRP_KEY_PLAY, 1, 0); go(100); key(RRP_KEY_PLAY, 1, 2); go(6000);
    CHECK(w && S.d[0].plays && !S.d[1].plays && S.loads >= 1, "A12 no song anywhere: PLAY on an empty deck, and Radio brings the first one");
}

/* ---- SHIFT + SYNC: on; the window up and down; held: off ---- */

static int line_only(void) { return !t_noted && t_lined; }
static void begin_long(void) { begin(9, "quick", 128); for (int i = 0; i < 9; i++) make_song(&SET[i], 128 * (1 + (rf() - .5) * .06), 128, 0); S.d[0].pos = 0; go(300); }
static void ready_far(const char *what)          /* on, and the next mix is minutes away */
{
    begin_long(); xrr_cfg_set(what, "on"); until(MXS_READY, 60000); go(400);
}
static void songs_again(void) { if (S.next > 7) S.next = 1; if (!S.d[0].plays && !S.d[1].plays) { int d = S.d[0].there ? 0 : 1; if (S.d[d].there) { S.d[d].pos = 0; S.d[d].plays = S.d[d].armed = 1; } } }
static void fold(void)
{
    begin(9, "quick", 128); xrr_cfg_set("automix", "on"); go(300); begin_long();      /* Automix is the one that was on last */
    with_shift(RRP_KEY_SYNC, 2); go(3000); int first = win_up(), far = until(MXS_READY, 60000); go(500); far &= g_m.secs > 60; go(30000); far &= win_up() && g_hand; with_shift(RRP_KEY_SYNC, 1); go(300);
    CHECK(first && far && line_only() && !g_hand && !strcmp(t_line.sign, "AUTOMIX") && t_line.on == 1 && !strcmp(t_line.key, "SHIFT + SYNC: open") && tap(RRP_KEY_KNOB, 0, 60) == 0, "S1 SHIFT + SYNC on deck 2: on, the window, and it stays; SHIFT + SYNC: the line with its key, and the knob is the player's");
    int k = with_shift(RRP_KEY_SYNC, 1), told = 0; for (int i = 0; i < 125; i++) { go(100); told += !strcmp(g_w.side, "BACK: back"); }
    CHECK(told > 20 && told < 70 && g_w.rows, "S2a while the rows have the foot, the line above says every few seconds what takes the window away (%d of 125)", told); int out = g_w.rows == 7 && !strcmp(g_w.out, "AUTOMIX"); uint32_t was = g_next.id; turn_by(1); go(100); int p = tap(RRP_KEY_KNOB, 0, 60); go(1500);
    CHECK(k == 2 && win_up() && out && is("automix", "on") && p == 2 && g_next.id != was, "S2 SHIFT + SYNC: the window is up, and the knob is its own; still on");
    until(MXS_READY, 60000); go(3000); int a = win_up(), turned_ = turn_by(1); go(30000); int c = win_up() && turn_by(-1); with_shift(RRP_KEY_SYNC, 2); go(300);
    if (getenv("SHOW")) printf("S3 a %d t %d c %d line %d st %d hand %d away %d row %d\n", a, turned_, c, line_only(), g_m.st, g_hand, g_away, g_row);
    CHECK(a && turned_ && c && line_only() && !turn_by(1), "S3 what a button opened stays until a button closes it; then turning is the player's zoom again");
    go(400); with_shift(RRP_KEY_SYNC, 1); go(600); a = win_up(); with_shift(RRP_KEY_SYNC, 2); go(300); c = line_only() && tap(RRP_KEY_KNOB, 0, 60) == 0; int cur = g_m.cur, seen = 0, mixed = 0, says = 0;
    if (getenv("SHOW")) printf("S4 a %d c %d hand %d away %d up %d\n", a, c, g_hand, g_away, win_up());
    S.d[cur].pos = SET[0].s.len_ms * .5;
    for (int i = 0; i < 4000 && g_m.cur == cur && g_m.st; i++) { go(100); seen += win_up(); mixed |= g_m.st == MXS_MIX; says |= g_m.st == MXS_MIX && !strcmp(t_line.main, "Mixing") && strstr(t_line.right, " LEFT"); }
    CHECK(a && c && !seen && mixed && says && g_m.cur != cur && is("automix", "on"), "S4 put away by hand: it stays away through the whole mix, the line says Mixing and for how long (%d)", seen);
    until(MXS_READY, 60000); go(1000); a = line_only(); for (int i = 0; i < 6000 && g_m.st == MXS_READY && g_m.secs > 44; i++) go(100);
    go(300); CHECK(a && win_up() && g_m.st == MXS_READY, "S5 with the next song it comes up by itself again, 45 seconds before its mix");
    until(MXS_MIX, 90000); go(3000); a = win_up(); k = with_shift(RRP_KEY_SYNC, 1); go(300); c = line_only() && g_m.st == MXS_MIX; go(700); with_shift(RRP_KEY_SYNC, 2); go(300);
    CHECK(a && k == 2 && c && win_up() && g_m.st == MXS_MIX, "S6 in the middle of a mix: away and back, the mix goes on, it is no touch");
    ready_far("automix"); with_shift(RRP_KEY_SYNC, 1); go(600); with_shift(RRP_KEY_SYNC, 1); go(12000); t_fader[1] = .2f; go(600); a = win_up() && !strcmp(g_w.head, "FADER 2 IS DOWN"); go(11000); c = line_only() && t_line.on == 2 && !strcmp(t_line.main, "Fader 2 is down"); t_fader[1] = 1; go(500);
    CHECK(a && c && line_only(), "S7 put away, then something is wrong: it comes up to say it, and folds again");
    key(RRP_KEY_PLAY, 1, 0); S.d[0].plays = S.d[0].armed = 1; go(300); key(RRP_KEY_PLAY, 1, 2); c = g_m.st == MXS_YOURS && line_only(); a = tap(RRP_KEY_KNOB, 0, 60) == 0; with_shift(RRP_KEY_SYNC, 1); go(300);
    if (getenv("SHOW")) printf("S8 c %d a %d up %d head %s st %d hand %d wait %d\n", c, a, win_up(), g_w.head, g_m.st, g_hand, g_m.wait);
    CHECK(c && a && win_up() && (!strcmp(g_w.head, "YOUR MIX") || g_m.wait) && tap(RRP_KEY_KNOB, 0, 60) == 2, "S8 put away, then YOUR MIX: the line says it, SHIFT + SYNC opens it and PUSH carries on");

    /* TRACK MARK, as platform/panels.c calls it */
    ready_far("automix"); a = win_up() && panel_up() == 1; panel_hide(); c = panel_up() == 0; go(300); c &= line_only() && tap(RRP_KEY_KNOB, 0, 60) == 0; go(20000); c &= line_only() && panel_up() == 0;
    panel_show(); k = panel_up() == 1; go(300); CHECK(a && c && k && win_up() && turn_by(1) && is("automix", "on"), "S9a TRACK MARK hides the window, Automix goes on; again: it is back, with the knob");
    go(30000); a = win_up() && panel_up() == 1; with_shift(RRP_KEY_SYNC, 1); go(300); c = line_only() && panel_up() == -1; ready_far("automix"); go(12000); k = line_only() && panel_up() == -1;
    t_menu = 1; go(300); t_menu = 0; go(300); k &= panel_up() == -1; CHECK(a && c && k, "S9b put away with SHIFT + SYNC, or gone to the line by itself: TRACK MARK is not ours, it opens the settings line as always");
    hold_shift(RRP_KEY_SYNC, 1, 900); go(8000); a = panel_up() == -1; panel_show(); go(300); a &= !t_noted; xrr_cfg_set("automix", "on"); go(300); CHECK(a && !g_hand, "S9c off: nothing to show, and an old press does nothing later");

    /* long: off, wherever it is, and never by a short one */
    static const int V[] = { -1, 1, 4, 3 }; int off = 0, n = 0, bar_ = 0, late = 0;
    for (int radio_ = 0; radio_ < 2; radio_++) for (int v = 0; v < 4; v++) for (int how = 0; how < 6; how++) {
        ready_far(radio_ ? "radio" : "automix"); t_view = V[v]; unsigned ch = 1 + (unsigned)(n & 1); n++;
        if (how == 1) go(12000);                                     /* 0 window, 1 line, 2 mix, 3 YOUR MIX, 4 menu, 5 a list */
        if (how == 2) { S.d[0].pos = SET[0].s.len_ms * .5; until(MXS_MIX, 400000); go(3000); }
        if (how == 3) { key(RRP_KEY_CUE, 1, 0); go(60); key(RRP_KEY_CUE, 1, 2); go(200); }
        if (how == 4) t_menu = 1;
        if (how == 5) t_screen = 0;
        go(300); key(RRP_KEY_SHIFT, ch, 0); go(150); int kept = key(RRP_KEY_SYNC, ch, 0); go(500);
        int on_ = is(radio_ ? "radio" : "automix", "on"), h = line_only() ? t_line.hold : g_w.hold; int b_ = how > 3 || (h > 300 && h < 1000); bar_ += b_; if (!b_) printf("INFO no bar: radio %d view %d how %d hold %d %d state %d line %d\n", radio_, V[v], how, g_w.hold, t_line.hold, g_m.st, line_only());
        go(400); int gone_ = is("automix", "off") && is("radio", "off") && (g_m.st == MXS_OFF || g_m.st == MXS_LEAVE); go(rn(0, 1500)); kept += key(RRP_KEY_SYNC, ch, 2); go(50); key(RRP_KEY_SHIFT, ch, 2); go(1500);
        off += on_ && gone_ && kept == 2; late += is("automix", "on") || is("radio", "on"); t_menu = 0; t_screen = 1; t_view = -1;
        if (!(on_ && gone_ && kept == 2)) printf("INFO not off: radio %d view %d how %d on %d gone %d kept %d state %d\n", radio_, V[v], how, on_, gone_, kept, g_m.st);
    }
    CHECK(off == n && !late && bar_ == n, "S9 held for 0.8 s: off while it is still down, and a bar fills until then; Automix and Radio, 4 screens, window, line, mix, YOUR MIX, menu, list, both decks (%d of %d, %d bars)", off, n, bar_);
    ready_far("automix"); with_shift(RRP_KEY_SYNC, 1); go(600); key(RRP_KEY_SHIFT, 1, 0); key(RRP_KEY_SYNC, 1, 0); go(300); key(RRP_KEY_SHIFT, 1, 2); go(3000); a = is("automix", "on") && !g_w.hold; k = win_up(); key(RRP_KEY_SYNC, 1, 2); go(300); c = win_up() == k && is("automix", "on");
    key(RRP_KEY_SHIFT, 1, 0); key(RRP_KEY_SYNC, 1, 0); go(200); key(RRP_KEY_SHIFT, 1, 2); go(100); key(RRP_KEY_SYNC, 1, 2); go(300);
    CHECK(a && c && win_up() != k && is("automix", "on"), "S10 SHIFT let go first: never off; a short one still is the window");
    key(RRP_KEY_SHIFT, 2, 0); key(RRP_KEY_SYNC, 2, 0); go(100); key(RRP_KEY_SHIFT, 2, 2); go(600); a = hold_shift(RRP_KEY_SYNC, 1, 900); go(300); CHECK(a == 2 && is("automix", "off"), "S11 a SYNC whose release never came does not stand in the way of switching off"); key(RRP_KEY_SYNC, 2, 2);
    begin_long(); with_shift(RRP_KEY_SYNC, 1); go(120); with_shift(RRP_KEY_SYNC, 1); go(3000); CHECK(is("automix", "on") && win_up(), "S12 a double press while it is off: on, and the window stays up");
    k = win_up(); with_shift(RRP_KEY_SYNC, 1); go(90); with_shift(RRP_KEY_SYNC, 1); go(400); a = win_up() != k; key(RRP_KEY_SHIFT, 1, 0); key(RRP_KEY_SYNC, 1, 0); go(60); key(RRP_KEY_SYNC, 2, 0); go(60); key(RRP_KEY_SYNC, 1, 2); go(30); key(RRP_KEY_SYNC, 2, 2); key(RRP_KEY_SHIFT, 1, 2); go(400);
    if (getenv("SHOW")) printf("S13 a %d k %d up %d hand %d st %d\n", a, k, win_up(), g_hand, g_m.st);
    CHECK(a && win_up() == k && is("automix", "on"), "S13 a double press while it is on is one, and so are both decks' SYNC together");
    ready_far("automix"); a = win_up(); for (int i = 0; i < 700 && win_up(); i++) go(20);
    with_shift(RRP_KEY_SYNC, 1); go(300); CHECK(a && line_only() && g_away, "S14 pressed to put it away just as it folds by itself: it stays away");
    t_menu = 1; go(400); k = with_shift(RRP_KEY_SYNC, 1); go(400); t_menu = 0; go(400); CHECK(k == 2 && line_only() && is("automix", "on"), "S15 a short one under the menu does nothing");
    k = key(RRP_KEY_SYNC, 1, 0); go(30); key(RRP_KEY_SHIFT, 1, 0); go(1200); k += key(RRP_KEY_SYNC, 1, 2); key(RRP_KEY_SHIFT, 1, 2); go(300); CHECK(!k && is("automix", "on"), "S16 SYNC alone, SHIFT only afterwards: the player's, however long");

    /* at any moment, in any order */
    ready_far("radio"); int bad = 0, st[10] = { 0 };
    for (int i = 0; i < 3000; i++) {
        unsigned ch = (unsigned)rn(1, 2), sh = (unsigned)rn(1, 2); int first_ = rn(0, 1); songs_again(); if (rn(0, 60) == 0) S.d[g_m.cur].pos = S.d[g_m.cur].pos + 60000;
        if (rn(0, 9)) key(RRP_KEY_SHIFT, sh, 0); else first_ = 2;
        key(RRP_KEY_SYNC, ch, 0); st[g_m.st]++; go(rn(10, 700));
        if (first_ == 1) { key(RRP_KEY_SHIFT, sh, 2); go(rn(0, 900)); }
        key(RRP_KEY_SYNC, ch, 2); if (!first_) { go(rn(0, 100)); key(RRP_KEY_SHIFT, sh, 2); }
        go(rn(0, 4) ? rn(20, 500) : rn(500, 9000)); if (rn(0, 5) == 0) { key(RRP_KEY_KNOB, 0, 0); go(60); key(RRP_KEY_KNOB, 0, 2); }
        if (is("radio", "off") && g_gone != MXO_LAST && g_gone != MXO_LOAD && g_gone != MXO_START) { bad++; printf("INFO off by a short one, press %d\n", i); }
        if (is("radio", "off")) { xrr_cfg_set("radio", "on"); go(1000); }
    }
    CHECK(!bad && st[MXS_READY] > 200 && st[MXS_MIX] > 50, "S17 3,000 short presses at any moment, SHIFT first or last or not at all: none switches it off (%d ready, %d mixing, %d yours)", st[MXS_READY], st[MXS_MIX], st[MXS_YOURS]);
}

/* ---- threads ---- */
static volatile int t_end; static unsigned t_seen;
static void *key_thread(void *a)
{
    static const unsigned ID[] = { RRP_KEY_CHFADER, RRP_KEY_EQLOW, RRP_KEY_TEMPO, RRP_KEY_CROSSFADER, RRP_KEY_PLAY, RRP_KEY_JOGTOUCH, RRP_KEY_KNOB, RRP_KEY_KNOB, RRP_KEY_KNOB, RRP_KEY_BACK, RRP_KEY_SYNC, RRP_KEY_LOAD, RRP_KEY_JOG };
    uint32_t r = 77; long was = 0, wait = 0; (void)a;
    while (!__atomic_load_n(&t_end, __ATOMIC_ACQUIRE)) {
        long now = xrr_now_ms(); uint8_t b[40] = { 0 };
        if (now - was < wait) { sched_yield(); continue; }
        was = now; r = r * 1664525u + 1013904223u; wait = (r >> 9) % 4 ? 1500 : 60000;          /* some mixes get through */
        unsigned id = ID[(r >> 8) % 13], ch = 1 + (r >> 16) % 2, sh = (r >> 20) % 3 == 0; float v = (float)((r >> 12) % 1000) / 1000; memcpy(b + 16, &v, 4);
        if (id <= RRP_KEY_TEMPO && id != RRP_KEY_TEMPO && (r >> 24) % 8) id = RRP_KEY_KNOB;              /* mostly: carry on */
        if (sh) t_claim(RRP_KEY_SHIFT, 1, 0, b);
        if (id == RRP_KEY_CHFADER || id == RRP_KEY_EQLOW || id == RRP_KEY_TEMPO || id == RRP_KEY_CROSSFADER) { t_claim(id, ch, 5, b); t_sub(id, ch, 5, b); }
        else { t_claim(id, ch, id == RRP_KEY_JOG ? 4 : 0, b); for (long t = xrr_now_ms(); xrr_now_ms() - t < (int)(r >> 22) % 900 && !__atomic_load_n(&t_end, __ATOMIC_ACQUIRE); ) sched_yield(); if (id != RRP_KEY_JOG) t_claim(id, ch, 2, b); }
        if (sh) t_claim(RRP_KEY_SHIFT, 1, 2, b);
    }
    return NULL;
}
static void *menu_thread(void *a)                /* the menu draws the window, asks for the help line and changes settings; others ask who has the decks */
{
    unsigned n = 0; (void)a;
    while (!__atomic_load_n(&t_end, __ATOMIC_ACQUIRE)) {
        const char *h = xrr_automix_help((int)(n & 1)); t_seen += (h ? strlen(h) : 0) + (unsigned)xrr_automix_deck(0) + (unsigned)xrr_automix_on() + (unsigned)(panel_up() + 1); if (!(n & 1023)) { if (n & 1024) panel_hide(); else panel_show(); }
        draw();
        n++; if (n % 60 == 0) xrr_cfg_set("automix", "on"); if (n % 200 == 0) xrr_cfg_set("automix_style", n % 400 ? "cut" : "quick"); if (n % 1100 == 0) xrr_cfg_set("radio", "on");
        __atomic_store_n(&t_menu, n % 90 > 85, __ATOMIC_RELAXED); usleep(300);
    }
    return NULL;
}
static void threads(void)
{
    pthread_t a, b; begin(60, "quick", 125); xrr_cfg_set("automix", "on");
    pthread_create(&a, NULL, key_thread, NULL); pthread_create(&b, NULL, menu_thread, NULL);
    int yours_n = 0, mixes = 0, last = 0;
    int i = 0; for (; i < 30000 || ((yours_n < 6 || mixes < 4) && i < 400000); i++) {
        go(100); if (g_m.st == MXS_YOURS && last != MXS_YOURS) yours_n++; if (g_m.st == MXS_MIX && last != MXS_MIX) mixes++; last = g_m.st;
        if (S.next > 50) S.next = 1;
        if (!S.d[0].plays && !S.d[1].plays) { int d = S.d[0].there ? 0 : 1; if (S.d[d].there) { S.d[d].pos = 0; S.d[d].plays = S.d[d].armed = 1; } }        /* somebody presses PLAY */
    }
    __atomic_store_n(&t_end, 1, __ATOMIC_RELEASE); pthread_join(a, NULL); pthread_join(b, NULL);
    xrr_cfg_set("radio", "off"); xrr_cfg_set("automix", "off"); go(20000);
    CHECK(yours_n > 5 && mixes > 2 && g_m.st == MXS_OFF && own_sound() && !t_other, "T1 %d minutes with keys, menu and settings at any moment: %d mixes, %d times the hand's; afterwards off and the player's own sound", i / 600, mixes, yours_n);
}
int main(void)
{
    sim_new(SET, 1, 0); S.t = 5000; g_p = (struct mx_port){ do_load, do_asked, do_play, do_fade, do_heard, do_tempo, do_home, do_slider, do_say, do_tone, do_echo, do_loose, NULL }; keys_folds(panel_hide); keys_start();        /* xrr_automix_start without its thread */
    evening(); hands(); keys(); others(); shows(); radio(); ways(); fold(); loads_by_hand(); sync_off(); threads();
    int fine = automix_init(); t_bad = 0x27794c; int bad = automix_init(); int on = xrr_automix_start();
    CHECK(!fine && on == -1 && bad == -1 && !g_ready && logged("AUTOMIX_REFUSED 0x27794c") && !strcmp(xrr_automix_help(0), "Not on this firmware") && !strcmp(xrr_automix_help(1), "Not on this firmware"), "R1 one word of the player is not the known one: refused, nothing starts, the menu says so");
    for (int i = 0; i < 2 * (int)(sizeof BRIEF / sizeof *BRIEF); i++) {      /* also what did not come up on the line today */
        static const char *const SIGN[] = { "AUTOMIX", "RADIO" }; int w = ui_text_w(&UI_S, BRIEF[i / 2]), room = 260 - ui_text_w(&UI_S, SIGN[i % 2]) - 12 - UI_GAP - 6;
        if (w > room) { t_long++; printf("INFO %d px too long for the line: %s \"%s\"\n", w - room, SIGN[i % 2], BRIEF[i / 2]); }
    }
    CHECK(!t_cut && !t_wide && !t_long && !t_dash, "W1 everything it says fits in the window and in the line (%d texts)", t_saids);
    if (getenv("SHOW")) for (int i = 0; i < t_saids; i++) printf("     %s\n", t_said[i]);
    if (getenv("SHOW")) for (int i = 0; i < t_logs && i < 80; i++) printf("  L  %s\n", t_log[i]);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
