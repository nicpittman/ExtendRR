/* samples.c -- SAMPLE PAD module of ExtendRR: the pads play short sounds of your own over the music.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings: sample_pad = off (default) / on, sample_key, sample_volume, sample_load_ends, sample_1 .. sample_8 (config/ExtendRR.txt). The
 * page More > Sample pad changes them while the player runs. The sounds: smp_load.c.
 *
 * HOT CUE held for half a second: the four pads of that deck are samples. Why this key: the player acts on HOT CUE only when it is let go
 * and does nothing with a long press (CODE, rr108.h), so the press can wait here without making anything late: let go sooner, the
 * press and its release go to everybody at that moment, which is the moment the player would have acted. BEAT LOOP opens stems on a song with stems, and
 * the other two pad mode buttons act on the press. sample_key = slip loop / beat jump takes one of those; then a short press of it
 * counts when it is let go.
 *
 * Samples and hot cues must never be mixed up, so:
 *   it never comes on by itself, and the sign (smp_sign.c) and the lights (smp_led.c) are there as long as it is on;
 *   any pad mode button ends it at once. Is the deck in that button's mode already, the press does only that, so the page stays;
 *   BACK makes the panel (smp_panel.c) a thin line; SHIFT + BACK ends it on both decks, a new song on that deck (sample_load_ends), a computer, RR Arcade and the demo too;
 *   while it is on nobody else sees a pad, also with SHIFT: SHIFT + pad stops that sound, it can not delete a hot cue.
 *
 * What a pad does: ONE SHOT plays the sound to its end; HOLD while the pad is held; BEAT starts it on the next beat of the master deck
 * (smp_beat.c), at once if there is none. A press while it sounds starts it again.
 *
 * A pad without a sound catches what its deck just played and plays it as a loop: catch.c. And there is a second page on which all eight do:
 * HOT CUE held opens the page that was there last; held once more, on a side whose pads are samples already, it is the other page.
 *
 * Off, without a good sound, or refused: no key is looked at, nothing in the player is changed. The sounds go in at the master, before
 * the MASTER knob (src/core/xrr_master.c). Threads: the key thread gives orders, the sound thread answers them (smp_voice.h).
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../ask/menu.h"
#include "smp_int.h"
#include "catch.h"
#include "../../ask/busy.h"

#define HOLD_MS   500
#define TICK_US   25000
#define AGAIN_MS  5000                     /* nothing found: look at the stick again after so long */
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_SEQ_CST)

const char *const SMP_MODE_NAME[SMP_MODES] = { "one shot", "hold", "beat" };
const char *const SMP_KEY_NAME[SMP_KEYS] = { "hot cue", "slip loop", "beat jump" };
static const unsigned KEY_ID[SMP_KEYS] = { RRP_KEY_HOTCUE, RRP_KEY_SLIPLOOP, RRP_KEY_BEATJUMP };
const int SMP_VOLUME[SMP_VOLUMES] = { 50, 75, 100, 125, 150 };

static int g_in, g_live;                   /* the hooks: 0 not tried, 1 in, -1 refused; the setting, and All mods */
static int g_mode[SMP_PADS], g_key, g_vol = 100, g_ends = 1;
static int g_pads[2];                      /* the pads of this deck are samples, as long as nobody came after us (smp_over.c) */
static uint32_t g_order[SMP_PADS];         /* to the sound thread: smp_voice.h */
static unsigned g_have, g_sounding;        /* a bit for each pad: its sound is in g_new; what the sound thread said last */
static struct { const int16_t *pcm; uint32_t frames; int ch; } g_new[SMP_PADS];
static long g_nobeat[2];
enum { IDLE, ARMED, OPENED };
static struct { int st, turns; long at; } g_arm[2];      /* the button is down; turns: the pads were open already, see mode_key */

int smp_mode(int p) { return GET(g_mode[p]); }
int smp_key(void) { return GET(g_key); }
int smp_volume(void) { return GET(g_vol); }
int smp_load_ends(void) { return GET(g_ends); }
int smp_on(void) { return GET(g_in) == 1 && GET(g_live); }
int smp_refused(void) { return GET(g_in) < 0; }
unsigned smp_sounding(void) { return GET(g_sounding); }
static int catches(void) { return ctc_on && ctc_on(); }      /* there is the page CATCH, so HOT CUE held always has something to open */
int smp_no_beat(int d) { long t = GET(g_nobeat[d]); return t && xrr_now_ms() - t < 1500; }
int xrr_samples_pads(int d) { return GET(g_pads[d]) && !smp_over(d); }

