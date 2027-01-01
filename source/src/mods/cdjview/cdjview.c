/* cdjview.c -- ExtendRR: CDJ View, one or two CDJ screens in place of the PLAY screen (experimental).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One thread of its own, in cpu1's idle time (xrr_thread_background), up to cdjview_fps times a
 * second: read the decks (cdjfeed.c), draw (cdjview_draw.c), copy what changed to fb1. It
 * draws nothing for the audio, message, GUI or menu thread and hooks nothing. While cdjview = off
 * there is no thread, no memory and no plane; switching it off later frees the picture (1 MB).
 *
 * fb1: the picture is the plane's base (platform/display.h has who owns fb1 when). The MODS menu,
 * readouts and the splash appear over it; the MODS browser takes the plane while it is open.
 *
 * When it shows. The player goes on drawing its own screens on fb0 underneath and does not know
 * about us, so we ask what is up (platform/stockui.h). The picture is there only while
 *   - the player's own table says the PLAY screen is shown and its menu is not, and
 *   - uiBrowse agrees: no browse list, menu or track details, and
 *   - the player has no warning or error over the whole screen, and
 *   - its text over a deck, if any, is one we have words for (cdjfeed.c); then the deck's own pane
 *     says it.
 * In every other case, and whenever it cannot tell, the plane is given back and the stock screen is
 * there as always, at the latest AWAY_MS or one picture later. If this thread gets no time at all, the poll thread
 * takes the plane away (STALL_MS) and the keys are the player's again. All of this is read from the
 * player's code and *unconfirmed* on a unit.
 *
 * Its waveforms are read whatever wave and the menu's Waveform say (wave.h, xrr_wave_reader). Refused: the player's code not as known, which
 * includes the code that says a warning is up.
 *
 * Another full-screen picture (the visualiser) runs on this same thread, as only one may own the
 * plane: xrr_cdjview_guest(). It shows and hides by the same rules, in place of CDJ View.
 *
 * One screen at a time, the setting `view` (cdjview_which.c): what was switched on last is what shows, and the other is off.
 * SHIFT + BACK leaves the view for the player's own screen. SHIFT + BROWSE goes there too, and from there
 * to the last view again; it never does anything else. The setting follows both. The press of BROWSE is kept from the
 * player and from every other module.
 *
 * Single shows the deck the player itself works on, the other two frame its number in white: DECK 1/2 changes it, and so do LOAD and a track search. We only
 * read which one it is, the button stays the player's. If that can't be read, it stays on the deck it was on.
 *
 * PUSH of the knob opens the view's settings on Layout, held it opens the player's GRID ADJUST, and TRACK MARK opens the view's settings in its last
 * line (cdjview_quick.c).
 *
 * Settings, followed live: view = player (default) / cdj view / vj view. cdjview_layout = stacked (default) / double / single / vertical. By itself
 * the picture is a CDJ's; the extras are off (default) / on: cdjview_other, cdjview_phrase, cdjview_bars (or beats: 4 8 16 32 from the playhead instead), cdjview_key, cdjview_air,
 * and cdjview_meter = off / step / slide (default). cdjview_look = waveforms (default) / classic: large digits, a turning ring and the beats in place of the waveforms, which are not read then
 * (cdjview_draw.h CDJV_X_*). cdjview_cues = large (default) / small / off: the cue marks on the whole song. cdjview_zoom = normal (default: 8 bars, 4 in double and vertical) / 1 bar / 2 bars / 4 .. 64 bars / whole song; the
 * knob turns it too while the view shows, right = closer. near and far, the words from before, become the step next to normal.
 * smooth_wave = on (default) / off: the scrolling waveform goes on by parts of a column (cdjview_smooth.h), in every layout that has one.
 * cdjview_file = off / on: [FLAC] beside a title when its file is FLAC, on every view and deck, from the loaded path or decoder.
 * cdjview_fps = 20 (default, the rate of the player's own screen) / 30 / 40, in a file 5 to 40, followed live; VJ View asks for it too, and takes less when it is busy.
 * Log: CDJVIEW_*, at most a line for a change and
 * one every 30 s.
 */
#include "../../core/xrr.h"
#include "../../ask/dc_sign.h"
#include "../../core/xrr_guard.h"
#include "../../platform/display.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "../../platform/stockkey.h"
#include "../../ui/deckcolor.h"
#include "../../ask/menu.h"
#include "../wave/wave.h"
#include "cdjview.h"
#include "cdjfeed.h"
#include "cdjstock.h"
#include "cdjview_which.h"
#include "../../ask/screens.h"
#include "cdjview_info.h"
#include "cdjview_top.h"
#include "cdjview_zoom.h"
#include "cdjview_hide.h"
#include "cdjview_smooth.h"
#include "../../ask/tips.h"
#include "../gain/gain.h"
#include "../../ask/busy.h"
#include "../decks/decks.h"
#include "../deckc/dc_vj.h"
#include "../automix/automix_keys.h"
#include "../deckc/deckc.h"

