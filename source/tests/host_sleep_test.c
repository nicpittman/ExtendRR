/* host_sleep_test.c -- ExtendRR: host test of src/mods/sleep/sleep.c, Auto screen off: when the screen goes black, what keeps it on, what
 * brings it back, and which move of a knob is a hand.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player, the display and the sounds are numbers here; tests/harness_sleep.c has the player's own timers and the plane. The poll thread is
 * this one: tick() moves the clock on and looks, four times a second as the core does.
 */
#include "host.h"
#include "../src/platform/display.h"
static int t_mods = 1, t_play, t_runs, t_box, t_up, t_who_n, t_blacks, t_no_plane, t_dims, t_wakes, t_anew, t_stand, t_timer, t_no_mgr, t_line, t_film, t_dark, t_shows, t_quiet;
static const char *t_no, *t_who = "", *t_deep_set, *t_power; static char t_set[16];
static int t_rec, t_led_install, t_lights_on, t_lights_off, t_deep_on;
int xrr_leds_install(void) { return t_led_install; }
void xrr_led_tick_subscribe(xrr_led_tick_fn f) { (void)f; }
int mock_sleep_lights(int on) { if (on && t_led_install) return -1; if (on && !t_deep_on) t_lights_on++; else if (!on && t_deep_on) t_lights_off++; t_deep_on = on; return 0; }
static int t_out(void); int mock_sleep_dark(void) { return t_out(); }
static int t_lamps, t_kept; void mock_lamps_keep(int on) { t_kept = on; }
static xrr_onkey_fn t_claim; int xrr_onkey_claim(xrr_onkey_fn f) { t_claim = f; return 0; }
#define xrr_sleep_lamps_keep mock_lamps_keep
int mock_sleep_lamps(int on) { if (on && t_led_install) return -1; __atomic_store_n(&t_lamps, on, __ATOMIC_RELEASE); return 0; }      /* from two threads, as the real one */
#define xrr_sleep_lights mock_sleep_lights
#define xrr_sleep_lamps mock_sleep_lamps
static int t_out(void) { return __atomic_load_n(&t_lamps, __ATOMIC_ACQUIRE); }
#define xrr_sleep_dark mock_sleep_dark
int rrp_stock_records(void) { return t_rec; }
static int t_usb[2];
int rrp_media_state(int kind) { return kind == 2 || kind == 3 ? t_usb[kind - 2] : 0; }
static int t_stick = 1; static long t_left;                /* no stick in = the player's 20 minutes run: so many ms are left */
static xrr_onkey_watch_fn t_key;
int xrr_mods_on(void) { return __atomic_load_n(&t_mods, __ATOMIC_SEQ_CST); }
static const char *t_aurora = "off", *t_light, *t_picture; static char t_named[16]; static int t_lit, t_lights, t_nolight; static int t_pic, t_pics, t_pic_no, t_pic_hid, t_pic_ends;
int xrr_cfg(const char *k, char *o, size_t n)
{
    if (!strcmp(k, "saver_light") && t_light) { snprintf(o, n, "%s", t_light); return 1; }
    if (!strcmp(k, "saver_picture") && t_picture) { snprintf(o, n, "%s", t_picture); return 1; }
    if (!strcmp(k, "saver_time") && t_aurora) { snprintf(o, n, "%s", t_aurora); return 1; }
    if (!strcmp(k, "custom_sleep") && t_deep_set) { snprintf(o, n, "%s", t_deep_set); return 1; }
    if (!strcmp(k, "stock_power_off") && t_power) { snprintf(o, n, "%s", t_power); return 1; }
    if (strcmp(k, "screen_off") || !t_set[0]) return 0;
    snprintf(o, n, "%s", t_set); return 1;
}
/* the picture before black (sleep_pic.c): numbers too */
int sleep_pic_start(const char *name) { snprintf(t_named, sizeof t_named, "%s", name); if (t_pic_no) return -1; t_pics++; __atomic_store_n(&t_pic, 1, __ATOMIC_SEQ_CST); return 0; }
int sleep_pic_asked(void) { return __atomic_load_n(&t_pic, __ATOMIC_SEQ_CST); }
int sleep_pic_shows(void) { return sleep_pic_asked() && !t_pic_hid; }
int sleep_pic_end(void) { const int was = __atomic_exchange_n(&t_pic, 0, __ATOMIC_SEQ_CST); t_pic_ends += was; return was; }
int xrr_onkey_install(void) { return 0; }
void xrr_onkey_touch(xrr_onkey_watch_fn f) { t_key = f; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_master_runs(int who) { return t_runs == who + 1; }
int xrr_deckc_plays(void) { return t_play; }
static int t_mix; int xrr_automix_on(void) { return t_mix; }
#include "../src/ask/dc_line.h"
static int t_four; int xrr_decks(void) { return t_four ? 4 : 2; }
int xrr_xdeck(int d, struct xdeck *o) { memset(o, 0, sizeof *o); o->loaded = o->playing = d == 3 && t_four == 2; return d < xrr_decks(); }
int ts_box_runs(void) { return t_box; }
const char *xrr_saver_no(void) { return t_no; }
int rrp_fb1_black(void) { t_blacks++; if (t_no_plane) return -1; __atomic_store_n(&t_up, 1, __ATOMIC_SEQ_CST); return 0; }
int rrp_fb1_black_up(void) { return __atomic_load_n(&t_up, __ATOMIC_SEQ_CST); }
int rrp_fb1_black_end(void) { return __atomic_exchange_n(&t_up, 0, __ATOMIC_SEQ_CST); }
int rrp_fb1_show(const rrp_view *v) { t_shows++; if (!t_quiet) __atomic_store_n(&t_up, 0, __ATOMIC_SEQ_CST); return 0; }
void rrp_fb1_curtain_who(char *o, int n) { snprintf(o, (size_t)n, "%s", t_who); }
int rrp_stock_line(void) { return t_line; } int rrp_stock_box(void) { return 0; } int rrp_stock_deck_message(int d) { (void)d; return 0; }
#include "../src/platform/awake.h"
int rrp_awake_anew(int which) { t_anew += which & RRP_SAVER ? 1 : 0; t_stand += which == (RRP_SAVER | RRP_STANDBY) ? 1 : 0; if (which & RRP_STANDBY && !t_stick) t_left = 1200000; return t_stick ? which & RRP_SAVER : which; }
int rrp_kept_awake(void) { return t_film; }
int rrp_saver_look(struct rrp_saver *s) { s->runs = t_timer; s->may = !t_no; return t_no_mgr ? -1 : 0; }
int rrp_saver_dim(void) { t_dims++; t_timer = 0; __atomic_store_n(&t_dark, 1, __ATOMIC_SEQ_CST); return 0; }
int rrp_light(int step) { if (t_nolight) return -1; __atomic_store_n(&t_lit, step, __ATOMIC_SEQ_CST); __atomic_add_fetch(&t_lights, 1, __ATOMIC_SEQ_CST); return 0; }
int rrp_saver_wake(void) { __atomic_add_fetch(&t_wakes, 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_dark, 0, __ATOMIC_SEQ_CST); return 0; }
#include "../src/mods/sleep/sleep.c"

/* without a stick: so many seconds, a tick each; returned: after how many the player switched itself off, 0 = it did not */
static int out(int s) { t_stick = 0; for (int i = 1; i <= s; i++) { t_left -= 1000; if (t_left <= 0) { t_stick = 1; t_left = 1200000; return i; } later(1000); sleep_poll(); } return 0; }
static void in(void) { t_stick = 1; t_left = 1200000; later(1000); sleep_poll(); }
static void tick(int s) { for (int i = 0; i < s * 4; i++) { later(250); sleep_poll(); } }
static void key(unsigned id, unsigned ch, unsigned op, int v) { uint8_t b[24] = { 0 }; memcpy(b + 12, &v, 4); t_key(id, ch, op, b); }
static int dark(void) { return GET(g_black) && rrp_fb1_black_up(); }
static int back(int ms) { for (int i = 0; i < ms && (GET(g_black) || __atomic_load_n(&t_dark, __ATOMIC_SEQ_CST)); i++) usleep(1000); return !GET(g_black) && !rrp_fb1_black_up() && !__atomic_load_n(&t_dark, __ATOMIC_SEQ_CST); }
static void set(const char *v) { snprintf(t_set, sizeof t_set, "%s", v); tick(1); }
static void hand(void) { key(RRP_KEY_PLAY, 1, 0, 0); }
#include "host_sleep_keep_cases.h"
#include "../src/core/shipped.h"
static const char *ships(const char *k) { for (unsigned i = 0; i < sizeof SHIPPED / sizeof *SHIPPED; i++) if (!strcmp(SHIPPED[i].key, k)) return SHIPPED[i].is; return NULL; }

int main(void)
{
    sleep_init(); sleep_poll();
    tick(7200);
    CHECK(!t_blacks && !t_dims && !t_anew && !t_stand, "SL1 without the setting: two hours, and nothing of the player's is touched");
    set("stock"); tick(7200);
    CHECK(!t_blacks && !t_dims && !t_anew && !t_stand, "SL2 STOCK: the same");
    t_runs = XRR_MASTER_GROOVE + 1; tick(100);
    CHECK(!t_blacks && t_anew >= 4 && t_anew <= 7 && t_stand == t_anew, "SL3 STOCK, the Groovebox is heard: the player's screen saver and its power off begin anew, every 20 seconds");
    t_runs = 0; t_anew = t_stand = 0; tick(100); CHECK(!t_anew && !t_stand, "SL4 and no more once it is silent");
    t_play = 1; tick(30); CHECK(t_anew && t_stand, "SL5 the same for Deck 3"); t_play = 0;
    t_four = 1; tick(30); t_anew = t_stand = 0; tick(30); CHECK(!t_anew && !t_stand && !xrr_ours_heard(), "SL5b Deck 4 is there and silent: nothing"); t_four = 2; tick(30); CHECK(t_anew && t_stand && !strcmp(xrr_ours_heard(), "Deck 4"), "SL5c Deck 4 plays alone: the player does not switch itself off"); t_four = 0; tick(30); t_anew = t_stand = 0;

    set("off"); t_anew = t_stand = 0; tick(100);
    CHECK(t_anew >= 99 && !t_stand && !t_blacks, "SL6 OFF: the player's own screen saver never gets there, its power off is left alone");

    set("5 min"); t_anew = 0; hand(); tick(295);
    CHECK(!t_blacks && t_anew >= 290, "SL7 5 MIN: not before, and the player's own does not come alone");
    tick(8); CHECK(dark() && t_blacks == 1 && t_dims == 1 && log_has("SLEEP the screen goes off after 300 s"), "SL8 then it is black, and the light goes down");
    tick(20); CHECK(dark() && t_dims == 1, "SL9 it stays so");
    hand(); CHECK(back(1000) && t_wakes == 1 && log_has("SLEEP the screen is back after 2"), "SL10 a button: all of it is back without the poll thread");
    tick(290); CHECK(!dark(), "SL11 and the time runs from there"); tick(20); CHECK(dark(), "SL12 black again");

    for (int i = 0; i < 40; i++) { key(0x4405, 1, RRP_OP_ANALOG, 500 + i % 3); key(RRP_KEY_TEMPO, 2, RRP_OP_ANALOG, 8000 + 40 * (i % 3)); t_timer = 1; tick(1); }
    CHECK(dark() && t_dims >= 40 && t_wakes == 1, "SL13 knobs that tremble by two steps: it stays black, and the light goes down again each time the player brings it back");
    key(RRP_KEY_JOG, 1, RRP_OP_TURN, 1); key(RRP_KEY_JOG, 1, RRP_OP_TURN, -1); key(RRP_KEY_JOG, 1, RRP_OP_TURN, 0); usleep(100000); CHECK(dark(), "SL14 a jog wheel that rocks by one step: no hand");
    key(0x4405, 1, RRP_OP_ANALOG, 512); CHECK(back(1000), "SL15 the same knob, turned by a hand");
    tick(301); CHECK(dark(), "SL16 black"); for (int i = 0; i < 3; i++) key(RRP_KEY_JOG, 1, RRP_OP_TURN, 1); CHECK(back(1000), "SL17 a wheel that is turned");
    { const long t0 = xrr_now_ms(); CHECK(!xrr_sleep_woken_by(t0 + 5000), "SL17b both SHIFT much later: the usual thing"); tick(301); key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, 1); const long both = xrr_now_ms(); CHECK(back(1000) && xrr_sleep_woken_by(both), "SL17c one SHIFT wakes the screen, and both held from then on do only that");
      key(RRP_KEY_SHIFT, 1, RRP_OP_UP, 0); tick(5); key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, 1); CHECK(!xrr_sleep_woken_by(xrr_now_ms()), "SL17d five seconds later on the lit screen: mods off and on as ever"); key(RRP_KEY_SHIFT, 1, RRP_OP_UP, 0); hand(); }
    tick(301); key(RRP_KEY_TEMPO, 2, RRP_OP_ANALOG, 8300); CHECK(back(1000), "SL18 the TEMPO slider, moved");
    tick(301); key(RRP_KEY_KNOB, 0, RRP_OP_TURN, -1); CHECK(back(1000), "SL19 one step of the big knob");
    { int n = t_blacks; for (int i = 0; i < 40; i++) { for (int k = 0; k < 9; k++) key(0x4405, 1, RRP_OP_ANALOG, 512 + (i * 9 + k) % 2); tick(30); } CHECK(t_blacks == n + 1 && dark(), "SL20 a trembling knob does not hold the time up either"); hand(); back(1000); }

    static const char *const WHY[XRR_MASTER_N] = { "Instant Sample", "a sample", "a clip", "the Groovebox", "a film", "a test" };
    int n = t_blacks, ok = 1; later(61000);
    for (int i = 0; i < XRR_MASTER_N; i++) { t_runs = i + 1; tick(400); char w[80]; snprintf(w, sizeof w, "SLEEP stays on: %s", WHY[i]); ok &= log_has(w); } t_runs = 0;
    CHECK(t_blacks == n && ok, "SL21 no black screen while a sample, a clip, the Groovebox or a film is heard, or a test works on the sound, and the log says which");
    t_play = 1; tick(400); t_play = 0; t_film = 1; tick(400); t_film = 0; t_box = 1; tick(400); t_box = 0; t_no = "a deck plays, loads or is held"; tick(400);
    CHECK(t_blacks == n, "SL22 nor while Deck 3 plays, a film without sound, a test, or the player itself says no");
    t_no = NULL; t_no_mgr = 1; tick(400); t_no_mgr = 0; CHECK(t_blacks == n, "SL23 nor when the player cannot be asked");
    tick(290); CHECK(t_blacks == n, "SL24 the time runs from the end of it"); tick(20); CHECK(dark(), "SL25 and then it comes");
    t_no = "a deck plays, loads or is held"; tick(2); CHECK(back(10) && log_has("a deck plays"), "SL26 something begins to play while it is black: back"); t_no = NULL;
    tick(302); CHECK(dark(), "SL27 black"); t_line = 205; sleep_poll(); CHECK(back(10) && log_has("the player has something to say"), "SL28 a message of the player's: back");
    tick(302); CHECK(dark(), "SL29 the same message still there: it does not hold it up"); t_line = 0; tick(2); CHECK(dark(), "SL30 nor does it bring it back when it goes");
    t_who = "a warning: SLOW STICK"; rrp_fb1_black_end(); CHECK(back(1000) && log_has("a warning: SLOW STICK"), "SL31 a warning takes the picture away: the light comes back too, and the log says who"); t_who = "";
    tick(302); CHECK(dark(), "SL32 black"); __atomic_store_n(&t_mods, 0, __ATOMIC_SEQ_CST); CHECK(back(1000) && log_has("all mods off"), "SL33 all mods off: back"); t_anew = 0; n = t_blacks; tick(400); CHECK(t_blacks == n && !t_anew, "SL34 and then nothing is done"); __atomic_store_n(&t_mods, 1, __ATOMIC_SEQ_CST);
    tick(302); CHECK(dark(), "SL35 on again"); set("stock"); CHECK(back(10), "SL36 STOCK chosen while it is black: back");
    set("1 min"); hand(); t_no_plane = 1; tick(62); CHECK(GET(g_black) && !rrp_fb1_black_up() && t_dark && log_has("no place for the black picture"), "SL37 no plane: the light goes down all the same"); hand(); CHECK(back(1000), "SL38 and comes back"); t_no_plane = 0;
    set("rubbish"); n = t_blacks; tick(400); CHECK(t_blacks == n, "SL39 a word that is none: as STOCK");
    /* the northern lights before it */
    #define PIC sleep_pic_asked()
    t_aurora = NULL; set("1 min"); hand(); tick(58); CHECK(!PIC && !GET(g_black), "SP1 not before the minute"); n = t_blacks; const int dims = t_dims; tick(5);
    CHECK(PIC && !GET(g_black) && t_blacks == n && t_dims == dims && log_has("SLEEP the screen saver after 60 s without a touch: aurora, light 2") && t_lit == 2 && !strcmp(t_named, "aurora"), "SP2 then the picture, not black; without a line AURORA, at light 2");
    tick(3590); CHECK(PIC && !GET(g_black) && t_dims == dims && xrr_sleep_covers() == 2, "SP3 an hour without a line in ExtendRR.txt"); tick(12); CHECK(dark() && !PIC && t_dims > dims && xrr_sleep_covers() == 1, "SP4 then black, and the picture is gone under it");
    hand(); CHECK(back(1000) && !xrr_sleep_covers(), "SP5 a touch: back"); t_aurora = "2 min"; tick(63); CHECK(PIC, "SP6 again"); hand(); CHECK(!PIC, "SP6 a touch ends it at once, on the key thread"); tick(2);
    CHECK(!GET(g_black) && log_has("a touch") && !GET(g_pic), "SP6 nothing goes black then"); tick(50); CHECK(!PIC, "SP7 the time runs from the touch"); tick(12); CHECK(PIC, "SP7 and it comes again");
    t_no = "a deck plays, loads or is held"; tick(2); CHECK(!PIC && !GET(g_black), "SP8 a deck plays: the picture goes"); t_no = NULL; tick(63); CHECK(PIC, "SP8 and comes back a minute after it stopped");
    t_line = 205; tick(2); CHECK(!PIC && !GET(g_black), "SP9 a message of the player's: it goes"); t_line = 0; tick(63); CHECK(PIC, "SP9 again");
    t_pic = 0; tick(2); CHECK(!GET(g_pic) && !GET(g_black) && log_has("it was closed"), "SP10 SHIFT + BACK closed it: no black, the time begins anew"); tick(63); CHECK(PIC, "SP10 again");
    t_pic_hid = 1; tick(6); CHECK(!GET(g_black) && !PIC && GET(g_pic) && t_lit == 2, "SP11 a list lies over it: that is dimmed, not black"); tick(100); CHECK(!GET(g_black), "SP11 for as long as a picture"); tick(22); CHECK(dark() && !PIC, "SP11 then black"); t_pic_hid = 0; hand(); back(1000);
    t_pic_no = 1; n = t_pics; tick(63); CHECK(!GET(g_black) && GET(g_pic) && t_lit == 2 && t_pics == n && log_has("what is there, dimmed, light 2"), "SP12 the menu has the screen: it is dimmed, no picture"); hand(); later(250); sleep_poll(); CHECK(!t_lit, "SP12 a touch: the light is back within a quarter of a second"); tick(2); CHECK(!GET(g_pic) && !GET(g_black), "SP12 and it is over"); tick(63); CHECK(GET(g_pic) && !PIC, "SP12 it comes again"); tick(121); CHECK(dark(), "SP12 then black"); t_pic_no = 0; hand(); back(1000);
    t_picture = "none"; n = t_pics; tick(63); CHECK(!GET(g_black) && GET(g_pic) && t_pics == n && t_lit == 2, "SP12b NONE: only dimmed, over the decks too"); t_no = "a deck plays, loads or is held"; tick(2); CHECK(!GET(g_pic) && !t_lit, "SP12b a deck plays: bright again"); t_no = NULL; t_aurora = "always"; tick(63); n = t_blacks; tick(4000); CHECK(GET(g_pic) && t_blacks == n && !GET(g_black) && t_lit == 2, "SP12b with ALWAYS it stays dimmed and never goes black"); hand(); tick(2); CHECK(!GET(g_pic) && !t_lit, "SP12b a touch ends it"); t_picture = NULL; t_aurora = "2 min";
    t_aurora = "always"; tick(63); n = t_blacks; tick(4000); CHECK(PIC && t_blacks == n && !GET(g_black), "SP13 ALWAYS: never black"); set("stock"); tick(2); CHECK(!PIC && !GET(g_pic), "SP14 STOCK chosen meanwhile: it goes");
    set("1 min"); hand(); tick(63); CHECK(PIC, "SP15 again"); __atomic_store_n(&t_mods, 0, __ATOMIC_SEQ_CST); tick(2); CHECK(!PIC && !GET(g_black), "SP15 all mods off: it goes"); __atomic_store_n(&t_mods, 1, __ATOMIC_SEQ_CST);
    t_aurora = "off"; hand(); n = t_pics; tick(63); CHECK(dark() && t_pics == n, "SP16 OFF: black at once"); hand(); back(1000);
    { struct sl_touch z; memset(&z, 0, sizeof z); const int e[] = { INT32_MAX, INT32_MIN, 0, INT32_MIN, INT32_MAX, -1 }; int h = 0;
      for (unsigned i = 0; i < 6; i++) { h += sl_hand(&z, 0x4405, 1, RRP_OP_ANALOG, e[i]); h += sl_hand(&z, RRP_KEY_TEMPO, 1, RRP_OP_ANALOG, e[i]); h += sl_hand(&z, RRP_KEY_JOG, 1, RRP_OP_TURN, e[i]); }
      char w[90]; snprintf(w, sizeof w, "SP17 the largest and the smallest number there is, one after the other: hands (%d)", h); CHECK(h == 14, w); }
    CHECK(minutes("5 min") == 5 && minutes("20 min") == 20 && minutes("1 hour") == 60 && minutes("12 hours") == 720 && !minutes("always") && !minutes("never") && minutes("999 hours") == 1440 && minutes("99999999999 min") == 999, "SP18 minutes and hours, a day at most");
    set("2 hours"); hand(); n = t_blacks; tick(7100); CHECK(t_blacks == n, "SP19 2 HOURS: not before"); tick(110); CHECK(dark(), "SP19 and then");
    /* the player's power off, with no stick in it */
    set("stock"); t_aurora = "off"; in(); CHECK(!log_has("no stick is in"), "SW1 a stick is in: the player does not do it anyway, and the log says nothing");
    for (const char *const *w = (const char *const[]){ "stock", "never", "5 min", NULL }; *w; w++) { char v[90]; set(*w); snprintf(v, sizeof v, "SW2 screen_off = %s, no stick, 14 hours: it never switches itself off", *w); CHECK(!out(50000), v); in(); }
    CHECK(log_has("SLEEP no stick is in: the player would switch itself off after 20 min, ExtendRR keeps it on"), "SW3 and the log says so");
    set("1 min"); CHECK(!out(4000) && dark(), "SW4 the screen saver comes instead"); hand(); CHECK(back(1000), "SW4 a touch brings the screen back, with ExtendRR"); in();
    __atomic_store_n(&t_mods, 0, __ATOMIC_SEQ_CST); CHECK(out(5000) == 1200, "SW5 all mods off: after 20 minutes, as without ExtendRR"); in();
    t_stick = 0; t_left = 1000 * 1195; tick(4); t_left = 5000; __atomic_store_n(&t_mods, 1, __ATOMIC_SEQ_CST); CHECK(!out(5000), "SW6 on again five seconds before its end: in time"); in();
    /* its light and which one */
    #define LIT __atomic_load_n(&t_lit, __ATOMIC_SEQ_CST)
    hand(); back(1000); set("1 min"); t_aurora = "2 min"; t_light = "3"; t_picture = "nebula"; tick(63); CHECK(PIC && LIT == 3 && !strcmp(t_named, "nebula"), "SP20 the picture and the light of the settings");
    hand(); later(250); sleep_poll(); CHECK(!LIT, "SP21 a touch: the light is back with the next look, a quarter of a second"); tick(2); n = t_lights; tick(20); CHECK(t_lights == n, "SP21 once");
    tick(63); CHECK(PIC && LIT == 3, "SP22 again"); tick(121); CHECK(dark() && LIT == 3, "SP22 black: the light is not given back under it"); hand(); CHECK(back(1000), "SP23 a touch"); for (int i = 0; i < 500 && LIT; i++) usleep(1000); CHECK(!LIT, "SP23 and the light is as it was, after the player's own way back");
    tick(63); t_no = "a deck plays, loads or is held"; tick(2); CHECK(!PIC && !LIT, "SP24 a deck plays: the light too"); t_no = NULL;
    tick(63); CHECK(LIT == 3, "SP25 again"); __atomic_store_n(&t_mods, 0, __ATOMIC_SEQ_CST); tick(2); CHECK(!LIT, "SP25 all mods off: the light is back"); __atomic_store_n(&t_mods, 1, __ATOMIC_SEQ_CST);
    t_light = "same"; n = t_lights; hand(); tick(63); CHECK(PIC && t_lights == n, "SP26 SAME: the light is not touched"); hand(); tick(2); CHECK(t_lights == n, "SP26 nor after it");
    t_light = "1"; t_nolight = 1; tick(63); CHECK(PIC && log_has("light 1 refused"), "SP27 another code: the picture all the same, and the log says so"); t_nolight = 0; n = t_lights; hand(); tick(2); CHECK(t_lights == n, "SP27 and nothing to give back");
    for (const char *const *w = (const char *const[]){ "", "0", "6", "22", "x", NULL }; *w; w++) { t_light = *w; CHECK(!pic_step(), "SP28 a word that is none: the light stays"); }
    t_light = t_picture = NULL; t_aurora = "off"; hand(); tick(63); CHECK(dark(), "SP29 black"); key(RRP_KEY_REC, 1, RRP_OP_DOWN, 0); CHECK(back(1000), "SP29 REC, the player's WAKE UP button, brings it back");
    tick(63); CHECK(dark(), "SP30 black again"); t_quiet = 1; t_shows = 0;
    { const rrp_view v = { 792, 24, 4, 456, 255, NULL, NULL, "performance", 1 };
      CHECK(rrp_fb1_show(&v) == 0 && t_shows == 1 && !log_has("on the screen now"), "SP31 the display receives a quiet performance refresh without a log takeover"); }
    t_quiet = 0; hand(); CHECK(back(1000), "SP32 a real touch still brings it back");
    set("1 min"); hand(); back(1000);
    /* the deeper stage: after black, with playback and rescue always winning */
    t_aurora = "off"; t_deep_set = "2 min"; t_power = "block"; set("1 min"); hand(); CHECK(deep_ms() == 120000, "DS0 the custom sleep setting is a time after black"); tick(63);
    CHECK(dark() && !GET(g_deep) && !t_lights_on, "DS1 the screensaver is black first: ExtendRR sleep has not begun");
    tick(112); CHECK(!GET(g_deep), "DS2 not before its own two minutes after black");
    const int before_lights = t_lights_on; tick(12); CHECK(GET(g_deep) && t_lights_on == before_lights + 1 && xrr_sleep_dark() && t_mods, "DS3 then low work and dark supported lights, with the mods still loaded");
    tick(4000); CHECK(GET(g_deep) && t_lights_on == before_lights + 1 && dark(), "DS4 it stays dark without repeated LED setup");
    hand(); CHECK(back(1000) && !GET(g_deep) && t_lights_off == 1, "DS5 one touch: the same view, the light and the LED chain return");
    hand(); back(1000); t_deep_set = "1 min"; tick(69); CHECK(dark(), "DS6a black again after a touch"); tick(69); CHECK(GET(g_deep), "DS6 a new setting applies after that black");
    t_no = "a deck plays, loads or is held"; tick(2); CHECK(!GET(g_deep) && back(1000), "DS7 playback ends deep sleep"); t_no = NULL;
    tick(69); CHECK(dark(), "DS8a black after paused decks"); tick(69); CHECK(GET(g_deep), "DS8 after paused decks it can sleep again");
    t_mix = 1; tick(2); CHECK(!GET(g_deep) && back(1000) && log_has("Automix or Radio is on"), "DS9a Automix is on, and silent: it wakes, and holds it off"); tick(400); CHECK(!dark(), "DS9b for as long as it is on"); t_mix = 0; tick(69); tick(69); CHECK(GET(g_deep), "DS9c off again: it sleeps again");
    t_rec = 1; tick(2); CHECK(!GET(g_deep) && back(1000) && log_has("recording"), "DS9 recording wakes and holds it off"); tick(400); CHECK(!dark(), "DS10 recording never enters it"); t_rec = -1; tick(2); CHECK(!dark() && log_has("recording"), "DS10b an unreadable recording state also keeps it awake"); t_rec = 0;
    tick(69); CHECK(dark(), "DS11a black after recording"); t_rec = 1; tick(2); CHECK(!dark() && log_has("recording"), "DS11 recording prevents the deep stage too"); t_rec = 0;
    t_deep_set = "1 min"; tick(130); CHECK(dark() && GET(g_deep), "DS11b the second stage is ready for a USB wake");
    t_usb[0] = RRP_STICK_LIBRARY; tick(2); CHECK(!dark() && !GET(g_deep) && log_has("a stick changed"), "DS11c inserting a stick wakes the screen and releases deep sleep");
    t_usb[0] = RRP_STICK_NONE; tick(2); CHECK(!dark() && !GET(g_deep) && log_has("a stick changed"), "DS11d removing the stick also wakes it");
    t_usb[0] = RRP_STICK_LIBRARY; tick(2); CHECK(!dark() && !GET(g_deep) && log_has("a stick changed"), "DS11e a newly readable library wakes it too");
    t_deep_set = "off"; hand(); back(1000); tick(70); CHECK(dark() && !GET(g_deep) && t_lights_on == t_lights_off, "DS12 OFF leaves the existing black-screen stage alone");
    t_deep_set = "off"; hand(); back(1000); tick(70); CHECK(dark() && !GET(g_deep) && t_lights_on == t_lights_off, "DS12 OFF leaves the existing black-screen stage alone");
    hand(); back(1000); t_power = "allow"; CHECK(out(5000) == 1200, "DS13 ALLOW stock power off: without a stick, the stock 20-minute timer runs"); in();
    t_power = "block"; CHECK(!out(5000), "DS14 BLOCK keeps the player and the loaded mods alive"); in();
    t_deep_set = "1 min"; t_led_install = 1; tick(130); CHECK(!GET(g_deep) && log_has("SLEEP_REFUSED") && dark(), "DS15 if the checked LED hook refuses, only the existing black stage runs"); t_led_install = 0;
    t_led_install = 0; t_deep_set = "off"; hand(); back(1000); tick(2); t_deep_set = "at once"; hand(); back(1000); tick(66); CHECK(dark() && GET(g_deep), "DS16 AT ONCE: the lights go with the black screen"); hand(); CHECK(back(1000) && !GET(g_deep), "DS16 and are back with a touch");
    { t_aurora = "5 min"; back(1000); hand(); tick(66); CHECK(GET(g_pic) && !GET(g_black) && !GET(g_deep) && t_out() && log_has("the lamps out but REC"), "DS17 AT ONCE: the lamps go with the picture, and it goes on"); hand(); sleep_poll(); CHECK(!t_out(), "DS18 a touch: the lamps are back with the next look, not a second later");
      { uint8_t b_[24] = { 0 }; tick(2); tick(66); CHECK(GET(g_pic) && t_kept && xrr_sleep_covers() == 2, "DS18b the poll thread says again and again that they stay out"); key(RRP_KEY_REC, 0, RRP_OP_DOWN, 1); CHECK(!t_kept && xrr_sleep_covers() == 0 && t_claim(RRP_KEY_REC, 0, RRP_OP_DOWN, b_) == 1, "DS18c REC in the dark: it wakes, the player does not get it, and what that touch opens is not closed for the picture");
        CHECK(t_claim(RRP_KEY_PLAY, 1, RRP_OP_DOWN, b_) == 0 && t_claim(RRP_KEY_REC, 0, RRP_OP_UP, b_) == 1 && t_claim(RRP_KEY_REC, 0, RRP_OP_UP, b_) == 0, "DS18d to its release, and no other key"); tick(2); key(RRP_KEY_REC, 0, RRP_OP_DOWN, 1); CHECK(t_claim(RRP_KEY_REC, 0, RRP_OP_DOWN, b_) == 0, "DS18e the lamps are on: REC records as ever"); }
      tick(2); t_picture = "none"; tick(66); CHECK(GET(g_pic) && GET(g_plain) && t_out(), "DS19 no picture, only dimmed: the lamps go as well"); tick(302); CHECK(dark() && GET(g_deep) && t_out(), "DS20 black: they stay out"); hand(); CHECK(back(1000) && !t_out(), "DS21 a touch: all of it is back");
      static const char *const MUSIC[] = { "a deck plays, loads or is held", "the level lights are on" };      /* pmwatch.c's words: AUTO PLAY, Automix and Radio play on the decks; AUX and MIC light MASTER's meter */
      for (int i = 0; i < 2; i++) { t_no = MUSIC[i]; tick(1); hand(); const int was_ = t_pics; tick(4000); t_no = NULL; tick(20); t_no = MUSIC[i]; tick(4000); CHECK(!GET(g_pic) && !GET(g_black) && !t_out() && t_pics == was_, i ? "DS22 AUX or MIC through MASTER for two hours: no screen saver, all lamps on" : "DS22 AUTO PLAY, Automix or Radio for two hours, 20 s between two songs: no screen saver, all lamps on"); }
      t_no = NULL; tick(66); CHECK(GET(g_pic) && t_out(), "DS23 the music ends: only after the whole time"); t_no = MUSIC[1]; tick(2); CHECK(!GET(g_pic) && !t_out(), "DS24 music begins under it: the screen and the lamps are back"); t_no = NULL; t_picture = NULL; t_aurora = "off"; hand(); tick(2); }
    t_deep_set = "at once"; t_aurora = "5 min"; hand(); back(1000); tick(66); CHECK(GET(g_pic) && t_out(), "DS25 the picture, and the lamps are out");
    t_usb[1] = RRP_STICK_LIBRARY; tick(2); CHECK(!GET(g_pic) && !dark() && !t_out(), "DS26 a stick goes in under the picture: the screen and the lamps are back"); tick(40); CHECK(!GET(g_pic) && !dark(), "DS27 and the whole time runs anew");
    hand(); tick(2); t_usb[0] = RRP_STICK_NONE; tick(2); t_aurora = "off"; hand(); tick(70); CHECK(dark(), "DS28 a stick that went before the dark"); tick(20); CHECK(dark(), "DS29 does not wake it later"); t_aurora = NULL; t_deep_set = NULL;
    t_deep_set = NULL; hand(); back(1000);
    /* as config/ExtendRR.txt ships it: four decks with songs, all stopped */
    t_aurora = ships("saver_time"); t_picture = ships("saver_picture"); t_light = ships("saver_light"); t_deep_set = ships("custom_sleep"); t_four = 1; t_no = NULL; hand(); back(1000);
    set(ships("screen_off")); hand(); tick(1805); CHECK((PIC && !strcmp(t_named, "aurora")) || dark(), "SF1 as shipped, songs loaded and stopped, nobody there for half an hour: AURORA or black, not the decks");
    CHECK(t_out(), "SF1b as shipped: the lamps are out as well, all but REC");
    hand(); back(1000); tick(2); t_no = "a deck plays, loads or is held"; tick(7200); CHECK(!PIC && !dark(), "SF2 as shipped, a deck plays for two hours: never covered"); t_no = NULL;
    t_four = 2; hand(); back(1000); tick(7200); CHECK(!PIC && !dark(), "SF3 as shipped, Deck 4 alone plays: never covered"); t_four = 0; t_light = t_picture = NULL; t_deep_set = NULL; set("1 min"); hand(); back(1000);
    sleep_keep_cases();
    RESULT();
}