/* ---- sound thread ---- */
static void mix(float *lr, int n)
{
    static struct smp_mix m; static unsigned got;
    uint32_t o[SMP_PADS]; unsigned have = GET(g_have), now;
    for (int p = 0; p < SMP_PADS; p++) {
        o[p] = GET(g_order[p]);
        if ((have & ~got) >> p & 1) { m.v[p].pcm = g_new[p].pcm; m.v[p].ch = g_new[p].ch; m.v[p].frames = m.v[p].at = g_new[p].frames; }
    }
    got = have;
    now = smp_run(&m, lr, n, o, (float)GET(g_vol) / 100, smp_on());
    if (now != g_sounding) SET(g_sounding, now);
    if (ctc_mix) ctc_mix(lr, n, (float)GET(g_vol) / 100);
    if (now || (ctc_idle && !ctc_idle())) return;
    xrr_master_run(XRR_MASTER_SAMPLES, 0);                  /* silent: from the next block on this is not called */
    for (int p = 0; p < SMP_PADS; p++) if (GET(g_order[p]) != o[p]) { xrr_master_run(XRR_MASTER_SAMPLES, 1); break; }      /* an order came between the two */
}
static void order(int p, int what, uint32_t frames)
{
    uint32_t was = GET(g_order[p]);
    if (!(GET(g_have) >> p & 1)) return;
    while (!__atomic_compare_exchange_n(&g_order[p], &was, smp_order(was, what, frames), 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) { }
    xrr_master_run(XRR_MASTER_SAMPLES, 1);
}
void smp_sound(int p, const int16_t *pcm, uint32_t frames, int ch)
{
    g_new[p].pcm = pcm; g_new[p].frames = frames; g_new[p].ch = ch;
    __atomic_fetch_or(&g_have, 1u << p, __ATOMIC_SEQ_CST);
}

/* ---- on and off ---- */
static int lent(void) { return xrr_cdjview_lent && xrr_cdjview_lent(); }
static int may_open(int d) { return smp_on() && (GET(g_have) >> (4 * d) & 15 || catches()) && !lent() && rrp_computer_mode() != 1; }
static void close_pads(int d, const char *why)
{
    if (!__atomic_exchange_n(&g_pads[d], 0, __ATOMIC_SEQ_CST)) return;
    for (int n = 0; n < 4; n++) order(4 * d + n, SMP_CANCEL, 0);      /* what sounds, sounds on; what waits for a beat does not come */
    xrr_log("SAMPLES deck %d: the pads are the player's again (%s)", d + 1, why);
}

/* ---- key thread ---- */
static void press(int d, int n)
{
    int32_t in = 0;
    if (smp_mode(4 * d + n) == SMP_BEAT && (in = smp_next_beat()) < 0) { in = 0; SET(g_nobeat[d], xrr_now_ms()); }
    order(4 * d + n, SMP_START, (uint32_t)in);
}
static int pad_key(int d, int n, unsigned op, int shifted)
{
    static volatile int own[2][4]; static int holds[2][4];
    int down = op == RRP_OP_DOWN, armed = ARMED;
    /* a pad while the button that ends it is still down: that was a short one, so the pad is a hot cue */
    if (down && GET(g_arm[d].turns) == 4 && __atomic_compare_exchange_n(&g_arm[d].st, &armed, IDLE, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) close_pads(d, "a pad");
    if (!rrp_press(&own[d][n], op, down && xrr_samples_pads(d) && !lent())) return 0;
    if ((op == RRP_OP_UP || op == RRP_OP_CANCEL) && ctc_let_go) ctc_let_go(4 * d + n);
    if (down && ctc_press && ctc_press(4 * d + n, shifted)) { holds[d][n] = 0; return 1; }
    if (down) {
        holds[d][n] = !shifted && smp_mode(4 * d + n) == SMP_HOLD;
        if (shifted) order(4 * d + n, SMP_STOP, 0); else press(d, n);
    } else if ((op == RRP_OP_UP || op == RRP_OP_CANCEL) && holds[d][n]) { holds[d][n] = 0; order(4 * d + n, SMP_STOP, 0); }
    return 1;
}
/* The deck is in this button's mode under the samples: to the player the press would be one for the other page */
static int same_mode(int d, unsigned id)
{
    static const unsigned OF[] = { RRP_KEY_HOTCUE, RRP_KEY_HOTCUE, RRP_KEY_BEATLOOP, RRP_KEY_SLIPLOOP, RRP_KEY_BEATJUMP };
    uint32_t pl = 0, inn = 0, mode = 0; int stems = 0, bypass; unsigned muted;
    if (rrp_deck_innards(d, &pl, &inn) || rrp_peek_word(inn + PI_PADMODE, &mode) || mode > 4) return 0;
    sct_state(d, &stems, &muted, &bypass);
    return !stems && OF[mode] == id;                          /* stems were there before the samples: that button ends them as well */
}
static int mode_key(int d, unsigned id, unsigned op)
{
    static const char *const NAME[] = { "HOT CUE", "BEAT LOOP", "BEAT JUMP", "SLIP LOOP" };
    static int own[2][4];                                     /* 1 = this press is over, 2 = it may become a hold, 3 and 4 = the same with the pads open; 4: the deck is in that mode */
    int *o = &own[d][id - RRP_KEY_HOTCUE], was = *o, armed = ARMED;
    if (op == RRP_OP_DOWN) {
        *o = 0;
        if (xrr_samples_pads(d) && id == KEY_ID[smp_key()] && catches()) {      /* two pages: short it is over, as ever, but only when it is let go; held it is the other page */
            *o = same_mode(d, id) ? 4 : 3; SET(g_arm[d].turns, *o); SET(g_arm[d].at, xrr_now_ms()); SET(g_arm[d].st, ARMED);
            return 1;
        }
        if (xrr_samples_pads(d)) { *o = same_mode(d, id); close_pads(d, NAME[id - RRP_KEY_HOTCUE]); return *o != 0; }
        if (smp_over(d) & SMP_OVER_GROOVE) close_pads(d, NAME[id - RRP_KEY_HOTCUE]);      /* this side is to be the player's, not samples again. With Deck 3 the button is Deck 3's */
        if (id == KEY_ID[smp_key()] && may_open(d)) { *o = 2; SET(g_arm[d].turns, 0); SET(g_arm[d].at, xrr_now_ms()); SET(g_arm[d].st, ARMED); }
        return *o != 0;
    }
    if (!was || (op != RRP_OP_UP && op != RRP_OP_CANCEL)) return was != 0;
    *o = 0;
    if (was >= 2 && __atomic_compare_exchange_n(&g_arm[d].st, &armed, IDLE, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
        if (was > 2) close_pads(d, NAME[id - RRP_KEY_HOTCUE]);
        return was == 4 ? 1 : XRR_KEY_TAP;                    /* a short one: everybody gets it now */
    }
    if (was >= 2) SET(g_arm[d].st, IDLE);
    return 1;
}
/* SHIFT + BACK gives the pads back, and that is all it does: CDJ View and VJ View stay, the next press leaves them (as with the groovebox,
 * gro_keys.c xrr_groove_back). The view may be asked about the press before this or after it, so for a moment afterwards it still counts */
static volatile long g_outed = -1000;
XRR_MAY_LACK(xrr_stems_back);
static int out_ours(void)
{
    if (xrr_page_open() || (!xrr_samples_pads(0) && !xrr_samples_pads(1))) return 0;
    /* SHIFT + BACK releases both sets of pads if the stems page is over the sampler. */
    return !xrr_box_up() || (xrr_stems_back && xrr_stems_back());
}
int xrr_samples_out(void) { return xrr_now_ms() - __atomic_load_n(&g_outed, __ATOMIC_RELAXED) < 50 || out_ours(); }
static int samples_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], back, ends[2];
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    int shifted = shift[1] || shift[2];
    if (id == RRP_KEY_BACK) {
        int take = op == RRP_OP_DOWN && shifted && out_ours();
        if (take) { __atomic_store_n(&g_outed, xrr_now_ms(), __ATOMIC_RELAXED); close_pads(0, "SHIFT + BACK"); close_pads(1, "SHIFT + BACK"); }
        if (op == RRP_OP_DOWN && !shifted) take = smp_panel_back();      /* the panel becomes the thin line */
        return rrp_press(&back, op, take);
    }
    if ((id == RRP_KEY_BEATL || id == RRP_KEY_BEATR) && ctc_beat_key && ctc_beat_key(id == RRP_KEY_BEATR, op)) return 1;      /* only while a loop's pad is held */
    if (ch < 1 || ch > 2) return 0;
    if (id == RRP_KEY_HOTCUE && rrp_press(&ends[ch - 1], op, op == RRP_OP_DOWN && shifted && ctc_end_all && ctc_end_all())) return 1;
    if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) return pad_key((int)ch - 1, (int)(id - RRP_KEY_PAD1), op, shifted);
    return id >= RRP_KEY_HOTCUE && id <= RRP_KEY_SLIPLOOP ? mode_key((int)ch - 1, id, op) : 0;
}

