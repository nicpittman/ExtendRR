/* decks.c -- ExtendRR platform: deck load records, deck file path, load by id.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Moved unchanged from src/mods/browse/browse.c in d19 (d16-d18c behaviour).
 */
#include "../core/xrr.h"
#include "peek.h"
#include "decks.h"
#include "../ask/playerset.h"
#include "media.h"

#define LOAD_REC    0x1610u          /* + deck * 0x5c: load record (state at +0, music_id at +8) */
#define LOAD_STRIDE 0x5cu
#ifndef RRP_BYTE_AND                 /* the host test has the player's memory elsewhere */
#define RRP_BYTE_AND(a, m) __atomic_and_fetch((uint8_t *)(uintptr_t)(a), (m), __ATOMIC_SEQ_CST)
#endif

int rrp_deck_rec_raw(int deck, uint8_t *rec)
{
    return rrp_peek(TOTAL_WK + LOAD_REC + deck * LOAD_STRIDE, rec, RRP_REC_BYTES);
}

/* The player writes these records while we read them, and its clock moves all the time: every read is done twice and has to be the same. If it is
 * not, it is read again at once, up to MOVES times, a few microseconds each: no lock, no sleep, no wait for the thread that writes. One look in 600 was caught
 * like that on the player (test16), and a caller took it for a deck that does not play. */
#define MOVES 5

/* UiGetPlayTime -> StatWatcher::getPlayTime reads the cached tPlayerStat.
 * IPlayingStatServer::isPlaying classifies its mode and end-of-track bit. */
struct tr_look { uint32_t stat, mode; int32_t total, elapsed; uint32_t end; };
static int tr_look(uint32_t slot, struct tr_look *o, uint32_t *seen)            /* 0 = read */
{
    enum { STAT_FIELDS = PS_MODE, STAT_END = PS_END_BYTE };
    uint32_t f[3]; uint8_t end;
    if (rrp_peek_word(slot, &o->stat) || o->stat < 0x1000 || o->stat > UINT32_MAX - STAT_END || (o->stat & 3) ||
        rrp_peek(o->stat + STAT_FIELDS, f, sizeof f) || rrp_peek(o->stat + STAT_END, &end, 1)) return *seen = o->stat, RRP_TR_STAT;
    o->mode = f[0]; o->total = (int32_t)f[1]; o->elapsed = (int32_t)f[2]; o->end = end & PS_END_BIT;
    return 0;
}
int rrp_deck_transport(int deck, struct rrp_transport *out, uint32_t *seen)
{
    enum { MANAGER_STAT = UIM_STAT_WATCHER, WATCHER_DECK = SW_STAT_DECK0 };
    uint32_t manager, vt, watcher;
    struct tr_look a, b;
    int rc, same = 0;

    *seen = 0;
    if ((unsigned)deck >= 2) return RRP_TR_ARG;
    if (rrp_peek_word(UI_MANAGER_CELL, &manager) || manager < 0x1000 || manager > UINT32_MAX - MANAGER_STAT)
        return *seen = manager, RRP_TR_CELL;
    if (rrp_peek_word(manager, &vt) || vt != UI_MANAGER_VT)                 /* identity: stock's ui::Reception */
        return *seen = vt, RRP_TR_VTABLE;
    if (rrp_peek_word(manager + MANAGER_STAT, &watcher) || watcher < 0x1000 || watcher > UINT32_MAX - WATCHER_DECK - 4)
        return *seen = watcher, RRP_TR_WATCHER;
    const uint32_t slot = watcher + WATCHER_DECK + (unsigned)deck * 4;
    if ((rc = tr_look(slot, &b, seen))) return rc;
    for (int i = 0; i < MOVES && !same; i++) {
        a = b;
        if ((rc = tr_look(slot, &b, seen))) return rc;
        same = a.stat == b.stat && a.mode == b.mode && a.total == b.total && a.elapsed == b.elapsed && a.end == b.end;
    }
    if (!same) return *seen = b.mode, RRP_TR_MOVING;
    if (a.mode < 2 || a.mode > 6 || a.total <= 0 || a.elapsed < 0 || a.elapsed > a.total)
        return *seen = a.mode, RRP_TR_RANGE;
    out->elapsed_ms = a.elapsed; out->total_ms = a.total;
    out->playing = (a.mode == 2 || a.mode == 5 || a.mode == 6) && !a.end;
    return 0;
}