#define IDLE_MS  100                       /* looks while switched off */
#define AWAY_MS  50                        /* looks while another screen is up */
#define STAT_MS  30000
#define STALL_MS 500                       /* no look for so long: nobody knows what the player shows under the picture. The poll thread takes it away then */
#define KEYS_MS  3000                      /* but until it has (g_taken) the DJ sees our picture, so the keys go on being ours. If it could not, they are not kept for ever */
#define STRIP    CDJV_STRIP                    /* rows copied at a time: the menu never waits for a whole picture */
#define PLAYHEAD 84                        /* of 256: a third from the left */
enum { OFF, DOUBLE, SINGLE, GUEST, STACKED, VERTICAL, MODES };         /* as xrr_cdjview_info says it */
static const char *const NAME[] = { "off", "double", "single", "vj view", "stacked", "vertical" };
static const uint8_t LAYOUT[] = { [DOUBLE] = CDJV_DOUBLE, [SINGLE] = CDJV_SINGLE, [STACKED] = CDJV_STACKED, [VERTICAL] = CDJV_VERTICAL };

static volatile int g_extra;               /* CDJV_X_*, and AHEAD: cdjv_state.ahead, which has no bit there */
static volatile int g_marks;               /* CDJV_CUES_* */
#define AHEAD 256
static volatile long g_foot_asked;         /* somebody wanted that room, and when: he asks for as long as he has something there */
static volatile int g_foot;                /* the last line has room between the Beat FX and the clocks */
static volatile int g_zoom = ZOOM_8, g_turned;         /* cdjview_zoom.h; the knob chose it: the setting follows */
static volatile int g_view, g_layout = STACKED;        /* VIEW_*: what is on, the thread follows; how CDJ View looks */
static volatile int g_keyed, g_last;       /* g_view was not changed by the setting: that follows; the view to bring back */
static const struct cdjv_guest *volatile g_guest;      /* VJ View's picture, once its module runs */
static const struct cdjv_guest *volatile g_lent;       /* a picture for a while, before all others */
static volatile int g_plain;               /* the plain PLAY screen is up under us */
static int g_started; static volatile int g_frame_ms = 50;      /* cdjview_fps */
static volatile int g_smooth;              /* smooth_wave */
static volatile long g_looked;             /* the thread's last look at the player's screen */
static volatile int g_taken;               /* the plane was taken from it meanwhile */
static int awake(void) { return xrr_now_ms() - g_looked < KEYS_MS; }
static volatile int g_took_q4 = 25 * 16, g_every_q4 = 50 * 16;      /* a guest's pictures, ms x 16, over the last ones */
static volatile unsigned g_frames, g_ms_sum, g_ms_max, g_kb, g_all;

/* ---------------------------- may it run here? ----------------------------- */
static const char *refusal(void)
{
    static char why[96];
    const char *code = cdjv_feed_check();
    if (code) { snprintf(why, sizeof why, "%s is not the player's known code", code); return why; }
    if (rrp_stock_message() < 0) return "the code that says a warning is up is not the player's known code, and CDJ View would hide the warning";
    return NULL;
}

/* ------------------------------- the screen ------------------------------- */
/* NULL = the plain PLAY screen is up; else what is, or that we cannot tell */
static const char *elsewhere(void)
{
    const struct cdjv_guest *l = g_lent;
    if (l && l->over) {
        const int m = rrp_stock_line(), b = rrp_stock_box();
        return (m && !(xrr_warn_tells && xrr_warn_tells(0, m))) || (b && !(xrr_warn_tells && xrr_warn_tells(1, b))) ? "the player shows a message" : NULL;
    }
    const char *why = rrp_stock_grid() == 1 ? "GRID ADJUST is on" : rrp_stock_elsewhere_but(xrr_warn_tells);
    if (why) return why;
    for (int d = 0; d < 2; d++) if (!cdjv_feed_knows(rrp_stock_deck_message(d))) return "a deck shows a text CDJ View has no words for";
    return NULL;
}

#define HINT_MS 3000                       /* the way out is named that long: each time a view is switched on (not when only its layout changes), and after a plain BACK */
static volatile long g_since;
static volatile int g_dj;                  /* vj_decks */
XRR_MAY_LACK(xrr_tips_on); XRR_MAY_LACK(xrr_tips_moment);         /* ../tips/tips.h: they say it then, in their own line */
long xrr_cdjview_hint(long now) { long left = g_since + HINT_MS - now; return left > 0 && !xrr_page_open() && !(xrr_tips_on && xrr_tips_on()) ? left : 0; }      /* under the menu it would shine through */
static struct cdjv_canvas *g_c;             /* CDJ View's picture ... */
static const struct cdjv_guest *g_in;      /* ... or whose it is instead, and its 800 x 480 pixels */
static uint16_t *g_gpx;
static volatile int g_up;
static unsigned g_shows;
/* From one view to the other the screen is not given back: the old picture stays up until the new one is drawn, and its memory goes then.
 * Only while g_up. What is lent (a game, the demo, a film) goes the old way: its owner waits for its close(). */
static struct cdjv_canvas *g_oc; static const struct cdjv_guest *g_oin;
static int g_borrowed;                      /* this picture is a lent one */
static void old_gone(void) { free(g_oc); g_oc = NULL; if (g_oin) g_oin->close(); g_oin = NULL; }
#define SAYS(n) ((n) <= 40 || (n) % 50 == 0)

