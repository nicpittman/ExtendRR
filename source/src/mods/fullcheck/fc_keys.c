/* fc_keys.c -- ExtendRR: Full check, the table of all keys and what each of them did (see fc_keys.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The numbers are platform/input.h's. The order is the one of the panel, so that a hand can go along it.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../arcade/arc_keys.h"
#include "fc_keys.h"

#define DECK_(p, c) \
    { RRP_KEY_LOOPIN, c, p, FK_BUTTON, 0, "LOOP IN" }, { RRP_KEY_LOOPOUT, c, p, FK_BUTTON, 0, "LOOP OUT" }, { RRP_KEY_RELOOP, c, p, FK_BUTTON, 0, "RELOOP" }, \
    { RRP_KEY_CALLPREV, c, p, FK_BUTTON, 0, "CALL <" }, { RRP_KEY_CALLNEXT, c, p, FK_BUTTON, 0, "CALL >" }, { RRP_KEY_CUEDELETE, c, p, FK_BUTTON, 1, "DELETE" }, \
    { RRP_KEY_TRACKREV, c, p, FK_BUTTON, 0, "TRACK <" }, { RRP_KEY_TRACKFWD, c, p, FK_BUTTON, 0, "TRACK >" }, { RRP_KEY_SEARCHREV, c, p, FK_BUTTON, 0, "SEARCH <" }, \
    { RRP_KEY_SEARCHFWD, c, p, FK_BUTTON, 0, "SEARCH >" }, { RRP_KEY_CUEMEMORY, c, p, FK_BUTTON, 1, "MEMORY" }, { RRP_KEY_VINYL, c, p, FK_BUTTON, 1, "VINYL" }, \
    { RRP_KEY_SYNC, c, p, FK_BUTTON, 0, "SYNC" }, { RRP_KEY_MASTER, c, p, FK_BUTTON, 0, "MASTER" }, { RRP_KEY_TEMPORANGE, c, p, FK_BUTTON, 0, "TEMPO RANGE" }, \
    { RRP_KEY_MASTERTEMPO, c, p, FK_BUTTON, 0, "MASTER TEMPO" }, { RRP_KEY_TEMPO, c, p, FK_FADER, 0, "TEMPO" }, { RRP_KEY_SHIFT, c, p, FK_BUTTON, 1, "SHIFT" }, \
    { RRP_KEY_JOGTOUCH, c, p, FK_TOUCH, 1, "WHEEL TOP" }, { RRP_KEY_JOG, c, p, FK_WHEEL, 1, "WHEEL" }, { RRP_KEY_CUE, c, p, FK_BUTTON, 0, "CUE" }, { RRP_KEY_PLAY, c, p, FK_BUTTON, 0, "PLAY" }, \
    { RRP_KEY_HOTCUE, c, p, FK_BUTTON, 1, "HOT CUE" }, { RRP_KEY_BEATLOOP, c, p, FK_BUTTON, 1, "BEAT LOOP" }, { RRP_KEY_SLIPLOOP, c, p, FK_BUTTON, 1, "SLIP LOOP" }, { RRP_KEY_BEATJUMP, c, p, FK_BUTTON, 1, "BEAT JUMP" }, \
    { RRP_KEY_PAD1, c, p, FK_BUTTON, 1, "PAD 1" }, { RRP_KEY_PAD1 + 1, c, p, FK_BUTTON, 1, "PAD 2" }, { RRP_KEY_PAD1 + 2, c, p, FK_BUTTON, 1, "PAD 3" }, { RRP_KEY_PAD4, c, p, FK_BUTTON, 1, "PAD 4" }
#define STRIP_(c, n) \
    { RRP_KEY_TRIM, c, FKP_MIXER, FK_KNOB, 0, "TRIM " n }, { RRP_KEY_EQHI, c, FKP_MIXER, FK_KNOB, 0, "HI " n }, { RRP_KEY_EQMID, c, FKP_MIXER, FK_KNOB, 0, "MID " n }, \
    { RRP_KEY_EQLOW, c, FKP_MIXER, FK_KNOB, 0, "LOW " n }, { RRP_KEY_COLOR, c, FKP_MIXER, FK_KNOB, 0, "COLOR " n }, { RRP_KEY_CHFADER, c, FKP_MIXER, FK_FADER, 0, "FADER " n }
#define MID_(id, how, sure, name) { id, 0, FKP_MIDDLE, how, sure, name }
#define MIX_(id, how, sure, name) { id, 0, FKP_MIXER, how, sure, name }
static const struct fk_item ITEM[] = {
    DECK_(FKP_DECK1, 1), DECK_(FKP_DECK2, 2),
    STRIP_(1, "1"), STRIP_(2, "2"),
    MIX_(RRP_KEY_CROSSFADER, FK_FADER, 0, "CROSSFADER"), MIX_(RRP_KEY_XFCURVE, FK_SWITCH, 0, "FADER CURVE"), MIX_(RRP_KEY_MASTERLV, FK_KNOB, 0, "MASTER LEVEL"), MIX_(RRP_KEY_AUXLV, FK_KNOB, 1, "AUX"), MIX_(RRP_KEY_AUXSW, FK_SWITCH, 1, "AUX SWITCH"),
    { RRP_KEY_HPCUE, 1, FKP_MIXER, FK_BUTTON, 0, "PHONES CUE 1" }, { RRP_KEY_HPCUE, 2, FKP_MIXER, FK_BUTTON, 0, "PHONES CUE 2" }, MIX_(RRP_KEY_HPMIX, FK_KNOB, 0, "PHONES MIX"), MIX_(RRP_KEY_HPLEVEL, FK_KNOB, 0, "PHONES LEVEL"),
    MIX_(RRP_KEY_MICSW, FK_SWITCH, 0, "MIC SWITCH"), MIX_(RRP_KEY_MICHI, FK_KNOB, 0, "MIC HI"), MIX_(RRP_KEY_MICLOW, FK_KNOB, 0, "MIC LOW"),
    MID_(RRP_KEY_BROWSE, FK_BUTTON, 1, "BROWSE"), MID_(RRP_KEY_TAGLIST, FK_BUTTON, 1, "TAG LIST"), MID_(RRP_KEY_INFO, FK_BUTTON, 1, "INFO"), MID_(RRP_KEY_MENU, FK_BUTTON, 1, "MENU"),
    MID_(RRP_KEY_SRC_FIRST, FK_BUTTON, 1, "MIDI"), MID_(RRP_KEY_REKORDBOX, FK_BUTTON, 1, "REKORDBOX"), MID_(RRP_KEY_SRC_FIRST + 2, FK_BUTTON, 1, "USB 1"), MID_(RRP_KEY_SRC_LAST, FK_BUTTON, 1, "USB 2"),
    MID_(RRP_KEY_TIMEMODE, FK_BUTTON, 0, "TIME MODE"), MID_(RRP_KEY_QUANTIZE, FK_BUTTON, 0, "QUANTIZE"), MID_(RRP_KEY_DECKSELECT, FK_BUTTON, 0, "DECK 1/2"), MID_(RRP_KEY_TAGTRACK, FK_BUTTON, 0, "TAG TRACK"),
    { RRP_KEY_LOAD, 1, FKP_MIDDLE, FK_BUTTON, 1, "LOAD 1" }, { RRP_KEY_LOAD, 2, FKP_MIDDLE, FK_BUTTON, 1, "LOAD 2" },
    MID_(RRP_KEY_CFX_FIRST, FK_BUTTON, 1, "FILTER"), MID_(RRP_KEY_CFX_FIRST + 1, FK_BUTTON, 1, "PITCH"), MID_(RRP_KEY_CFX_FIRST + 2, FK_BUTTON, 1, "DUB ECHO"), MID_(RRP_KEY_CFX_LAST, FK_BUTTON, 1, "NOISE"),
    MID_(RRP_KEY_BEATL, FK_BUTTON, 1, "BEAT <"), MID_(RRP_KEY_BEATR, FK_BUTTON, 1, "BEAT >"), MID_(RRP_KEY_BFXTYPE, FK_SWITCH, 0, "FX SELECT"), MID_(RRP_KEY_BFXCH, FK_SWITCH, 0, "CH SELECT"),
    MID_(RRP_KEY_LVDEPTH, FK_KNOB, 1, "LEVEL/DEPTH"), MID_(RRP_KEY_FXON, FK_BUTTON, 1, "FX ON/OFF"), MID_(RRP_KEY_REC, FK_BUTTON, 0, "REC"), MID_(RRP_KEY_TRACKMARK, FK_BUTTON, 1, "TRACK MARK"),
    { RRP_KEY_KNOB, 0, FKP_MIDDLE, FK_TURN, 1, "TURN" }, { RRP_KEY_KNOB, 0, FKP_MIDDLE, FK_BUTTON, 1, "PUSH" }, MID_(RRP_KEY_BACK, FK_BUTTON, 1, "BACK"),
};
#define N_ITEM ((int)(sizeof ITEM / sizeof *ITEM))
_Static_assert(sizeof ITEM / sizeof *ITEM <= 128, "more words of bits");
#define MOVED 24                                 /* of 1023: a knob that only trembles by itself did not answer */
#define STEPS 30                                 /* of a wheel */
#define N_NEW 12
#define N_HELD 16

