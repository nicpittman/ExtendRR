/* dc_show.c -- ExtendRR, deck C on the screen: what, where and when. The drawing is dc_strip.c, dc_mixer.c, dc_teach_page.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * In CDJ View deck 3 is a deck of the picture itself (dc_scene.c), so nothing lies over it. On the stock screen it has a strip between the
 * two waveforms, or one line while it has no song. The mixer (DECK 1/2 held) is a panel at the lower edge, "Show me how" a page over all of it.
 * All of it is the menu's lowest plane (xrr_note): the menu, a box, the SHIFT sheet, a game or the demo go over it, and it never takes
 * the knob. So DS.page is what is seen, not what is wanted: CDJ View stands still only behind "Show me how" while that is there, keys are taken only for one
 * that is there, and a mixer that nobody sees closes itself. Over a list one line shows for a moment after a key for deck 3. Never over a warning of the player.
 */
#include "deckc_int.h"
#include "dc_board.h"
#include "dc_box.h"
#include "dc_face.h"
#include "dc_mixer.h"
#include "../keep/decksong.h"
#include "../../ask/menu.h"
#include "../../platform/decks.h"
#include "../../platform/stockui.h"
#include "../cdjview/cdjview_hide.h"
#include "../jog/jog.h"
#include "../wave/wave.h"
#include "../../abi/rr108.h"
#include "../keep/keep.h"
#include "../../platform/peek.h"
#pragma weak xrr_jog_vinyl
#pragma weak xrr_wave_info
#pragma weak xrr_wave_look
#pragma weak rrp_deck_path
#pragma weak xrr_xd_short

/* They stand beside the player's own, which move 20 times a second: every round of the thread (40 ms), every other one while the core is short */
#define SWAP_MS  (xrr_xd_short && !xrr_xd_short() ? 36 : 66)
#define STRIP_MS 120                             /* while it plays: every picture costs */
#define PAGE_MS  200                             /* a page is the whole screen; the mixer is not, and goes with the knob */
#define KEY_MS   3000

/* Drawn by deck C's own thread on cpu1 into g_work, 800 to a row; what changed goes to the page, the strip or the line, each with its own
 * place: the menu's thread may still take the one that is going. It works on cpu0, where nothing is to spare: it only copies to g_scr */
static uint16_t g_work[CDJV_W * CDJV_H], g_scr[CDJV_W * CDJV_H], g_page[CDJV_W * CDJV_H], g_strip[STRIP_W * STRIP_H], g_line[DC_LINE_W * DC_LINE_H];
static pthread_mutex_t g_pm = PTHREAD_MUTEX_INITIALIZER;
static void take(const uint16_t *px, size_t bytes) { pthread_mutex_lock(&g_pm); memcpy(g_scr, px, bytes); pthread_mutex_unlock(&g_pm); }
static void r_page(void) { take(g_page, sizeof g_page); }
static void r_mixer(void) { take(g_page, (size_t)MIXER_W * (size_t)mixer_h(DECKS_MOST) * 2); }
static void r_strip(void) { take(g_strip, sizeof g_strip); }
static void r_swap(void) { take(g_page, (size_t)SWAP_W * (SWAP_H + SWAP_H2) * 2); }
static void r_line(void) { take(g_line, sizeof g_line); }
#define VIEW(w, h, x, y, f) { w, h, x, y, 255, g_scr, f, "deck 3", 1 }
#define MIX(n) VIEW(MIXER_W, MIXER_HEAD + MIXER_ROW * (n) + MIXER_FOOT, MIXER_X, CDJV_H - (MIXER_HEAD + MIXER_ROW * (n) + MIXER_FOOT) - 2, r_mixer)
static const rrp_view PAGE = VIEW(CDJV_W, CDJV_H, 0, 0, r_page), MIX_3 = MIX(3), MIX_4 = MIX(4), STRIP = VIEW(STRIP_W, STRIP_H, STRIP_X, STRIP_Y, r_strip), LINE = VIEW(DC_LINE_W, DC_LINE_H, DC_LINE_X, DC_LINE_Y, r_line),
    LOW_LINE = VIEW(DC_LINE_W, DC_LINE_H, DC_LINE_X, DC_LOW_Y, r_line), LOW_STRIP = VIEW(STRIP_W, STRIP_H, STRIP_X, CDJV_H - STRIP_H - 2, r_strip),
    SWAP_1 = VIEW(SWAP_W, SWAP_H, 0, SWAP_Y, r_swap), SWAP_2 = VIEW(SWAP_W, SWAP_H2, 0, SWAP_Y + SWAP_H, r_swap), SWAP_12 = VIEW(SWAP_W, SWAP_H + SWAP_H2, 0, SWAP_Y, r_swap);
static int swapped(const rrp_view *v) { return v == &SWAP_1 ? 1 : v == &SWAP_2 ? 2 : v == &SWAP_12 ? 3 : 0; }      /* 1: Deck 3 has deck 1's place, 2: Deck 4 deck 2's */
/* The whole screen: see-through but for the two panels of each deck of ours, and what is said between them. Only what has changed is copied, on cpu0 too.
 * It stays up from the first press of DECK 1/2 until its row of boxes goes, so going there and back changes no mode of the display unit */