static void hide(const char *why)
{
    if (!g_up) return;
    cdjv_info(0, 0, 0, 0);
    rrp_fb1_base_hide();
    g_up = 0; old_gone();
    if (SAYS(g_shows)) xrr_log("CDJVIEW_HIDDEN %s; shown %u times so far", why, g_shows);
}
int xrr_cdjview_shows(const struct cdjv_guest *g) { return g_up && g_plain && !g_taken && awake() && (g_lent ? g == g_lent : g_view == (g ? VIEW_VJ : VIEW_CDJ) && (!g || g == g_guest)); }
int xrr_cdjview_covers(const struct cdjv_guest *g) { return g_up && g_plain && !g_taken && g && g == g_lent && awake(); }
int xrr_cdjview_shows_any(void) { return g_up && g_plain && !g_taken && awake() && !g_lent && g_view != VIEW_PLAYER; }
int xrr_cdjview_lent(void) { return g_lent != NULL; }
static void drop(const char *why)
{
    if (!g_c && !g_gpx && !g_oc && !g_oin) return;
    hide(why);
    if (g_c) { free(g_c); g_c = NULL; }
    if (g_gpx) { g_in->close(); g_gpx = NULL; }
    cdjv_feed_forget();
    xrr_log("CDJVIEW_OFF");
}
static int aside(const struct cdjv_guest *guest, int view)
{
    if (!g_up || !g_plain || g_oc || g_oin || g_lent || g_borrowed || view == VIEW_PLAYER || g_in == guest) return 0;
    if (g_c) g_oc = g_c; else g_oin = g_in;
    g_c = NULL; g_gpx = NULL; cdjv_feed_forget();
    if (SAYS(g_shows)) xrr_log("CDJVIEW_HIDDEN once the other one is drawn; shown %u times so far", g_shows);
    return 1;
}
/* It is off then, in the menu too: choosing it again tries again */
static void failed(const char *why)
{
    if (g_lent) g_lent = NULL; else { g_view = VIEW_PLAYER; g_keyed = 1; }
    xrr_log("CDJVIEW_OFF %s; off until it is switched on again", why);
    xrr_say("NO VIEW");
}
static int room(const struct cdjv_guest *guest)      /* memory for the picture; 0 = none, and it is off */
{
    if (guest ? g_gpx != NULL : g_c != NULL) return 1;
    g_since = xrr_now_ms(); g_borrowed = g_lent != NULL;
    if (guest) { g_in = guest; g_gpx = guest->open(); } else { g_in = NULL; g_c = calloc(1, sizeof *g_c); }
    if (g_gpx || g_c) return 1;
    failed("no memory for the picture");
    return 0;
}

XRR_MAY_LACK(xrr_gain_says);                /* ../gain/gain.c: how far TRIM should go, as long as it should */
XRR_MAY_LACK(xrr_said);        /* the menu's (menu.h) */
XRR_MAY_LACK(xrr_practice_hides);                          /* practice.c: cdjv_deck.hide */
XRR_MAY_LACK(xrr_practice_on);                             /* a session runs. SHIFT + BACK ends that first, and the view with the next press */

int cdjv_classic(void) { return g_view == VIEW_CDJ && !g_lent && g_extra & CDJV_X_CLASSIC; }
static void hint(struct cdjv_state *s, int on)       /* where a deck's messages go, unless it has one */
{
    const char *const T[] = { "SHIFT + BACK: out", cdjv_quick_built ? cdjv_quick_hint() : cdjv_classic() ? "PUSH: settings" : "TURN: zoom" };
    for (int d = 0; d < 2 && on; d++) {
        struct cdjv_deck *k = &s->deck[d];
        if ((k->have & CDJV_MSG && k->msg[0]) || (s->layout == CDJV_SINGLE && d != s->show)) continue;      /* single: the small box keeps the other deck's title */
        k->have |= CDJV_MSG; k->msg_bad = 0;
        snprintf(k->msg, sizeof k->msg, "%s", T[s->layout == CDJV_SINGLE ? 0 : d]);
    }
}
/* Stems live on a deck: their reader has the same idle time of cpu1 as this, and a late page is heard. Half the pictures then.
 * An extra deck works on that core too: half of them then, but only while that core is short. (Until test16 VJ View always drew half beside
 * one, needed or not; it looks after its own pace now, visual_pace.h.) */
XRR_MAY_LACK(xrr_xd_in_use);       /* ../decks: an extra deck has a song */
XRR_MAY_LACK(xrr_xd_short);        /* ../decks/xd_power.c: measured once a second, with a gap between short and enough */
/* Where deck d is to a part of a column, for its lane alone: pos_smp stays what the player says, and all else goes by that. This thread, once for each picture.
 * us: when pos_smp was read (cdjv_us). Off: nothing is touched, and the first picture after it begins anew, for what it knew is too old */