int fk_count(void) { return N_ITEM; }
const struct fk_item *fk_at(int i) { return &ITEM[i]; }
const char *fk_page(int p) { static const char *const NAME[FKP_N] = { "DECK 1", "DECK 2", "MIXER", "MIDDLE" }; return NAME[p]; }

/* ---- what was seen: the key thread writes it, then sets the bit ---- */
static uint32_t g_ok[4], g_skip[4];
static struct seen { int16_t lo, hi; uint8_t any, ch, op; } g_seen[N_ITEM];
static struct { uint16_t id; uint8_t ch, op; } g_new[N_NEW];
static int g_nnew;
static int bit(const uint32_t *w, int i) { return __atomic_load_n(&w[i / 32], __ATOMIC_ACQUIRE) >> i % 32 & 1; }
static void mark(uint32_t *w, int i) { if (!bit(w, i)) __atomic_fetch_or(&w[i / 32], 1u << i % 32, __ATOMIC_RELEASE); }
int fk_state(int i) { return bit(g_ok, i) ? FK_ANSWERED : bit(g_skip, i) ? FK_SKIPPED : FK_WAITS; }

/* ---- key thread ---- */
static struct arc_keys g_wheels;
static int g_turned[2];
static struct { uint16_t id; uint8_t ch, used; } g_held[N_HELD];
static int g_nheld, g_taken;                     /* presses of ours not let go yet; steps the player never saw */
static int g_busy;                               /* any of that, for the poll thread */

