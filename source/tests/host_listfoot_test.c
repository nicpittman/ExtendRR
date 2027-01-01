/* host_listfoot_test.c -- LOADING from one source (platform/decks.c) and the decks under the song list (browse/deckfoot.c), with 2, 3 and 4 decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "It should probably actually have deck 3 there if it's turned on as well. Loading doesn't work there as well. Like it should show
 * if a deck is loading like immediately." The player's load record is a stand-in that behaves as the logs show: an accepted load is in it only
 * 0.13 to 0.31 s after the press, a refused one never. OUT=dir writes the pictures (565, 800 x 480).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/platform/decks.h"
/* what the decks do comes from here; the load record and all about it is the real thing */
#define rrp_deck_transport real_transport
#define rrp_deck_bpm real_bpm
#define rrp_deck_mix real_mix
#define rrp_deck_phones real_phones
#include "../src/platform/decks.c"
#undef rrp_deck_transport
#undef rrp_deck_bpm
#undef rrp_deck_mix
#undef rrp_deck_phones
#include "../src/mods/menu/deckline.c"
#include "../src/mods/browse/deckfoot.c"

static int g_bad, g_all; static long t_now = 100000;
#define CHECK(c, ...) do { int ok_ = (c) != 0; g_all++; g_bad += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); } while (0)
long xrr_now_ms(void) { return t_now; }
void xrr_log(const char *f, ...) { (void)f; }
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
static int t_file, t_sign = 1, t_phones[2];
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "cdjview_file") ? t_file : !strcmp(k, "foot_phones") ? t_sign : def; }
int rrp_deck_phones(int d) { return t_phones[d]; }
static int g_level = 200;
static struct { uint32_t st, id; int kind; int plays, at, len, air; unsigned bpm; } P[2];
int rrp_peek(uint32_t a, void *o, size_t n)
{
    for (uint32_t d = 0; d < 2; d++) if (a == TOTAL_WK + LOAD_REC + d * LOAD_STRIDE) { uint8_t r[16] = { 0 }; memcpy(r, &P[d].st, 4); r[9] = (uint8_t)P[d].kind; memcpy(r + 12, &P[d].id, 4); memcpy(o, r, n < 16 ? n : 16); return 0; }
    return -1;
}
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { memset(o, 0, sizeof *o); *seen = 1; if (P[d].st != 18) return RRP_TR_STAT; o->playing = (uint8_t)P[d].plays; o->elapsed_ms = P[d].at; o->total_ms = P[d].len; return 0; }
float rrp_deck_bpm(int d, unsigned *raw, int *unit) { *raw = P[d].bpm; *unit = 100; return (float)P[d].bpm / 100; }
int rrp_deck_mix(int d, struct rrp_mix *o) { memset(o, 0, sizeof *o); o->level = P[d].air ? g_level : 0; return 0; }
int rrp_stock_deck_message(int d) { (void)d; return 0; }
static int unplugged;
int xrr_browse_track(int kind, uint32_t id, char *t, char *a, size_t n) { (void)kind; if (unplugged) return -1; snprintf(t, n, "Song number %u", (unsigned)id); snprintf(a, n, "Somebody"); return 0; }
static struct xdeck X[4]; static int t_decks = 2, t_hand;
int xrr_decks(void) { return t_decks; }
int xrr_xdeck(int d, struct xdeck *o) { if (d < 2 || d >= t_decks) return 0; *o = X[d]; return 1; }
int xrr_deckc_hand(void) { return t_hand; }
/* Song rescue: a bit for each deck whose stick is out and whose song is in memory; its seconds; does it play */
static int t_out, t_secs = 200, t_goes = 1;
int xrr_keep_sounds(int d, int *kind, uint32_t *id) { if (!(t_out >> d & 1)) return -1; *kind = 2; *id = (uint32_t)d + 1; return t_secs; }
int xrr_keep_plays(int d) { (void)d; return t_goes; }
static int t_clock = 1; int xrr_keep_clock(int d, int *at, int *total) { (void)d; *at = 100000; *total = 300000; return t_clock; }
int xrr_kept(int d, struct xrr_kept *o) { memset(o, 0, sizeof *o); o->kind = 2; o->id = (uint32_t)d + 1; snprintf(o->title, sizeof o->title, "Written down"); return 1; }
/* the stick's library: four songs */
pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; volatile unsigned g_lib_gen = 1; static char pool[] = "\0Night People\0" "8A\0"; static struct trk trk[8]; static struct lib lib = { .t = trk, .n = 8, .pool = pool };
const struct lib *brw_lib_of(int kind) { return !unplugged && kind == 2 ? &lib : NULL; }
int brw_lib_find(const struct lib *l, uint32_t id) { (void)l; return id < 8 ? (int)id : -1; }
size_t brw_font_text(char *o, size_t cap, const char *u, size_t n) { snprintf(o, cap, "%.*s", (int)n, u); return strlen(o); }
static int t_keys = 1;
int xrr_keys_info(int *k) { *k = t_keys; return 0; }
void xrr_keys_text(const char *in, char *o, size_t cap) { snprintf(o, cap, "%s", in); }
unsigned preview_ask(int who, const char *d, const char *p) { (void)d; (void)p; return 10 + (unsigned)who; }
void preview_drop(int who) { (void)who; }
int preview_get(int who, unsigned nr, uint8_t *to) { (void)who; (void)nr; for (int i = 0; i < PREVIEW_W; i++) to[i] = (uint8_t)(8 + (i * 7 + i / 9) % 22); return 1; }
int preview_rgb(int who, unsigned nr, uint8_t (*to)[3]) { (void)who; (void)nr; for (int i = 0; i < PREVIEW_W; i++) { to[i][0] = 200; to[i][1] = 40; to[i][2] = 160; } return 1; }