extern __typeof__(rrp_fb1_sees) rrp_fb1_sees __attribute__((weak));
enum { SW_BOX = 1, SW_FOOT = 4, SW_CLOCK = 16, SW_ROW = 64, SW_LINE = 128, SW_ALL = 256 };          /* the first three << side */
static int g_sw_new, g_sw_now;                   /* under g_pm; the menu's thread alone */
static rrp_rect sw_rect(int bit)
{
    const int side = (bit & (SW_BOX | SW_FOOT | SW_CLOCK)) == 0, x = side * SWAP_FOOT_W;
    if (bit == SW_ALL) return (rrp_rect){ 0, 0, CDJV_W, CDJV_H };
    if (bit == SW_ROW) return (rrp_rect){ STRIP_X, STRIP_Y, STRIP_W, STRIP_H };
    if (bit == SW_LINE) return (rrp_rect){ SWAP_WAVE, DC_LINE_Y, SWAP_LANE, DC_LINE_H };
    if (bit < SW_FOOT) return (rrp_rect){ 0, (int16_t)(SWAP_Y + side * SWAP_H), SWAP_W, side ? SWAP_H2 : SWAP_H };
    if (bit < SW_CLOCK) return (rrp_rect){ (int16_t)x, SWAP_FOOT_Y, SWAP_FOOT_W, SWAP_FOOT_H };
    return (rrp_rect){ (int16_t)(x + SWAP_CLOCK_X), SWAP_CLOCK_Y, SWAP_CLOCK_W, SWAP_CLOCK_H };
}
static int p_whole(rrp_rect *r, int most) { int n = 0; for (int b = SW_ALL; b && n < most; b >>= 1) if (g_sw_now & b) { r[n++] = sw_rect(b); if (b == SW_ALL) break; } return n; }
static void r_whole(void)
{
    rrp_rect r[8]; pthread_mutex_lock(&g_pm); g_sw_now = g_sw_new; g_sw_new = 0;
    for (int i = 0, n = p_whole(r, 8); i < n; i++) for (int y = r[i].y; y < r[i].y + r[i].h; y++) memcpy(g_scr + y * CDJV_W + r[i].x, g_page + y * CDJV_W + r[i].x, (size_t)r[i].w * 2);
    pthread_mutex_unlock(&g_pm);
}
static void sw_put(int bit)                      /* from g_work. 0 would be a hole: our black is a shade beside it */
{
    const rrp_rect r = sw_rect(bit); pthread_mutex_lock(&g_pm);
    for (int y = r.y; y < r.y + r.h; y++) {
        const uint16_t *from = g_work + y * CDJV_W + r.x; uint16_t *to = g_page + y * CDJV_W + r.x;
        for (int x = 0; x < r.w; x++) to[x] = from[x] ? from[x] : 0x0020;
    }
    g_sw_new |= bit; pthread_mutex_unlock(&g_pm);
}
static void sw_away(int bit)                     /* the player's own again */
{
    const rrp_rect r = sw_rect(bit); pthread_mutex_lock(&g_pm);
    for (int y = r.y; y < r.y + r.h; y++) memset(g_page + y * CDJV_W + r.x, 0, (size_t)r.w * 2);
    g_sw_new |= bit; pthread_mutex_unlock(&g_pm);
}
static const rrp_view SWAP_ALL = { CDJV_W, CDJV_H, 0, 0, 255, g_scr, r_whole, "deck 3", 1, 1, p_whole };
static int swaps(void)                           /* 0 strip, 1 only the panels above, 2 also those at the bottom */
{
    char v[12] = ""; if (xrr_cfg("deckc_stock", v, sizeof v) && v[0] && strcmp(v, "swap")) return v[0] == 'w';
    return rrp_fb1_sees && rrp_fb1_sees() ? 2 : 1;
}