void xrr_cdjview_smooth(int d, struct cdjv_deck *k, uint32_t us)
{
    static struct cdjv_smooth at[4];
    k->smooth = 0;
    if (!g_smooth || d < 0 || d > 3) return;
    cdjv_smooth_feed(&at[d], k->load_gen, k->loaded, (k->have & CDJV_POS) != 0, k->have & CDJV_PLAY && k->playing, k->pos_smp, us, k->reverse);
    k->pos_fine = cdjv_smooth_at(&at[d], us); k->smooth = 1;
}
static int frame_ms(void)
{
    int live = 0;
    for (int d = 0; d < 2 && !live; d++) { int bypass; unsigned muted; sct_state(d, &live, &muted, &bypass); }
    int less = !live && xrr_xd_in_use && xrr_xd_in_use() && (!xrr_xd_short || xrr_xd_short());
    return cdjv_step_ms(g_frame_ms, live || less);
}
/* ---- the picture itself is guarded (xrr_guard.h): what falls in it is off until power off, the thread and all else go on ---- */
#define OURS "CDJ View"
XRR_MAY_LACK(xrr_deck3_draw);      /* ../deckc/dc_scene.c: three decks in every layout, -1 = deck 3 is off */
struct picture { const struct cdjv_guest *guest; const struct cdjv_state *s; long now; int n; struct cdjv_canvas *top; };
static void picture(void *a) { struct picture *p = a; if (p->top) p->n = cdjv_draw(p->s, p->top); else if (p->guest) p->guest->draw(p->s, p->now); else if (!xrr_deck3_draw || (p->n = xrr_deck3_draw(p->s, g_c)) < 0) p->n = cdjv_draw(p->s, g_c); }
static void lost(const struct cdjv_guest *guest, int lent)
{
    hide("it fell"); cdjv_top_lost();
    if (guest) { if (g_gpx && guest->fell) xrr_fell_title = guest->fell(); g_gpx = NULL; } else g_c = NULL;      /* not freed: that memory may be damaged */
    if (lent) g_lent = NULL; else { if (g_last == g_view) g_last = VIEW_PLAYER; g_view = VIEW_PLAYER; }       /* the setting stays: after power off it is there again */
}
static volatile int g_guest_ms;                  /* a guest's own, slower step, while it shows */
unsigned xrr_cdjview_pace(int *step) { int f = frame_ms(), g = g_guest_ms; *step = f > g ? f : g; return g_all; }
int xrr_cdjview_asks(int *now) { if (now) *now = frame_ms(); return g_frame_ms; }
/* one frame; returns the ms until the next look */
static long frame(void)
{
    static struct cdjv_state s;
    static rrp_rect r[CDJV_MAX_RECTS];
    static long next;
    static int show;                       /* single: the deck in the pane */
    long now = xrr_now_ms();
    if ((g_lent || g_view != VIEW_PLAYER) && xrr_poll_lost && xrr_poll_lost(NULL) && !xrr_mods_on()) { g_lent = NULL; g_view = VIEW_PLAYER; }      /* whoever follows that switch may be who stands */
    int view = g_view, layout = g_layout, n = 1;
    const struct cdjv_guest *lent = g_lent, *guest = lent;
    if (!guest && view == VIEW_VJ) guest = g_guest;
    if (g_taken) { g_up = g_taken = 0; old_gone(); cdjv_info(0, 0, 0, 0); }
    if (guest ? xrr_fell(guest->name) : view == VIEW_CDJ && xrr_fell(OURS)) { lost(guest, lent != NULL); return IDLE_MS; }
    const char *why = elsewhere();
    g_looked = now;
    g_plain = !why && !(g_up && rrp_fb1_base_rects(NULL, 0));               /* else the MODS browser has the plane */
    if (guest ? g_c != NULL || (g_gpx && g_in != guest) : g_gpx != NULL) if (why || !aside(guest, view)) drop(view == VIEW_PLAYER ? "the player's own screen is on" : "the other picture takes its place");
    if (!guest && view != VIEW_CDJ) { drop("the player's own screen is on"); return g_last ? AWAY_MS : IDLE_MS; }
    if (why) { hide(why); return AWAY_MS; }
    if (!room(guest)) return IDLE_MS;
    if (!g_plain) return AWAY_MS;

    struct cdjv_canvas *top = cdjv_top(!lent && !xrr_fell(OURS), !guest); const int extra = top ? g_extra & ~CDJV_X_CLASSIC : g_extra;      /* a panel is open: both decks above it, whatever was there, and always with waveforms */
    s.extra = (uint8_t)(guest ? 0 : extra); cdjv_feed(&s, now); cdjv_plan_feed(&s);
    s.extra16 = (uint16_t)(xrr_cfg_on("cdjview_file", 0) ? CDJV_X_FILE : 0);
    for (int d = 0; d < 2; d++) if (!(s.extra16 & CDJV_X_FILE) || s.deck[d].file_type != RRP_FILE_FLAC) s.deck[d].have &= ~(uint32_t)CDJV_FLAC;
    int active = rrp_stock_active_deck();
    if (active >= 0) show = active;
    struct cdjv_canvas *c = top ? top : g_c; static const uint16_t *has;             /* what the plane shows */
    if (top) guest = NULL;
    s.layout = top ? CDJV_TOP : LAYOUT[layout]; s.show = (uint8_t)show; s.active = (uint8_t)(active + 1); s.ms = (uint32_t)now; s.cue_marks = (uint8_t)g_marks; s.extra = (uint8_t)(extra | (top ? cdjv_top_extra() : 0)); s.ahead = (g_extra & AHEAD) != 0; s.playhead_q8 = PLAYHEAD;
    for (int d = 0; d < 2; d++) xrr_cdjview_smooth(d, &s.deck[d], s.pos_us);
    static int at = -1; cdjv_zoom_fill(&s, top && !xrr_cdjview_dj() ? cdjv_top_zoom(LAYOUT[layout], g_zoom) : g_zoom, &at);
    static struct cdjv_quick quick;
    cdjv_quick_get(&quick); s.quick = quick; s.foot_lent = g_foot_asked && now - g_foot_asked < 1500;
    long span = xrr_span_in();
    struct picture p = { guest, &s, now, 1, top };
    s.deck[0].hide = s.deck[1].hide = (uint8_t)(xrr_practice_hides ? xrr_practice_hides() : 0);
    if (!guest) { cdjv_hide_deck(&s.deck[0]); cdjv_hide_deck(&s.deck[1]); }
    if (guest) { if (xrr_guarded(guest->name, picture, &p)) goto fell; if (!lent) cdjv_quick_over(&quick, "VJ VIEW", g_gpx); } else {
        int who = xrr_said ? xrr_said(s.readout, sizeof s.readout) : 0;
        if (!s.readout[0] && xrr_gain_says) who = xrr_gain_says(s.readout, sizeof s.readout) + 1;
        s.readout_deck = who > 0 ? (uint8_t)who : 0;
        hint(&s, !top && !(xrr_practice_on && xrr_practice_on()) && xrr_cdjview_hint(now) > 0); if (xrr_guarded(OURS, picture, &p)) goto fell;
        n = p.n;
    }
    g_foot = cdjv_foot_free(&s);           /* s.foot_lent makes no difference to it */
    xrr_span_out(SP_DRAW, span);
    cdjv_feed_done();
    uint32_t rows = guest && guest->rows ? guest->rows() : ~0u;      /* the guest knows what of its picture is new */
    if (!g_up && elsewhere()) return AWAY_MS;                /* a list was opened while this was drawn */
    uint16_t *pic = guest ? g_gpx : c->px; int other = g_up && pic != has;
    if (!g_up || other) {
        rrp_view v = { CDJV_W, CDJV_H, 0, 0, 255, pic, NULL, "cdjview", 1 };
        if (rrp_fb1_base_show(&v) < 0) { failed("no 800 x 480 plane"); return IDLE_MS; }
        has = pic;
        if (!top) cdjv_top_free();
        if (other) rrp_fb1_base_rects(&(rrp_rect){ 0, 0, CDJV_W, CDJV_H }, 1);
    }
    int fresh = g_oc || g_oin; if (fresh) old_gone();        /* the plane has another one by now */
    if (!g_up || fresh) {
        g_up = 1; g_shows++;
        if (SAYS(g_shows)) xrr_log("CDJVIEW_SHOWN %s", guest ? guest->name : NAME[layout]);
    } else if (!other) {
        unsigned px = 0;
        if (guest) { n = 0; for (int k = 0; k < CDJV_H / STRIP; k++) if (rows >> k & 1) r[n++] = (rrp_rect){ 0, k * STRIP, CDJV_W, STRIP }; }
        for (int i = 0; i < n; i++) {
            if (!guest) { struct cdjv_rect *q = &c->rect[i]; r[i] = (rrp_rect){ q->x, q->y, q->w, q->h }; }
            px += (unsigned)r[i].w * (unsigned)r[i].h;
        }
        span = xrr_span_in();
        rrp_fb1_base_rects(r, n);
        xrr_span_add(SP_COPY, span, px / 512);
        g_kb += px / 512;
    }
    cdjv_info(!lent, view == VIEW_CDJ ? LAYOUT[layout] : CDJV_DJ, show, now);
    long end = xrr_now_ms(), took = end - now;
    if (guest) {                                             /* how much later a guest's picture is seen: xrr_cdjview_seen */
        static long was; long every = now - was; was = now;
        if (every > 0 && every < 400 && took < 400 && rows == ~0u) { g_took_q4 += (int)(took * 16 - g_took_q4) / 8; g_every_q4 += (int)(every * 16 - g_every_q4) / 8; }
    }
    g_looked = end;
    g_frames++; g_all++; g_ms_sum += (unsigned)took; if ((unsigned)took > g_ms_max) g_ms_max = (unsigned)took;
    int step = frame_ms(), slow = guest && guest->step ? guest->step() : 0;
    g_guest_ms = slow; if (slow > step) step = slow;
    next = next + step > end ? next + step : end + 1;           /* a steady beat; late = at once, no catching up */
    if (next > end + step) next = end + step;
    return next - end;
fell:
    cdjv_feed_done(); cdjv_feed_forget(); lost(guest, lent != NULL);
    return AWAY_MS;
}
static void *view_thread(void *arg)
{
    (void)arg;
    xrr_thread_tag("cdjview", "xrr-cdjview");
    xrr_thread_background("CDJVIEW");
    long wait = 0;
    for (;;) {
        usleep((unsigned)wait * 1000);
        if (xrr_watch_look) xrr_watch_look();              /* the menu's thread looks, too: whoever is not stuck with it */
        wait = frame();
    }
    return NULL;
}
static int start_thread(void)
{
    pthread_t th; pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 128 * 1024);
    int rc = pthread_create(&th, &at, view_thread, NULL);
    pthread_attr_destroy(&at);
    return rc;
}

