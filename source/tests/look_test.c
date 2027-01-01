/* look_test.c -- ExtendRR: the Original look is the first release's, pixel for pixel.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Draws every page, row, state and choice of the MODS menu, the readouts, the stems badge, the
 * splash and the MODS browser, and prints one hash of all pixels per group. Run over the first
 * release's source it wrote look_original.txt; run over this source it has to print the same
 * (look_test.sh does both). The browser's groups were written again for v1.2.0: the title SONGS, deck 2 in pink,
 * two dots after a cut text and room beside the deck marks are wanted; with these four taken back they were the
 * first release's. For ExtendRR two of them and the splash again: PICK A SONG for PICK A TRACK, and the new name. The All mods, Settings and Extras rows and the browser's BEST MATCHES are left out
 * (MENU_NO_SETTINGS_ROW, BRW_NO_MIXES): they did not exist.
 * The player is the functions at the end. Two programs: PART_BROWSER is the browser, else the menu.
 */
enum { LOOK_MODS = 80 };                         /* so many modules the pictures of look_original.txt were made with */
#include LOOK_VERSION_H                    /* core/xrr.h with a fixed version and build */
#ifdef PART_BROWSER
#include "mods/browse/browser.c"
#include "mods/browse/browser_list.c"
#include "mods/browse/browser_press.c"
#else
#include "mods/menu/menu.c"
#include "mods/menu/menu_keys.c"
#include "mods/menu/menu_says.c"
#include "mods/menu/menu_info.c"
#include "mods/slip/slip.h"
#include "mods/browse/mixes.h"
#if __has_include("mods/browse/brw_look.h")
#include "mods/browse/brw_look.h"
#endif
#endif
#ifdef XRR_LOOK_H
#define TWO_LOOKS 1
#endif

static long T = 100000;                    /* the clock */
static int g_small;                        /* rows_fit asks as the small menu does: it has shorter words for some values */
static int g_version_pixels;               /* rows_fit: the first page's title, in the Original look's own font */
static uint32_t H;
static int N;
static void hash(const uint16_t *px, int n) { for (int i = 0; i < n; i++) H = (H ^ px[i]) * 16777619u; N++; }
static void group(const char *name) { printf("%-34s %4d pictures %08x\n", name, N, H); H = 2166136261u; N = 0; }