/* d30 step 8: the slip background playhead (same tPlayerStat as rrp_deck_transport). 0 = read;
 * *slipping = the deck is slipping now, *slip_ms its background position (only when slipping). */
int rrp_deck_slip(int deck, int *slipping, int32_t *slip_ms)
{
    uint32_t manager, vt, watcher, stat, again, t;
    uint8_t flag;
    *slipping = 0; *slip_ms = 0;
    if ((unsigned)deck >= 2) return RRP_TR_ARG;
    if (rrp_peek_word(UI_MANAGER_CELL, &manager) || manager < 0x1000 || manager > UINT32_MAX - UIM_STAT_WATCHER) return RRP_TR_CELL;
    if (rrp_peek_word(manager, &vt) || vt != UI_MANAGER_VT) return RRP_TR_VTABLE;
    if (rrp_peek_word(manager + UIM_STAT_WATCHER, &watcher) || watcher < 0x1000 || watcher > UINT32_MAX - SW_STAT_DECK0 - 8) return RRP_TR_WATCHER;
    uint32_t slot = watcher + SW_STAT_DECK0 + (unsigned)deck * 4;
    if (rrp_peek_word(slot, &stat) || stat < 0x1000 || stat > UINT32_MAX - PS_SLIP_TIME - 4 || (stat & 3) ||
        rrp_peek(stat + PS_SLIP_BYTE, &flag, 1) || rrp_peek_word(stat + PS_SLIP_TIME, &t) ||
        rrp_peek_word(slot, &again) || again != stat)
        return RRP_TR_STAT;
    *slipping = (flag & PS_SLIP_BIT) != 0;
    if (*slipping) *slip_ms = (int32_t)t;
    return 0;
}

/* What the player shows about a deck, from the same tPlayerStat (rr108.h PS_*). The offsets are
 * only trusted while three of the player's own getters are the code they were read from. */
static int status_known(void)
{
    static const uint32_t C[3][3] = { { A_SW_MASTER, SW_MASTER_W0, SW_MASTER_W1 }, { A_SW_HOTIN, SW_HOTIN_W0, SW_HOTIN_W1 }, { A_SW_RANGE, SW_RANGE_W0, SW_RANGE_W1 } };
    static volatile int known;                                  /* 1 yes, -1 no; the player's code never changes while it runs */
    if (!known) {
        int ok = 1;
        for (int i = 0; i < 3; i++) { uint32_t w[2]; if (rrp_peek(C[i][0], w, 8) || w[0] != C[i][1] || w[1] != C[i][2]) ok = 0; }
        known = ok ? 1 : -1;
    }
    return known > 0;
}
static uint32_t le32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void status_parse(const uint8_t *p, struct rrp_status *o)
{
    const uint8_t *f = p + PS_FLAGS;
    unsigned at = p[PS_LOOPNO] >= 1 && p[PS_LOOPNO] <= 8 ? PS_HOTLOOP_INOUT : p[PS_SLIP_BYTE] & PS_EMERG_BIT ? PS_EMERG_INOUT : PS_CUE_INOUT;
    memset(o, 0, sizeof *o);                                    /* two reads are compared with memcmp */
    o->range = p[PS_RANGE]; o->master_tempo = (f[0] & PS_MT_BIT) != 0; o->looping = (f[1] & PS_LOOP_BIT) != 0;
    o->quantize = (f[2] & PS_Q_BIT) != 0; o->master = (f[2] & PS_MASTER_BIT) != 0; o->sync = (f[2] & PS_SYNC_BIT) != 0;
    memcpy(&o->rate_x100, p + PS_RATE, 2); memcpy(&o->beats_num, p + PS_BEATS, 2); memcpy(&o->beats_den, p + PS_BEATS + 2, 2);
    o->loop_in_ms = o->loop_out_ms = RRP_NO_MS;
    if (o->looping && le32(p + at) < le32(p + at + 4) && le32(p + at + 4) != PS_NO_TIME) { o->loop_in_ms = le32(p + at); o->loop_out_ms = le32(p + at + 4); }
    for (int i = 0; i < 8; i++) {
        const uint8_t *h = p + PS_HOT + (unsigned)i * PS_HOT_N;
        o->hot[i].in_ms = le32(h + 4); o->hot[i].out_ms = le32(h + 8); o->hot[i].loop = (h[2] | h[3]) != 0;
        memcpy(o->hot[i].rgb, h + 48, 3);
    }
}
int rrp_deck_status(int deck, struct rrp_status *out)
{
    enum { N = PS_EMERG_INOUT + 8 };
    uint32_t manager, vt, watcher, stat = 0, was;
    uint8_t raw[N];
    struct rrp_status b;
    if ((unsigned)deck >= 2) return RRP_TR_ARG;
    if (!status_known()) return RRP_TR_CODE;
    if (rrp_peek_word(UI_MANAGER_CELL, &manager) || manager < 0x1000 || manager > UINT32_MAX - UIM_STAT_WATCHER) return RRP_TR_CELL;
    if (rrp_peek_word(manager, &vt) || vt != UI_MANAGER_VT) return RRP_TR_VTABLE;
    if (rrp_peek_word(manager + UIM_STAT_WATCHER, &watcher) || watcher < 0x1000 || watcher > UINT32_MAX - SW_STAT_DECK0 - 8) return RRP_TR_WATCHER;
    uint32_t slot = watcher + SW_STAT_DECK0 + (unsigned)deck * 4;
    for (int i = 0; i <= MOVES; i++) {
        was = stat; if (i) b = *out;
        if (rrp_peek_word(slot, &stat) || stat < 0x1000 || stat > UINT32_MAX - N || (stat & 3) || rrp_peek(stat, raw, N)) return RRP_TR_STAT;
        status_parse(raw, out);
        if (i && was == stat && !memcmp(out, &b, sizeof b)) return 0;
    }
    return RRP_TR_MOVING;
}

