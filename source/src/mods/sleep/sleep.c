/* sleep.c -- ExtendRR: Auto screen off, the screen goes black when nobody touches the player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * screen_off = stock (default) | never | 1 min | 2 min | 5 min | 10 min | 20 min | 30 min | 1 hour | 2 hours | 5 hours | 12 hours
 *
 * The player has a screen saver of its own (rr108.h, "What the screen saver does"). It only dims, after 5 minutes with both decks empty,
 * but after 100 with a song on one of them, not at all with a deck that stands in the jog mode CDJ, and one step of any knob begins that
 * time anew. With or without ExtendRR.
 *   STOCK   that one, as it is.
 *   NEVER   its time begins anew before it is over.
 *   1 MIN.. ours, also with songs loaded: the player's own dimming, and a black picture over everything (rrp_fb1_black). The light itself
 *           stays on at its lowest step: switching it off is not safe on both kinds of screen.
 * The first touch brings all of it back and does its job, as after the player's own.
 * saver_time = 1 hour (default) | off | the same times | always: so long a picture of VJ View is seen first (sleep_pic.c), then it goes
 * black; ALWAYS: it never does. Our menu and our list make way for it and come back with the touch (menu.c asks xrr_sleep_covers); the
 * player's own pages stay under it. Over a game or a message there is no picture: what is there stays and is only dimmed.
 * saver_picture = aurora (default) | the others as vj_picture has them, without CLIP | none: always only dimmed, whatever is on the screen.
 * saver_light = 2 (default) | 1 .. 5 | same: how bright the screen is meanwhile, in the player's own steps and never brighter than that
 * one is set. Only the light changes, not what the player saves: after a power cut it is as it was.
 *
 * stock_power_off = block (default) | allow. Without a stick the stock player can power down after 20 minutes; ExtendRR lives in RAM and would be
 * gone. BLOCK resets that timer while the mods are on. ALLOW deliberately restores stock behaviour and can therefore lose the mods at power-down.
 * custom_sleep = at once (default) | off | 1 | 2 | 5 | 10 | 20 | 30 min: every lamp but REC, the WAKE UP button, goes out. AT ONCE: with the
 * screen saver, picture or not. A time: so long after the black screen. With the black screen the display work stops as well.
 * No worker thread, playback or rescue is suspended. A touch, playback, recording or rescue need wakes it.
 *
 * Never while something plays: decks 1 and 2, whoever starts them (AUTO PLAY, Automix, Radio), a deck that loads or is held, anything that
 * lights the level meters of MASTER, so AUX and MIC too (the player says all that itself, pmwatch.c), Deck 3, a film, the
 * Groovebox, samples; nor while a test runs. When it cannot be told, the screen stays on. The player knows nothing of what ExtendRR
 * plays, so while that is heard its own screen saver and its power off wait as well, whatever the setting says.
 *
 * Threads: the key thread only notes the time of a touch. The poll thread looks once a second. While it is black a small thread waits for
 * the touch, and the poll thread looks for it too, should that one not be there. Neither has a lock while it waits for the player.
 *
 * Log: SLEEP, when the setting changes, when the player is kept from switching itself off, when it goes black and why it comes back, and what keeps it on, at most once a minute.
 */
#include "../../core/xrr.h"
#include "../../platform/awake.h"
#include "../../platform/display.h"
#include "../../platform/input.h"
#include "../../platform/media.h"
#include "../../platform/stockui.h"
#include "../../ask/busy.h"
#include "../../ask/dc_line.h"
#include "sleep_pic.h"
#include "sleep_touch.h"
#include "sleep_deep.h"
#include "../keep/keep.h"
#include "../deckc/deckc.h"
#include "../tests/tests.h"

XRR_MAY_LACK(xrr_keep_copying);  /* keep/keep.c: absent means no rescue activity */
XRR_MAY_LACK(xrr_deckc_plays);
XRR_MAY_LACK(xrr_automix_on);
XRR_MAY_LACK(ts_box_runs);     /* tests/tests.h */
const char *xrr_saver_no(void);                  /* ../pmwatch */

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define LOOK_MS   1000
#define OURS_MS   20000                          /* so often the player's own two begin anew while something of ours is heard */
#define DIM_MS    30000                          /* the light once more while it is black: something may have brought it back */
#define NAP_US    30000
#define COMES_MS  4000                           /* so long the picture may take to come up */
enum { STOCK = -1, NEVER = 0 };

