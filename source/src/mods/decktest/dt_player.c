/* dt_player.c -- ExtendRR, deck test: the player and the DJ. See dt_player.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../decks/xd_look.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/media.h"
#include "../../platform/peek.h"
#include "../telemetry/tele_read.h"
#include "dt_controls.h"
#include "dt_plan.h"
#include "dt_player.h"
#include "../../ui/say.h"
#include "../../platform/stockui.h"
#include "../rrfx/rrfx.h"
#include "../../platform/stockrest.h"

/* only in the version with the whole menu, or only in a newer one */
XRR_MAY_LACK(xrr_cfg_set);
XRR_MAY_LACK(xrr_page_open);
XRR_MAY_LACK(rrp_stock_message);
XRR_MAY_LACK(rrp_stock_elsewhere);
XRR_MAY_LACK(xrr_beatfx_on);
XRR_MAY_LACK(tele_known);
XRR_MAY_LACK(tele_mix);
XRR_MAY_LACK(xrr_stock_rest);                  /* src/platform/stockrest.h */
XRR_MAY_LACK(xrr_stock_resting);

/* ---- a deck ---- */
void dt_side(int d, int32_t need, int tempo, struct dt_side *o)
{
    struct xd_real r; struct rrp_transport t; struct rrp_status st; uint32_t seen, state = 0, id = 0; int kind = 0;
    memset(o, 0, sizeof *o);
    xd_real_deck(d, &r);
    o->playing = r.playing; o->loaded = r.loaded; o->left_ms = -1;
    if (!rrp_deck_rec(d, &state, &kind, &id)) o->song = id * 4 + (uint32_t)(kind & 3);
    if (!rrp_deck_transport(d, &t, &seen) && t.total_ms > 0) o->left_ms = t.total_ms - t.elapsed_ms;
    int known = !rrp_deck_status(d, &st);
    if (known) { o->rate = st.rate_x100; o->sync = st.sync != 0; }
    int32_t left = o->left_ms;                                             /* of the song; faster, it lasts less long */
    if (left > 0 && o->rate > -9500) left = (int32_t)((int64_t)left * 10000 / (10000 + o->rate));
    unsigned s = left > 0 ? (unsigned)left / 1000 : 0; int v = o->rate, a = v < 0 ? -v : v;
    if (!r.loaded || !r.playing) { o->state = DT_SILENT; snprintf(o->say, sizeof o->say, r.loaded ? "stopped" : "empty"); }
    else if (r.tempo < 0) { o->state = DT_NO_TEMPO; snprintf(o->say, sizeof o->say, "MASTER TEMPO is off"); }
    else if (tempo && known && a < DT_TEMPO_X100) { o->state = DT_SLOW; snprintf(o->say, sizeof o->say, "the tempo is %s%d.%d %%, it has to be +6 %%", v < 0 ? "-" : "+", a / 100, a / 10 % 10); }
    else if (o->left_ms >= 0 && left < need) { o->state = DT_SHORT; snprintf(o->say, sizeof o->say, "only %u:%02u left", s / 60, s % 60); }
    else if (o->left_ms < 0) snprintf(o->say, sizeof o->say, "ready");
    else snprintf(o->say, sizeof o->say, "ready, %u:%02u left", s / 60, s % 60);
}
int dt_files_there(char path[2][512])
{
    struct rrp_fst st;
    for (int d = 0; d < 2; d++) if (path[d][0] && rrp_file_stat(path[d], &st)) return 0;
    return 1;
}
int dt_warning(void) { return rrp_stock_message && rrp_stock_message() > 0; }
int dt_covered(void)
{
    static int known;                    /* its main screen was seen: ExtendRR knows this player's screens. Else only a message counts (as in headroom.c) */
    int away = rrp_stock_elsewhere && rrp_stock_elsewhere() != NULL;
    known |= !away;
    return dt_warning() || (known && away);
}

/* ---- the screens ---- */
enum { VIEW, LAYOUT, PICTURE, PRACTICE, REST, OWNS };
static struct { const char *key, *def; char was[24]; int moved; } g_own[OWNS] = { { "view", "player", "", 0 }, { "cdjview_layout", "stacked", "", 0 }, { "vj_picture", "aurora", "", 0 }, { "practice", "off", "", 0 }, { "stock_covered", "", "", 0 } };
#define HEAVIEST "lasers"                /* of VJ View, by the headroom test on the player: 0 % of the second processor left */
static int g_any;
void dt_scene_bench(int any) { g_any = any; }
static void set(int i, const char *val)
{
    if (!xrr_cfg_set) return;
    if (!g_own[i].moved && !xrr_cfg(g_own[i].key, g_own[i].was, sizeof g_own[i].was)) snprintf(g_own[i].was, sizeof g_own[i].was, "%s", g_own[i].def);
    g_own[i].moved = 1;
    xrr_cfg_set(g_own[i].key, val);
}
int dt_rests(void) { return xrr_stock_rest && xrr_stock_resting && xrr_stock_resting() >= 0; }
void dt_scene(int what)
{
    char v[24];
    if (xrr_cfg("practice", v, sizeof v) && strcmp(v, "off")) set(PRACTICE, "off");          /* its box is on the same plane */
    if (what == DT_VJ) { set(PICTURE, HEAVIEST); set(VIEW, "vj view"); }
    else if (what != DT_LONG) { set(LAYOUT, "stacked"); set(VIEW, "cdj view"); }
    if (what == DT_LONG || !dt_rests()) return;
    if (!g_own[REST].moved && !xrr_cfg("stock_covered", g_own[REST].was, sizeof g_own[REST].was)) strcpy(g_own[REST].was, xrr_stock_resting() > 0 ? "on" : "off");
    g_own[REST].moved = 1;
    xrr_stock_rest(what != DT_DRAW);
}
int dt_scene_holds(int what)
{
    char v[24];
    if (what == DT_LONG || g_any || !xrr_cfg("view", v, sizeof v)) return 1;
    return !strcmp(v, what == DT_VJ ? "vj view" : "cdj view");
}
void dt_scene_back(void)
{
    for (int i = 0; i < OWNS; i++) {
        if (!g_own[i].moved) continue;
        g_own[i].moved = 0;
        if (i == REST) xrr_stock_rest(!strcmp(g_own[i].was, "rest") || !strcmp(g_own[i].was, "on")); else xrr_cfg_set(g_own[i].key, g_own[i].was);
    }
}