/* BPM, tempo range and Master Tempo as the player shows them (rr108.h PS_BPM ..), read twice like the
 * transport. The offsets are only trusted while the code they were read from is the known one. */
static int tempo_known(void)
{
    static const uint32_t C[][3] = { PS_TEMPO_CODE };
    static int known;                            /* 1 yes, -1 no: the player's code does not change while it runs */
    for (unsigned i = 0; !known && i < sizeof C / sizeof *C; i++) {
        uint32_t w[2];
        if (!rrp_peek(C[i][0], w, sizeof w) && w[0] == C[i][1] && w[1] == C[i][2]) continue;
        known = -1;
        xrr_log("DECK_TEMPO the code at 0x%x is not stock: BPM from the library, range 6 %%, Master Tempo taken as on", C[i][0]);
    }
    if (!known) known = 1;
    return known > 0;
}
static uint32_t shown_bpm(const uint8_t *p)
{
    uint32_t v; memcpy(&v, p, 4);
    return v == PE_BPM_NONE || v < 3000 + PS_BPM_MORE || v > 30000 + PS_BPM_MORE ? 0 : v - PS_BPM_MORE;      /* 30-300 BPM */
}
int rrp_deck_tempo(int deck, struct rrp_tempo *out)
{
    enum { N = PS_FLAGS + 2 };
    uint32_t manager, vt, watcher, stat = 0, was;
    uint8_t a[N], b[N];

    if ((unsigned)deck >= 2) return RRP_TR_ARG;
    if (!tempo_known()) return RRP_TR_CODE;
    if (rrp_peek_word(UI_MANAGER_CELL, &manager) || manager < 0x1000 || manager > UINT32_MAX - UIM_STAT_WATCHER) return RRP_TR_CELL;
    if (rrp_peek_word(manager, &vt) || vt != UI_MANAGER_VT) return RRP_TR_VTABLE;
    if (rrp_peek_word(manager + UIM_STAT_WATCHER, &watcher) || watcher < 0x1000 || watcher > UINT32_MAX - SW_STAT_DECK0 - 8) return RRP_TR_WATCHER;
    for (int i = 0; i <= MOVES; i++) {
        was = stat; if (i) memcpy(b, a, N);
        if (rrp_peek_word(watcher + SW_STAT_DECK0 + (unsigned)deck * 4, &stat) || stat < 0x1000 || stat > UINT32_MAX - N || (stat & 3) || rrp_peek(stat, a, N)) return RRP_TR_STAT;
        if (!i || was != stat || memcmp(a + PS_BPM, b + PS_BPM, 8) || a[PS_RANGE] != b[PS_RANGE] || ((a[PS_FLAGS] ^ b[PS_FLAGS]) & PS_MT_BIT)) continue;
        *out = (struct rrp_tempo){ shown_bpm(a + PS_BPM), shown_bpm(a + PS_BPM_OWN), a[PS_RANGE], (a[PS_FLAGS] & PS_MT_BIT) != 0 };
        return 0;
    }
    return RRP_TR_MOVING;
}