/* --------------------------------- the key --------------------------------- */
static void turn(int view, const char *key) { g_view = view; __atomic_store_n(&g_keyed, 1, __ATOMIC_RELEASE); xrr_log("CDJVIEW_KEY %s: %s", key, view == VIEW_CDJ ? "CDJ View" : view == VIEW_VJ ? "VJ View" : "the player's own screen"); }
XRR_MAY_LACK(xrr_knob_taken);         /* the menu's (menu.h): a mod's box or line is up and has the knob */
XRR_MAY_LACK(xrr_samples_back);             /* ../samples: BACK alone made its panel small */
XRR_MAY_LACK(xrr_box_up);
XRR_MAY_LACK(xrr_automix_back);            /* ../automix/automix_keys.h */
XRR_MAY_LACK(xrr_automix_knob);        /* the same: its window offers a choice, and has the knob alone */
XRR_MAY_LACK(xrr_deckc_back);               /* ../deckc: SHIFT + BACK takes the hands off deck C first */
XRR_MAY_LACK(xrr_groove_back);              /* ../groove: the same */
XRR_MAY_LACK(xrr_stems_back);               /* ../stems/stempage.c: the same */
XRR_MAY_LACK(xrr_samples_out);              /* ../samples: SHIFT + BACK gives the pads back first */
int cdjv_push_ours(void) { return !xrr_page_open() && !(xrr_deckc_covers && xrr_deckc_covers()) && !(xrr_automix_knob && xrr_automix_knob(0)) && (!xrr_box_up || !xrr_box_up() || cdjv_info_up()); }      /* a line takes turns only: the player's long push would switch GRID ADJUST on under the picture */
int cdjv_knob_ours(void) { return !xrr_page_open() && (!xrr_knob_taken || !xrr_knob_taken() || cdjv_info_up()); }      /* the song info is such a box, but ours */
static int view_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)      /* key thread */
{
    static volatile int shift[3], own;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    if (cdjv_quick_key(id, op, shift[1] || shift[2], b)) return 1;
    int on = g_lent || g_view != VIEW_PLAYER, free = (shift[1] || shift[2]) && g_plain && awake() && (!xrr_box_up() || cdjv_info_up());
    if (op == RRP_OP_DOWN && (id == RRP_KEY_PLAY || id == RRP_KEY_CUE || id == RRP_KEY_LOAD || id == RRP_KEY_JOGTOUCH)) cdjv_info_done();      /* the hands are on a deck: the song info gives way */
    if (id == RRP_KEY_BACK) {                                   /* the menu keeps it from the player (menu.c back_key); without SHIFT the view says how to leave */
        if (op == RRP_OP_DOWN && g_lent && (shift[1] || shift[2])) { g_lent = NULL; return 0; }      /* out of a game, also while something lies over it */
        if (op == RRP_OP_DOWN && !shift[1] && !shift[2] && xrr_samples_back && xrr_samples_back()) return 0;
        if (op == RRP_OP_DOWN && xrr_automix_back && xrr_automix_back()) return 0;      /* alone or with SHIFT: the window goes, the view stays */
        if (op != RRP_OP_DOWN || !on || !g_up || xrr_page_open() || (xrr_deckc_back && xrr_deckc_back()) || (xrr_groove_back && xrr_groove_back()) || (xrr_stems_back && xrr_stems_back())) return 0;
        if (free && !(xrr_samples_out && xrr_samples_out()) && !(xrr_practice_on && xrr_practice_on())) { const int was = g_view; turn(VIEW_PLAYER, "SHIFT + BACK"); if (xrr_tips_moment) xrr_tips_moment(was == VIEW_VJ ? TM_BACK_VJ : TM_BACK_CDJ); }
        else if (!shift[1] && !shift[2]) { g_since = xrr_now_ms(); if (xrr_tips_moment) xrr_tips_moment(TM_WAY_OUT); }
        return 0;
    }
    if (id == RRP_KEY_KNOB && op == RRP_OP_TURN) {              /* as on the player's own screen, which nobody sees now */
        if (xrr_automix_knob && xrr_automix_knob(1)) return 0;
        if (shift[1] || shift[2] || !(xrr_cdjview_shows(NULL) || (xrr_cdjview_dj() && xrr_cdjview_shows_any())) || !cdjv_knob_ours()) return 0;       /* with SHIFT it chooses the screen (the menu's) */
        if (cdjv_classic()) { xrr_say("NO WAVEFORM"); return 1; }           /* nothing to zoom: it says why, and the zoom stays for when they are back */
        int z = g_zoom + (*(const int32_t *)(b + 12) > 0 ? -1 : 1);
        if (z >= 0 && z < ZOOMS) { g_zoom = z; g_turned = 1; }
        char t[16]; cdjv_zoom_says(t, sizeof t, g_zoom); xrr_say(t);          /* at the last step too: it says that there is no more */
        return 1;
    }
    if (id != RRP_KEY_BROWSE || (op == RRP_OP_DOWN && !g_lent && xrr_page_open())) return 0;      /* over an open list or menu it closes that first */
    if (op == RRP_OP_DOWN && xrr_screen_keys && xrr_screen_keys()) { own = 0; return 0; }         /* the key rule: SHIFT + BROWSE is the stock list */
    if (!rrp_press(&own, op, op == RRP_OP_DOWN && free && (on || (g_last && xrr_mods_on())))) return 0;
    if (op != RRP_OP_DOWN) return 1;
    if (g_lent) g_lent = NULL; else turn(on ? VIEW_PLAYER : g_last, "SHIFT + BROWSE (kept from the player)");
    return 1;
}