/* The player's own colours, or its BLUE (UTILITY, SHORTCUT, the stick's settings): what it draws its decks with, this side's first. Decks 3 and 4 go along */
static volatile int g_blue[DC_OURS];
static void blue_look(const struct dc_room room[2], long now)
{
    static long at; if (at && now - at < 1000) return;
    at = now | 1;
    for (int x = 0; x < DC_OURS; x++) {
        int blue = 0; uint32_t v;
        for (int i = 1; i >= 0; i--) { const int d = x ^ i; if (room[d].loaded && !rrp_peek_word(WV_MONO + (uint32_t)d * WV_MONO_STRIDE + 12, &v)) blue = v != 1; }
        g_blue[x] = blue;
    }
}
void dc_waveform(int x, struct cdjv_deck *k, unsigned gen)
{
    k->stock = k->stock_whole = NULL; k->stock_count = 0; k->ours.beat = 0;
    k->have &= ~(uint32_t)(CDJV_WAVE | CDJV_GRID); k->bands = NULL; k->beats = NULL; k->band_count = k->nbeats = 0; k->load_gen = dc_about[x].gen;
    if (dc_about[x].gen == gen && dc_about[x].bands) { k->have |= CDJV_WAVE; k->bands = dc_about[x].bands; k->band_count = dc_about[x].nbands; k->band_norm = dc_about[x].norm; }
    if (dc_about[x].gen == gen && dc_about[x].tint && !g_blue[x]) {
        k->have |= CDJV_WAVE; k->stock = dc_about[x].tint; k->stock_count = dc_about[x].ntint;
        if (dc_about[x].small) k->stock_whole = k->stock + (size_t)k->stock_count * 3;
    }
    k->have &= ~(uint32_t)(CDJV_HOT | CDJV_HOT_COLOR | CDJV_MEM | CDJV_CUE); k->cues = NULL; k->ncues = 0;
    if (dc_about[x].gen == gen && dc_about[x].nmarks) { k->have |= CDJV_HOT | CDJV_HOT_COLOR | CDJV_MEM | CDJV_CUE; k->cues = dc_about[x].hot; k->ncues = dc_about[x].nmarks; }
    if (dc_about[x].gen == gen && dc_about[x].marks) { k->have |= CDJV_GRID; k->beats = dc_about[x].marks; k->nbeats = dc_about[x].nbeats; }
}
static void out(const rrp_view *v, struct cdjv_rect r)                   /* r: of g_work, which has the view at its top left */
{
    uint16_t *px = swapped(v) || v == &PAGE || v == &MIX_3 || v == &MIX_4 ? g_page : v->h == STRIP_H ? g_strip : g_line;
    pthread_mutex_lock(&g_pm);
    for (int y = r.y; y < r.y + r.h; y++) memcpy(px + y * v->w + r.x, g_work + y * CDJV_W + r.x, (size_t)r.w * 2);
    pthread_mutex_unlock(&g_pm);
}

/* ------------------------------ decks 1 and 2 for the mixer ------------------------------ */
static struct { uint32_t song; char title[96], artist[96]; } g_name[2]; static pthread_mutex_t g_nm = PTHREAD_MUTEX_INITIALIZER;
void dc_names(void)                              /* the poll thread: the library may make it wait */
{
    static uint32_t is[2]; static long again[2]; static char t[96], a[96];          /* again: the library did not know it. It may still be reading the stick */
    if (!xrr_browse_track) return;
    for (int d = 0; d < 2; d++) {
        uint32_t st = 0, id = 0, song; int kind = 0, gone;
        song = !deck_song_now(d, &st, &kind, &id, &gone) && st == RRP_DECK_LOADED ? rrp_song_key(kind, id) : 0;          /* as dc_room.song */
        if (song == is[d] && (!again[d] || xrr_now_ms() < again[d])) continue;
        t[0] = a[0] = 0; again[d] = 0;
        if (song && xrr_browse_track(kind, id, t, a, sizeof t)) { t[0] = a[0] = 0; again[d] = xrr_now_ms() + 2000; }
        pthread_mutex_lock(&g_nm); g_name[d].song = song; memcpy(g_name[d].title, t, sizeof t); memcpy(g_name[d].artist, a, sizeof a); pthread_mutex_unlock(&g_nm);
        is[d] = song;
    }
}
static void real(struct desk_deck *o, int d, const struct dc_room *r)
{
    static char t[2][96], a[2][96]; struct cdjv_deck k; struct rrp_mix m;
    memset(&k, 0, sizeof k);
    if (!pthread_mutex_trylock(&g_nm)) { int is = g_name[d].song == r->song; memcpy(t[d], is ? g_name[d].title : "", is ? sizeof t[d] : 1); memcpy(a[d], is ? g_name[d].artist : "", is ? sizeof a[d] : 1); pthread_mutex_unlock(&g_nm); }
    k.playing = r->plays != 0; k.loading = rrp_loads_now(d, NULL, NULL) == RRP_LOADS; k.loaded = r->loaded != 0 && (!k.loading || k.playing); k.title = t[d]; k.artist = a[d]; k.have = k.loading && !k.loaded ? 0u : (t[d][0] ? CDJV_TITLE : 0u) | (a[d][0] ? CDJV_ARTIST : 0u) | (r->bpm ? CDJV_BPM : 0u); k.bpm_x100 = r->bpm;
    char path[512];
    if (k.loaded && rrp_deck_path && !rrp_deck_path(d, path, sizeof path) && xrr_cfg_on("cdjview_file", 0) && rrp_file_type(path) == RRP_FILE_FLAC) { k.file_type = RRP_FILE_FLAC; k.have |= CDJV_FLAC; }
    if (cdjv_hide_deck) cdjv_hide_deck(&k);
    int no = rrp_deck_mix(d, &m); if (!no) { k.have |= CDJV_MIX; k.level = m.level; k.low = m.low; k.mid = m.mid; k.high = m.high; }
    board_real(o, d, &k, no ? -1 : m.fader, dc_room_cue(d));
    memset(o->time, 0, sizeof o->time); o->tenth = 0;                    /* the mixer has no clock */
}

