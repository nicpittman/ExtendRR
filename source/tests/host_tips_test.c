/* host_tips_test.c -- ExtendRR: host test of the tips (src/mods/tips) with the real sheet of SHIFT (menu/shift.c), the menu's own table
 * (menu/settings.c) and the real fonts: every text has room, no key is named that this version does not have or that is switched off, no key
 * stands twice, the same words for the same things; and when a line comes, how often, and when never.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * See tests/host.h. Under ThreadSanitizer it is the race test of the key thread, the menu's thread and those that report a moment.
 *   cc -g -O1 -w -fsanitize=undefined -o /tmp/tips tests/host_tips_test.c src/ui/ui.c src/ui/ui_font.c -lpthread && /tmp/tips
 */
#define HOST_U32
#include "host.h"
#undef CHECK                                    /* thousands of looks: only what is wrong is printed */
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } } while (0)
static int get(int *p) { return __atomic_load_n(p, __ATOMIC_RELAXED); }
static void put(int *p, int v) { __atomic_store_n(p, v, __ATOMIC_RELAXED); }

/* ---- the settings: what ExtendRR.txt would say ---- */
static struct { char k[24], v[24]; } t_c[128]; static int t_nc; static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
static void set(const char *k, const char *v)
{
    int i = 0; pthread_mutex_lock(&t_mx);
    while (i < t_nc && strcmp(t_c[i].k, k)) i++;
    if (i == t_nc) { snprintf(t_c[i].k, 24, "%s", k); t_nc++; }
    snprintf(t_c[i].v, 24, "%s", v); pthread_mutex_unlock(&t_mx);
}
void splash_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b) { (void)id; (void)ch; (void)op; (void)b; }
int xrr_cfg(const char *k, char *out, size_t n)
{
    int r = 0; pthread_mutex_lock(&t_mx);
    for (int i = 0; i < t_nc; i++) if (!strcmp(t_c[i].k, k) && t_c[i].v[0]) { snprintf(out, n, "%s", t_c[i].v); r = 1; }
    pthread_mutex_unlock(&t_mx); return r;
}
int xrr_cfg_on(const char *k, int def) { char v[24]; return xrr_cfg(k, v, sizeof v) ? !strcmp(v, "on") : def; }
int xrr_cfg_int(const char *k, int def) { char v[24]; return xrr_cfg(k, v, sizeof v) ? atoi(v) : def; }
int xrr_cfg_set(const char *k, const char *v) { set(k, v); return 0; }
int xrr_cfg_count(void) { return t_nc; }