static long g_minute = 60000;                    /* the tests have a shorter one */
static int  g_own;                               /* the setting is one of ours: the keys are looked at */
static long g_touched; static unsigned g_touches;        /* key thread: when, how many */
static int  g_black;                             /* the screen is off by us; who sets it back to 0 does the rest */
static unsigned g_at;                            /* g_touches when it went off */
static long g_since;                             /* and when */
static long g_awake;                             /* the last moment something kept it on */
static int  g_pic;                               /* the picture is wanted: 1 until a touch, black or anything else ends it */
static int  g_plain;                             /* there is no picture: what was on the screen stays, with less light */
static long g_pic_at;                            /* poll thread: since when */
static int  g_low;                               /* the light is ours: whoever sets it back to 0 gives it back */
static long g_woke;                              /* key thread: the last touch that found the screen dark or with the picture; 0 = none */
static int  g_rec;                               /* key thread: this press of REC is ours */
static int  g_plane;                             /* the black picture is up: 0 = there was no place, only the light went down */
static int  g_deep;                              /* ExtendRR sleep: display work and supported LEDs are dark; mods stay loaded */
static int  g_light_failed;                      /* deep sleep never starts if its checked LED hook cannot be installed */
static int  g_deep_was;                          /* the setting is on: it waits for black and then for its own time */

/* ---- the key thread ---- */
/* Both SHIFT held since then began on a dark screen: that press wakes it, and does not switch the mods off as well (menu/bothshift.c) */
int xrr_sleep_woken_by(long since) { const long w = GET(g_woke), d = since - w; return w && d > -1000 && d < 1000; }
static void on_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static struct sl_touch t; int v;
    if (!GET(g_own)) return;
    memcpy(&v, b + 12, 4);
    if (!sl_hand(&t, id, ch, op, v)) return;
    if (id == RRP_KEY_REC && op == RRP_OP_DOWN && xrr_sleep_dark()) SET(g_rec, 1);
    SET(g_touched, xrr_now_ms()); __atomic_fetch_add(&g_touches, 1, __ATOMIC_RELEASE);
    if (GET(g_black) || GET(g_pic)) SET(g_woke, GET(g_touched) | 1);
    if (GET(g_pic)) sleep_pic_end();             /* seen at once; the poll thread says so */
    xrr_sleep_lamps_keep(0);
}
/* In the dark REC is the one lamp that is lit, WAKE UP: that press only wakes, and records nothing. All of the press is kept, to its release */
static int rec_wakes(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    (void)ch; (void)b;
    if (id != RRP_KEY_REC || !GET(g_rec)) return 0;
    if (op == RRP_OP_UP || op == RRP_OP_CANCEL) SET(g_rec, 0);
    return 1;
}