/* d35: deck 0/1's ui::Player and its PlayerInnards, every link identity-checked (stock Reception,
 * ui::Player vtable and channel, PlayerInnards vtable and deck byte). 0 = found. */
int rrp_deck_innards(int deck, uint32_t *player, uint32_t *inn)
{
    uint32_t m, vt, arr, n, pl, in, w;
    uint8_t c;
    *player = *inn = 0;
    if ((unsigned)deck >= 2) return RRP_TR_ARG;
    if (rrp_peek_word(UI_MANAGER_CELL, &m) || m < 0x1000 || m > UINT32_MAX - 0x100) return RRP_TR_CELL;
    if (rrp_peek_word(m, &vt) || vt != UI_MANAGER_VT) return RRP_TR_VTABLE;
    if (rrp_peek_word(m + UIM_PLAYERS, &arr) || rrp_peek_word(m + UIM_NPLAYERS, &n) || (int32_t)n < 2 || arr < 0x1000 || (arr & 3) ||
        rrp_peek_word(arr + 4u * (unsigned)deck, &pl) || pl < 0x1000 || (pl & 3)) return RRP_TR_WATCHER;
    if (rrp_peek_word(pl, &w) || w != UIP_VTBL || rrp_peek(pl + UIP_CH, &c, 1) || c != deck + 1 ||
        rrp_peek_word(pl + UIP_INNARDS, &in) || in < 0x1000 || (in & 3)) return RRP_TR_STAT;
    if (rrp_peek_word(in, &w) || w != PI_VTBL || rrp_peek(in + PI_DECK_BYTE, &c, 1) || c != deck + 1) return RRP_TR_STAT;
    *player = pl; *inn = in;
    return 0;
}

/* deck's file path (same chain as wave.c); 0 = ok */
int rrp_deck_path(int deck, char *path, size_t cap)
{
    uint32_t pe, b, e, player, ro, impl;
    if (!cap) return -1;
    if (rrp_peek_word(PE_CELL, &pe) || !pe || rrp_peek_word(pe + 12, &b) || rrp_peek_word(pe + 16, &e) || e <= b || (e - b) / 4 <= (uint32_t)deck) return -1;
    if (rrp_peek_word(b + 4u * deck, &player) || !player || rrp_peek_word(player + 0xc8, &ro) || !ro || rrp_peek_word(ro + 4, &impl) || !impl) return -1;
    size_t n = 0; int ended = 0;
    while (n < cap - 1) {
        uint32_t a = impl + n;
        size_t k = 4096 - (a & 4095);
        if (k > 64) k = 64;
        if (k > cap - 1 - n) k = cap - 1 - n;
        if (rrp_peek(a, path + n, k)) return -1;
        if (memchr(path + n, 0, k)) { ended = 1; break; }
        n += k;
    }
    path[cap - 1] = 0;
    return ended && path[0] == '/' ? 0 : -1;       /* a cut-off path is not a file type or a title: never guess from its bytes */
}

/* ------------------------------ load by id ------------------------------- */
/* The stock "load this library track to deck n" function (the phone drag-and-drop
 * and duplicate-load path), music_id {node 0, device kind, browse kind 1 =
 * library, 0, id}. d17 proved it one track at a time; d18's browser uses it. */
static const uint32_t LOAD_FN_STOCK[4] = { LOAD_FN_W0, LOAD_FN_W1, LOAD_FN_W2, LOAD_FN_W3 };
typedef int (*load_by_id_fn)(int deck, const uint8_t *music_id, int mode);
#ifndef RRP_LOAD_CALL                    /* the host test has a player of its own */
#define RRP_LOAD_CALL(deck, mid, mode) ((load_by_id_fn)(uintptr_t)A_LOAD_BY_ID)(deck, mid, mode)
#endif
/* d18c: one pending load per deck (d18b dropped the first result when a second LOAD came
 * within 8 s). The worker confirms; result: 1 loaded, 2 not loaded (read once by the browser). */
static volatile struct { int kind; uint32_t id; long at, seen; int result, hand; } g_watch[2];         /* hand: somebody pressed LOAD for it */
static volatile struct { int why; long at; } g_failed[2];
static void asked(int d, int kind, uint32_t id, int hand) { g_failed[d].why = 0; g_watch[d].kind = kind; g_watch[d].id = id; g_watch[d].result = 0; g_watch[d].hand = hand; g_watch[d].seen = -1; g_watch[d].at = xrr_now_ms(); }
static void failed(int d, int why) { g_failed[d].at = xrr_now_ms(); g_failed[d].why = why; g_watch[d].at = 0; g_watch[d].result = why; }