/* -------------------------------- controls -------------------------------- */
int xrr_cdjview_foot_free(void) { g_foot_asked = xrr_now_ms() | 1; return g_foot; }
int xrr_cdjview_dj(void) { return g_dj && g_view == VIEW_VJ && !g_lent; }
int xrr_cdjview_info(int *mode) { *mode = g_view == VIEW_CDJ ? g_layout : g_view == VIEW_VJ ? GUEST : OFF; return refusal() ? -1 : 0; }
XRR_MAY_LACK(xrr_vj_four_playing);
const char *xrr_cdjview_why(int view)
{
    if (cdjv_feed_check() || rrp_stock_message() < 0) return "NOT ON THIS FIRMWARE";
    if (view != VIEW_PLAYER && xrr_fell(view == VIEW_VJ && g_guest ? g_guest->name : OURS)) return "STOPPED. RESTART";
    if (view == VIEW_VJ && xrr_vj_four_playing && xrr_vj_four_playing()) return "NOT WITH 4 DECKS";
    return view == VIEW_VJ && !g_guest ? "NOT RUNNING" : NULL;
}
static const char *start(void)             /* the thread runs from here on; else why not */
{
    const char *why = refusal();
    if (!why && xrr_wave_reader()) why = "no thread for the waveforms";
    if (!why && !g_started) {
        if (start_thread()) why = "no thread"; else g_started = 1;
        if (g_started && (xrr_onkey_install() || xrr_onkey_claim(view_key))) xrr_log("CDJVIEW_KEY not connected: no SHIFT + BROWSE");
    }
    if (why) xrr_log("CDJVIEW_REFUSED %s", why);
    return why;
}
static int g_set;                          /* what the setting said last: only a change there is followed */
static int choose(int view)                /* 0 = done, -1 = it cannot be here: the player's own screen, and the setting says so too */
{
    int missing = view == VIEW_VJ && !g_guest;
    g_lent = NULL;                         /* another screen is wanted */
    if (missing) xrr_log("CDJVIEW_SET visualiser: it does not run here");
    if (missing || (view != VIEW_PLAYER && start())) { g_view = VIEW_PLAYER; g_keyed = 1; return -1; }
    if (view != VIEW_PLAYER) g_last = view;
    if (view != g_view) xrr_log("CDJVIEW_SET %s", view == VIEW_CDJ ? NAME[g_layout] : view == VIEW_VJ ? g_guest->name : "off");
    g_view = view;
    return 0;
}
int xrr_cdjview_guest(const struct cdjv_guest *g) { g_guest = g; return cdjv_view() == VIEW_VJ ? choose(g_set = VIEW_VJ) : 0; }
int xrr_cdjview_guest_on(void) { return g_view == VIEW_VJ; }
int xrr_cdjview_ready(void) { return start() ? -1 : 0; }
/* Until its pixels are all in the plane; then it stands for one picture, so half of that; and the screen itself takes 17 ms from top to bottom */
int xrr_cdjview_seen(void) { return (g_took_q4 + g_every_q4 / 2) / 16 + 8; }
int xrr_cdjview_lend(const struct cdjv_guest *g) { if (g && (xrr_fell(g->name) || start())) return -1; g_lent = g; return 0; }