/* ------------------------------ what there is to see ------------------------------ */
#define STOPPED(now) (DS.stopped_at && (now) - DS.stopped_at < 10000)
#define IS_OFF(now)  (DS.off_at && (now) - DS.off_at < DC_WHY_MS)          /* SHIFT + LOAD while it is off */
/* this side's fader and knobs: where they stand, and what was moved and does nothing yet */
static struct desk_moves g_edit[DC_OURS];        /* the lists as they were: what is back keeps its place in it. D.m is held */
static void left_side(struct desk *k)
{
    const int said = D.h.why && D.in.ms - D.h.why_at < DC_WHY_MS, s = D.n, r = DS.room[s].range ? DS.room[s].range : 10;
    memcpy(k->trims, D.trims, sizeof k->trims);
    k->stir = (uint8_t)(!said ? 0 : D.h.why == DC_W_ST1 || (D.h.why == DC_W_ST && D.h.why_n & DC_ST_WAITS) ? 1 + (D.h.why_n & 7) : D.h.why == DC_W_SLIDER && D.h.why_n == s + 1 ? 1 + DM_TEMPO : 0);
    static int cross_at; static long cross_ms;          /* the CROSSFADER, where it is deck 3's volume and has to go to its silent end first */
    if (D.in.at - cross_at > 20 || cross_at - D.in.at > 20) { cross_at = D.in.at; cross_ms = D.in.ms; }
    if (!k->stir && !D.in.one && !D.in.knob && D.in.xf == DC_XF_LOCKED && cross_ms && D.in.ms - cross_ms < DC_WHY_MS) k->stir = 1 + DM_CROSS;
    if (k->stir) k->care = 0;                    /* the list says it, with the place it has to go to */
    if ((s ? k->right : k->left) && D.h.slider[s].away && D.h.slider[s].known) k->tempo = (struct desk_ctl){ 1, 1, (int16_t)(D.h.slider[s].at * r / 10), (int16_t)(D.h.slider[s].last * r / 10) };
    const int v = xrr_jog_vinyl ? xrr_jog_vinyl(s) : -1; k->jog = (uint8_t)(v < 0 ? 0 : v ? 1 : 2);
}
static void look(struct dc_seen *e, int stopped, int off)                /* D.m is held */
{
    struct dc_more m = { .why = D.x.why }; struct dc_words w; struct cdjv_deck *k = &e->k; struct board_three t = { .k = k };
    struct dc_in in = D.in; const int wakes = in.x < DC_X_LOADS && dk_wakes(D.n); if (wakes) in.x = DC_X_LOADS;          /* picked, and the deck still wakes: for the eyes it loads */
    int snap = 0; memset(e, 0, sizeof *e); k->third = (uint8_t)(1 + D.n);
    m.starts_in = D.x.state == XD_PLAYING ? dc_sync_beats(&D.s, &D.l) : 0; m.mixing_at_master = DS.mixing > 985; m.level_zero = DS.level < 5; m.time = (uint8_t)(D.x.state == XD_PLAYING && D.beats ? dc_sync_time(&D.s, &D.l, &D.g) : DC_T_NONE);
    long beside = D.beside;                      /* off the beat since: right after PLAY or SYNC it is on its way, and a line that says "late" for a second only confuses */
    if (m.time != DC_T_AHEAD && m.time != DC_T_BEHIND && m.time != DC_T_TEMPO) beside = 0; else if (!beside) beside = D.in.ms;
    D.beside = beside;
    if (beside && D.in.ms - beside < DC_BESIDE_MS) m.time = DC_T_NONE;
    m.listens = D.x.state == XD_PLAYING && (D.in.ms - D.play_at < DC_LISTEN_MS || D.in.ms - D.cue_at < DC_LISTEN_MS); dc_words(&D.h, &in, &m, &w);
    if (wakes) { k->loading = 1; k->have = CDJV_TITLE | CDJV_ARTIST; k->title = DS.wish.song.title; k->artist = DS.wish.song.artist; }
    else if (D.in.x >= DC_X_LOADS) {
        int32_t pos = D.x.pos > 0 ? D.x.pos : 0;
        k->loading = D.in.x == DC_X_LOADS; k->loaded = !k->loading && D.x.len != 0; k->playing = D.x.state == XD_PLAYING; k->pos_smp = (uint32_t)pos;
        k->elapsed_ms = (uint32_t)((uint64_t)pos * 10 / 441); k->total_ms = (uint32_t)((uint64_t)D.x.len * 10 / 441);
        k->have = CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_PLAY | CDJV_PITCH | CDJV_TITLE | CDJV_ARTIST | (D.x.bpm_x100 ? CDJV_BPM : 0u) | (D.song.key[0] ? CDJV_KEY : 0u);
        k->bpm_own_x100 = D.x.bpm_x100; k->bpm_x100 = (uint32_t)((int64_t)D.x.bpm_x100 * (100000 + D.x.tempo) / 100000); k->pitch_x100 = D.x.tempo / 10;
        if (D.in.loop == 2) {
            int32_t a, b; if (dc_hop_loop(&a, &b) && a >= 0 && b > a) { k->loop_active = 1; k->loop_in_smp = (uint32_t)a; k->loop_out_smp = (uint32_t)b; k->loop_beats_x32 = (uint32_t)D.in.n32; k->have |= CDJV_LOOP | CDJV_LOOP_PTS | (D.in.n32 > 0 ? CDJV_LOOP_BEATS : 0u); }
        }
        k->have |= CDJV_SYNC; k->sync = D.in.sync != DC_SY_OFF;        /* as decks 1 and 2: the word is there while the light is not dark */ k->master_tempo = D.x.master_tempo; k->title = k->loading ? D.song.title : D.x.title; k->artist = D.song.artist; k->file_type = D.x.file_type; memcpy(k->key, D.song.key, sizeof k->key);
        if (xrr_cfg_on("cdjview_file", 0) && D.x.file_type == RRP_FILE_FLAC) k->have |= CDJV_FLAC;
        k->have |= CDJV_QUANTIZE; snap = dc_room_snap(D.n); k->quantize = snap != 0;           /* its keys ask the real deck of its side at every press: the sign says what they will find */
        if (DS.room[D.n].range) { k->have |= CDJV_RANGE; k->range = DS.room[D.n].range; }          /* the slider under the hand */
        if (cdjv_hide_deck) cdjv_hide_deck(k);
        int bands = 1; if (xrr_wave_info) xrr_wave_info(&bands);          /* the menu's Waveform is for all decks. STOCK: the player draws only its own two, so ours has its blue */
        k->blue = !bands; k->look = (uint8_t)(bands && xrr_wave_look && xrr_wave_look() > 0 ? xrr_wave_look() : 0);
    }
    e->is = in.x != DC_X_NONE && !stopped && !off;
    t.load = D.x.state == XD_LOADING ? (int)D.x.loaded : -1; t.starts_in = m.starts_in; t.cued = D.cue > dc_cue_begin() + XD_RATE / 10; t.picks = D.picks; memcpy(t.knob, D.knob, sizeof t.knob); t.st = &D.st; t.can = dc_left_can();
    board_three(&e->desk.d[2], &D.h, &in, &w, &t); e->desk.d[2].n = (uint8_t)(3 + D.n);
    e->desk.d[2].usb = (uint8_t)(D.in.x >= DC_X_LOADS && (D.song.kind == 2 || D.song.kind == 3) ? D.song.kind - 1 : 0); e->desk.d[2].snap = (uint8_t)snap;
    e->desk.mic = (uint8_t)(D.in.knob ? D.in.mic : D.picks == -1 ? 1 : D.picks < 0 ? 2 : 0);
    e->desk.care = (uint8_t)board_next(e->desk.next, sizeof e->desk.next, &D.h, &in, &m, &w);
    if (D.teach.on) e->desk.d[2].fader = (struct desk_ctl){ D.teach_xf != DC_XF_NOT_THRU, D.teach_xf == DC_XF_LOCKED, (int16_t)(D.teach_pct * 10), D.in.at };
    if (D.halted_at && !stopped && !(D.h.why == DC_W_POWER && D.in.ms - D.h.why_at < DC_WHY_MS)) {               /* the guard's word stays until PLAY, CUE or a new song */
        char own[72], to[96]; board_halted(own, sizeof own, D.halted, D.h.side, D.in.hand); snprintf(e->desk.next, sizeof e->desk.next, "%.71s", dc_words_of(D.n, own, to, sizeof to)); e->desk.care = 1;
    }
    else if (!stopped && !off && !(D.h.why && D.in.ms - D.h.why_at < DC_WHY_MS)) {           /* an answer to a button goes first */
        char own[72]; const int b = dc_busy_words(own, sizeof own); if (b) { snprintf(e->desk.next, sizeof e->desk.next, "%s", own); e->desk.care = b > 1; }
        e->busy = (uint8_t)b;
    }
    memcpy(desk_back(&e->desk, D.n), D.back, sizeof e->desk.back);
    e->desk.decks = (uint8_t)(decks_now() > 3 ? 4 : 3); e->desk.side = (uint8_t)(DS.ours > 1 ? D.n + 1 : 0);
    int why = D.h.why && D.in.ms - D.h.why_at < DC_WHY_MS;
    e->desk.left = dc_decks[0].h.side >= 0 ? 3 : 1; e->desk.right = DS.ours > 1 && dc_decks[1].h.side >= 0 ? 4 : 2; e->desk.act = (uint8_t)(D.in.act == 1 ? 2 : 1); e->desk.row = D.h.tap_at && D.in.ms - D.h.tap_at < DC_BOX_MS;
    if (e->desk.row && D.h.side < 0 && !why && !D.halted_at) { snprintf(e->desk.next, sizeof e->desk.next, D.in.act == 1 ? "Again: Deck " DC_NAME : D.in.d[1].loaded ? "Again: Deck 2, then Deck " DC_NAME : "Again: Deck " DC_NAME); e->desk.care = 0; }
    if (e->desk.row && DS.ours > 1 && !why && !D.halted_at) { snprintf(e->desk.next, sizeof e->desk.next, "Again: Deck %d", dc_deck_next(desk_in_hand(&e->desk))); e->desk.care = 0; }
    if (DS.no_four && xrr_now_ms() - DS.no_four_at < DC_WHY_MS) { char t[72], u[72]; snprintf(t, sizeof t, "%s", DS.no_four); board_say(u, sizeof u, t); snprintf(e->desk.next, sizeof e->desk.next, "Deck 4: %.60s", u); e->desk.care = 1; }
    if (stopped) { char s[72]; snprintf(s, sizeof s, "DECK " DC_NAME " OFF: %.50s", DS.stopped); board_say(e->desk.next, sizeof e->desk.next, s); }
    if (off) snprintf(e->desk.next, sizeof e->desk.next, "Extra decks are off. MENU: Number of decks");
    if (stopped || off) { e->desk.care = 1; e->desk.d[2].hand = e->desk.left = e->desk.row = 0; }
    if (!stopped && !off) { e->desk.rest.deck = D.in.rest.deck; e->desk.rest.pct = D.in.rest.pct; e->desk.rest.lies = D.in.rest.lies; } else memset(&e->desk.rest, 0, sizeof e->desk.rest);
    left_side(&e->desk); e->desk.set = g_edit[D.n];
    board_rest(&e->desk); g_edit[D.n] = e->desk.set;
    k->title = k->artist = NULL;                 /* they stay behind the lock: desk has the words */
}
static long touched(const struct deckc *d) { return d->key_at > d->moved_at ? d->key_at : d->moved_at; }          /* a key, or its fader and knobs */
/* With 4 decks: both, one after the other, and the words, the moves and the rest are those of the one that was touched last */
static int both(struct dc_seen *e, int stopped, int off)
{
    static struct dc_seen f; const int last = DS.ours > 1 && touched(&dc_decks[1]) > touched(&dc_decks[0]);
    DS.last = last;
    look(e, stopped, off);
    if (DS.ours < 2) return 0;
    dc_in_work = &dc_decks[1]; look(&f, stopped, off); dc_in_work = &dc_decks[0];
    /* the one that is in trouble has the word, whichever was touched last */
    const struct dc_seen *const mine = last ? &f : e, *const its = last ? e : &f; char next[sizeof f.desk.next] = ""; int care = 0; const struct deckc *const m = &dc_decks[last];
    if (its->busy > mine->busy && !m->halted_at && !(m->h.why && m->in.ms - m->h.why_at < DC_WHY_MS)) { memcpy(next, its->desk.next, sizeof next); care = its->desk.care; }
    if (last) { const struct desk_deck three = e->desk.d[2]; memcpy(f.desk.back, e->desk.back, sizeof f.desk.back); e->desk = f.desk; e->desk.d[2] = three; }
    else memcpy(e->desk.back_2, f.desk.back_2, sizeof e->desk.back_2);
    if (next[0]) { memcpy(e->desk.next, next, sizeof next); e->desk.care = (uint8_t)care; }
    e->desk.d[3] = f.desk.d[2]; e->k4 = f.k;
    /* its own: board_three asked for Deck 3's */
    e->desk.d[3].kept = (int16_t)(e->desk.d[3].play && xrr_keep_sign ? xrr_keep_sign(3) : 0);
    e->is |= f.is;
    if (stopped || off) e->desk.right = 0;
    board_rest(&e->desk);
    return last;
}
static struct dc_seen g_seen; static pthread_mutex_t g_sm = PTHREAD_MUTEX_INITIALIZER;
static void put_down(const struct dc_seen *e) { if (!pthread_mutex_trylock(&g_sm)) { g_seen = *e; pthread_mutex_unlock(&g_sm); } }     /* deck C's thread waits for nobody: next time, then */
int dc_seen_get(struct dc_seen *o) { pthread_mutex_lock(&g_sm); *o = g_seen; pthread_mutex_unlock(&g_sm); return dc_mode_now() != DC_OFF && o->desk.d[2].n; }        /* just switched on: until deck C's thread has been here there is nothing to see, and no number */