/* ---- its own thread: the half second, and what ends it ---- */
static struct { uint32_t id; int loads; } g_song[2];
static int new_song(int d, int now)        /* now 1: this is the song from here on */
{
    uint32_t st = 0, id = 0; int kind = 0, is;
    if (rrp_deck_rec(d, &st, &kind, &id)) return 0;
    id ^= (uint32_t)kind << 28; is = !now && ((st == RRP_DECK_LOADING && !g_song[d].loads) || (st == RRP_DECK_LOADED && id != g_song[d].id));
    if (now || st == RRP_DECK_LOADING || st == RRP_DECK_LOADED) { g_song[d].loads = st == RRP_DECK_LOADING; if (now || st == RRP_DECK_LOADING) g_song[d].id = id; }
    return is;
}
static void hands(void)
{
    static int n; int look = !(++n & 7), opened = 0;
    for (int d = 0; d < 2; d++) {
        int armed = ARMED;
        if (GET(g_arm[d].st) == ARMED && xrr_now_ms() - GET(g_arm[d].at) >= HOLD_MS && __atomic_compare_exchange_n(&g_arm[d].st, &armed, OPENED, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST) && may_open(d)) {
            if (GET(g_arm[d].turns)) { if (xrr_samples_pads(d)) ctc_page_turn(); continue; }
            new_song(d, 1);
            if (ctc_page_opens) ctc_page_opens(GET(g_have) != 0);
            smp_panel_opens(d); SET(g_pads[d], 1); opened = 1 << d;
            smp_over_look(opened, GET(g_pads[0]) | GET(g_pads[1]) << 1);
            xrr_log("SAMPLES deck %d: the pads are samples (%s held)", d + 1, SMP_KEY_NAME[smp_key()]);
        }
        if (!GET(g_pads[d])) continue;
        if (!smp_on()) close_pads(d, "switched off");
        else if (lent()) close_pads(d, "a game or the demo has the screen");
        else if (look && rrp_computer_mode() == 1) close_pads(d, "a computer has the player");
        else if (look && new_song(d, 0) && smp_load_ends()) close_pads(d, "a new song");
    }
    if (!opened) smp_over_look(0, GET(g_pads[0]) | GET(g_pads[1]) << 1);
}
static void *smp_hands(void *arg)
{
    (void)arg;
    xrr_thread_tag("SAMPLEKEYS", "xrr-smpkeys");
    for (;;) {
        hands();
        if (ctc_turn) ctc_turn(smp_on() && rrp_computer_mode() != 1);      /* also under a game or the demo: a loop goes on */
        usleep(TICK_US);
    }
    return NULL;
}