/* ---- what the DJ does: key thread ---- */
static volatile unsigned g_touched; static volatile int g_turned;
static struct dt_controls *g_ctl; static pthread_mutex_t g_ctl_m = PTHREAD_MUTEX_INITIALIZER;
static int of_a_deck(unsigned id)        /* a button that changes what a deck plays, or reads from the stick */
{
    return (id >= RRP_KEY_PLAY && id <= 0x4125u && id != RRP_KEY_SHIFT && id != RRP_KEY_VINYL && id != RRP_KEY_TEMPO) || id == RRP_KEY_LOAD || id == RRP_KEY_JOGTOUCH ||
           id == RRP_KEY_TRACKFWD || id == RRP_KEY_TRACKREV || id == RRP_KEY_CALLNEXT || id == RRP_KEY_CALLPREV;
}
static int sees(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    int32_t v = 0;
    (void)ch;
    if (op == RRP_OP_DOWN && of_a_deck(id)) g_touched = id;
    if (key && (op == RRP_OP_TURN || op == RRP_OP_ANALOG)) memcpy(&v, key + 12, 4);
    if (id == RRP_KEY_KNOB && op == RRP_OP_TURN && ((xrr_page_open && xrr_page_open()) || dt_covered())) __atomic_fetch_add(&g_turned, v < 0 ? -v : v, __ATOMIC_RELAXED);
    if (g_ctl) {
        pthread_mutex_lock(&g_ctl_m);
        if (g_ctl && op != RRP_OP_HOLD) dt_controls_key(g_ctl, id, v, xrr_now_ms());
        pthread_mutex_unlock(&g_ctl_m);
    }
    return 0;
}
void dt_keys_install(void)
{
    static int in;
    if (in) return;
    in = 1;
    if (xrr_onkey_claim(sees)) xrr_log("DECKTEST keys are not seen: no place");
}
unsigned dt_key_seen(void) { return __atomic_exchange_n(&g_touched, 0, __ATOMIC_ACQ_REL); }
int dt_turns(void) { return __atomic_exchange_n(&g_turned, 0, __ATOMIC_ACQ_REL); }
void dt_controls_watch(struct dt_controls *c) { pthread_mutex_lock(&g_ctl_m); g_ctl = c; pthread_mutex_unlock(&g_ctl_m); }
void dt_controls_lock(void) { pthread_mutex_lock(&g_ctl_m); }
void dt_controls_unlock(void) { pthread_mutex_unlock(&g_ctl_m); }

static int mix(struct tele_mix *m) { static int known = -1; if (known < 0) known = tele_known && tele_mix && tele_known(); return known && !tele_mix(m); }
int dt_fx_state(void)
{
    struct tele_mix m; int on = xrr_beatfx_on ? xrr_beatfx_on() : -1;
    if (on < 0 || !mix(&m)) return -1;
    int away = 0, lit = 0;
    for (int d = 0; d < 2; d++) { away |= m.knob[d][KN_COLOR] < 350 || m.knob[d][KN_COLOR] > 650; lit |= (m.cfx[d] & 0xff) != 0; }
    return (on > 0) | away << 1 | lit << 2;
}
int dt_fader(int d) { struct tele_mix m; return mix(&m) ? m.knob[d][KN_FADER] : -1; }
static int there(uint32_t code) { uint32_t w; return !rrp_peek_word(code, &w) && w != 0; }
int dt_switch(int control, int32_t *engine, int32_t *raw)
{
    struct tele_mix m; void *dj;
    *engine = *raw = -1;
    if (control == DT_K_CROSS || control == DT_K_THRU) {
        if (!mix(&m)) return -1;
        *raw = (int32_t)m.curves;
        if (control == DT_K_CROSS) *engine = m.cross;
        return -1;                       /* which number is THRU is not known: what the switch sends, and this number before and after, go into the log */
    }
    if ((control != DT_K_MIC && control != DT_K_AUXOFF) || !there(DJIF_GETVALID) || !there(A_DJ_GETAUXATT) || !(dj = xrr_dj())) return -1;
    if (control == DT_K_MIC) { *raw = CALL(int (*)(void *, int), DJIF_GETVALID)(dj, DJ_CH_MIC); return *raw == 0; }
    *raw = CALL(int (*)(void *), A_DJ_GETAUXATT)(dj);
    return *raw == 0;                    /* rr108.h: 0 = muted */
}