/* one table of marks; at its byte the player itself only does |= and &=, on its database thread */
static int unmark(uint32_t obj, uint32_t magic, uint32_t id)
{
    uint32_t h[7], end, a, n = 0;                 /* magic, end, bytes, places, next, ids, marks */
    if (!obj || obj & 3 || rrp_peek(obj, h, sizeof h) || h[0] != magic || h[3] > 65536 || rrp_peek_word(h[1], &end) || end != magic) return 0;
    uint8_t b[256];
    for (uint32_t i = id ? id - 1 : 0, to = id ? id : h[3]; i < to && i < h[3]; i += sizeof b) {
        uint32_t k = to - i > sizeof b ? (uint32_t)sizeof b : to - i;
        if (rrp_peek(h[6] + i, b, k)) break;
        for (uint32_t j = 0; j < k; j++) {
            if (!(b[j] & DBS_MARK_NO)) continue;
            if (rrp_peek_word(obj, &a) || a != magic) return (int)n;      /* the stick went out meanwhile */
            RRP_BYTE_AND(h[6] + i + j, (uint8_t)~DBS_MARK_NO); n++;
        }
    }
    return (int)n;
}
int rrp_unmark(uint32_t id)
{
    static const uint32_t C[] = DBS_MARKS_CODE;
    uint32_t w[3], v, obj[8]; int n = 0;
    if (rrp_peek(C[0], w, sizeof w) || w[0] != C[1] || w[1] != C[2] || w[2] != C[3] || rrp_peek_word(C[4], &v) || v != C[5] || rrp_peek(DBS_MARKS, obj, sizeof obj)) return -1;
    for (int i = 0; i < (id ? 4 : 8); i++) n += unmark(obj[i], i < 4 ? DBS_MARK_SONGS : DBS_MARK_FILES, id);
    return n;
}