/* ---- the settings, poll thread and menu thread ---- */
static int choice(const char *key, const char *const *name, int n, int def)
{
    char v[16];
    if (xrr_cfg(key, v, sizeof v)) for (int i = 0; i < n; i++) if (!strcmp(v, name[i])) return i;
    return def;
}
void smp_options(void)
{
    static const char *const PERCENT[SMP_VOLUMES] = { "50", "75", "100", "125", "150" };
    char key[12] = "sample_1";
    for (int p = 0; p < SMP_PADS; p++) { key[7] = (char)('1' + p); SET(g_mode[p], choice(key, SMP_MODE_NAME, SMP_MODES, SMP_ONE_SHOT)); }
    SET(g_key, choice("sample_key", SMP_KEY_NAME, SMP_KEYS, SMP_KEY_HOTCUE));
    SET(g_vol, SMP_VOLUME[choice("sample_volume", PERCENT, SMP_VOLUMES, 2)]);
    SET(g_ends, xrr_cfg_on("sample_load_ends", 1));
    if (ctc_options) ctc_options();
}
static void put_in(void)                   /* the first sound is there */
{
    pthread_t th; pthread_attr_t at; int bad;
    if (g_in || !(GET(g_have) || catches())) return;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 64 * 1024);
    bad = xrr_onkey_install() || xrr_master_install() || xrr_master_set_mix(XRR_MASTER_SAMPLES, mix) || pthread_create(&th, &at, smp_hands, NULL) || xrr_onkey_claim(samples_key);
    pthread_attr_destroy(&at);
    SET(g_in, bad ? -1 : 1);
    if (bad) xrr_log("SAMPLES_REFUSED no way to the keys or into the sound");
    else { smp_beat_ok(); smp_panel_in(); xrr_log("SAMPLES ready: hold %s", SMP_KEY_NAME[smp_key()]); }
}
static void samples_poll(void)
{
    static long tried;
    long now = xrr_now_ms(); int f = smp_folder();
    smp_options();
    if (!GET(g_live) || g_in < 0) return;
    if (f == SMP_NOT_READ || (f < SMP_READING && now - tried >= AGAIN_MS)) { tried = now; smp_load_start(); }
    put_in();
    if (g_in > 0) smp_led_poll();
}
static void samples_live(int on)
{
    SET(g_live, on);
    if (!on) for (int d = 0; d < 2; d++) close_pads(d, "switched off");
}
static int samples_init(void)
{
    static const uint32_t W[][2] = SMP_WORDS;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { xrr_log("SAMPLES_REFUSED 0x%x holds %08x, expected %08x", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); g_in = -1; return -1; }
    }
    smp_options();
    samples_live(xrr_cfg_on("sample_pad", 0) && xrr_mods_on());
    return 0;
}