/* ---- on and off ---- */
static int minutes(const char *v)                /* "5 min", "2 hours"; no number = 0. A day at most: written by hand, more would not fit into milliseconds */
{
    int m = 0;
    for (; *v >= '0' && *v <= '9' && m < 100; v++) m = m * 10 + (*v - '0');
    if (strstr(v, "hour")) m *= 60;
    return m < 1440 ? m : 1440;
}
static int setting(void)                         /* STOCK, NEVER or minutes */
{
    char v[16];
    if (!xrr_mods_on() || !xrr_cfg("screen_off", v, sizeof v)) return STOCK;
    if (!strcmp(v, "never") || !strcmp(v, "off")) return NEVER;
    return minutes(v) ? minutes(v) : STOCK;
}
static long pic_ms(void)                         /* so long the picture is seen before black: 0 = none, -1 = it stays */
{
    char v[16];
    if (!xrr_cfg("saver_time", v, sizeof v)) return 60 * g_minute;
    return !strcmp(v, "always") ? -1 : minutes(v) * g_minute;
}
static int pic_step(void)                        /* the light while it is seen, 0 = as it is */
{
    char v[16];
    if (!xrr_cfg("saver_light", v, sizeof v)) return 2;
    return v[0] >= '1' && v[0] <= '5' && !v[1] ? v[0] - '0' : 0;
}
static int lamps_out(void)                       /* -1 = not on this player: they stay on */
{
    if (!g_light_failed && xrr_sleep_lamps(1)) { g_light_failed = 1; xrr_log("SLEEP_REFUSED the lamps are not the player's known code: they stay on, the screen saver stays as it is"); }
    return g_light_failed ? -1 : 0;
}
static void light_back(void) { xrr_sleep_lamps(0); if (__atomic_exchange_n(&g_low, 0, __ATOMIC_ACQ_REL)) rrp_light(0); }
static void deep(int on, long now)
{
    if (on == GET(g_deep)) return;
    if (on && lamps_out()) return;
    SET(g_deep, on);
    xrr_sleep_lights(on);
    SET(g_awake, now);
    xrr_log("SLEEP %s", on ? "ExtendRR sleep: picture work and lights dark, REC lit; mods and playback stay on" : "ExtendRR sleep ends: the lights are drawn anew");
}
static void lift(const char *why)                /* any thread: one of them does it */
{
    deep(0, xrr_now_ms());
    if (!__atomic_exchange_n(&g_black, 0, __ATOMIC_ACQ_REL)) return;
    const long now = xrr_now_ms(); static unsigned n;
    SET(g_awake, now);
    if (GET(g_plane)) rrp_fb1_black_end();       /* first what can be seen; if somebody has taken it away, nothing */
    rrp_saver_wake(); light_back();              /* the player's way back goes to the step we had set */
    if (++n <= 100) xrr_log("SLEEP the screen is back after %ld s: %s", (now - GET(g_since)) / 1000, why);
}
static const char *over(char who[96])            /* why it ends now; NULL = it does not */
{
    if (GET(g_touches) != GET(g_at)) return "a touch";
    if (!xrr_mods_on()) return "all mods off";
    if (GET(g_plane) && !rrp_fb1_black_up()) { rrp_fb1_curtain_who(who, 96); return who[0] ? who : "somebody took the picture away"; }
    return NULL;
}
static void *night(void *arg)
{
    (void)arg;
    xrr_thread_tag("sleep", "xrr-sleep");
    char who[96]; const char *why = NULL;
    while (GET(g_black) && !(why = over(who))) {
        usleep(NAP_US);
    }
    if (why) lift(why);
    return NULL;
}
static void fall(unsigned at, long idle)
{
    static unsigned n; pthread_t th; pthread_attr_t a;
    SET(g_at, at); SET(g_since, xrr_now_ms());
    SET(g_plane, rrp_fb1_black() == 0);
    const int dim = rrp_saver_dim();
    if (++n <= 100) xrr_log("SLEEP the screen goes off after %ld s without a touch%s%s", idle / 1000, GET(g_plane) ? "" : "; no place for the black picture", dim ? "; the light stays" : "");
    SET(g_black, 1);
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &a, night, NULL)) xrr_log("SLEEP no thread: the poll thread waits for the touch");
    pthread_attr_destroy(&a);
}

/* ---- what keeps it on ---- */
const char *xrr_ours_heard(void)                 /* something of ours is heard, or in the headphones: its name, NULL = nothing. Any thread but the sound's */
{
    static const char *const WHO[XRR_MASTER_N] = { "Instant Sample", "a sample", "a clip", "the Groovebox", "a film", "a test" };
    for (int i = 0; i < XRR_MASTER_N; i++) if (xrr_master_runs(i)) return WHO[i] ? WHO[i] : "a sound";
    if (xrr_deckc_plays && xrr_deckc_plays()) return "Deck 3";
    struct xdeck x; for (int d = 3, n = decks_now(); d < n; d++) if (xdeck_now(d, &x) && x.playing) return "Deck 4";
    return NULL;
}
static const char *keeps(void)
{
    struct rrp_saver s;
    if (rrp_kept_awake()) return "a film";
    if (ts_box_runs && ts_box_runs()) return "a test";
    if (rrp_stock_records() != 0) return "recording";       /* -1 = cannot tell: recording wins over sleep too */
    if (xrr_keep_copying && xrr_keep_copying()) return "Song rescue copies";
    if (xrr_automix_on && xrr_automix_on()) return "Automix or Radio is on";      /* also between two songs, or with MASTER down */
    if (rrp_saver_look(&s)) return "the player's screen saver is not the known one";
    return s.may ? NULL : xrr_saver_no();
}
static int deep_ms(void)
{
    char v[16];
    if (!xrr_cfg("custom_sleep", v, sizeof v)) return 0;
    if (!strcmp(v, "at once")) return 1;
    return minutes(v) * (int)g_minute;
}
static int stock_allowed(void)
{
    char v[16];
    return xrr_cfg("stock_power_off", v, sizeof v) && !strcmp(v, "allow");
}
static int usb_changed(void)                     /* the latest completed media scan: a stick or a newly readable library can need the screen */
{
    static int was[2] = { -1, -1 }, first = 1;
    int now[2] = { rrp_media_state(2), rrp_media_state(3) };
    if (first) { first = 0; was[0] = now[0]; was[1] = now[1]; return 0; }
    int changed = now[0] != was[0] || now[1] != was[1];
    was[0] = now[0]; was[1] = now[1];
    return changed;
}
static int stock_says(void)                      /* 1 = the player has a message that was not there with the last look: the black picture would hide it */
{
    static int was[4]; const int is[4] = { rrp_stock_line(), rrp_stock_box(), rrp_stock_deck_message(0), rrp_stock_deck_message(1) }; int said = 0;
    for (int i = 0; i < 4; i++) { said |= is[i] > 0 && is[i] != was[i]; was[i] = is[i]; }
    return said;
}
static void told(const char *why, long now)      /* what keeps it on, when that changes */
{
    static char was[96]; static long at; static unsigned n;
    if (why && !strcmp(why, was)) return;
    if (!why && !was[0] && at && now - at < g_minute) return;
    snprintf(was, sizeof was, "%s", why ? why : ""); at = now;
    if (++n <= 200) xrr_log("SLEEP %s%s", why ? "stays on: " : "nothing keeps it on, the time runs", why ? why : "");
}