/* ---- the player and the other modules ---- */
static int t_mode, t_lent, t_elsewhere, t_rows = -1, t_plays[2], t_level[2], t_moving, t_mix_no, t_msg, t_dmsg, t_foot = 1, t_quick, t_knob, t_fx, t_practice, t_mods = 1, t_off, t_stems, t_pads;
static int t_rule;                               /* the key alone is ours */
#include "../src/ask/dc_line.h"
static int t_decks = 2; static struct xdeck t_xdk;        /* deck 3: ../src/ask/dc_line.h */
int  xrr_decks(void) { return get(&t_decks); }
int  xrr_xdeck(int d, struct xdeck *o) { if (d != 2 || get(&t_decks) < 3) return 0; *o = t_xdk; return 1; }
int  xrr_screen_keys(void) { return get(&t_rule); }
static int t_lvl, t_cat, t_width = 798, t_types, t_none, t_new = 0;              /* t_new: bits, the parts that are still to come */
enum { NEW_LIST = 1, NEW_MENU = 2, NEW_BOTH = 4 };
int  xrr_mods_on(void) { return get(&t_mods); }
int  xrr_module_switch(const char *name, int *on) { *on = !(!strcmp(name, "stems") && get(&t_off) & 1) && !(!strcmp(name, "sample_pad") && get(&t_off) & 2); return 1; }
const char *xrr_module_state(int i, int *st) { *st = 1; return i ? "visualiser" : "cdjview"; }
int  xrr_module_count(void) { return 2; }
int  xrr_module_loaded(int i) { (void)i; return 1; }
int  xrr_cdjview_info(int *m) { *m = get(&t_mode); return 0; }
int  xrr_cdjview_shows_any(void) { return get(&t_mode) != 0; }
int  xrr_cdjview_lent(void) { return get(&t_lent); }
int  xrr_cdjview_foot_free(void) { return get(&t_foot); }
int  xrr_cdjview_quick_open(void) { return get(&t_quick); }
void xrr_cdjview_quick_tick(long now) { (void)now; }
const char *xrr_cdjview_why(int view) { (void)view; return NULL; }
int  xrr_practice_on(void) { return get(&t_practice); }
int  xrr_fxpage_up(void) { return get(&t_fx); }
int  xrr_samples_pads(int d) { return get(&t_pads) >> d & 1; }
int  xrr_upnext_stock_key(void) { return 1; }
int  xrr_browse_running(void) { return !(get(&t_off) & 4); }
int  xrr_brw_stock_stems(void) { return get(&t_rows); }
int  xrr_brw_where(int *l, int *c, int *n) { *n = !get(&t_none); *l = get(&t_lvl); *c = get(&t_cat); return get(&t_width); }
int  xrr_brw_upnext(int o) { (void)o; return 0; }
void xrr_brw_tag(int s) { (void)s; }
int  xrr_brw_shift_says(char *turn, char *push) { strcpy(turn, "sort"); strcpy(push, "up a page"); return 1; }
int  xrr_lizard_on(void) { return get(&t_off) >> 3 & 1; }
int  xrr_knob_taken(void) { return get(&t_knob); }
int  xrr_say_ok(void) { return 1; }
int  menu_list_mods(void) { char v[16]; return xrr_cfg("browser", v, sizeof v) && !strcmp(v, "mods"); }
int  xrr_arcade_on(void) { return 0; }
void xrr_brw_key(int b) { (void)b; }
int  brw_find_types(void) { return get(&t_types); }
const struct brw_chiprow *brw_chips_row(void) { return (const void *)&t_types; }      /* a list with filters */
int  full_on(void) { return 1; }
void both_watch(unsigned a, unsigned b, unsigned c) { (void)a; (void)b; (void)c; }
int  xrr_automix_on(void) { char v[8]; return xrr_cfg("automix", v, sizeof v) && !strcmp(v, "on"); }      /* asked by shift.c once those parts are in */
int  xrr_roll_key_on(void) { return 1; }
#include "../src/platform/decks.h"
#include "../src/mods/stems/stemctl.h"
int  rrp_deck_transport(int d, struct rrp_transport *t, uint32_t *seen) { *seen = 0; if (get(&t_moving)) return RRP_TR_MOVING; t->playing = get(&t_plays[d]); return 0; }
int  rrp_deck_mix(int d, struct rrp_mix *m) { m->level = (uint16_t)get(&t_level[d]); return get(&t_mix_no); }
const char *rrp_stock_elsewhere(void) { return get(&t_elsewhere) ? "a browse list is up" : NULL; }
int  rrp_stock_play_screen(void) { return 1; }
int  rrp_stock_message(void) { return get(&t_msg); }
int  rrp_stock_deck_message(int d) { return d ? get(&t_dmsg) : 0; }
int  rrp_computer_mode(void) { return 0; }
void sct_state(int d, int *on, unsigned *muted, int *bypass) { *on = get(&t_stems) >> d & 1; *muted = 0; *bypass = 0; }
/* what settings.c asks of the menu's other files */
int  xrr_cfx_info(int *b, int *n, int *on) { *b = *on = 0; *n = 1; return 0; }
int  xrr_cfx_bank_fx(int bank, const char **fx) { (void)bank; (void)fx; return 0; }
int  live_now(int l) { (void)l; return 0; }
int  live_choices(int l) { (void)l; return 2; }
void live_text(int l, int k, char *out, size_t n) { (void)l; (void)k; snprintf(out, n, "-"); }
int  live_apply(int l, int k) { (void)l; (void)k; return 0; }
const char *live_help(int l) { (void)l; return NULL; }
const char *xrr_radio_help(int row) { (void)row; return NULL; }
const char *xrr_automix_help(int row) { (void)row; return NULL; }
int  xrr_automix_deck(int d) { (void)d; return 0; }
int  live_clips(void) { return 0; }
#include "../src/mods/menu/settings.c"
const menu_page *filled(int page) { (void)page; return NULL; }
#define row_of sh_row_of                        /* each file's own */
#define is_on sh_is_on
#define g_sheet sh_sheet
#define rows sh_rows
#define frame sh_frame
#define g_v sh_v
#define g_set sh_set
#include "../src/mods/menu/buttons.c"
#include "../src/mods/menu/btnnamed.c"
#include "../src/mods/menu/shift.c"
#undef row_of
#undef is_on
#undef g_sheet
#undef rows
#undef frame
#undef g_v
#undef g_set
static int t_has(const char *f) { int n = get(&t_new); return !strcmp(f, "full_on") ? n & NEW_MENU : !strcmp(f, "both_watch") ? n & NEW_BOTH : n & NEW_LIST; }
#define TIPS_HAS(f) (t_has(#f) != 0)
#define row_of tp_row_of
#define is_on tp_is_on
#define g_v tp_v
#define g_set tp_set
#define room tp_room
#define words tp_words
#define T tp_T
#include "../src/mods/tips/tips.c"
#include "../src/mods/tips/tips_text.c"
#define rows tp_rows
#define cells tp_cells
#undef FOOT
#include "../src/mods/tips/tips_draw.c"