/* ---- the row in the menu ---- */
int xrr_samples_row(char *t, size_t n)
{
    static const char *const MISSING[] = { [SMP_NOT_READ] = "ON", [SMP_NO_STICK] = "NO STICK", [SMP_NO_FOLDER] = "NO FOLDER", [SMP_NO_FILE] = "NO SOUNDS", [SMP_READING] = "READING" };
    int f = smp_folder(), some = GET(g_have) != 0 || catches();
    if (smp_refused()) { snprintf(t, n, "REFUSED"); return SMP_ROW_REFUSED; }
    if (!GET(g_live)) { snprintf(t, n, "OFF"); return SMP_ROW_OFF; }
    if (some) { snprintf(t, n, "ON"); return SMP_ROW_ON; }
    snprintf(t, n, "%s", f == SMP_READ ? "NO SOUNDS" : MISSING[f]);
    return f == SMP_NOT_READ || f == SMP_READING ? SMP_ROW_ON : SMP_ROW_MISSING;
}
const char *xrr_samples_help(void)
{
    char t[12]; int f = smp_folder(), row = xrr_samples_row(t, sizeof t);
    if (row == SMP_ROW_REFUSED) return "Not available on this player: the log says why";
    if (row == SMP_ROW_ON && !GET(g_have) && f > SMP_NOT_READ && f != SMP_READING) return "Empty pads catch loops. For your own sounds: folder SAMPLES next to ExtendRR.txt, up to 8 files";
    if (row != SMP_ROW_MISSING) return NULL;
    return f == SMP_NO_STICK ? "Insert the ExtendRR stick. Copy your sounds to a folder SAMPLES on it" : f == SMP_NO_FOLDER ? "Make a folder SAMPLES next to ExtendRR.txt with up to 8 short sounds"
         : f == SMP_NO_FILE ? "The folder SAMPLES is empty. Copy up to 8 short WAV or MP3 files to it" : "No file in SAMPLES can play. PUSH: the page says why";
}
const xrr_module xrr_mod_samples = { .name = "sample_pad", .init = samples_init, .poll = samples_poll, .dynamic = 1, .live = samples_live };