/* ---- the picture before ---- */
int xrr_sleep_covers(void) { return GET(g_black) ? 1 : GET(g_pic) && !GET(g_plain) && sleep_pic_asked() ? 2 : 0; }
static void pic_over(const char *why)
{
    static unsigned n;
    sleep_pic_end(); SET(g_pic, 0); SET(g_plain, 0);
    if (why) light_back();                       /* else it goes black now, and lift() does it */
    if (why && ++n <= 100) xrr_log("SLEEP the screen saver ends after %ld s: %s", (xrr_now_ms() - g_pic_at) / 1000, why);
}
/* With every look while the picture is wanted. at: the touches when it came. 1 = black now */
static int pic_look(const char *why, long now)
{
    const long most = pic_ms();
    if (GET(g_touches) != GET(g_at)) { pic_over("a touch"); return 0; }
    if (why) { SET(g_awake, now); pic_over(why); return 0; }
    if (!g_plain) {
        if (!sleep_pic_asked()) { SET(g_awake, now); pic_over("it was closed"); return 0; }
        if (now - g_pic_at > COMES_MS && !sleep_pic_shows()) { SET(g_plain, 1); sleep_pic_end(); }      /* a message lies over it, or it could not come up: what is there is dimmed */
    }
    return most >= 0 && now - g_pic_at >= most;
}