/* ================================================================== the texts */
static int caps_ok(const char *t) { for (; *t; t++) if (*t >= 'a' && *t <= 'z') return 0; return 1; }
static int plain(const char *t) { for (; *t; t++) if (*t < 32 || *t > 126) return 0; return 1; }        /* also: no long dashes */
static void test_texts(void)
{
    for (int i = 0; i < tips_nkeys; i++) {
        const struct tips_key *k = &tips_keys[i];
        struct tips_cell c; memset(&c, 0, sizeof c);
        char t[48]; struct tips_key now = *k; int named = 0;
        if (k->key[0] == '=') CHECK(btn_named(k->key + 1, t, sizeof t) >= 0, "\"%s\": no button does that (menu/buttons.c)", k->key + 1);
        else if (!strncmp(k->key, "HOLD ", 5) && k->when != TW_SLIPLOOP && k->when != TW_JUMP && strcmp(k->key, "HOLD INFO")) {      /* those are not in the table: another key of the sample pad, and the menu of before */
            for (int b = 0; b < btn_n; b++) { btn_text(&btn_all[b], t, sizeof t); named |= !strcmp(t, k->key); }
            CHECK(named, "%s: the table of buttons has no such key", k->key);
        }
        now.key = tips_key_is(k->key); k = &now;
        CHECK(strlen(k->key) < sizeof c.key && strlen(k->what) < sizeof c.what, "\"%s %s\" is cut", k->key, k->what);
        snprintf(c.key, sizeof c.key, "%s", k->key); snprintf(c.what, sizeof c.what, "%s", k->what);
        CHECK(caps_ok(k->key), "%s: a key is in capitals, as printed", k->key);
        CHECK(plain(k->key) && plain(k->what), "\"%s\": plain letters only", k->what);
        CHECK(k->what[0] >= 'A' && k->what[0] <= 'Z' && k->what[strlen(k->what) - 1] != '.', "\"%s\": a capital first, no stop at the end", k->what);
        CHECK(k->line || k->part != TK_LINE, "%s: only for the line, and without a place in it", k->key);
        if (k->set) CHECK(k->when == TW_NO_ROW || k->when == TW_ROW || row_of(k->set) >= 0, "no setting \"%s\"", k->set);
        for (int j = 0; j < i; j++) {                               /* one word for one thing */
            const struct tips_key *o = &tips_keys[j];
            if (strcasecmp(o->what, k->what) == 0) CHECK(!strcmp(o->what, k->what), "\"%s\" and \"%s\"", o->what, k->what);
        }
    }
    for (int m = 0; m < TM_N; m++) {
        struct tips_line l = { 1 };
        snprintf(l.it[0].key, sizeof l.it[0].key, "%s", tips_key_is(tips_moments[m].key));
        snprintf(l.it[0].what, sizeof l.it[0].what, "%s", tips_moments[m].what ? tips_moments[m].what : "Normal screen");
        CHECK(plain(l.it[0].what) && caps_ok(l.it[0].key), "\"%s\"", l.it[0].what);
        CHECK(!tips_moments[m].what || strlen(tips_moments[m].what) < sizeof l.it[0].what, "\"%s\" is cut", l.it[0].what);
        CHECK(tips_line_w(&l) <= TL_MOST, "\"%s\" is %d wide, there are %d", l.it[0].what, tips_line_w(&l), TL_MOST);
    }
    for (int i = 0; i < TS_N; i++) {
        CHECK(tips_screens[i].name && caps_ok(tips_screens[i].name) && plain(tips_screens[i].name), "screen %d has no name", i);
        CHECK(ui_text_w(&UI_M, tips_screens[i].name) + ui_text_w(&UI_M, tips_screens[i].more) + ui_text_w(&UI_S, tips_both_off) + 60 < TT_W, "%s: no room for its title", tips_screens[i].name);
    }
    for (int i = 0; i < TE_N; i++) CHECK(tips_empty[i] && plain(tips_empty[i]), "empty state %d", i);
    CHECK(ui_text_w(&UI_S, tips_empty[TE_LIST_HOW]) < 460 && ui_text_w(&UI_S, tips_empty[TE_FOLDER_HOW]) < 560, "the way out of an empty place is too long");
}