int rrp_deck_rec(int deck, uint32_t *state, int *kind, uint32_t *id)
{
    uint8_t r[16];
    if (deck < 0 || deck > 1 || rrp_peek(TOTAL_WK + LOAD_REC + deck * LOAD_STRIDE, r, sizeof r)) return -1;
    memcpy(state, r, 4); *kind = r[9]; memcpy(id, r + 12, 4);
    return 0;
}
static int load_known(void)
{
    uint32_t code[4];
    if (!rrp_peek(A_LOAD_BY_ID, code, sizeof code) && !memcmp(code, LOAD_FN_STOCK, sizeof code)) return 1;
    xrr_log("BRW_LOAD refused: load function at 0x%x is not stock (%08x %08x %08x %08x)", A_LOAD_BY_ID, code[0], code[1], code[2], code[3]);
    return 0;
}
static int ask_player(int deck, int kind, uint32_t id, const char *title, int hand)      /* 1 = it said yes */
{
    if (rrp_unmark(id) > 0) xrr_log("BRW_LOAD deck=%d id %u: it did not load before and was marked; the mark is off, the player tries it again", deck + 1, id);
    uint8_t mid[8] = { 0, (uint8_t)kind, 1, 0, (uint8_t)id, (uint8_t)(id >> 8), (uint8_t)(id >> 16), (uint8_t)(id >> 24) };
    int rc = RRP_LOAD_CALL(deck, mid, 3);
    xrr_log("BRW_LOAD deck=%d USB%d track id %u '%s': %s (rc=%d)", deck + 1, kind - 1, id, title ? title : "",
            rc == 1 ? "asked the player" : "the player refused", rc);
    if (rc == 1) asked(deck, kind, id, hand);
    return rc == 1 ? 1 : 0;
}
XRR_MAY_LACK(xrr_load_locked);         /* ask/menu.h */
XRR_MAY_LACK(rrp_media_state);     /* media.h; not in every host test */
#include "load_hand.h"
int rrp_load_id(int deck, int kind, uint32_t id, const char *title)
{
    uint32_t state = 0; int hand, busy;
    if (deck < 0 || deck > 1 || (kind != 2 && kind != 3)) return -2;
    if (!load_known()) return -3;
    pthread_mutex_lock(&g_hand_mx);
    hand = by_hand(deck); busy = rrp_peek_word(TOTAL_WK + LOAD_REC + deck * LOAD_STRIDE, &state) || state == RRP_DECK_LOADING || g_asking[deck];
    if (!hand && !busy) g_asking[deck] = 1;
    pthread_mutex_unlock(&g_hand_mx);
    if (hand) { xrr_log("BRW_LOAD deck=%d id %u not asked: a song loaded by hand is on its way there", deck + 1, id); return -5; }
    if (busy) { xrr_log("BRW_LOAD deck=%d is loading (state %u) -- not asked", deck + 1, state); return -4; }
    return ask_as(deck, kind, id, title, 0);
}
int rrp_load_by_itself(int deck, int kind, uint32_t id) { return (unsigned)deck < 2 && id && g_watch[deck].id == id && g_watch[deck].kind == kind && !g_watch[deck].hand; }
int rrp_load_asked(int deck, int *kind, uint32_t *id)
{
    int is = 0;
    if (deck < 0 || deck > 1) return 0;
    pthread_mutex_lock(&g_hand_mx);
    if (g_kept[deck].kind) { is = 1; *kind = g_kept[deck].kind; *id = g_kept[deck].id; }
    else if (g_watch[deck].at) { is = 1; *kind = g_watch[deck].kind; *id = g_watch[deck].id; }
    pthread_mutex_unlock(&g_hand_mx);
    return is;
}
int rrp_load_result(int deck, uint32_t *id)
{
    if (deck < 0 || deck > 1) return 0;
    int r = __atomic_exchange_n(&g_over[deck], 0, __ATOMIC_ACQ_REL);
    if (r) { *id = g_over_id[deck]; return r; }
    r = g_watch[deck].result;
    if (r) { *id = g_watch[deck].id; g_watch[deck].result = 0; }
    return r;
}
int rrp_deck_loads(int deck, int *kind, uint32_t *id)
{
    uint32_t st = 0, of = 0; int k = 0;
    if (deck < 0 || deck > 1) return 0;
    const int asked = g_watch[deck].at != 0, is = !asked && !rrp_deck_rec(deck, &st, &k, &of) && st == RRP_DECK_LOADING;
    if (asked) { k = g_watch[deck].kind; of = g_watch[deck].id; }
    if (kind) *kind = k;
    if (id) *id = of;
    return asked || is ? RRP_LOADS : g_failed[deck].why && xrr_now_ms() - g_failed[deck].at < LOAD_SAID_MS ? g_failed[deck].why : 0;
}
static int hot_cues(int deck)
{
    struct rrp_status s; int n = 0;
    if (rrp_deck_status(deck, &s)) return -1;
    for (int i = 0; i < 8; i++) n += s.hot[i].in_ms != RRP_NO_MS;
    return n;
}
static int hot_load(int deck)
{
    uint32_t pe, list, p, vt, w; uint8_t b;
    if (rrp_peek_word(PL_HOTLOAD_AT, &w) || w != PL_HOTLOAD_W || rrp_peek_word(PE_CELL, &pe) || !pe || rrp_peek_word(pe + PE_PLAYERS, &list) || !list) return -1;
    if (rrp_peek_word(list + 4u * (uint32_t)deck, &p) || !p || rrp_peek_word(p, &vt) || vt != PLE_VTBL || rrp_peek(p + PL_HOTLOAD, &b, 1)) return -1;
    return b != 0;
}
void rrp_load_tick(void)
{
    for (int d = 0; d < 2; d++) {
        long at = g_watch[d].at;
        if (!at) continue;
        uint8_t r[16] = { 0 };
        long el = xrr_now_ms() - at;
        if (!rrp_peek(TOTAL_WK + LOAD_REC + d * LOAD_STRIDE, r, sizeof r)) {
            uint32_t st, id; memcpy(&st, r, 4); memcpy(&id, r + 12, 4);
            int ours = r[9] == g_watch[d].kind && id == g_watch[d].id;
            if (ours && st == RRP_DECK_LOADING && g_watch[d].seen < 0) g_watch[d].seen = el;
            if (ours && st == RRP_DECK_NO_FILE) {              /* taken and not to be had: NO FILE and the like (14 of 14 after a stick came back, 21 Dec 2026) */
                xrr_log("BRW_LOAD deck=%d FAILED: the player has no such file on USB%d now, id %u (state 19) after %ld ms", d + 1, r[9] - 1, id, el);
                failed(d, RRP_NO_FILE); continue;
            }
            if (ours && st != RRP_DECK_LOADING && !rrp_deck_bare(st)) {
                xrr_log("BRW_LOAD deck=%d confirmed: load record shows USB%d id %u (state %u) after %ld ms", d + 1, r[9] - 1, id, st, el);
                /* Both times are observations by the worker. A short load can skip state 7 between polls. */
                /* hot: saved hot cues of the song; hot_load: 1 = the player put them on the pads before it called the deck loaded. -1 = not to be read */
                xrr_log("BRW_LOAD_TIME deck=%d usb=%u id=%u record_ms=%ld ready_ms=%ld hot=%d hot_load=%d",
                        d + 1, r[9] - 1, id, g_watch[d].seen, el, hot_cues(d), hot_load(d));
                g_watch[d].at = 0; g_watch[d].result = 1; continue;
            }
            /* XZ's own rule: 1 s after LOAD a deck that isn't loading and doesn't show the
             * track did not load it. RR: an accepted load shows the new id in state 7 within 0.13-0.31 s
             * (13 of 13); a refused one never changes the record. While loading, the 8 s window below. */
            if (el >= 1000 && !ours && st != RRP_DECK_LOADING) {
                xrr_log("BRW_LOAD deck=%d NOT loaded: after %ld ms the record shows kind %u id %u state %u, not loading (XZ's 1 s rule) -- deck playing?", d + 1, el, r[9], id, st);
                if (__atomic_load_n(&g_kept[d].kind, __ATOMIC_RELAXED)) { g_watch[d].at = 0; g_watch[d].result = 0; }      /* a kept press is asked for once more (load_hand.h) */
                else failed(d, RRP_NOT_LOADED);
                continue;
            }
        }
        if (el > 8000) {
            xrr_log("BRW_LOAD deck=%d NOT confirmed within 8 s (record kind %u id %u state %u; the loading window) -- deck playing?", d + 1, r[9], *(uint32_t *)(r + 12), *(uint32_t *)r);
            failed(d, RRP_NOT_LOADED);
        }
    }
}