#ifdef PART_BROWSER                        /* radio_lib.c asks for the names */
int xrr_keys_deck(int deck, char *out, size_t cap) { return -1; }      /* no song on a deck */
int xrr_keys_index(const char *in) { return -1; }
int xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t cap) { return -1; }
#endif
#ifndef PART_BROWSER
int full_on(void) { return 0; }             /* menu/full.c, screens.c: the small menu is what is looked at here */
void full_reset(void) {}
void full_menu(uint16_t *px, const menu_now *m) {}
int full_tick(long now) { return 0; }
int full_info_last(int nmod) { return 0; }
int screens_follow(void) { return 0; }
void screens_seen(void) {}
int rrp_stock_can_open(int what) { return 1; }
int rrp_stock_open(int what) { return 0; }
void both_poll(void) {}                    /* menu/bothshift.c, home.c: no keys and no box in a picture of the menu */
int both_tick(long now) { return 0; }
const rrp_view *both_view(long now, uint16_t *px) { return NULL; }
void home_tick(long now) {}
int rrp_stock_home(void) { return 0; }
int xrr_thread_io_low(void) { return 0; }
int rrp_computer_mode(void) { return 0; } int rrp_stock_grid(void) { return 0; } int rrp_stock_screen(void) { return 0; } int rrp_stock_menu(void) { return 0; }      /* no player: the key rule (menu/keyrule.c) finds no stock page */
int xrr_samples_row(char *t, size_t n) { snprintf(t, n, "OFF"); return 0; }      /* the sample pad is not here */
const char *xrr_samples_help(void) { return NULL; }
static struct { int rrfx, type, ron, cfx, bank, banks, con, wave, won, bx, x, keys, kn, slip, deck, ph, left, mix, eq, fx, brw, st[2][3]; xrr_deckset ds; } S;
static int g_mods, g_runs = 1;             /* how many modules the core lists; what a module says of itself (xrr_module_switch) */
#ifdef TWO_LOOKS
#include "ui/ui.h"
#include "ui/pixel_font.h"
/* t in two lines broken at a space, each at most `most` wide: in UI_S (Professional), or in letters of 6 px */
static int wide(const char *t, size_t n, int small) { char a[160]; snprintf(a, sizeof a, "%.*s", (int)n, t); return small ? (int)strlen(a) * 6 : ui_text_w(&UI_S, a); }
static int two_lines(const char *t, int most, int small)
{
    size_t n = strlen(t), all = n;
    while (n && wide(t, n, small) > most) { while (n && t[n - 1] != ' ') n--; if (n) n--; }
    return n == all || (n && wide(t + n + 1, all - n - 1, small) <= most);
}
static void rows_fit(void)
{
    int bad = 0, rows = 0;
    char t[160], v[24];
    g_small = 1;
    for (g_runs = -1; g_runs < 2; g_runs++)
        for (int i = 0; i < set_count(); i++, rows++) {
            const char *h = set_help(i, t, 96);
            if (h == t && strlen(t) == 95) h = "cut off";
            if (!strcmp(h, "cut off") || !two_lines(h, MENU_W - 2 * UI_PAD, 0) || !two_lines(h, MENU_W - 32, 1)) { bad++; printf("DOES NOT FIT: %s: %s\n", set_at(i)->label, h); }
            for (int k = 0; k < set_choices(i); k++) {
                char l[40];
                set_text(i, k, v, sizeof v); ui_caps(l, sizeof l, set_at(i)->label);
                if (ui_text_w(&UI_R, l) + ui_value_w(&UI_B, &UI_S, v) > MENU_W - 60 || (int)(strlen(l) + strlen(v)) * 12 > MENU_W - 90) { bad++; printf("DOES NOT FIT: %s %s\n", l, v); }
            }
        }
    g_runs = 1; g_small = 0;
    printf("%d rows of the menu, in three states: %s\n", rows / 3, bad ? "some words do not fit" : "every word fits, in both looks");
}
#endif
static void whole(void) { draw(); hash(g_px, 400 * 316); }
#ifdef TWO_LOOKS
/* Info with as many modules as there can be: each of them comes into view (another name = another picture), the refused one without a turn */
/* The readout of the professional look: every text that a part of ExtendRR says there stays inside its frame, two free columns at each side */
static void readout_fits(void)
{
    static const char *const SAY[] = { "ELAPSED TIME", "TIME LEFT", "AUTO CUE ON", "AUTO CUE OFF", "SHIFT + INFO", "WITH SHIFT", "NO MEMORY", "JUMP 64/128", "JUMP 16/32", "JUMP +16", "JMP -128", "SETTINGS LOCKED", "NO BEAT GRID", "NOT AVAILABLE",
                                       "NO WAVEFORM", "TURN IS IN USE", "SLIDER DOWN", "ZOOM 16 BARS", "ZOOM 2 BARS", "SHOTS FULL", "MATCHING", "NO ARCADE", "LONGER THAN ALL OF",
                                       "PARAM +100", "PARAM -100", "PARAM 0", "NO COLOR FX", "NOT FOR PITCH", "NOT FOR NOISE", "AUX TO CENTRE", "TURN AUX BACK" };
    int bad = 0; mn_look = &look_professional;
    for (unsigned i = 0; i < sizeof SAY / sizeof *SAY; i++) {
        xrr_say(SAY[i]); ro_draw(); int out = 0, lit = 0;
        for (int y = 2; y < 26; y++) for (int x = 2; x < 102; x++) { const int on = g_ropx[y * 104 + x] != 0; lit += on; out += on && (x < 4 || x >= 100); }
        if (out || lit < 60) { bad++; printf("READOUT CUT OR EMPTY: %s\n", SAY[i]); }
    }
    /* the first release's look has room for 8 letters: +40 and +4 have to be two pictures there, too */
    static const char *const N[] = { "PARAM +4", "PARAM +40", "PARAM +41", "PARAM +100", "PARAM -100", "PARAM 0", "NOT FOR PITCH" }; static uint16_t pic[7][104 * 28];
    mn_look = &look_original; for (int i = 0; i < 7; i++) { xrr_say(N[i]); ro_draw(); memcpy(pic[i], g_ropx, sizeof pic[i]); for (int k = 0; k < i; k++) if (!memcmp(pic[i], pic[k], sizeof pic[i])) { bad++; printf("READOUT THE SAME: %s\n", N[i]); } }
    mn_look = &look_original; printf("The readout shows %s\n", bad ? "NOT every text whole" : "every text whole");
}
static int g_other = -1, g_bad = -1;       /* this module has another name; this one is refused */
static uint32_t info_seen(int turns) { uint32_t was = H; mn_look->reset(); mn_page = PG_INFO; mn_info_update(1); H = 2166136261u; for (g_info_at = 0; turns-- > 0; do_turn(1)) { whole(); N--; } uint32_t h = H; H = was; return h; }
static void info_whole(void)
{
    int bad = 0;
    g_mods = LOOK_MODS; g_bad = g_mods - 1;
    for (int look = 0; look < 2; look++) {
        mn_look = look ? &look_professional : &look_original;
        g_other = -1;
        uint32_t all = info_seen(g_mods), first = info_seen(1);
        for (g_other = 0; g_other < g_mods; g_other++) if (info_seen(g_mods) == all) { bad++; printf("NOT ON INFO: module %d, %s\n", g_other, mn_look->name); }
        g_other = g_bad;
        if (info_seen(1) == first) { bad++; printf("NOT AT ONCE ON INFO: the refused one, %s\n", mn_look->name); }
    }
    mn_look = &look_original; g_other = g_bad = -1; g_info_at = 0;
    readout_fits();
    printf("Info shows %s\n", bad ? "NOT every module" : "every module, a refused one first, in both looks");
}
#endif
static void base(void)
{
    memset(&S, 0, sizeof S);
    S.type = 3; S.ron = 1; S.banks = 1; S.con = 1; S.bank = 2; S.won = 1; S.x = 1; S.kn = 1; S.left = 1; S.eq = 1; S.fx = 1; S.slip = -1; S.brw = 1;
    S.ds = (xrr_deckset){ .keep = 1, .mode = 0, .vsa = { 48, 255 }, .needlelock = 1 };
    mn_brw_mods = 1; g_mods = 9;
}
int main(void)
{
    H = 2166136261u;
#ifdef TWO_LOOKS
    mn_look = &look_original;
#endif
    mn_menu_up = 1;
    base();
#ifdef TWO_LOOKS
    rows_fit();
    info_whole();
    base();
    /* Original's 5x7 title text is not part of src/ui's text transcript: compare its pixels, in the same grey as the title. */
    mn_page = PG_MAIN; whole();
    { char want[24]; snprintf(want, sizeof want, "v%s, until power off", XRR_VERSION); const uint16_t dim = (uint16_t)((110 >> 3) << 11 | (120 >> 2) << 5 | 140 >> 3);
      const int first = MENU_W - 14 - ((int)strlen(want) * 6 - 1);
      for (int x = 0; want[x]; x++) for (int row = 0; row < 7; row++) { const uint8_t bits = xz_pixel_font_row((unsigned char)want[x], row);
        for (int k = 0; k < 5; k++) g_version_pixels += (g_px[(18 + row) * MENU_W + first + x * 6 + k] == dim) == ((bits & (16 >> k)) != 0); } }
    printf("Original first page: %s\n", g_version_pixels == (int)strlen("v" XRR_VERSION ", until power off") * 7 * 5 ? "every version-text pixel is there" : "the version's pixels are wrong");
    group("main, with the mod version");
#endif
    for (g_mods = 0; g_mods <= 12; g_mods++)
        for (g_alpha = 0; g_alpha <= 255; g_alpha += 85) {
            S.ron = g_mods & 1; S.con = g_mods >> 1 & 1; S.won = g_mods >> 2 & 1;
            mn_info_update(1);
            snprintf(mn_info[0], 48, "RRMODS 1 %s", g_mods & 1 ? "d42 a long build name" : "d42"); snprintf(mn_info[2], 48, "Player CPU %d%%  (2 cores)", g_mods * 9);
            snprintf(mn_info[3], 48, "Load 1.0%d 0.50 0.25", g_mods % 10); snprintf(mn_info[4], 48, "RAM %d MB free+cache (9 free)", g_mods * 40);
            mn_page = 1; whole();
        }
    group("info");
    static const char *const TXT[] = { "JUMP +16", "JUMP -128", "PAGE 3", "FX: MIC", "FX: SWITCH", "", "ABCDEFGHIJKLMN" };
    for (int v = -5; v < 1200; v += 7) { xrr_say_fx_time(v, 0); ro_draw(); hash(g_ropx, 104 * 28); xrr_say_fx_time(v, 1); ro_draw(); hash(g_ropx, 104 * 28); }
    for (unsigned i = 0; i < sizeof TXT / sizeof *TXT; i++) { xrr_say(TXT[i]); ro_draw(); hash(g_ropx, 104 * 28); }
    group("readout, number and text");
    for (int d = 1; d < 4; d++) for (int v = 0; v < 256; v++) { xrr_say_brake(d, v); ro_draw(); hash(g_ropx, 104 * 28); }
    group("readout, brake");
    bd_draw(); hash(g_bdpx, 104 * 28); group("stems badge");
    static uint16_t card[SP_MOST];           /* its clock and when it comes are ../src/mods/splash; 3000 ms was the first release's */
    for (int refused = 0; refused < 3; refused++)
        for (int loaded = 0; loaded < 20; loaded += 6)
            for (int el = -100; el < 3300; el += 100) { mn_look->splash(card, el < 0 ? 0 : el > 3000 ? 3000 : el, 3000, loaded, refused); hash(card, 384 * 172); }
    group("splash");
    return 0;
}
int   xrr_rrfx_info(int *t, int *o) { *t = S.type; *o = S.ron; return S.rrfx; }
const char *xrr_rrfx_name(int t) { static const char *const X[] = { "?", "Reverb", "Trans", "Roll", "Flanger", "Spiral", "Helix", "V.Brake", "Echo" }; return X[t > 0 && t < 9 ? t : 0]; }
int   xrr_rrfx_set_type(int t) { return 0; }
int   xrr_rrfx_set_on(int o) { return 0; }
int   xrr_cfx_info(int *b, int *bs, int *o) { *b = S.bank; *bs = S.banks; *o = S.con; return S.cfx; }
int   xrr_cfx_set_on(int o) { return 0; }
int   xrr_cfx_set_bank(int b) { return 0; }
int   xrr_wave_info(int *o) { *o = S.won; return S.wave; }
int   xrr_wave_look(void) { return S.wave < 0 ? -1 : S.won; }
int   xrr_wave_pick(void) { return S.wave < 0 ? -1 : S.won; }
const char *xrr_wave_stick(void) { return ""; }
const char *xrr_wave_word(int k) { return k ? "3-BAND" : "STOCK"; }
int   xrr_cdjview_shows(const struct cdjv_guest *g) { return 0; }
int   xrr_wave_set(int o) { return 0; }
int   xrr_tele_save(int d) { return 0; }
int   xrr_cdjview_info(int *m) { *m = 0; return -1; }
int   rrp_stock_message(void) { return 0; }
int   rrp_stock_line(void) { return 0; }
int   rrp_stock_play_screen(void) { return 1; }
int   rrp_stock_box(void) { return 0; }
int   rrp_fb1_sign_room(void) { return 0; }
int   xrr_warn_tells(int what, int msg) { (void)what; (void)msg; return 0; }
int   xrr_beatx_info(int *x) { *x = S.x; return S.bx; }
const char *xrr_beatx_name(int x) { static const char *const X[] = { "OFF", "BACKSPIN", "REV ROLL" }; return x >= 0 && x < 3 ? X[x] : "?"; }
int   xrr_beatx_set(int x) { return 0; }
int   xrr_keys_info(int *k) { *k = S.kn; return S.keys; }
const char *xrr_keys_name(int k) { static const char *const X[] = { "AS EXPORTED", "CAMELOT", "CLASSIC", "OPEN KEY" }; return k >= 0 && k < 4 ? X[k] : "?"; }
int   xrr_keys_set(int k) { return 0; }
int   xrr_slip_info(int st[2][3]) { memcpy(st, S.st, sizeof S.st); return S.slip; }
int   xrr_slip_action(int a) { return 0; }
const char *xrr_slip_name(int a) { static const char *const X[] = { "D1 SLIP", "D1 REV", "D2 SLIP", "D2 REV" }; return a >= 0 && a < 4 ? X[a] : "?"; }
int   xrr_deck_info(xrr_deckset *o) { *o = S.ds; return S.deck; }
int   xrr_deck_set_keep(int o) { return 0; }
int   xrr_deck_set_mode(int m) { return 0; }
int   xrr_deck_set_vsa(int d, int v) { return 0; }
int   xrr_deck_set_needlelock(int o) { return 0; }
int   xrr_vsa_ms(int v) { return v < 10 ? 0 : v > 250 && v < 255 ? -1 : v * v / 12; }
const char *xrr_brake_mode_name(int m) { static const char *const X[] = { "TOUCH & RELEASE", "TOUCH", "RELEASE" }; return m >= 0 && m < 3 ? X[m] : "?"; }
int   xrr_screen_playhead_info(int *l) { *l = S.left; return S.ph; }
int   xrr_screen_set_playhead(int l) { return 0; }
int   xrr_mixer_info(int *e, int *f) { *e = S.eq; *f = S.fx; return S.mix; }
int   xrr_mixer_set_eq(int o) { return 0; }
int   xrr_mixer_eq(int d) { return S.eq; }
int   xrr_mixer_eq_styles(int p[3]) { p[0] = 0; p[1] = 4; p[2] = 1; return 3; }
int   xrr_mixer_eq_centred(int *iso) { *iso = 0; return 0; }
int   xrr_mixer_set_fx(int w) { return 0; }
const char *xrr_mixer_fx_name(int w) { static const char *const X[] = { "SWITCH", "MIC", "AUX" }; return w >= 0 && w < 3 ? X[w] : "?"; }
int   xrr_browse_running(void) { return S.brw; }
int   xrr_browse_capture(long ms) { return 0; }
int   xrr_brw_stock_stems(void) { return 0; }
static const char *const MOD[] = { "rrfx", "colorfx", "menu", "wave", "observe", "ledtest", "jump", "stems", "flac", "mixer", "browse", "screen" };
int   xrr_module_count(void) { return g_mods; }
const char *xrr_module_state(int i, int *st)
{
#ifdef TWO_LOOKS
    static char t[LOOK_MODS][16];
    if (g_mods > 12) { *st = i == g_bad ? -1 : 1; snprintf(t[i], sizeof t[i], "%s %d", i == g_other ? "other" : "module", i); return t[i]; }
#endif
    *st = i == 8 ? -1 : i == 4 || i == 7 ? 0 : 1;
    return MOD[i];
}
int   xrr_module_loaded(int i) { return 1; }
int   xrr_core_ready(void) { return 1; }
int   xrr_onkey_install(void) { return 0; }
void  xrr_onkey_subscribe(xrr_onkey_fn f) { }
void  xrr_onkey_answers(int (*asks)(void)) { }
void  xrr_cpu_state_provider(void (*f)(char *, size_t)) { }
void  xrr_thread_tag(const char *a, const char *b) { }
void  rrp_fb1_set_device(const char *d) { }
void  rrp_fb1_present(void) { }
int   rrp_fb1_show(const rrp_view *v) { return 0; }
void  rrp_fb1_hide(void) { }
void  rrp_fb1_probe(void) { }
void  xrr_brw_open(void) { } void xrr_brw_turn(int d) { } void xrr_brw_push(void) { } void xrr_brw_load(int d) { }
int   xrr_brw_back(void) { return 0; } int xrr_brw_tick(void) { return 0; }
void  xrr_brw_tag(int s) { } int xrr_brw_upnext(int o) { return 0; } int xrr_upnext_stock_key(void) { return 0; } void xrr_upnext_stock_tick(void) { }
#ifdef TWO_LOOKS
void  xrr_brw_draw(uint16_t *p, const struct menu_look *l) { }
int   xrr_cfx_bank_fx(int b, const char *f[4]) { return -1; }
const char *xrr_cfx_button(int k) { return ""; }
int   xrr_module_switch(const char *n, int *o) { *o = 1; return g_runs; }
int   xrr_mods_on(void) { return 1; }
int   xrr_cfg_set(const char *k, const char *v) { return 0; }
const char *rrp_media_root(void) { return "/none"; }
const char *xrr_cdjview_why(int view) { return NULL; }      /* menu.c and settings.c ask for these two weakly; not every linker allows that */
int   xrr_browser_info_tap(void) { return 0; }
void  xrr_brw_sort(int d) { } void xrr_brw_only(void) { } void xrr_brw_shift(int h) { } void xrr_cdjview_quick_tick(long now) { } void xrr_cdjview_quick_show(int row) { }
int   shift_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b, int menu, int answers) { return 0; }          /* SHIFT held: Studio's sim-shift.test.js */
int   shift_free(void) { return 1; }
#ifdef TWO_LOOKS
#include "ask/page.h"
const menu_page xrr_jog_page = { "Jog adjust" };
static int eq_tick(long t) { return 0; } static void eq_draw(const page_pen *p, int offer) { }
const menu_under xrr_eq_under = { eq_tick, eq_draw };
#endif
const char *xrr_mixer_eq_name(void) { return "PRECISE / DJM600 ISO"; }
const char *volatile xrr_fell_title; int xrr_fell(const char *name) { return 0; } int xrr_guarded(const char *name, void (*fn)(void *arg), void *arg) { fn(arg); return 0; }      /* nothing falls here (xrr_guard.h) */
int xrr_jog_choice(void) { return 1; } int xrr_jog_adjust_set(int x) { return 0; } const char *xrr_jog_text(int k) { return k < 0 ? "MEDIUM" : "CUSTOM +8"; }
int   shift_watch(unsigned id, unsigned ch, unsigned op, const uint8_t *b) { return 0; }
int   xrr_onkey_claim(xrr_onkey_fn f) { return 0; }
int   shift_tick(long now, int plane, int readout, int *changed) { *changed = 0; return 0; }
const rrp_view *shift_view(int what, uint16_t *px) { return NULL; }
void  shift_hidden(void) { }
void  shift_over_list(uint16_t *px, int w, int h) { }
int   xrr_autoplay_get(void) { return 1; }                  /* the player's own AUTO PLAY MODE, where the row is there */
int   xrr_autoplay_set(int on) { return 0; }
int   xrr_autoplay_words(const uint32_t (*c)[2], int n, const char *w) { return 1; }
int   xrr_player_setting(int id, int *v) { return 0; }        /* a new player: what each row says without an entry */
int   xrr_param_there(void) { return 1; }
int   xrr_arcade_open(void) { return 0; } void xrr_arcade_close(void) { } int xrr_arcade_on(void) { return 0; }
int   xrr_param_why(void) { return -1; }
int   xrr_fxeq_there(void) { return 1; }
int   xrr_lizard_ready(void) { return 1; } const char *xrr_lizard_help(void) { return "Copy sample1.wav or sample1.mp3 next to ExtendRR.txt"; }
int xrr_fxeq_lent(void) { return 0; }
int   xrr_fxeq_why(void) { return -1; }
int   xrr_riser_there(void) { return 1; }
int   xrr_riser_why(void) { return -1; }
int   xrr_riser_low(void) { return 0; }
int   xrr_radio_choices(int row) { return 3; }                 /* Radio's rows, where the stick has everything */
int   xrr_radio_now(int row) { return 1; }
void  xrr_radio_text(int row, int k, char *out, size_t n) { snprintf(out, n, "DRUM AND BASS"); }
int   xrr_radio_set(int row, int k) { return 0; }
const char *xrr_radio_help(int row) { return NULL; }
void  xrr_thread_background(const char *w) { }
const char *brw_cat_name(int c) { return ""; }
const char *const brw_by_name[] = { "" };
const char *brw_mix_why(const mix_fit *f) { return ""; }
void  brw_mix_tempo(const mix_fit *f, char *o, size_t n) { }       /* never on screen here */
void  brw_mix_bpm(uint32_t v, char *o, size_t n) { }
void  brw_mix_empty(const brw_mix *m, char a[32], char b[64]) { }
#else
void  xrr_brw_draw(uint16_t *p) { }
#endif