/* ============================================================== what is on now */
static void screen_is(int s)
{
    static const uint8_t mode[] = { 0, 4, 2, 1, 5, 3 };
    static const uint8_t cat[] = { 0, C_TRACK, C_MIX, C_HIST, C_UP, C_TRACK };
    put(&t_mode, s <= TS_VJ ? mode[s] : s == TS_QUICK ? 4 : 0);
    put(&t_quick, s == TS_QUICK); put(&t_fx, s == TS_FXPAGE); put(&t_practice, s == TS_PRACTICE); put(&t_types, s == TS_SEARCH);
    put(&t_elsewhere, s == TS_PLAYERS_LIST); put(&t_rows, s == TS_PLAYERS_LIST ? 0 : -1);
    if (s >= TS_PLACES && s <= TS_SEARCH) { put(&t_lvl, s == TS_PLACES ? L_CAT : L_TRK); put(&t_cat, cat[s - TS_PLACES]); }
    set("view", s == TS_VJ ? "vj view" : (s >= TS_STACKED && s <= TS_VERTICAL) || s == TS_QUICK ? "cdj view" : "player");
}
static int a_list(int s) { return s >= TS_PLACES && s <= TS_SEARCH; }
static int t_hands; int xrr_deckc_sign(void) { return get(&t_hands); }           /* 3: the left side works deck 3 */
static const char *const SW[] = { "fx_page", "slip", "launch_bar", "tempo_glide", "automix_key", "fxtime", "mixer", "automix", "stems", "sample_pad", "shift_help", "riser", "deckc" };
#define N_SW ((int)(sizeof SW / sizeof *SW))
static unsigned t_seed = 7;
static unsigned rnd(unsigned n) { t_seed = t_seed * 1103515245u + 12345u; return (t_seed >> 16) % n; }
static void switches(unsigned bits)
{
    for (int i = 0; i < N_SW; i++) set(SW[i], bits >> i & 1 ? !strcmp(SW[i], "tempo_glide") ? "16" : !strcmp(SW[i], "deckc") ? "mix" : "on" : "off");
    put(&t_hands, bits >> 12 & 1 ? bits & 1 ? 3 : 1 : 0);
    put(&t_off, (bits >> 8 & 1 ? 0 : 1) | (bits >> 9 & 1 ? 0 : 2) | (bits >> 13 & 1 ? 0 : 4) | (bits >> 14 & 1 ? 8 : 0));
    set("browser", bits >> 15 & 1 ? "mods" : "player");
    put(&t_new, bits >> 16 & 7); put(&t_pads, bits >> 19 & 1); put(&t_stems, bits >> 20 & 1); put(&t_knob, bits >> 21 & 1); put(&t_rule, bits >> 25 & 1);
    set("vj_pads", bits >> 22 & 1 ? "on" : "off");
    set("sample_key", bits >> 23 & 1 ? "hot cue" : bits >> 24 & 1 ? "slip loop" : "beat jump");
}
static const char *says(const struct tips_sheet *t, int from, int n, const char *key) { for (int i = from; i < from + n; i++) if (!strcmp(t->c[i].key, key)) return t->c[i].what; return NULL; }
/* a third deck: its sheet has the same targets, each of them once, and leaves the player's own buttons to the page Buttons. WITH SHIFT begins with this screen's keys */
static void test_crowded(void)
{
    static const struct { int sc; const char *key[3]; } FIRST[] = { { TS_STOCK, { "TURN", "MEMORY", "SYNC" } }, { TS_STACKED, { "TURN", "BACK", "TEMPO" } }, { TS_VJ, { "TURN", "PADS", "BACK" } } };
    tips_init();
    for (unsigned k = 0; k < sizeof FIRST / sizeof *FIRST; k++) {
        const struct tips_sheet *t = &g_sheet; int keys[2];
        for (int more = 0; more < 2; more++) {
            switches(0xffffffu & ~(1u << 21) & ~(1u << 14) | 1u << 25); screen_is(FIRST[k].sc); screens(); g_seen_view = 1; put(&t_decks, 2 + more); fill(0); keys[more] = t->here + t->with;
            for (int i = 0, at = 0, last = -1; i < 3; i++) {
                for (at = 0; at < t->with && strcmp(t->c[t->here + at].key, FIRST[k].key[i]); at++) { }
                if (at == t->with) continue;     /* not there in this state */
                CHECK(at == last + 1, "%s, %d decks: WITH SHIFT has %s in place %d", tips_screens[FIRST[k].sc].name, 2 + more, FIRST[k].key[i], at + 1); last = at;
            }
            for (int i = t->here; i < t->here + t->with && more; i++) {
                CHECK(strncmp(t->c[i].what, "Stock ", 6) || !strcmp(t->c[i].key, "BACK"), "three decks: %s %s", t->c[i].key, t->c[i].what);
                for (int j = 0; j < t->here; j++) CHECK(strcmp(t->c[i].what, t->c[j].what), "three decks: %s stands there twice", t->c[i].what);
            }
        }
        CHECK(keys[1] + 5 <= keys[0] + 1, "%s: %d keys with two decks, %d with three", tips_screens[FIRST[k].sc].name, keys[0], keys[1]);
        if (FIRST[k].sc == TS_VJ) CHECK(says(t, 0, t->here, "PUSH") && !strcmp(says(t, 0, t->here, "PUSH"), "Settings") && says(t, 0, t->here, "TRACK MARK"), "VJ View says what PUSH and TRACK MARK do");
    }
    put(&t_decks, 2);
}
static void test_sheets(void)
{
    static uint16_t px[800 * 310]; const ui_surface s = { px, 800, 310 };
    static int most[TS_N];
    tips_init();
    for (int round = 0; round < 4000; round++) {
        int sc = (int)rnd(TS_N), list = a_list(sc);
        unsigned bits = round < 4 * TS_N ? 0xffffffu & ~(1u << 21) & ~(round / TS_N & 1 ? 1u << 19 : 0) & ~(round >= 2 * TS_N ? 1u << 14 : 0) | (round >= 2 * TS_N ? 1u << 25 : 0) : rnd(65536) << 16 ^ rnd(65536);
        if (round < 4 * TS_N) sc = round % TS_N, list = a_list(sc);
        switches(bits); screen_is(sc); screens(); g_seen_view = 1;
        int was = h_nlog;
        fill(list);
        const struct tips_sheet *t = &g_sheet;
        CHECK(h_nlog == was, "%s, switches %x: %s", tips_screens[sc].name, bits, h_log[(h_nlog - 1) % 256]);
        CHECK(g_tips == t->here + t->with && g_tips > 0 && t->name == tips_screens[sc].name, "screen %d: %d keys, called %s", sc, g_tips, t->name);
        CHECK(tips_sheet_h(t) <= TT_H && g_w == TT_W, "%s: %d high", t->name, tips_sheet_h(t));
        if (tips_sheet_rows(t->here, t->with) > most[sc]) most[sc] = tips_sheet_rows(t->here, t->with);
        for (int part = 0; part < 2; part++) for (int a = part ? t->here : 0, e = part ? t->here + t->with : t->here, i = a; i < e; i++) {
            CHECK(t->c[i].what[0], "%s: %s \"%s\"", t->name, t->c[i].key, t->c[i].what);
            for (int j = a; j < i; j++) CHECK(strcmp(t->c[i].key, t->c[j].key), "%s: %s stands twice", t->name, t->c[i].key);
        }
        int boxed = bits >> 21 & 1 && !list && sc != TS_FXPAGE && sc != TS_PRACTICE;
        CHECK(!boxed || !t->here, "a box has the knob, and the sheet names it");
        if (!boxed) {
            CHECK(sc == TS_STOCK || sc == TS_PLAYERS_LIST || !strcmp(t->c[0].key, "TURN") || (!strcmp(t->c[0].key, "BEAT < + >") && t->here > 3), "%s begins with %s", t->name, t->c[0].key);
            CHECK(!says(t, 0, t->here, "HOLD BEAT LOOP") || (bits >> 8 & 1), "stems are off, and are named");
            CHECK(!says(t, 0, t->here, "HOLD HOT CUE") || (bits >> 9 & 1 && bits >> 23 & 1), "the sample pad is off or on another key, and is named");
            CHECK(!says(t, 0, t->here, "HOLD BROWSE") || bits >> 16 & 1, "search is not there yet");
            CHECK(!says(t, 0, t->here, "MENU") || bits >> 16 & 3 || bits >> 25 & 1, "MENU alone does nothing of ours yet");
            if (sc >= TS_STOCK && sc <= TS_VJ && bits >> 25 & 1) CHECK(says(t, 0, t->here, "MENU") && !strcmp(says(t, 0, t->here, "MENU"), "The menu") && !says(t, 0, t->here, "HOLD INFO"), "%s: MENU alone is ours", t->name);
            { const char *with = says(t, t->here, t->with, "MENU"); if (sc >= TS_STOCK && sc <= TS_VJ && !boxed && bits >> 25 & 1) CHECK(with && !strcmp(with, "Stock menu"), "%s: with SHIFT it is stock", t->name); }
            if (sc >= TS_STACKED && sc <= TS_VERTICAL) CHECK(says(t, 0, t->here, "PUSH") && !says(t, 0, t->here, "TRACK MARK") == !(bits >> 25 & 1), "%s: PUSH, and TRACK MARK where it is ours", t->name);
            CHECK(!says(t, 0, t->here, "BROWSE") || (bits >> 15 & 1 && bits >> 13 & 1), "BROWSE opens the player's list");
        }
        { const char *c = says(t, t->here, t->with, "TEMPO"), *q = says(t, 0, t->here, "FADER 1, EQ 1"); int h3 = get(&t_hands) == 3 && sc <= TS_VJ;
          CHECK(sc > TS_VJ || (c && !strcmp(c, "Deck 3 headphones")) == h3, "%s: SHIFT + TEMPO is deck 3's CUE only while the hands are on it", t->name);
          CHECK(boxed || sc > TS_VJ || (q && !strcmp(q, "Deck 3")) == h3, "%s: its fader and EQ too", t->name); CHECK(!says(t, t->here, t->with, "FADER 1, EQ 1") && !says(t, 0, t->here, "MIC HI, LOW"), "%s: that needs no SHIFT, and the MIC has its knobs", t->name); }
        CHECK(!strcmp(t->close, bits >> 18 & 1 ? tips_both_off : tips_close), "the right end of the title");
        xrr_tips_sheet_draw(&s, 10, 310 - 2 - g_h);
        struct tips_line l; g_wide = rnd(2) ? 500 : 798; line_of(&l, sc, room(sc));
        if (l.n) {
            CHECK(tips_line_w(&l) <= room(sc), "%s: the line is %d wide", tips_screens[sc].name, tips_line_w(&l));
            CHECK((bits >> 10 & 1) == !strcmp(l.it[l.n - 1].key, "HOLD SHIFT"), "%s: the line ends with %s", tips_screens[sc].name, l.it[l.n - 1].key);
            for (int i = 0; i < l.n; i++) CHECK(l.it[i].what[0] >= 'a' && l.it[i].what[0] <= 'z', "\"%s\"", l.it[i].what);
        }
        if (sc != TS_FXPAGE && sc != TS_PRACTICE && sc != TS_QUICK && bits >> 10 & 1) CHECK(l.n >= (sc == TS_PLAYERS_LIST && (!(bits >> 13 & 1) || bits >> 25 & 1) ? 0 : 2), "%s: the line has %d keys", tips_screens[sc].name, l.n);
    }
    for (int i = 0; i < TS_N; i++) printf("  %-18s %-12s most rows %d\n", tips_screens[i].name, tips_screens[i].more, most[i]);
    set("tips", "off"); tips_poll(); fill(0); CHECK(!g_tips && g_nrow > 0, "tips = off: the plain sheet");
    for (int h = 1; h <= 3; h += 2) { int n = 0; put(&t_hands, h); fill(0); for (int k = 0; k < g_nrow; k++) n += btn_all[g_row[k]].when == HAND3 || btn_all[g_row[k]].when == CH3 || btn_all[g_row[k]].when == EQ3; CHECK(n == (h == 3 ? 2 : 0), "the plain sheet, hands on deck %d: %d keys of deck 3", h, n); }
    set("tips", "on"); tips_poll(); put(&t_mods, 0); fill(0); CHECK(!g_tips, "mods off: the plain sheet"); put(&t_mods, 1);
}