/* d24 fix round (Filter Echo, Gate/Comp, slip probe): see decks.h and rr108.h FN_PE_QBPM */
static float deck_bpm(int ch, int tempo, unsigned *raw, int *unit)
{
    static int told;
    int guard = *(const volatile uint32_t *)(uintptr_t)(FN_PE_QBPM + 8) == FN_PE_QBPM_W2 &&
                *(const volatile uint32_t *)(uintptr_t)(FN_PE_QBPM + 12) == FN_PE_QBPM_W3;
    if (!guard && !told) { told = 1; xrr_log("DECK_BPM getQBpmForDisplay not stock -- no deck BPM (Filter Echo at 128)"); }
    *raw = PE_BPM_NONE; *unit = 0;
    if (!guard || ch < 0 || ch > 1) return 0.0f;
    void *pe = *(void *volatile *)(uintptr_t)PE_CELL;
    if (!pe) return 0.0f;
    typedef unsigned (*qbpm_fn)(void *, int, int);
    unsigned v = CALL(qbpm_fn, FN_PE_QBPM)(pe, ch, tempo);
    *raw = v;
    if (v >= 3000 && v <= 30000) { *unit = 100; return (float)v * 0.01f; }   /* 30-300 BPM x100 */
    if (v >= 300 && v < 3000)    { *unit = 10;  return (float)v * 0.1f; }    /* 30-300 BPM x10  */
    return 0.0f;
}
float rrp_deck_bpm(int ch, unsigned *raw, int *unit) { return deck_bpm(ch, 1, raw, unit); }
float rrp_deck_bpm_grid(int ch, unsigned *raw, int *unit) { return deck_bpm(ch, 0, raw, unit); }

/* ------------------------------- the mixer --------------------------------
 * Plain memory reads (rr108.h MIX_CODE): no lock, no call into the sound engine. */