static int press(unsigned id, unsigned ch, unsigned op, int take)      /* as rrp_press, for any key */
{
    int i = 0;
    while (i < N_HELD && !(g_held[i].used && g_held[i].id == id && g_held[i].ch == ch)) i++;
    if (op == RRP_OP_DOWN) {
        if (i < N_HELD) { if (!take) { g_held[i].used = 0; g_nheld--; } return take; }
        for (i = 0; take && i < N_HELD; i++) if (!g_held[i].used) { g_held[i].id = (uint16_t)id; g_held[i].ch = (uint8_t)ch; g_held[i].used = 1; g_nheld++; break; }
        return take;
    }
    if (i == N_HELD) return 0;
    if (op == RRP_OP_UP || op == RRP_OP_CANCEL) { g_held[i].used = 0; g_nheld--; }
    return 1;
}
static void answered(int i, unsigned ch, unsigned op)
{
    if (bit(g_ok, i)) return;
    g_seen[i].ch = (uint8_t)ch; g_seen[i].op = (uint8_t)op;
    mark(g_ok, i);
}
static int is_turn(const struct fk_item *k) { return k->how == FK_TURN; }
/* Which one it is. A channel the table does not have: the first of that number that still waits (the log says how it came) */
static int which(unsigned id, unsigned ch, unsigned op)
{
    int other = -1, turn = id == RRP_KEY_KNOB && op == RRP_OP_TURN;
    for (int i = 0; i < N_ITEM; i++) {
        if (ITEM[i].id != id || is_turn(&ITEM[i]) != turn) continue;
        if (!ITEM[i].ch || ITEM[i].ch == ch) return i;
        if (other < 0 || (bit(g_ok, other) && !bit(g_ok, i))) other = i;
    }
    return other;
}
static void stranger(unsigned id, unsigned ch, unsigned op)
{
    int n = g_nnew;
    for (int i = 0; i < n; i++) if (g_new[i].id == id && g_new[i].ch == ch) return;
    if (n >= N_NEW) return;
    g_new[n].id = (uint16_t)id; g_new[n].ch = (uint8_t)ch; g_new[n].op = (uint8_t)op;
    __atomic_store_n(&g_nnew, n + 1, __ATOMIC_RELEASE);
}
static int wheel(int on, unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    struct arc_took t;
    int kept = arc_keys_event(&g_wheels, on, id, ch, op, (uint8_t *)(uintptr_t)key, &t), i;
    g_taken = g_wheels.deck[0].taken || g_wheels.deck[1].taken;
    if (!kept || !on || ch < 1 || ch > 2 || (i = which(id, ch, op)) < 0) return kept;
    if (id == RRP_KEY_JOGTOUCH) { if (t.how) answered(i, ch, op); }
    else if ((g_turned[ch - 1] += t.jog < 0 ? -t.jog : t.jog) >= STEPS) answered(i, ch, op);
    return kept;
}
static int event(int on, unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    if (id == RRP_KEY_JOG || id == RRP_KEY_JOGTOUCH) return wheel(on, id, ch, op, key);
    if (!on) return g_nheld ? press(id, ch, op, 0) : 0;
    if (id == RRP_KEY_USBSTOP) return 0;
    int i = which(id, ch, op), how = i < 0 ? op <= RRP_OP_CANCEL ? FK_BUTTON : FK_KNOB : ITEM[i].how;
    if (i < 0) stranger(id, ch, op);
    if (how == FK_TURN) { answered(i, ch, op); return 1; }
    if (how == FK_BUTTON) {
        if (op > RRP_OP_CANCEL) return 0;
        if (i >= 0 && op == RRP_OP_DOWN) answered(i, ch, op);
        return press(id, ch, op, 1);
    }
    if (i >= 0 && (op != RRP_OP_ANALOG || how == FK_SWITCH)) answered(i, ch, op);
    else if (i >= 0 && !bit(g_ok, i)) {
        struct seen *s = &g_seen[i]; int v; memcpy(&v, key + 12, 4);
        v = v < -30000 ? -30000 : v > 30000 ? 30000 : v;
        if (!s->any) { s->any = 1; s->lo = s->hi = (int16_t)v; }
        if (v < s->lo) s->lo = (int16_t)v;
        if (v > s->hi) s->hi = (int16_t)v;
        if (s->hi - s->lo >= MOVED) answered(i, ch, op);
    }
    return 0;
}
int fk_event(int on, unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    int kept = event(on, id, ch, op, key);
    __atomic_store_n(&g_busy, g_nheld || g_taken || !arc_keys_idle(&g_wheels), __ATOMIC_RELEASE);
    return kept;
}
int fk_clean(void) { return !__atomic_load_n(&g_busy, __ATOMIC_ACQUIRE); }