/* ======================================================================== when */
static int drawn, seen_ms; static char last[200];
static int run(int ms, int list)                /* the menu's thread for so long; returns the ms in which a line was up */
{
    int up = 0;
    for (int t = 0; t < ms; t += 15) {
        int fresh = 0, on;
        later(15);
        if (list) { int r = xrr_tips_list(0); on = T.st != NONE; if (r) drawn++; }
        else {
            const rrp_view *v = xrr_tips_line(&fresh); on = v != NULL;
            if (v) {
                CHECK(v->x >= 0 && v->x + v->w <= 800 && v->y + v->h <= 480 && v->w * v->h <= PX_N && !(v->w & 7) && !(v->x & 1), "a place the plane does not take: %d,%d %dx%d", v->x, v->y, v->w, v->h);
                if (fresh) { v->render(); drawn++; }
            }
        }
        if (on) { up += 15; last[0] = 0; for (int i = 0; i < T.l.n; i++) snprintf(last + strlen(last), sizeof last - strlen(last), "%s %s;", T.l.it[i].key, T.l.it[i].what); }
    }
    return up;
}
static void anew(const char *how) { memset(&T, 0, sizeof T); T.here = -1; PUT(g_told, 0); PUT(g_asked, 0); PUT(g_press, 0); set("tips", how); tips_poll(); later(1000); }
static void home(void) { put(&t_mode, 0); put(&t_elsewhere, 1); put(&t_rows, -1); run(600, 0); }      /* a screen without a line */
static void key(unsigned id, unsigned op) { xrr_tips_key(id, op); }
static void test_when(void)
{
    switches(1u << 10 | 3u << 8 | 1u << 13 | 1u << 15 | 1u << 23); put(&t_plays[0], 1); put(&t_level[0], 256);
    anew("on"); home(); screen_is(TS_STACKED); drawn = 0;
    int up = run(300, 0); CHECK(!up, "not in the first moment"); up = run(6000, 0);
    CHECK(up >= STAY && up <= STAY + 2 * TL_FADE * STEP + 100, "%d ms", up);
    CHECK(!strcmp(last, "PUSH settings;HOLD SHIFT buttons;"), "%s", last);
    CHECK(drawn == 2 * TL_FADE - 1, "drawn %d times", drawn);
    CHECK(!run(60000, 0), "it came again by itself");
    home(); screen_is(TS_STACKED); CHECK(run(6000, 0) > 0, "the second time");
    home(); screen_is(TS_STACKED); CHECK(!run(6000, 0), "a third time");
    screen_is(TS_SINGLE); CHECK(run(6000, 0) > 0, "another layout is another screen");
    anew("on"); home(); screen_is(TS_SONGS); CHECK(run(6000, 1) > 0, "a song list: once"); home(); screen_is(TS_SONGS); CHECK(!run(6000, 1), "a song list: a second time");
    anew("first time only"); home(); screen_is(TS_STACKED); CHECK(run(6000, 0) > 0, "first: once"); home(); screen_is(TS_STACKED); CHECK(!run(6000, 0), "first: twice");
    anew("off"); home(); screen_is(TS_STACKED); xrr_tips_moment(TM_WAY_OUT); CHECK(!run(6000, 0) && !g_asked, "off"); CHECK(!strcmp(xrr_tips_empty(TE_LIST, "EMPTY"), "EMPTY"), "off: the words of before");
    /* a press */
    anew("on"); home(); screen_is(TS_VJ); run(1500, 0); CHECK(T.st == UP, "it is up"); key(RRP_KEY_TEMPO, RRP_OP_ANALOG); run(300, 0); CHECK(T.st == UP, "a slider is no press");
    key(RRP_KEY_PLAY, RRP_OP_DOWN); up = run(3000, 0); CHECK(up <= (TL_FADE + 1) * STEP + 30, "it goes with a press, not after %d ms", up);
    anew("on"); home(); screen_is(TS_STACKED); run(200, 0); key(RRP_KEY_KNOB, RRP_OP_TURN); CHECK(!run(6000, 0), "who presses at once needs no line"); home(); screen_is(TS_STACKED); CHECK(run(6000, 0) > 0, "and it was not counted");
    home(); screen_is(TS_STACKED); CHECK(run(6000, 0) > 0, "so there is the second");
    /* two songs are heard */
    anew("on"); put(&t_plays[1], 1); put(&t_level[1], 200); home(); screen_is(TS_STACKED); CHECK(!run(6000, 0), "in a mix"); home(); put(&t_level[1], 0); screen_is(TS_STACKED); CHECK(run(6000, 0) > 0, "its fader is down");
    anew("on"); put(&t_mix_no, 1); home(); screen_is(TS_STACKED); CHECK(!run(6000, 0), "not known: as if heard"); put(&t_mix_no, 0);
    anew("on"); home(); screen_is(TS_STACKED); run(1500, 0); put(&t_level[1], 200); CHECK(run(3000, 0) < 700, "a mix begins: the line goes"); put(&t_plays[1], 0); put(&t_level[1], 0);
    anew("on"); t_xdk = (struct xdeck){ .loaded = 1, .playing = 1, .level = 200 }; put(&t_decks, 3); home(); screen_is(TS_STACKED); CHECK(!run(6000, 0), "deck 3 is in the mix");
    anew("on"); t_xdk.level = 0; home(); screen_is(TS_STACKED); CHECK(run(6000, 0) > 0, "deck 3 is only in the headphones"); t_xdk.level = 200; put(&t_decks, 2); anew("on"); home(); screen_is(TS_STACKED); CHECK(run(6000, 0) > 0, "deck 3 is off");
    /* warnings and what else needs the room */
    int *const no[] = { &t_msg, &t_dmsg, &t_lent };
    for (int i = 0; i < 3; i++) { anew("on"); put(no[i], 1); home(); screen_is(TS_STACKED); CHECK(!run(6000, 0), "%d is up", i); put(no[i], 0); }
    anew("on"); put(&t_foot, 0); home(); screen_is(TS_STACKED); CHECK(!run(6000, 0), "no room at the foot"); put(&t_foot, 1);
    anew("on"); home(); screen_is(TS_STACKED); run(1500, 0); later(400); CHECK(xrr_tips_line(&up) == NULL, "another box was there: the line does not come back in the middle");
    anew("on"); home(); put(&t_mods, 0); screen_is(TS_STACKED); CHECK(!run(6000, 0), "mods off"); put(&t_mods, 1);
    /* the lists */
    anew("on"); home(); screen_is(TS_SONGS); drawn = 0; up = run(6000, 1); CHECK(up >= STAY && up < STAY + 700 && drawn == 2 * TL_FADE, "our list: %d ms, drawn %d", up, drawn); CHECK(!strncmp(last, "TURN choose;PUSH load, list stays;INFO details;", 47), "%s", last);
    put(&t_width, -1); CHECK(!run(6000, 1), "the box LOAD"); put(&t_width, 798); CHECK(!run(6000, 1), "after it"); put(&t_width, 0); screen_is(TS_UPNEXT); CHECK(!run(6000, 1), "a look without the row for it"); put(&t_width, 798);
    put(&t_none, 1); screen_is(TS_BEST); CHECK(!run(6000, 1), "nothing in it: its own words"); fill(1); CHECK(!says(&g_sheet, 0, g_sheet.here, "PUSH") && says(&g_sheet, 0, g_sheet.here, "BACK"), "PUSH does nothing in an empty list"); put(&t_none, 0); g_filled = 1;
    screen_is(TS_PLACES); run(1500, 1); CHECK(T.st == UP && xrr_tips_list(1) == 2 && T.st == NONE, "SHIFT is held: the sheet, and the list is drawn whole");
    set("browser", "player"); anew("on"); home(); screen_is(TS_PLAYERS_LIST); CHECK(run(6000, 0) > 0 && strstr(last, "SHIFT + TAG TRACK"), "the player's list: %s", last);
    set("browser", "mods"); anew("on"); home(); screen_is(TS_PLAYERS_LIST); CHECK(run(6000, 0) > 0 && strstr(last, "stock list"), "ours is chosen, and the player's opened: %s", last); home(); screen_is(TS_PLAYERS_LIST); run(6000, 0); CHECK(!strstr(last, "stock list"), "once is enough: %s", last);
    /* the right moment */
    for (int k = 0; k < TM_N * 2; k++) {
        int m = k % TM_N;
        if (m == TM_STOCK_LIST || m == TM_BACK_CDJ || m == TM_BACK_VJ) continue;
        set("automix", k < TM_N ? "off" : "on");
        set("cdjview_phrase", "on"); anew("on"); home(); screen_is(TS_STACKED); run(20000, 0); last[0] = 0;
        xrr_tips_moment(m); up = run(6000, 0); CHECK(up >= STAY, "moment %d: %d ms", m, up);
        CHECK(m == TM_WAY_OUT ? !strcmp(last, "SHIFT + BACK stock decks;") : strstr(last, tips_moments[m].what) != NULL, "%s", last);
        xrr_tips_moment(m); CHECK((run(6000, 0) > 0) == tips_moments[m].each, "moment %d a second time", m);
        anew("on"); put(&t_plays[1], 1); put(&t_level[1], 200); home(); screen_is(TS_STACKED); run(4000, 0); xrr_tips_moment(m); CHECK((run(8000, 0) > 0) == tips_moments[m].each, "moment %d in a mix", m);
        put(&t_plays[1], 0); CHECK(!run(9000, 0), "moment %d is old news", m);
        if (!tips_moments[m].each) { xrr_tips_moment(m); CHECK(run(6000, 0) > 0, "moment %d the next time", m); }
    }
    set("cdjview_phrase", "off"); anew("on"); home(); screen_is(TS_STACKED); run(20000, 0); xrr_tips_moment(TM_NO_PHRASES); CHECK(!run(9000, 0), "Sections is off: nobody misses phrases");
    for (int m = TM_BACK_CDJ; m <= TM_BACK_VJ; m++) {      /* out of a view with SHIFT + BACK: the way back, each time and in a mix too, on the stock screen only */
        anew("first"); put(&t_plays[1], 1); put(&t_level[1], 200); home(); screen_is(TS_STACKED); run(4000, 0);
        for (int k = 0; k < 3; k++) { xrr_tips_moment(m); screen_is(TS_STOCK); last[0] = 0; up = run(6000, 0); CHECK(up >= 3000 && up <= 5000 && !strcmp(last, m == TM_BACK_VJ ? "SHIFT + TURN CDJ, VJ VIEW;" : "SHIFT + TURN CDJ VIEW;"), "way back %d, time %d: %d ms, %s", m, k, up, last); screen_is(TS_STACKED); run(1000, 0); }
        xrr_tips_moment(m); CHECK(!run(6000, 0), "still in the view: nothing");
        put(&t_msg, 1); xrr_tips_moment(m); screen_is(TS_STOCK); CHECK(!run(6000, 0), "not over a message of the player's"); put(&t_msg, 0);
        screen_is(TS_STACKED); run(1000, 0); xrr_tips_moment(m); screen_is(TS_STOCK); run(1500, 0); CHECK(T.st == UP, "it is there"); put(&t_dmsg, 1); run(1000, 0); CHECK(T.st == NONE, "and gives way to a message"); put(&t_dmsg, 0);
        put(&t_plays[1], 0); anew("off"); home(); xrr_tips_moment(m); screen_is(TS_STOCK); CHECK(!run(6000, 0), "off: nothing");
    }
    xrr_tips_moment(-1); xrr_tips_moment(99); CHECK(!strcmp(xrr_tips_empty(77, "x"), "x"), "not one of them");
}
static void test_random(void)                    /* keys, screens and switches without any order */
{
    static uint16_t px[798 * 308];
    int up = 0;
    anew("on");
    for (int i = 0; i < 60000; i++) {
        switch (rnd(24)) {
        case 0: screen_is((int)rnd(TS_N)); break;
        case 1: switches(rnd(65536) << 16 ^ rnd(65536)); break;
        case 2: put(&t_plays[rnd(2)], (int)rnd(2)); put(&t_level[rnd(2)], (int)rnd(257)); break;
        case 3: put(&t_msg, !rnd(6)); put(&t_moving, !rnd(3)); put(&t_lent, !rnd(8)); break;
        case 4: xrr_tips_moment((int)rnd(TM_N + 2) - 1); break;
        case 5: key(rnd(90), rnd(8)); break;
        case 6: put(&t_width, rnd(4) ? 798 : (int)rnd(3) * 250 - 1); break;
        case 7: if (!rnd(6)) anew(rnd(3) ? "on" : rnd(2) ? "off" : "first time only"); break;
        case 8: fill((int)rnd(2)); { const ui_surface s = { px, 798, 308 }; shift_over_list(px, 798, 308); (void)s; } break;
        case 9: put(&t_mods, rnd(5) != 0); break;
        }
        up += run(15 * (int)rnd(12), (int)rnd(2));
        xrr_tips_list_draw(px, 798, 308);
        if (T.st != NONE) CHECK(T.screen >= 0 && T.screen < TS_N && T.l.n > 0 && T.l.n <= TL_ITEMS, "a line of nothing");
    }
    CHECK(up > 100000, "only %d ms of lines", up);
    put(&t_mods, 1); put(&t_moving, 0); put(&t_msg, 0); put(&t_lent, 0); put(&t_width, 798);
}
/* the three kinds of threads at once, for ThreadSanitizer */
static int t_end;
static void *keys(void *a) { (void)a; for (unsigned i = 0; !get(&t_end); i++) { xrr_tips_key(i % 60, i % 6); (void)xrr_tips_on(); usleep(300); } return NULL; }
static void *others(void *a) { (void)a; for (int i = 0; !get(&t_end); i++) { xrr_tips_moment(i % TM_N); (void)xrr_tips_empty(i % TE_N, ""); tips_poll(); usleep(400); } return NULL; }
static void test_threads(void)
{
    pthread_t a, b; int c = 0;
    screen_is(TS_STACKED); set("tips", "on");
    pthread_create(&a, 0, keys, 0); pthread_create(&b, 0, others, 0);
    for (int i = 0; i < 1500; i++) { const rrp_view *v = xrr_tips_line(&c); if (v) v->render(); if (i % 50 == 0) fill(0); later(10); usleep(200); }
    put(&t_end, 1); pthread_join(a, 0); pthread_join(b, 0);
}
int main(void)
{
    test_texts(); test_sheets(); test_crowded(); test_when(); test_random(); test_threads();
    RESULT();
}