/* ------------------------------ where ------------------------------ */
/* A box or a line of another mod is up. It goes before a note, so a page of ours would be there for the keys and for CDJ View, but not for the eyes */
XRR_MAY_LACK(xrr_knob_taken);
int dc_covered(void) { return xrr_knob_taken && xrr_knob_taken(); }
enum { P_NONE, P_STRIP, P_LINE };
static int told(void) { return (rrp_stock_deck_message(0) != 0) | (rrp_stock_deck_message(1) != 0) << 1; }          /* the player says something on its deck 1, 2: that side is its own as long */
static const rrp_view *place(int is, int hand, int spoke, int page, int decks, int row, int say, int on, int ours, int told)      /* ours: 1 = the left side has Deck 3, 2 = the right side Deck 4. told: told(), those are not in ours. spoke: a key for it a moment ago, or the guard's word. row: of boxes */
{
    if ((xrr_page_open && xrr_page_open()) || rrp_stock_message() > 0 || (xrr_cdjview_lent && xrr_cdjview_lent())) return NULL;
    int view = xrr_cdjview_shows_any && xrr_cdjview_shows_any();
    if (!view && rrp_stock_elsewhere()) return row ? &LOW_STRIP : spoke ? &LOW_LINE : NULL;         /* a list */
    if (page && !dc_covered()) return page == DC_PAGE_TEACH ? &PAGE : decks > 3 ? &MIX_4 : &MIX_3;
    int mode = 0, vj = view && xrr_cdjview_info && xrr_cdjview_info(&mode) >= 0 && mode == 3;
    if (view && !vj) return on ? NULL : &LOW_LINE;           /* CDJ View has it in the picture, with its next step; not once it is off */
    if (vj && on && xrr_deck3_shown && xrr_deck3_shown()) return NULL;          /* the same: its strip or its decks have it */
    if (view) return row || (hand && is) ? &LOW_STRIP : spoke ? &LOW_LINE : NULL;
    const int way = on ? swaps() : 0;
    if (told && !(way && ours)) return NULL;
    if (way == 2 && (ours || row)) return &SWAP_ALL;         /* at once, also while the row of boxes is there: up to 18c that kept the panels away for 2.5 s after DECK 1/2 */
    if (way && ours) return ours == 3 ? &SWAP_12 : ours == 2 ? &SWAP_2 : &SWAP_1;          /* VINYL: 1 becomes 3, 2 becomes 4. On 1 and 2 it is the stock screen */
    if (way && !row) return say ? &LINE : NULL;
    return is || row ? &STRIP : say ? &LINE : NULL;          /* no song, and nothing to say: the stock screen as it is */
}
static const rrp_view *g_was;                    /* what this deck said last */
void dc_show_off(void) { DS.page = DC_PAGE_NONE; if (g_was && xrr_note_mine(g_was)) xrr_note(NULL, 0); g_was = NULL; }