void cdjv_parts(void)                      /* what the panes show. The poll thread, and the menu's right after a change; the second of two at once has nothing to add */
{
    static const struct { const char *name; int bit; } X[] = { { "cdjview_other", CDJV_X_OTHER }, { "cdjview_phrase", CDJV_X_SECTIONS }, { "cdjview_bars", CDJV_X_BARS }, { "cdjview_key", CDJV_X_KEY }, { "cdjview_air", CDJV_X_AIR } };
    static int busy;
    char v[16]; int extra = 0;
    if (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE)) return;
    int was = g_layout, to = STACKED;
    if (!xrr_cfg("cdjview_layout", v, sizeof v)) v[0] = 0;
    for (int i = DOUBLE; i < MODES; i++) if (i != GUEST && !strcmp(v, NAME[i])) to = i;
    g_layout = to;
    if (g_layout != was && g_view == VIEW_CDJ) xrr_log("CDJVIEW_SET %s", NAME[g_layout]);
    for (unsigned i = 0; i < sizeof X / sizeof *X; i++) if (xrr_cfg_on(X[i].name, 0)) extra |= X[i].bit;
    cdjv_hide_read();
    if (xrr_cfg("cdjview_bars", v, sizeof v) && !strcmp(v, "beats")) extra |= AHEAD;
    if (!xrr_cfg("cdjview_meter", v, sizeof v)) v[0] = 0;
    if (!strcmp(v, "on")) xrr_cfg_set("cdjview_meter", "slide");              /* from before there were two: the menu knows the new words only */
    if (strcmp(v, "off")) extra |= strcmp(v, "step") ? CDJV_X_METER : CDJV_X_METER | CDJV_X_STEP;
    if (!xrr_cfg("cdjview_cues", v, sizeof v)) v[0] = 0;
    g_marks = !strcmp(v, "small") ? CDJV_CUES_SMALL : !strcmp(v, "off") ? CDJV_CUES_OFF : CDJV_CUES_LARGE;
    int look = xrr_cfg("cdjview_look", v, sizeof v);
    if (!look && (look = xrr_cfg("cdjview_waves", v, sizeof v) && !strcmp(v, "classic"))) xrr_cfg_set("cdjview_look", v);      /* its name for one build: the menu knows the new one only */
    if (look && !strcmp(v, "classic")) extra |= CDJV_X_CLASSIC;
    g_smooth = xrr_cfg_on("smooth_wave", 1);
    int fps = 0;
    if (xrr_cfg("cdjview_fps", v, sizeof v)) for (const char *p = v; *p >= '0' && *p <= '9' && fps < 1000; p++) fps = fps * 10 + (*p - '0');
    g_frame_ms = fps >= 5 && fps <= 40 ? 1000 / fps : 50;
    g_extra = extra; g_dj = xrr_cfg_on("vj_decks", 0); xrr_deck_set_follow();
    if (g_turned) { g_turned = 0; xrr_cfg_set("cdjview_zoom", cdjv_zoom_word(g_zoom)); }
    if (!xrr_cfg("cdjview_zoom", v, sizeof v)) v[0] = 0;
    int zoom = cdjv_zoom_read(v, xrr_cdjview_dj() ? CDJV_DJ : LAYOUT[g_layout]);
    if (v[0] && strcmp(v, "normal") && strcmp(v, cdjv_zoom_word(zoom)))          /* near, far, 16: the menu knows the full words only */
        xrr_cfg_set("cdjview_zoom", (v[0] >= '1' && v[0] <= '9') || !strcmp(v, "near") || !strcmp(v, "far") || !strcmp(v, "song") ? cdjv_zoom_word(zoom) : "normal");
    if (!g_turned) g_zoom = zoom;
    __atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
}
static void follow(int first)              /* poll thread: the setting, or a key that changed the view before it */
{
    if (first && !screens_extendrr()) cdjv_view_say(VIEW_PLAYER);      /* start = stock */
    int old = cdjv_view_old(first, first ? cdjv_view() : g_set), view = cdjv_view();
    if (old >= 0 && view == g_set) { cdjv_view_say(old); view = cdjv_view(); }
    cdjv_parts();
    if (__atomic_exchange_n(&g_keyed, 0, __ATOMIC_ACQ_REL)) { view = g_view; cdjv_view_say(view); g_set = view; return; }
    if (view == g_set || (first && view == VIEW_VJ && !g_guest)) return;      /* its module starts after this one: xrr_cdjview_guest */
    g_set = view;
    if (choose(view) && !first) xrr_say("NO VIEW");
}
static int cdjview_init(void)
{
    follow(1);
    return g_set != VIEW_PLAYER && g_view == VIEW_PLAYER ? -1 : 0;      /* refused: says so in the log and in Info, and counts as refused */
}
static void cdjview_poll(void)
{
    static long last;
    long now = xrr_now_ms();
    static long still; long looked = g_looked; int late = xrr_now_ms() - looked >= STALL_MS;      /* twice the same last look: this thread may have been held up itself */
    if (g_up && !g_taken && late && looked == still && !rrp_fb1_base_hide_try()) { g_taken = 1; xrr_log("CDJVIEW_STALLED no time for a look at the player's screen for %ld ms: its own screen is back", xrr_now_ms() - looked); }
    still = late ? looked : -1;
    follow(0);
    int bands = 1; xrr_wave_info(&bands); cdjv_stock_tick(now, g_view == VIEW_CDJ && !bands && !cdjv_classic());
    if (now - last < STAT_MS) return;
    unsigned n = g_frames, sum = g_ms_sum, most = g_ms_max, kb = g_kb;
    g_frames = g_ms_sum = g_ms_max = g_kb = 0;
    if (n && last) xrr_log("CDJVIEW_STAT %ld s: %u frames, %u ms each (most %u), %u KB copied a second", (now - last) / 1000, n, sum / n, most, (unsigned)((uint64_t)kb * 1000 / (uint64_t)(now - last)));
    last = now;
}
const xrr_module xrr_mod_cdjview = { "cdjview", 0, cdjview_init, cdjview_poll, 1 };