/* ---- poll thread ---- */
void fk_begin(void)
{
    memset(g_seen, 0, sizeof g_seen); g_turned[0] = g_turned[1] = 0; g_nnew = 0;
    for (int i = 0; i < 4; i++) { __atomic_store_n(&g_ok[i], 0, __ATOMIC_RELEASE); g_skip[i] = 0; }
}
int fk_asked(int from)
{
    for (int k = 0; k < N_ITEM; k++) { int i = (from + k) % N_ITEM; if (i != N_ITEM - 1 && fk_state(i) == FK_WAITS) return i; }
    return fk_state(N_ITEM - 1) == FK_WAITS ? N_ITEM - 1 : -1;
}
void fk_skip(int i) { if (i >= 0 && i < N_ITEM) mark(g_skip, i); }
void fk_skip_page(int page) { for (int i = 0; i < N_ITEM; i++) if (ITEM[i].page == page) mark(g_skip, i); }
struct fk_sum fk_sum(int page)
{
    struct fk_sum s = { 0, 0, 0, 0 };
    for (int i = 0; i < N_ITEM; i++) {
        int st = fk_state(i);
        if (page >= 0 && ITEM[i].page != page) continue;
        s.all++; s.answered += st == FK_ANSWERED; s.skipped += st == FK_SKIPPED; s.waits += st == FK_WAITS;
    }
    return s;
}
void fk_missing(char *out, size_t n)
{
    out[0] = 0;
    for (int p = 0; p < FKP_N; p++) {
        int first = 1;
        for (int i = 0; i < N_ITEM; i++) {
            size_t at = strlen(out);
            if (ITEM[i].page != p || fk_state(i) == FK_ANSWERED || at + 1 >= n) continue;
            if (first) snprintf(out + at, n - at, "%s%s: %s", at ? ". " : "", fk_page(p), ITEM[i].name); else snprintf(out + at, n - at, ", %s", ITEM[i].name);
            first = 0;
        }
    }
}
static void map_log(void)                        /* every control that was used, with its numbers: key/channel/op, and how far a knob or a fader went */
{
    char t[700];
    for (int p = 0; p < FKP_N; p++) {
        size_t at = 0;
        for (int i = 0; i < N_ITEM; i++) {
            if (ITEM[i].page != p || !bit(g_ok, i)) continue;
            if (at > 600) { xrr_log("FULLCHECK_MAP %s (key/channel/op): %s", fk_page(p), t); at = 0; }
            at += (size_t)snprintf(t + at, sizeof t - at, "%s%s %04x/%u/%u", at ? ", " : "", ITEM[i].name, ITEM[i].id, g_seen[i].ch, g_seen[i].op);
            if (ITEM[i].how == FK_KNOB || ITEM[i].how == FK_FADER) at += (size_t)snprintf(t + at, sizeof t - at, " %d..%d", g_seen[i].lo, g_seen[i].hi);
        }
        if (at) xrr_log("FULLCHECK_MAP %s (key/channel/op): %s", fk_page(p), t);
    }
}
void fk_log(void)
{
    char t[700];
    map_log();
    for (int p = 0; p < FKP_N; p++) {
        t[0] = 0;
        for (int i = 0; i < N_ITEM; i++) {
            size_t at = strlen(t);
            if (ITEM[i].page != p || !bit(g_ok, i)) continue;    /* before the bit is there, the entry is the key thread's */
            if (!ITEM[i].sure || (ITEM[i].ch && g_seen[i].ch != ITEM[i].ch)) snprintf(t + at, sizeof t - at, "%s%s %04x/%u/%u", at ? ", " : "", ITEM[i].name, ITEM[i].id, g_seen[i].ch, g_seen[i].op);
        }
        if (t[0]) xrr_log("FULLCHECK_SEEN %s, numbers not seen before on a player (key/channel/op): %s", fk_page(p), t);
    }
    for (int i = 0, n = __atomic_load_n(&g_nnew, __ATOMIC_ACQUIRE); i < n; i++) xrr_log("FULLCHECK_NEW a key nobody knows: id=0x%04x ch=%u op=%u", g_new[i].id, g_new[i].ch, g_new[i].op);
}