#else /* ------------------------------ the browser ------------------------------ */
static uint16_t px[BRW_W * BRW_H];
static int g_keys, g_rc;
static uint32_t g_on[2];
#ifdef TWO_LOOKS
static const menu_look ORIGINAL = { .browser = brw_draw_original };
#endif
static void whole(void)
{
#ifdef TWO_LOOKS
    xrr_brw_draw(px, &ORIGINAL);
#else
    xrr_brw_draw(px);
#endif
    hash(px, BRW_W * BRW_H);
}
/* a library: 40 tracks, 12 artists, folders in folders, long and foreign names */
struct lib *g_lib[MAX_LIBS]; pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; volatile unsigned g_lib_gen;
static uint32_t put(struct lib *l, const char *t) { uint32_t at = (uint32_t)l->used; strcpy(l->pool + at, t); l->used += strlen(t) + 1; return at; }
void brw_counts(struct lib *l) __attribute__((weak));
static struct lib *lib_make(int kind, int n)
{
    static const char *const W[] = { "Night Drive", "\xc3\x89toile du nord (Extended Club Mix)", "A", "\xe5\xa4\x9c", "Warehouse Tool Number Seven (Dub)", "Caf\xc3\xa9" };
    struct lib *l = calloc(1, sizeof *l);
    char t[90];
    l->kind = kind; l->pool = calloc(1, 65536); l->used = 1; l->n = (uint32_t)n;
    l->t = calloc(64, sizeof *l->t); l->by_title = calloc(64, 4); l->art = calloc(16, sizeof *l->art); l->art_trk = calloc(64, 4); l->pl = calloc(32, sizeof *l->pl); l->pl_trk = calloc(64, 4);
    for (int i = 0; i < n; i++) {
        snprintf(t, sizeof t, "%s %d", W[i % 6], i);
        l->t[i] = (struct trk){ .id = 100u + (uint32_t)i, .title = put(l, t), .artist = i % 7 ? put(l, W[(i + 1) % 6]) : 0, .key = put(l, i & 1 ? "Am" : "F#m"), .bpm_x100 = i % 9 ? 12000u + (uint32_t)i * 37u : 0, .secs = (uint16_t)(i * 77) };
        l->by_title[i] = l->art_trk[i] = l->pl_trk[i] = (uint32_t)i;
    }
    l->na = n ? 12 : 0;
    for (uint32_t i = 0; i < l->na; i++) l->art[i] = (struct grp){ .gid = 50 + i, .name = i ? put(l, W[i % 6]) : 0, .first = i * 3, .cnt = 3 };
    l->np = n ? 20 : 0;
    for (uint32_t i = 0; i < l->np; i++) {
        snprintf(t, sizeof t, "%s folder or list %u", W[i % 6], i);
        l->pl[i] = (struct pls){ .id = 200 + i, .parent = i < 12 ? 0 : 199 + i, .name = put(l, t), .first = i, .cnt = i == 2 ? 0 : 20 - i, .folder = i >= 11 && i < 18 };
    }
    if (brw_counts) brw_counts(l);               /* a source from before it has none */
    return l;
}
static void walk(const char *name, int n) { for (int i = 0; i < n; i++) { whole(); xrr_brw_turn(i % 5 ? 1 : 3); } xrr_brw_turn(-100); whole(); group(name); }
int main(void)
{
    H = 2166136261u;
    xrr_brw_open(); whole(); group("browser, no stick");
    g_lib[0] = lib_make(2, 40); g_lib[1] = lib_make(3, 5); g_lib_gen++;
    xrr_brw_tick(); walk("browser, sources", 3);
    xrr_brw_push(); walk("browser, categories", 4);
    xrr_brw_push(); g_on[0] = 101; g_on[1] = 103; T += 300; xrr_brw_tick(); walk("browser, tracks", 30);
    for (g_keys = 0; g_keys < 4; g_keys++) { xrr_brw_tick(); whole(); }
    for (g_rc = -5; g_rc < 2; g_rc++) for (int d = 0; d < 2; d++) { xrr_brw_load(d); whole(); }
    xrr_brw_push(); whole(); T += 5000; xrr_brw_tick(); whole();
    group("browser, messages");
    xrr_brw_back(); xrr_brw_turn(1); xrr_brw_push(); walk("browser, playlists", 14);
    xrr_brw_load(0); whole();
    xrr_brw_turn(2); xrr_brw_push(); whole(); xrr_brw_back(); group("browser, empty list");
    for (int i = 0; i < 9; i++) { xrr_brw_turn(100); xrr_brw_push(); whole(); }      /* down the folders */
    for (int i = 0; i < 9; i++) { xrr_brw_back(); whole(); }
    group("browser, folders in folders");
    xrr_brw_turn(-9); xrr_brw_turn(2); xrr_brw_push(); walk("browser, artists", 14); xrr_brw_push(); whole(); group("browser, an artist");
    return 0;
}
void  xrr_keys_text(const char *in, char *out, size_t cap) { snprintf(out, cap, "%d%.3s", g_keys, in); }
int   xrr_keys_info(int *k) { *k = g_keys; return 0; }
int   brw_lib_has_stems(const struct lib *l, uint32_t id) { return id % 3 == 0; }
int   rrp_load_id(int d, int k, uint32_t id, const char *t) { return g_rc; }
int   rrp_load_hand(int d, int k, uint32_t id, const char *t) { return g_rc; }
int   rrp_load_result(int d, uint32_t *id) { return 0; }
void  rrp_load_go(void) { } int rrp_load_waits(void) { return 0; } int rrp_load_drop(void) { return 0; }
void  xrr_autoplay_from(int deck, int kind, uint32_t id) { }      /* where there is Autoplay */
void xrr_autoplay_here(int deck) { (void)deck; }
void brw_reset_professional(void) { }      /* the other look is not in this part */
int   xrr_autoplay_then(int deck, int kind, uint32_t id) { return 0; }
void  xrr_radio_from(int deck, int kind, uint32_t *id, uint32_t n, const char *name) { free(id); }
int   rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = 18; *kind = 2; *id = g_on[d]; return 0; }
#ifdef TWO_LOOKS                           /* BEST MATCHES is never opened here */
void  xrr_keys_shifted(const char *in, int s, char *o, size_t n) { }
int   brw_lib_find(const struct lib *l, uint32_t id) { return -1; }
int   rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *s) { return -1; }
int   rrp_deck_tempo(int d, struct rrp_tempo *o) { return -1; }
int   xrr_tempo_range(int name) { return name; }
int   rrp_deck_path(int d, char *p, size_t n) { return -1; }
#endif
#endif

long  xrr_now_ms(void) { return T; }
void  xrr_log(const char *f, ...) { }
int   xrr_cfg(const char *k, char *o, size_t n) { if (!g_small || strcmp(k, "menu_size")) return 0; snprintf(o, n, "small"); return 1; }
int   xrr_cfg_on(const char *k, int d) { return d; }