void dc_show(long now)                           /* one thread at a time */
{
    const rrp_view *const was = g_was; static struct dc_seen e, last; static long drawn; static struct teach t, lt; static struct cdjv_state s; static struct cdjv_peaks small;
    static unsigned lastgen; static int lastmore, lastpage, head = STRIP_HEAD, zoom = STRIP_ZOOM, lasthead, lastzoom; struct dc_room room[2]; unsigned gen; int more;
    static long unseen;
    dc_lock(0);
    if (!DS.mixer || DS.page == DC_PAGE_MIXER) unseen = 0; else if (!unseen) unseen = now | 1; else if (now - unseen >= DC_PAGE_GONE) { DS.mixer = 0; unseen = 0; xrr_log("DECKC the mixer closes: something else has had the screen"); }
    int stopped = STOPPED(now), on = dc_mode_now() != DC_OFF, off = !on && !stopped && IS_OFF(now), spoke = now - D.key_at < KEY_MS || now - dc_decks[1].key_at < KEY_MS || (DS.no_four && now - DS.no_four_at < DC_WHY_MS) || stopped || off, page = stopped || !on ? DC_PAGE_NONE : D.teach.on ? DC_PAGE_TEACH : DS.mixer ? DC_PAGE_MIXER : DC_PAGE_NONE;
    const int four = both(&e, stopped, off); t = D.teach.t; t.right = D.in.right; memcpy(room, DS.room, sizeof room);
    const struct own_vol vol = DS.own_vol[1]; const int mix = D.in.own && D.in.knob, alone = DS.ours < 2;
    dc_unlock(); blue_look(room, now);
    if (e.desk.decks > 3 && alone) { struct xdeck x; (void)xdeck_now(3, &x); board_fourth(&e.desk.d[3], &x, mix ? &vol : NULL); board_rest(&e.desk); }          /* it is on its way, or not ours. That call takes the lock itself */
    put_down(&e);

    const int says = told(), sides = ((e.desk.left == 3) | (e.desk.right == 4) << 1) & ~says;
    const rrp_view *to = on || stopped || off ? place(e.is, e.desk.d[2].hand || (e.desk.decks > 3 && e.desk.d[3].hand), spoke, page, e.desk.decks, e.desk.row, e.desk.next[0] || e.desk.rest.deck || (!swaps() && (e.desk.left > 2 || e.desk.right > 2)), on && !stopped, sides, says) : NULL;
    if (to != &PAGE && to != &MIX_3 && to != &MIX_4) page = DC_PAGE_NONE;
    const int there = page && xrr_note_shows(to) ? page : DC_PAGE_NONE; if (there != DS.page) { DS.page_at = now; DS.page = there; }
    if (!to) { if (was) dc_show_off(); return; }
    pthread_mutex_lock(&dc_about_m); gen = dc_about[four].gen * 2 + (unsigned)four;
    more = (dc_about[four].nbands != 0) | (dc_about[!four].nbands != 0) << 1 | (dc_about[four].ntint != 0) << 2 | (dc_about[!four].ntint != 0) << 3 | (int)(dc_about[!four].gen & 0xffff) << 4; pthread_mutex_unlock(&dc_about_m);
    if (page == DC_PAGE_MIXER) { for (int d = 0; d < 2; d++) real(&e.desk.d[d], d, &room[d]); board_back(&e.desk); board_rest(&e.desk); }
    if (page) { struct desk_deck *d = &e.desk.d[2]; for (int i = 0; i < 2; i++, d++) { d->tenth = 0; d->red = 0; if (page == DC_PAGE_MIXER) memset(d->time, 0, sizeof d->time); } memset(&e.k, 0, sizeof e.k); memset(&e.k4, 0, sizeof e.k4); }          /* a page is drawn for what it shows, not for every tenth of a second */

    const int whole = to == &SWAP_ALL, swap = whole ? sides : swapped(to), over = !whole || says ? 0 : e.desk.row ? SW_ROW : swap_says(&e.desk) ? SW_LINE : 0; static int lastsides, lastover, owe;
    if (to == &STRIP || swap) { int h, z; if (dc_stock_wave(&h, &z)) { head = h; zoom = z < 64 ? 64 : z > 4096 ? 4096 : z; } }          /* it follows the DJ's zoom */
    int anew = to != was || page != lastpage || (whole && (sides != lastsides || over != lastover)) || head != lasthead || zoom != lastzoom, moved = anew || memcmp(&e, &last, sizeof e) || memcmp(&t, &lt, sizeof t) || gen != lastgen || more != lastmore, changed = anew || ((moved || (whole && owe)) && now - drawn >= (page == DC_PAGE_TEACH ? PAGE_MS : swap ? SWAP_MS : STRIP_MS));
    if (changed) {
        const struct cdjv_rect all = { 0, 0, (int16_t)to->w, (int16_t)to->h }; struct cdjv_rect r[6];
        if (page == DC_PAGE_MIXER) { int n = mixer_draw(g_work, &e.desk, anew ? NULL : &last.desk, r); for (int i = 0; i < n; i++) out(to, r[i]); }
        else if (page) { teach_draw(g_work, &t, &e.desk, anew ? NULL : &lt); out(to, all); }
        else if (swap || whole) {
            static struct swap_keep keep[2]; const int foot = whole && (anew || owe); struct cdjv_deck *const k[2] = { &e.k, &e.k4 };
            s.zoom_q8 = (uint16_t)zoom; pthread_mutex_lock(&dc_about_m);
            for (int i = 0; i < 2; i++) if (swap >> i & 1) { dc_waveform(i, k[i], dc_about[i].gen);
                swap_draw(g_work, whole ? SWAP_Y + i * SWAP_H : swap == 3 && i ? SWAP_H : 0, i ? SWAP_H2 : SWAP_H, head, &s, k[i], &e.desk, 2 + i, &keep[i]);
                if (foot) swap_foot(g_work, i * SWAP_FOOT_W, &s, k[i], &e.desk, 2 + i, &keep[i]); else if (whole) swap_clock(g_work, i * SWAP_FOOT_W, k[i], &e.desk, 2 + i); }
            pthread_mutex_unlock(&dc_about_m);
            for (int i = 0; i < 2; i++) { k[i]->bands = NULL; k[i]->beats = NULL; k[i]->cues = NULL; k[i]->stock = k[i]->stock_whole = NULL; }
            if (!whole) { if (swap_says(&e.desk)) swap_line(g_work, SWAP_WAVE, (swap & 1 ? SWAP_H : SWAP_H2) - DC_LINE_H, DC_LINE_H, &e.desk); out(to, all); }
            else {
                if (to != was) sw_away(SW_ALL);          /* all of it once; from then on what goes, and what is new */
                else { if (lastover & ~over) sw_away(lastover); for (int i = 0; i < 2; i++) if ((lastsides & ~sides) >> i & 1) { sw_away(SW_BOX << i); sw_away(SW_FOOT << i); } }
                struct cv v = { g_work, STRIP_X, STRIP_Y, STRIP_X + STRIP_W, STRIP_Y + STRIP_H, 0 };
                if (over == SW_ROW) face_row(&v, STRIP_X, STRIP_Y, STRIP_W, STRIP_H, &e.desk);
                else if (over) swap_line(g_work, SWAP_WAVE, DC_LINE_Y, DC_LINE_H, &e.desk);
                for (int i = 0; i < 2; i++) if (swap >> i & 1) { sw_put(SW_BOX << i); sw_put((foot ? SW_FOOT : SW_CLOCK) << i); }
                if (over) sw_put(over);
                owe = !foot; lastsides = sides; lastover = over;          /* below only the time goes with every picture, the rest with every second */
            }
        }
        else if (to->h == STRIP_H) {
            s.zoom_q8 = (uint16_t)zoom; pthread_mutex_lock(&dc_about_m);          /* the song's beats and columns stay where they are for so long */
            static struct desk one; one = e.desk; if (four) one.d[2] = e.desk.d[3];          /* it has room for one song: the one that was touched last */
            struct cdjv_deck *const k = four ? &e.k4 : &e.k; dc_waveform(four, k, gen / 2); strip_draw(g_work, 0, 0, head, &s, k, &one, &small);
            pthread_mutex_unlock(&dc_about_m);
            k->bands = NULL; k->beats = NULL; k->cues = NULL; k->stock = k->stock_whole = NULL; out(to, all);
        } else { struct cv v = { g_work, 0, 0, to->w, to->h, 0 }; face_next(&v, 0, 0, to->w, to->h, &e.desk); out(to, all); }
        last = e; lt = t; lastgen = gen; lastmore = more; lastpage = page; lasthead = head; lastzoom = zoom; drawn = now;
        for (int i = 0; i < 2; i++) if (swap >> i & 1 || (to->h == STRIP_H && i == four)) { struct cdjv_deck *const k = i ? &last.k4 : &last.k; k->have &= ~(uint32_t)(CDJV_WAVE | CDJV_GRID); k->band_count = k->nbeats = k->band_norm = k->stock_count = 0; k->load_gen = 0; }          /* as look() has it: only what moves counts */
    }
    g_was = to;
    xrr_note(to, changed);
}