/* ---- the poll thread ---- */
static void follow(int t)
{
    static int was = STOCK;
    if (t == was) return;
    was = t; SET(g_awake, xrr_now_ms()); SET(g_own, t > 0);
    if (t > 0) xrr_log("SLEEP the screen goes off after %d min without a touch", t);
    else xrr_log("SLEEP %s", t == NEVER ? "the screen stays on" : "the player's own screen saver, as it is");
}
static void stay_on(long now)                    /* stock auto power off is blocked unless the owner explicitly allows it */
{
    static long at; static int was; static unsigned n;
    if (!xrr_mods_on() || stock_allowed() || (at && now - at < OURS_MS)) return;
    at = now;
    const int held = (rrp_awake_anew(RRP_STANDBY) & RRP_STANDBY) != 0;         /* its time runs only without a stick, and while no deck plays */
    if (held && !was && ++n <= 100) xrr_log("SLEEP no stick is in: the player would switch itself off after 20 min, ExtendRR keeps it on");
    was = held;
}
static void sleep_poll(void)
{
    static long look, played, light; static const char *was;
    const long now = xrr_now_ms(); const char *why; char who[96];
    if (GET(g_pic) && (GET(g_plain) ? GET(g_touches) != GET(g_at) : !sleep_pic_asked())) light_back();                        /* a touch: at once, the rest with the next look */
    const int stick = usb_changed();             /* with every look, so that one from before the dark does not count */
    if (GET(g_pic) && !GET(g_black) && stick) { SET(g_awake, now); pic_over("a stick changed"); }
    if (GET(g_black) && ((why = over(who)) || (stick && (why = "a stick changed")) || (stock_says() && (why = "the player has something to say")))) lift(why);
    if (now - look < LOOK_MS) return;
    look = now;
    if ((GET(g_pic) || GET(g_black)) && GET(g_touches) == GET(g_at)) xrr_sleep_lamps_keep(1);
    const int t = setting(); follow(t);
    stay_on(now);
    if (GET(g_pic) && t <= 0) pic_over("the setting");
    const char *mine = xrr_mods_on() ? xrr_ours_heard() : NULL;
    if (mine && (!was || now - played >= OURS_MS)) { played = now; rrp_awake_anew(RRP_SAVER | RRP_STANDBY); }
    was = mine;
    if (t <= 0) {
        if (GET(g_black)) lift("the setting");
        if (t == NEVER) rrp_awake_anew(RRP_SAVER);
        return;
    }
    if ((why = mine ? mine : keeps())) SET(g_awake, now);
    told(why, now);
    if (GET(g_black)) {
        struct rrp_saver s;
        if (why) lift(why);
        else {
            const int after = deep_ms();
            if (after && !GET(g_deep) && now - GET(g_since) >= after) deep(1, now);
            if ((!rrp_saver_look(&s) && s.runs) || now - light >= DIM_MS) { light = now; rrp_saver_dim(); }      /* a trembling knob brings the light back, and the player's time runs again */
        }
        return;
    }
    const int deep_time = deep_ms();
    if (!deep_time) g_light_failed = 0;
    if (GET(g_deep)) deep(0, now);
    if (g_deep_was != (deep_time > 0)) {
        g_deep_was = deep_time > 0;
        xrr_log("SLEEP ExtendRR sleep %s", deep_time == 1 ? "goes with the screen saver" : deep_time ? "waits for the black screen and its own timer" : "off");
    }
    rrp_awake_anew(RRP_SAVER);                   /* ours says when: not before, and not dimmed alone */
    const unsigned at = GET(g_touches); const long hand = GET(g_touched), kept = GET(g_awake), from = hand - kept > 0 ? hand : kept;
    if (GET(g_pic)) {
        if (!why && stock_says()) why = "the player has something to say";
        if (pic_look(why, now)) { light = now; fall(at, now - from); pic_over(NULL); }      /* black first, then the picture under it goes: nothing flashes up in between */
        return;
    }
    if (why || now - from < t * g_minute) return;
    stock_says();
    char what[16] = "aurora"; xrr_cfg("saver_picture", what, sizeof what);
    if (pic_ms()) {
        static unsigned n; const int step = pic_step(), plain = !strcmp(what, "none") || sleep_pic_start(what);
        SET(g_at, at); g_pic_at = now; SET(g_plain, plain); SET(g_pic, 1);
        if (step) { SET(g_low, 1); if (rrp_light(step)) SET(g_low, 0); }
        const int out = deep_ms() == 1 && !lamps_out();
        if (GET(g_touches) != at) sleep_pic_end();                             /* in between: the next look says so */
        if (++n <= 100) xrr_log("SLEEP the screen saver after %ld s without a touch: %s, light %d%s%s", (now - from) / 1000,
            plain ? "what is there, dimmed" : what, step, step && !GET(g_low) ? " refused" : "", out ? ", the lamps out but REC" : "");
        return;
    }
    light = now; fall(at, now - from);
}
static int sleep_init(void)
{
    char v[16];
    if (xrr_cfg("screen_off_minute_ms", v, sizeof v)) { long m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 60000; c++) m = m * 10 + (*c - '0'); if (m >= 500) g_minute = m; }      /* the tests' */
    if (xrr_onkey_install()) { xrr_log("SLEEP_REFUSED it could not hear the keys, so no touch could bring the screen back"); return -1; }
    xrr_onkey_touch(on_key);
    if (xrr_onkey_claim(rec_wakes)) xrr_log("SLEEP no place to hold REC back: in the dark it wakes, and does its job");
    SET(g_awake, xrr_now_ms());
    return 0;
}
/* def_on 1: it follows its setting itself; with that on STOCK it only looks for sounds of ours */
const xrr_module xrr_mod_sleep = { "sleep", 1, sleep_init, sleep_poll, 1, NULL, NULL };