static int mix_known(void)
{
    static const uint32_t C[][3] = { MIX_CODE };
    static int known;                            /* 1 yes, -1 no: the player's code does not change while it runs */
    for (unsigned i = 0; !known && i < sizeof C / sizeof *C; i++) {
        uint32_t w[2];
        if (!rrp_peek(C[i][0], w, sizeof w) && w[0] == C[i][1] && w[1] == C[i][2]) continue;
        known = -1;
        xrr_log("DECK_MIX the code at 0x%x is not stock: faders and EQ knobs unknown", C[i][0]);
    }
    if (!known) known = 1;
    return known > 0;
}
static int unit_float(uint32_t w, float *f) { memcpy(f, &w, 4); return *f >= 0.0f && *f <= 1.0f; }      /* 0 also for a NaN */
static int channel_of(int deck, uint32_t *ch, uint32_t *engine)      /* the deck's MixerChannel. 0 = found, else RRP_TR_ */
{
    uint32_t v[2], vt, nr;
    if ((unsigned)deck >= 2) return RRP_TR_ARG;
    if (!mix_known()) return RRP_TR_CODE;
    if (rrp_peek_word(A_ME_SINGLETON, engine) || !*engine || rrp_peek(*engine, v, 8) || !v[0] || v[1] < v[0] || v[1] - v[0] > 64) return RRP_TR_CELL;
    for (uint32_t p = v[0]; p + 4 <= v[1]; p += 4)
        if (!rrp_peek_word(p, ch) && *ch && !rrp_peek_word(*ch, &vt) && vt == MIXCH_VPTR && !rrp_peek_word(*ch + IC_NUMBER, &nr) && nr == (uint32_t)deck) return 0;
    return RRP_TR_VTABLE;
}
int rrp_deck_trim(int deck, float *gain)
{
    uint32_t ch, me, w; float trim; int rc = channel_of(deck, &ch, &me);
    if (rc) return rc;
    if (rrp_peek_word(A_TRIM_CURVE + 4 * 127, &w) || w != TRIM_CURVE_G127 || rrp_peek_word(A_TRIM_CURVE + 4 * 255, &w) || w != TRIM_CURVE_G255) return RRP_TR_CODE;
    if (rrp_peek_word(ch + IC_TRIM, &w) || !unit_float(w, &trim) || rrp_peek(A_TRIM_CURVE + 4 * (uint32_t)((0.5f + trim * 1023) * 0.25f), gain, 4)) return RRP_TR_RANGE;
    return 0;
}
int rrp_deck_phones(int deck)
{
    uint32_t ch, me; uint8_t on = 0;
    return channel_of(deck, &ch, &me) || rrp_peek(ch + IC_CUE_ON, &on, 1) || on > 1 ? 2 : on;
}
int rrp_deck_mix(int deck, struct rrp_mix *out)
{
    uint32_t me, ch, mo, w, eq, k[3];
    float fader, x, knob[3], gain = 1.0f, trim; static volatile uint8_t open[2]; uint8_t shut = 0;
    int rc = channel_of(deck, &ch, &me); if (rc) return rc;
    if (rrp_peek_word(ch + IC_FADER, &w) || !unit_float(w, &fader)) return RRP_TR_RANGE;
    if (rrp_peek_word(ch + IC_EQ_ACTIVE, &eq) || !eq || rrp_peek(eq + EQO_KNOBS, k, sizeof k)) return RRP_TR_STAT;
    for (int i = 0; i < 3; i++) if (!unit_float(k[i], &knob[i])) return RRP_TR_RANGE;
    if (rrp_peek_word(ch + IC_XF_SIDE, &w)) return RRP_TR_STAT;
    if (w == 1 || w == 2) {
        uint32_t side = w, table; uint16_t g;
        if (rrp_peek_word(me + ME_MASTER, &mo) || !mo || rrp_peek_word(mo + MO_XFADER, &w) || !unit_float(w, &x) || rrp_peek_word(ch + IC_XF_TABLE, &table) || !table) return RRP_TR_STAT;
        uint32_t at = (uint32_t)(x * 1023.0f + 0.5f);
        if (rrp_peek(table + 2 * (side == 1 ? at : 1023 - at), &g, 2)) return RRP_TR_STAT;
        gain = g > 32767 ? 1.0f : (float)g / 32767.0f;
    }
    if (!rrp_peek_word(ch + IC_TRIM, &w) && unit_float(w, &trim)) { if (trim > 0.02f) open[deck] = 1; else shut = open[deck]; }        /* 0 = nothing, 0.02 = - 75 dB: DigitalTrimCurve */
    *out = (struct rrp_mix){ (uint16_t)(fader * gain * 256.0f + 0.5f), (uint8_t)(knob[2] * 255.0f + 0.5f), (uint8_t)(knob[1] * 255.0f + 0.5f), (uint8_t)(knob[0] * 255.0f + 0.5f),
                             (uint16_t)(fader * 256.0f + 0.5f), (uint16_t)(gain * 256.0f + 0.5f), shut };
    return 0;
}