static uint16_t px[FM_W * FM_H], was[FM_W * FM_H];
static int look(void) { const int d = brw_foot_tick(t_now); if (d) brw_foot_draw(px); return d; }          /* what the menu's thread does, once per picture */
#define SIGN_Y (BRW_H + 37)                       /* the triangle or the two bars under the deck's number: counted on their own */
static int in_sign(int x, int y, int col) { const int l = col * FM_W / t_decks + IN; return y >= SIGN_Y && y < SIGN_Y + 14 && x >= l && x < l + UI_DECK_W; }
static int count(uint16_t c, int col, int sign) { int n = 0; for (int y = BRW_H; y < FM_H; y++) for (int x = col * FM_W / t_decks; x < (col + 1) * FM_W / t_decks; x++) n += px[y * FM_W + x] == c && in_sign(x, y, col) == sign; return n; }
static int of(uint16_t c, int col) { return count(c, col, 0); }
static int bar_in(int col, uint16_t c) { int n = 0; for (int y = BAR_Y; y < BAR_Y + BAR_H; y++) n += px[y * FM_W + col * FM_W / t_decks + 3] == c; return n; }
static int bar(int col) { return bar_in(col, AIR_RED); }
static int same(int col) { int n = 0; for (int y = BRW_H; y < FM_H; y++) for (int x = col * FM_W / t_decks; x < (col + 1) * FM_W / t_decks; x++) n += px[y * FM_W + x] != was[y * FM_W + x]; return !n; }
static void save(const char *n) { const char *o = getenv("OUT"); char p[256]; if (!o) return; snprintf(p, sizeof p, "%s/%s.raw", o, n); FILE *f = fopen(p, "wb"); if (f) { fwrite(px, 2, FM_W * FM_H, f); fclose(f); } }
static void stage(int decks, int hand)
{
    for (int d = 0; d < 2; d++) { P[d].st = 18; P[d].kind = 2; P[d].id = (uint32_t)d + 1; P[d].plays = d == 0; P[d].at = 60000 + d * 50000; P[d].len = 300000; P[d].air = d == 0; P[d].bpm = 12600 + (unsigned)d * 200; g_watch[d].at = 0; g_failed[d].why = 0; }
    for (int d = 2; d < 4; d++) { memset(&X[d], 0, sizeof X[d]); X[d] = (struct xdeck){ .loaded = 1, .playing = d == 2, .kind = 2, .level = d == 2 ? 180 : 0, .id = (uint32_t)d + 1, .bpm_x100 = 12650, .elapsed_ms = 91000, .total_ms = 312000 }; snprintf(X[d].title, sizeof X[d].title, "Extra song %d", d + 1); }
    t_decks = decks; t_hand = hand; for (int i = 0; i < 8; i++) { trk[i].id = (uint32_t)i; trk[i].artist = 1; trk[i].key = 14; trk[i].keyn = 1; }
    memset(px, 0, sizeof px); brw_foot_gone(); brw_foot_fresh(); t_now += 5000; look();
}
int main(void)
{
    char t[40];
    for (int decks = 2; decks <= 4; decks++) for (int d = 0; d < decks; d++) {
        stage(decks, decks > 2 ? 1 : 0); snprintf(t, sizeof t, "%d_decks", decks); save(t); memcpy(was, px, sizeof was); int none = !of(UI_AMBER, d), quick, others = 1;
        /* the press, in the same millisecond as the last look: the player's record still has the old song */
        if (d < 2) asked(d, 2, 5, 0); else { X[d].loads = 1; X[d].loaded = X[d].playing = 0; X[d].id = 5; snprintf(X[d].title, sizeof X[d].title, "Song number 5"); }
        quick = look() && of(UI_AMBER, d) > 60; for (int o = 0; o < decks; o++) if (o != d) others &= same(o); snprintf(t, sizeof t, "%d_decks_%d_loads", decks, d + 1); save(t);
        CHECK(none && quick && others, "LF1 %d decks, a song to deck %d: LOADING in the first picture after the press, and only there", decks, d + 1);
        if (d > 1) { X[d].loads = 0; X[d].loaded = 1; CHECK(look() && !of(UI_AMBER, d), "LF2 deck %d: it is there, LOADING goes at once", d + 1); continue; }
        t_now += 250; P[d].st = 7; P[d].id = 5; rrp_load_tick(); look(); int on = of(UI_AMBER, d) > 60; t_now += 2600; rrp_load_tick(); look(); on &= of(UI_AMBER, d) > 60; P[d].st = 18; P[d].plays = 0; P[d].at = 0; rrp_load_tick();
        CHECK(on && look() && !of(UI_AMBER, d) && !strcmp(g_now[d].k.title, "Song number 5") && g_now[d].k.loaded, "LF2 deck %d: LOADING for as long as the player reads, then the song", d + 1);
        /* refused: the record never changes */
        stage(decks, 0); memcpy(was, px, sizeof was); asked(d, 2, 5, 0); look(); on = of(UI_AMBER, d) > 60; t_now += 1100; rrp_load_tick(); int said = look() && !of(UI_AMBER, d) && of(UI_RED, d) > 60 && !strcmp(g_now[d].k.msg, "NOT LOADED"); t_now += LOAD_SAID_MS + 300; look();
        CHECK(on && said && same(d), "LF3 deck %d did not take it: NOT LOADED, then its own song again as before", d + 1);
        asked(d, 2, 5, 0); look(); t_now += 300; P[d].st = 19; P[d].id = 5; rrp_load_tick(); look(); CHECK(!strcmp(g_now[d].k.msg, "NO FILE"), "LF4 deck %d: taken, but the file is not there: NO FILE", d + 1);
        /* the player's own list: nobody tells us of the press, its record does */
        stage(decks, 0); P[d].st = 7; P[d].id = 6; CHECK(look() && of(UI_AMBER, d) > 60, "LF5 deck %d, loaded in the player's own list: LOADING with its record", d + 1);
    }
    /* which deck is in hand: its number is light, the others' are not. Without Deck 3 all is as it was */
    for (int decks = 3; decks <= 4; decks++) for (int hand = 1; hand <= decks; hand++) {
        stage(decks, hand); int lit = 0, at = 0; for (int d = 0; d < decks; d++) { uint16_t ink; if (px[(BRW_H + 10) * FM_W + d * FM_W / decks + IN + 1] == xrr_deck_tile(d, TILE_PLAYS, &ink)) { lit++; at = d + 1; } }
        CHECK(lit == 1 && at == hand, "LF6 %d decks, deck %d in hand: its number is the light one", decks, hand);
    }
    /* 121.97 is 122.0 under the list, too, as on the player's PLAY screen: it was cut off to 121.9 */
    stage(4, 0); P[0].bpm = 12197; P[1].bpm = 12194; X[2].bpm_x100 = 9995; X[3].bpm_x100 = 12604; t_now += 5000; look();
    CHECK(!strcmp(g_now[0].k.bpm, "122.0") && !strcmp(g_now[1].k.bpm, "121.9") && !strcmp(g_now[2].k.bpm, "100.0") && !strcmp(g_now[3].k.bpm, "126.0"), "LF15 tempos are rounded, on all four decks: %s %s %s %s", g_now[0].k.bpm, g_now[1].k.bpm, g_now[2].k.bpm, g_now[3].k.bpm);
    /* the words have room in a narrow column: nothing leaves it (each is drawn alone, over a colour) */
    for (int decks = 2; decks <= 4; decks++) { int ok = 1; for (int d = 0; d < decks; d++) { stage(decks, 0); P[0].at = P[1].at = 0; P[0].len = P[1].len = 5990000; X[2].total_ms = X[3].total_ms = 5990000; X[2].elapsed_ms = X[3].elapsed_ms = 0; P[0].bpm = P[1].bpm = 18888; X[2].bpm_x100 = X[3].bpm_x100 = 18888; t_now += 300; brw_foot_tick(t_now); for (int i = 0; i < FM_W * FM_H; i++) px[i] = 0x1234; const ui_surface s = { px, FM_W, FM_H }; column(&s, d, &g_now[d]);
            for (int y = 0; y < FM_H; y++) for (int x = 0; x < FM_W; x++) if ((y < BRW_H || x < d * FM_W / decks || x >= (d + 1) * FM_W / decks) && px[y * FM_W + x] != 0x1234) ok = 0; snprintf(g_now[d].key, sizeof g_now[d].key, "12A"); ok &= row_w(big_of(&g_now[d]), &g_now[d]) <= WAVE_W; }
        CHECK(ok, "LF7 %d decks: 99 minutes, 188.8 BPM and a key have room, nothing leaves its column", decks); }
    /* fewer calls, not more: nothing changed, nothing is drawn */
    stage(3, 3); P[0].plays = X[2].playing = 0; t_now += 300; look(); int idle = 1; for (int i = 0; i < 50; i++) { t_now += 20; idle &= !look(); } CHECK(idle, "LF8 nothing moves: no picture is made");
    /* does it play, how far is its fader open, and the colours of the song */
    for (int decks = 2; decks <= 4; decks++) { stage(decks, 0); snprintf(t, sizeof t, "%d_decks_signs", decks); save(t); int ok = 1;
        for (int d = 0; d < decks; d++) { const int plays = d == 0 || d == 2; ok &= plays ? count(UI_GREEN, d, 1) > 60 && !count(UI_AMBER, d, 1) : count(UI_AMBER, d, 1) == 112 && !count(UI_GREEN, d, 1); }
        CHECK(ok, "LF9 %d decks: a green triangle where a song plays, two amber bars where it stands", decks);
        CHECK(bar(0) == bar_of(200) && !bar(1) && (decks < 3 || bar(2) == bar_of(180)) && (decks < 4 || !bar(3)), "LF10 %d decks: the red bar is as high as the deck is open", decks);
        g_level = 256; t_now += 300; look(); int full = bar(0); g_level = 1; t_now += 300; look(); int least = bar_in(0, UI_GREY), red = bar(0); g_level = 200;
        CHECK(full == BAR_H && least == 1 && !red, "LF10 open: all of it, red; the least bit: one line, and grey, for nobody hears it"); }
    stage(2, 0); CHECK(of(UI_RGB(200, 40, 160), 0) > 2000 && of(UI_LINE, 0) > 200, "LF11 the waveform has the song's own colours, what was played is dark");
    /* the stick goes out: the songs stay on the decks and their small waveforms stay in the footer */
    stage(2, 0); t_now += 300; look();
    const int strip0 = g_now[0].strip, strip1 = g_now[1].strip;
    unplugged = 1; g_lib_gen++; t_now += 300; look();
    CHECK(strip0 && strip1 && g_now[0].strip == strip0 && g_now[1].strip == strip1 && of(UI_RGB(200, 40, 160), 0) > 2000,
          "LF12 the stick goes out: both footer waveforms stay, with the songs on the decks");
    /* and when it comes back the same songs are still there, not loaded again */
    unplugged = 0; g_lib_gen++; t_now += 300; look();
    CHECK(g_now[0].strip == strip0 && g_now[1].strip == strip1, "LF13 the stick is back: the same footer waveforms are still there");
    /* all four columns keep what was already read */
    stage(4, 0); t_now += 300; look();
    const int strip2 = g_now[2].strip, strip3 = g_now[3].strip;
    unplugged = 1; g_lib_gen++; t_now += 300; look();
    CHECK(strip2 && strip3 && g_now[2].strip == strip2 && g_now[3].strip == strip3, "LF14 four decks: the stick goes out and decks 3 and 4 keep their footer waveforms");
    t_keys = 2; g_lib_gen++; t_now += 300; look();
    CHECK(g_now[0].strip == strip0 && g_now[1].strip == strip1 && g_now[2].strip == strip2 && g_now[3].strip == strip3,
          "LF15 the key display changes while the stick is out: the footer waveforms stay");
    /* another song on a deck while the library is away has no picture of the old one */
    P[1].id = 7; t_now += 300; look();
    CHECK(!g_now[1].strip, "LF16 another song on the deck while the stick is out: no waveform of the song before it");
    unplugged = 0; g_lib_gen++;
    for (int decks = 2; decks <= 4; decks++) for (int type = RRP_FILE_UNKNOWN; type <= RRP_FILE_FLAC; type++) {
        stage(decks, 0); for (int d = 2; d < 4; d++) X[d].file_type = (uint8_t)type;
        t_file = 0; t_now += 300; look(); memcpy(was, px, sizeof was); t_file = 1; t_now += 300; look(); brw_foot_fresh(); look();
        int changed = 0; for (int i = 0; i < FM_W * FM_H; i++) changed += px[i] != was[i];
        if (type != RRP_FILE_FLAC) CHECK(!changed, "LF17 %d decks, file type %d: no badge or layout change", decks, type);
        else { CHECK(decks < 3 || g_now[2].k.flac && g_now[decks - 1].k.flac, "LF17 %d decks, FLAC: the extra-deck badge is present only on visible extra decks", decks); }
        for (int d = 2; d < decks; d++) CHECK(X[d].title[0] && !strstr(g_now[d].k.title, "[FLAC]"), "LF17 deck %d title is not changed by its badge", d + 1);
    }
    for (int decks = 3; decks <= 4; decks++) {
        stage(decks, 0); for (int d = 2; d < 4; d++) X[d].file_type = RRP_FILE_FLAC;
        t_file = 0; t_now += 300; look(); CHECK(!g_now[2].k.flac && !g_now[decks - 1].k.flac, "LF17 extra deck %d OFF: no badge", decks);
        t_file = 1; t_now += 300; look(); CHECK(g_now[2].k.flac && g_now[decks - 1].k.flac, "LF17 extra deck %d ON: exact decoder evidence becomes a badge", decks);
    }
    t_file = 0;
    for (int decks = 2; decks <= 4; decks++) {   /* the headphones sign: who is on CUE, on each deck of its own */
        int ok = 1, off = 1;
        stage(decks, 0); t_now += 300; look();
        for (int d = 0; d < decks; d++) {
            t_phones[0] = d == 0; t_phones[1] = d == 1; for (int x = 2; x < 4; x++) X[x].phones = x == d;
            t_now += 300; look(); for (int e = 0; e < decks; e++) ok &= !!g_now[e].phones == (e == d);
            memcpy(was, px, sizeof was); t_sign = 0; t_now += 300; look(); for (int e = 0; e < decks; e++) off &= !g_now[e].phones;
            ok &= memcmp(was, px, sizeof was) != 0; t_sign = 1;
        }
        t_phones[0] = t_phones[1] = X[2].phones = X[3].phones = 0;
        CHECK(ok, "LF18 %d decks: the headphones sign is on the deck whose CUE is on, and only there", decks); CHECK(off, "LF18 %d decks, Headphones sign = OFF: none", decks);
    }
    for (int decks = 2; decks <= 4; decks++) {   /* USB STOP: the player empties its load record and the song plays on from memory. It said "No song" */
        stage(decks, 0); P[0].at = 100000; t_now += 300; look(); char name[64]; snprintf(name, sizeof name, "%s", g_now[0].k.title); const int at = g_now[0].at, air = (int)brw_foot_air();
        for (int d = 0; d < 2; d++) { P[d].st = 6; P[d].id = 0; P[d].kind = 0; } t_out = 3; unplugged = 1; g_lib_gen++; t_now += 300; look(); snprintf(t, sizeof t, "%d_decks_stick_out", decks); save(t);
        CHECK(g_now[0].k.loaded && g_now[1].k.loaded && !strcmp(g_now[0].k.title, name) && !strcmp(g_now[0].artist, "Night People") && g_now[0].strip, "LF19 %d decks, the stick is out and both songs are in memory: title, artist and waveform stay", decks);
        CHECK(!strcmp(g_now[0].k.left, "-3:20") && g_now[0].k.playing && g_now[0].k.air && g_now[0].at == at && at > 0 && (air & 3) == 1 && (brw_foot_air() & 3) == 1, "LF20 %d decks: its time (%s), its place and ON AIR go on", decks, g_now[0].k.left);
        t_secs = 60; t_now += 300; look(); CHECK(g_now[0].at == at && !strcmp(g_now[0].k.left, "-3:20"), "LF20b %d decks, only a minute of it is in memory: its time and its place are still those of the song", decks); t_secs = 200;
        t_goes = 0; t_now += 300; look(); CHECK(g_now[0].k.loaded && !g_now[0].k.playing, "LF21 %d decks: it stands, and is still there", decks); t_goes = 1;
        t_out = 0; t_now += 300; look(); CHECK(!g_now[0].k.loaded && !g_now[1].k.loaded && !(brw_foot_air() & 3), "LF22 %d decks: its memory is gone too: No song", decks);
        unplugged = 0; g_lib_gen++;
    }
    {   /* nobody asked for its title while the stick was in */
        fm_deck k[2]; memset(k, 0, sizeof k); stage(2, 0); for (int d = 0; d < 2; d++) { P[d].st = 6; P[d].id = 0; } t_out = 3; unplugged = 1; char n[96]; t_clock = 0; t_now += 5000; name_of(0, 2, 999, n, sizeof n, t_now); deckline_read(k, t_now);
        CHECK(!strcmp(k[0].title, "Written down") && k[0].loaded && !k[0].left[0], "LF23 a title that Song rescue wrote down: %s; no time that nobody knows", k[0].title); t_out = 0; unplugged = 0; t_clock = 1;
    }
    printf("RESULT %s (%d checks, %d failures)\n", g_bad ? "FAIL" : "ALL_PASS", g_all, g_bad); return g_bad != 0;
}
