/* host_setups_test.c -- ExtendRR: host test of the profiles (src/mods/setups) with the menu's own table (settings.c) and the core's
 * own settings (xrr_core.c): what a profile changes, that it all comes back, the files on the stick, any damage to them, and the page.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * See tests/host.h. Under ThreadSanitizer it is the race test of the menu thread and the thread that reads and writes the files.
 */
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif
#include "../src/mods/mixer/eqprof.c"            /* before host.h: they look into floats with the real uint32_t */
#undef WHY
#define PI PI_600
#include "../src/mods/mixer/eq600.c"
#undef PI
#undef WHY
#define HOST_U32
#include "host.h"
static int t_show_count = 2;
static char t_file[64];
#undef XRR_CONFIG
#define XRR_CONFIG t_file
#define xrr_module_switch core_module_switch     /* the one here says that every module runs */
#define xrr_cfg_set real_cfg_set
#include "host_core.h"
#undef xrr_cfg_set
int xrr_cfg_set(const char *k, const char *v) { int rc = real_cfg_set(k, v); if (!rc && !strcmp(k, "deckc") && !strcmp(v, "off")) t_show_count = 2; return rc; }
#undef xrr_module_switch
#include "../src/platform/decks.h"
#include "../src/platform/media.h"
#include "../src/ask/live.h"
#include "../src/mods/deckc/deckc.h"
#include "../src/mods/setups/setups.h"
#include "../src/mods/setups/setups_eq.h"
#include "../src/mods/mixer/eqset.h"

/* the modules behind the table: all there and running */
const char *xrr_cdjview_why(int view) { (void)view; return NULL; }
int xrr_cfx_info(int *b, int *n, int *on) { *b = *on = 0; *n = 1; return 0; }
int xrr_cfx_bank_fx(int bank, const char **fx) { (void)bank; (void)fx; return 0; }
static char t_out[24];                        /* a setting that Studio left out of the build */
static int t_live[128], t_applied, t_iso, t_deck3, t_gro, t_plays[2];
/* the EQ: one style for both decks is t_live[LV_EQ]; t_two = each deck has its own, or OWN: t_eq and t_own */
static int t_two, t_eq[2], t_own[2][EQC_N], t_can = 1, t_eqbad;
static const int T_EQ[] = { EQP_STOCK, EQP_SUB_, EQP_DJM600 };
static int t_mixer(void) { return xrr_cfg_on("mixer", 1); }       /* off: both decks have the stock EQ, on again: as it was (host_mixer_test.c Q12, Q13) */
int xrr_mixer_info(int *eq, int *fx) { if (!t_mixer()) return -1; *eq = !t_two && t_live[LV_EQ] < 0 ? 2 : 0; *fx = 0; return 0; }
int xrr_mixer_eq(int d) { return !t_mixer() ? EQP_STOCK : t_two ? t_eq[d] : T_EQ[t_live[LV_EQ] < 0 ? 0 : t_live[LV_EQ]]; }
const int *xrr_mixer_eq_custom(int d) { return t_own[d]; }
int xrr_mixer_eq_styles(int p[EQP_N]) { for (int i = 0; i < EQP_N; i++) p[i] = i; return EQP_N; }
int eqset_two(void) { return t_can; }
const char *xrr_eq_word(int s) { static const char *const W[] = { "STOCK", "+12 DB", "WIDE", "PRECISE", "SUB", "OWN" }; return s >= 0 && s < EQP_N ? W[s] : "?"; }
int xrr_mixer_set_eq_deck(int who, int p, const int *k)
{
    if (who == t_eqbad) return -1;
    for (int d = 0; d < 2; d++) t_eq[d] = who >> d & 1 ? p : xrr_mixer_eq(d);
    for (int d = 0; d < 2; d++) if (k && p == EQP_CUSTOM && who >> d & 1) memcpy(t_own[d], k, sizeof t_own[d]);
    t_two = t_eq[0] != t_eq[1] || p == EQP_CUSTOM;
    for (int i = 0; !t_two && i < 3; i++) if (T_EQ[i] == p) t_live[LV_EQ] = i;
    return 0;
}
int xrr_deckc_shows(void) { return t_show_count; }
int xrr_deckc_show(int n) { t_show_count = n; return 0; }
static int decks_set(void) { char v[24]; return !xrr_cfg("deckc_decks", v, sizeof v) ? 1 : v[0] - '2'; }
int live_now(int l) { return l == LV_EQ && !t_mixer() ? -2 : l == LV_EQ && t_two ? -1 : l == LV_DECKS ? decks_set() : t_live[l & 127]; }
int live_choices(int l) { return l == LV_EQ || l == LV_DECKS ? 3 : 2; }
void live_text(int l, int k, char *out, size_t n)
{
    static const char *const EQ[] = { "STOCK", "SUB", "+12 DB" };
    if (k < 0) k = live_now(l);
    if (l == LV_DECKS && k >= 0) { snprintf(out, n, "%d", k + 2); return; }
    snprintf(out, n, "%s", k < 0 ? "?" : l == LV_EQ ? EQ[k] : l == LV_VSA1 ? (k ? "330 ms" : "0 ms") : k ? "ON" : "OFF");
}
int live_apply(int l, int k) { if (l == LV_EQ) t_two = 0; t_live[l & 127] = k; t_applied++; return 0; }
const char *live_help(int l) { (void)l; return NULL; }
int live_clips(void) { return 1; }
int playerset_now(int r) { return r == PS_EQCURVE && t_iso; }
const char *xrr_radio_help(int row) { (void)row; return NULL; }
void xrr_deckc_now(struct xrr_deckc_now *o) { o->state = t_deck3; }
int xrr_groove_on(void) { return t_gro; }
int rrp_deck_transport(int d, struct rrp_transport *t, uint32_t *seen) { *seen = 0; t->playing = t_plays[d]; return 0; }
static char t_root[64];
const char *rrp_media_root(void) { return t_root; }
int xrr_module_switch(const char *name, int *on) { *on = xrr_cfg_on(name, 0); return 1; }
static const char *t_state(int i, int *st);      /* every module that a row names is there and runs */
static int t_count(void);
#define xrr_module_state t_state
#define xrr_module_count t_count
#define xrr_module_loaded(i) 1
#include "../src/mods/menu/settings.c"
static int t_count(void) { return N_SET; }
static const char *t_state(int i, int *st) { *st = 1; return SET[i].module ? SET[i].module : ""; }
#undef xrr_module_state
#undef xrr_module_count
#undef xrr_module_loaded
#include "../src/ui/ui.h"
#include "../src/ask/page.h"
#define S filled_S
#include "../src/mods/menu/filled.c"
#undef S
extern const menu_page xrr_setups_page;
const menu_under xrr_eq_under; const menu_page xrr_jog_page, xrr_samples_page, xrr_look_page, xrr_term_page, xrr_tests_page, xrr_live_page, xrr_credits_page, xrr_guide_page;      /* other files' */
int xrr_term_there(void) { return 1; }
int ts_live_there(void) { return 1; }
const char *xrr_automix_help(int radio) { (void)radio; return NULL; }
int xrr_automix_brings(void) { return 0; }
int xrr_left_out_key(const char *key) { return t_out[0] && !strcmp(key, t_out); }
static int t_reread; void smp_options(void) { t_reread++; }

static int is(const char *key, const char *want) { char v[64]; return xrr_cfg(key, v, sizeof v) ? !strcmp(v, want) : !want[0]; }
static void fresh(const char *file)           /* ExtendRR.txt with that in it, and nothing set by hand. #bare: a setting without a line has no value (xrr_core.c) */
{
    int fd = open(t_file, O_WRONLY | O_CREAT | O_TRUNC, 0644); ssize_t n = write(fd, "#bare\n", 6); n += write(fd, file, strlen(file)); (void)n; close(fd);
    g_copy[g_now].n = 0; g_copy[g_now].file[0] = 1; cfg_load(); memset(t_live, 0, sizeof t_live); t_two = 0; eqc_start(0, t_own[0]); eqc_start(0, t_own[1]); t_show_count = 2;
}
/* everything that is set, as one text: to compare before and after */
static const char *all_now(void) { static char t[2][SU_TEXT]; static int w; int rows; w ^= 1; t[w][su_write(t[w], SU_TEXT - 1, &rows)] = 0; return t[w]; }
static int has(const su_item *it, int n, const char *say) { char t[64]; for (int i = 0; i < n; i++) { su_say(&it[i], t, sizeof t); if (!strcmp(t, say)) return i + 1; } return 0; }
static int done_with(int st) { for (int i = 0; i < 500 && su_file_state() == SUF_BUSY; i++) usleep(10000); return su_file_state() == st; }
static int sh(const char *f, ...) { char c[600]; va_list a; va_start(a, f); vsnprintf(c, sizeof c, f, a); va_end(a); return system(c); }
static int text(const char *path, char *o, size_t cap) { char p[200]; snprintf(p, sizeof p, "%s%s", t_root, path); int fd = open(p, O_RDONLY); ssize_t n = fd < 0 ? -1 : read(fd, o, cap - 1); if (fd >= 0) close(fd); o[n > 0 ? n : 0] = 0; return (int)n; }

/* MY OWN with that text: as if the stick had it */
#define SU_MINE SU_OWN
static int mine_n(void) { static su_item own[SU_ITEMS]; return su_own_items(0, own); }
static int mine(const char *t, size_t n, int *strange)
{
    struct su_files *f = calloc(1, sizeof *f);
    f->n = 1; strcpy(f->f[0].file, "MY OWN.txt"); f->f[0].len = n; memcpy(f->text[0], t, n);
    su_own_fill(f); free(f);
    if (strange) *strange = su_own_strange(0);
    return mine_n();
}
#define MINE(t, strange) mine(t, sizeof t - 1, strange)
/* a job for the stick, and what is there after it */
static int job(int rc, int st) { return !rc && done_with(st); }
static int names(const char *want)            /* the list as "A|B|": taken as the page does */
{
    char t[SU_OWN_MOST * SU_NAME + 2] = ""; struct su_files *f = su_file_take();
    su_own_fill(f); free(f);
    for (int i = !su_own_is(0); i < su_own_n(); i++) { strcat(t, su_own_name(i)); strcat(t, "|"); }
    if (strcmp(t, want)) printf("     the list is %s\n", t);
    return !strcmp(t, want);
}

/* the page as the menu shows it, both sizes; what is around its ground has to stay as it is */
static int paint(int big)
{
    enum { W = 800, H = 480 }; static uint16_t px[W * H]; int w = big ? W : 400, h = big ? H : 316, x = 12, y = big ? 64 : 34, gw = big ? 776 : 376, gh = big ? 336 : 252, bad = 0, ink = 0;
    for (int i = 0; i < w * h; i++) px[i] = 0x1234;
    ui_fill(&(ui_surface){ px, w, h }, x, y, gw, gh, UI_BLACK);
    filled_draw(px, w, x, y, gw, gh, -1);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        int in = i >= x - 6 && i < x + gw + 6 && j >= y && j < y + gh + 6;
        if (!in && px[j * w + i] != 0x1234) bad++;
        ink += in && px[j * w + i] != UI_BLACK;
    }
    return !bad && ink > 100;
}
static int both(void) { return paint(0) && paint(1); }
static const menu_page *G = &xrr_setups_page;
static int go(const char *row) { for (int i = 0; i < 20; i++) G->turn(-1, 0); for (int i = 0; i < 20 && strcmp(G->row(), row); i++) G->turn(1, 0); return !strcmp(G->row(), row); }
static const char *push_word(void) { static const char *w[3]; w[0] = w[1] = w[2] = NULL; G->keys(w); return w[1] ? w[1] : ""; }
static void wait_page(void) { for (int i = 0; i < 500; i++) { G->tick(xrr_now_ms()); if (su_file_state() != SUF_BUSY) break; usleep(5000); } G->tick(xrr_now_ms()); }
#include "host_setups_eq.h"

/* Number of decks: one setting, 3 from the start. A hand that chooses 3 or 4 sees them at once, still empty, while a profile only sets the number. */
static void many_decks(void)
{
    const int many = row_of("MODS/Number of decks"); char h[160], said[240];
    fresh(""); snprintf(h, sizeof h, "%s", set_help(many, said, sizeof said)); snprintf(said, sizeof said, "ED1 3 decks as delivered, one row for it, and it says how a song gets there: '%s'", h);
    CHECK(row_of("Decks/Extra decks play in") < 0 && set_now(many) == 1 && strstr(h, "PUSH on a song"), said);
    CHECK(!set_choose(many, 2) && is("deckc_decks", "4 decks") && t_show_count == 4, "ED2 a hand chooses 4: that number, and they show");
    CHECK(!set_choose(many, 0) && is("deckc", "off") && is("deckc_decks", "2 decks") && t_show_count == 2 && set_now(many) == 0, "ED3 2 is one step: the extra decks go");
    CHECK(!set_choose(many, 1) && is("deckc_decks", "3 decks") && t_show_count == 3 && !set_choose(many, 1) && t_show_count == 3, "ED4 3, and the number that is there already, chosen again");
    fresh("deckc_decks = 4 decks\n"); CHECK(set_now(many) == 2 && t_show_count == 2, "ED7 power on with 4 decks in the file: 4 are chosen, two show until a song comes");
    fresh(""); CHECK(!set_apply(many, 2) && is("deckc_decks", "4 decks") && t_show_count == 2 && t_deck3 == XRR_DC_NONE, "ED8 a profile sets the number and starts nothing");
    { static su_item it[SU_ITEMS]; static char t[SU_TEXT]; int rows = 0, odd = 0; size_t l = su_write(t, sizeof t, &rows); CHECK(l && strstr(t, "number_of_decks = 4\n") && !strstr(t, "deckc = "), "ED10 a profile that is saved now has the number");
      set_apply(many, 0); int k = su_parse(t, l, it, &odd), found = 0; for (int i = 0; i < k; i++) if (it[i].row == many) { found = 1; set_apply(many, it[i].k); } CHECK(found && !odd && set_now(many) == 2, "ED10 and brings it back");
      static const char OLD[] = "number_of_decks = 4\ndeckc = headphones\n"; k = su_parse(OLD, sizeof OLD - 1, it, &odd); CHECK(k == 1 && !odd && it[0].row == many, "ED11 a profile from before: its line about the headphones is passed over without a word"); }
    fresh("cdjview_file = on\ncdjview_air = on\n"); int bad_file; su_set(SU_MINIMAL, &bad_file); CHECK(is("cdjview_file", "off") && is("cdjview_air", "off"), "F8 MINIMAL switches the badge off with the other view extras"); su_undo(&bad_file); CHECK(is("cdjview_file", "on") && is("cdjview_air", "on"), "F8 undo restores the badge as well");
    fresh(""); int bad; su_set(SU_CLUB, &bad); CHECK(set_club() && set_choose(many, 0) == -1 && set_now(many) == 1, "ED9 Lock settings: the number does not change"); su_undo(&bad); fresh("");
}
int main(void)
{
    static su_item it[SU_ITEMS]; static char buf[SU_TEXT], got[SU_TEXT]; int n, bad, strange, rows; char say[80];
    snprintf(t_file, sizeof t_file, "/tmp/xrr-setups-%d", (int)getpid()); snprintf(t_root, sizeof t_root, "%s.media", t_file);

    /* DEFAULT: how it was at the start. One value ExtendRR.txt has and the menu does not, a live row on, one that nobody can name, one that comes later */
    static const char START[] = "cdjview_meter = on\ncdjview_phrase = on\ncdjview_bars = on\nbar_numbers = on\nwarn_red = on\ntempo_guard = 45\nrickroll_key = on\nsample_1 = hold\nshift_help = off\n";
    fresh(START); t_live[LV_LIZARD] = 1; t_live[LV_EQ] = -1; strcpy(t_out, "warn_busy");
    xrr_setups_start(0); xrr_setups_start(1); CHECK(!log_has("PROFILES AT START") && !su_changes(SU_DEFAULT, it), "PR70 before every module has started: nothing is taken down");
    g_core_ready = 1; xrr_setups_start(0); later(1000); xrr_setups_start(0); CHECK(!log_has("PROFILES AT START"), "PR71 nor in the first two seconds, while old words of ExtendRR.txt are put into new ones");
    xrr_cfg_set("cdjview_meter", "slide"); later(1100); xrr_setups_start(0);
    CHECK(log_has("PROFILES AT START: ") == 1 && log_has("leaves out eq_style") == 1 && log_has("as they are, 1 more") == 1 && !su_changes(SU_DEFAULT, it), "PR72 then it is, once, and DEFAULT is set: there is nothing it would change");
    t_live[LV_EQ] = 0; t_out[0] = 0; later(1100); xrr_setups_start(0); later(1100); xrr_setups_start(0);
    CHECK(log_has("has warn_busy too") == 1 && log_has("eq_style") == 1 && log_has("PROFILES AT START") == 3 && !su_changes(SU_DEFAULT, it), "PR73 a setting that is there only later: taken as it is then, one line for it");
    char *start = strdup(all_now());
    xrr_cfg_set("cdjview_zoom", "4 bars"); t_live[LV_EQ] = 1; n = su_changes(SU_DEFAULT, it);
    CHECK(has(it, n, "Zoom NORMAL") && !has(it, n, "EQ style STOCK"), "PR74 what was changed by hand since then goes back, what could not be read is left alone"); t_live[LV_EQ] = 0; xrr_cfg_set("cdjview_zoom", "normal");
    su_set(SU_DEFAULT, &bad); while (su_back(it) >= 0) su_undo(&bad);
    su_set(SU_DEFAULT, &bad); int c = su_set(SU_CLUB, &bad), cb = bad, l = set_club() && t_live[LV_LIZARD] == 0 && is("rickroll_key", "off") && is("tempo_guard", "30"); n = su_changes(SU_DEFAULT, it);
    CHECK(c > 5 && !cb && l && su_opens_lock(it, n) && has(it, n, "Lock settings OFF") == 1 && has(it, n, "TEMPO slider lock 45") > 1 && has(it, n, "Instant Sample ON") > 1 && has(it, n, "Rickroll key ON") > 1, "PR75 after CLUB: DEFAULT opens the lock first, and has the value that only ExtendRR.txt has");
    CHECK(su_set(SU_DEFAULT, &bad) == n && !bad && !set_club() && t_live[LV_LIZARD] == 1 && is("rickroll_key", "on") && is("tempo_guard", "45") && !strcmp(all_now(), start) && !su_changes(SU_DEFAULT, it), "PR76 one push: the lizard and Rickroll are on again, and every setting is as it was at the start");
    su_set(SU_MINIMAL, &bad); CHECK(strcmp(all_now(), start) && su_set(SU_DEFAULT, &bad) > 5 && !strcmp(all_now(), start), "PR77 and after MINIMAL");
    xrr_cfg_set("groove", "on"); xrr_cfg_set("deckc_decks", "4 decks"); t_gro = 1; t_deck3 = XRR_DC_PLAYS; CHECK(!su_changes(SU_DEFAULT, it), "PR78 Deck 3 and the Groovebox sound: DEFAULT leaves them"); t_gro = t_deck3 = 0; CHECK(su_changes(SU_DEFAULT, it) == 2, "PR79 silent: they go back too");
    while (su_back(it) >= 0) su_undo(&bad); free(start);

    /* what is in the two that are text */
    fresh("");
    for (int p = SU_CLUB; p < SU_OWN; p++) {
        int lines = 0; for (const char *c = su_ready(p); *c; c++) lines += *c == '\n';
        n = mine(su_ready(p), strlen(su_ready(p)), &strange);
        snprintf(say, sizeof say, "PR1 %s: every name and value in it is one of the menu's (%d)", su_name(p), n); CHECK(!strange && n == lines && n > 8, say);
    }
    CHECK(strstr(su_ready(SU_MINIMAL), "warn_red = on\n") && strstr(su_ready(SU_MINIMAL), "warn_next = on\n") && strstr(su_ready(SU_MINIMAL), "warn_room = off\n"), "PR84 MINIMAL keeps the two warnings that matter: too loud, and no next song");
    su_own_fill(NULL);
    CHECK(!mine_n() && !su_changes(SU_MINE, it) && su_back(it) == -1 && !su_undo(&bad), "PR2 no profile of one's own, nothing set yet: nothing to change, nothing to take back");

    /* setting one, and back */
    fresh("cdjview_meter = slide\ncdjview_phrase = off\ncdjview_zoom = 4 bars\n");
    n = su_changes(SU_DEFAULT, it);
    CHECK(has(it, n, "Sections ON") && has(it, n, "Bar numbers ON") && has(it, n, "Stock bar numbers ON") && !has(it, n, "Phase meter SLIDE") && !has(it, n, "Lock settings OFF"), "PR3 it names what would change, and nothing that is so already");
    char *was = strdup(all_now());
    CHECK(su_set(SU_DEFAULT, &bad) == n && !bad && is("cdjview_phrase", "on") && is("cdjview_zoom", "normal") && !su_changes(SU_DEFAULT, it), "PR4 all of it is set, and then there is nothing more to change");
    CHECK(text("/../nothing", got, 9) < 0 && ({ int fd = open(t_file, O_RDONLY); ssize_t k = read(fd, got, sizeof got - 1); close(fd); got[k] = 0; !strcmp(got, "#bare\ncdjview_meter = slide\ncdjview_phrase = off\ncdjview_zoom = 4 bars\n"); }), "PR5 ExtendRR.txt is as it was");
    CHECK(!strcmp(su_back_name(), "DEFAULT") && su_undo(&bad) == n && !bad && !strcmp(all_now(), was) && su_back(it) == -1, "PR6 back: every setting is as before");
    free(was);
    fresh("tempo_guard = 45\n");
    CHECK(su_set(SU_CLUB, &bad) > 5 && !bad && is("tempo_guard", "30") && su_undo(&bad) && is("tempo_guard", "45"), "PR7 a value that only ExtendRR.txt has comes back too");

    /* Lock settings */
    fresh(""); n = su_changes(SU_CLUB, it);
    CHECK(has(it, n, "Lock settings ON") == n && su_set(SU_CLUB, &bad) == n && !bad && set_club(), "PR8 CLUB locks the menu, as the last thing it does");
    CHECK(set_apply(row_of("shift_help"), 0) == -1 && has(it, su_back(it), "Lock settings OFF") == 1, "PR9 it is locked, and to go back opens it first");
    CHECK(su_undo(&bad) == n && !bad && !set_club() && is("warn_next", "off") && is("hotcue_protect", "off"), "PR10 back from CLUB: open, and everything as before");

    /* one after the other */
    fresh("cdjview_meter = off\n"); was = strdup(all_now());
    su_set(SU_DEFAULT, &bad); su_set(SU_MINIMAL, &bad);
    CHECK(is("cdjview_meter", "step") && !strcmp(su_back_name(), "MINIMAL") && su_undo(&bad) && is("cdjview_meter", "slide") && !strcmp(su_back_name(), "DEFAULT") && su_undo(&bad) && !strcmp(all_now(), was), "PR11 two of them: back one after the other, to where it began");
    for (int i = 0; i < 7; i++) su_set(i & 1 ? SU_DEFAULT : SU_MINIMAL, &bad);
    int back = 0; while (back < 20 && su_back(it) >= 0) { su_undo(&bad); back++; }
    CHECK(back == 3, "PR12 seven of them: three are kept"); free(was);

    /* one's own */
    fresh("deck_colors = mint-magenta\ntempo_own = 12\nsample_1 = hold\nsample_pad = on\n"); t_live[LV_VSA1] = 1; t_live[LV_EQ] = 2;
    size_t len = su_write(buf, sizeof buf, &rows); buf[len] = 0;
    CHECK(strstr(buf, "\ndeck_colors = mint-magenta\n") && strstr(buf, "\ntempo_own = 12\n") && strstr(buf, "\nbrake_deck_1 = 330 ms\n") && strstr(buf, "\neq_style = +12 db\n") && strstr(buf, "\nsample_1 = hold\n") && strstr(buf, "\nsample_pad = on\n"), "PR13 the file has every setting as the menu has it, also those without a name in ExtendRR.txt");
    CHECK(!strstr(buf, "\nautomix = ") && !strstr(buf, "\npractice = ") && !strstr(buf, "\nfullcheck") && !strstr(buf, "\nheadroom") && !strstr(buf, "\ndecktest") && !strstr(buf, "\nprofile"), "PR14 nothing in it starts anything");
    CHECK(mine(buf, len, &strange) == rows && rows > 60 && !strange && !su_changes(SU_MINE, it), "PR15 read again it is all known, and nothing would change");
    fresh(""); n = su_changes(SU_MINE, it);
    CHECK(n == 6 && has(it, n, "Deck colours MINT-MAGENTA") && has(it, n, "Own tempo range 12") + has(it, n, "Own tempo range 12%") && su_set(SU_MINE, &bad) == 6 && !bad && t_live[LV_VSA1] == 1 && t_live[LV_EQ] == 2 && is("sample_1", "hold"), "PR16 after a power off: one push and it is as it was saved");
    CHECK(su_undo(&bad) == 6 && !t_live[LV_VSA1] && is("deck_colors", "neutral"), "PR17 and back");
    n = (int)strlen(all_now()); snprintf(say, sizeof say, "PR18 the file has room: %d of %d bytes", n, SU_TEXT); CHECK(n < SU_TEXT / 2, say);

    /* what must not happen */
    fresh("");
    static const char ODD[] = "\n# a word\r\n  CDJVIEW_PHRASE\t=  On \r\nautomix = on\npractice = 3\nfullcheck = run\nnew_thing = on\ncdjview_meter = sideways\nno line at all\n= on\nzoom =\ncdjview_bars = off\ncdjview_bars = on";
    n = mine(ODD, sizeof ODD - 1, &strange);
    CHECK(n == 2 && strange == 8 && has(it, su_changes(SU_MINE, it), "Sections ON") && has(it, su_changes(SU_MINE, it), "Bar numbers ON"), "PR19 names and values nobody knows are passed over, what is known counts, the last one if it is there twice");
    static const char GO[] = "demo = start\ngroove = demo\nnumber_of_decks = 4\n"; mine(GO, sizeof GO - 1, &strange);
    CHECK(su_changes(SU_MINE, it) == 1 && has(it, 1, "Number of decks 4"), "PR20 the demo and the Groovebox's demo are never started");
    t_deck3 = XRR_DC_PLAYS; CHECK(!su_changes(SU_MINE, it), "PR21 Deck 3 plays: it stays as it is"); t_deck3 = 0;
    many_decks();
    xrr_cfg_set("groove", "on"); MINE("groove = off\n", NULL); t_gro = 1; CHECK(!su_changes(SU_MINE, it), "PR22 the Groovebox sounds: it stays on"); t_gro = 0; CHECK(su_changes(SU_MINE, it) == 1, "PR23 silent: it can be switched off");
    MINE("eq_style = sub\n", NULL); t_iso = 1; CHECK(!su_changes(SU_MINE, it), "PR24 a style that would switch the stock ISOLATOR off: not from here"); t_iso = 0; CHECK(su_changes(SU_MINE, it) == 1, "PR25 with the stock EQUALIZER it is set");

    MINE("shift_help = off\nsample_2 = beat\n", NULL); CHECK(su_changes(SU_MINE, it) == 2, "PR61 two that are here"); strcpy(t_out, "shift_help");
    CHECK(su_changes(SU_MINE, it) == 1 && su_set(SU_MINE, &bad) == 1 && !bad && t_reread, "PR62 what is not in this build is not touched, and the sample pad looks at its settings again"); t_out[0] = 0; su_undo(&bad);
    n = MINE("spin_beats = 4 beats\nrev_key = press\nfx_out = backspin\nmovies = on\ninstant_settings = on\n", &strange); char *old5 = strdup(all_now()); int ch = su_changes(SU_MINE, it);
    CHECK(n == 5 && !strange && ch == 5 && su_set(SU_MINE, &bad) == 5 && !bad && is("spin_beats", "4 beats") && is("rev_key", "press") && is("fx_out", "backspin") && is("movies", "on") && is("instant_settings", "on") &&
          su_undo(&bad) == 5 && !strcmp(all_now(), old5), "PR88 the settings of December (Backspin length, Reverse button, An effect ends by, Movies, Instant settings) are in a profile, and come back"); free(old5);

    eq_lines(); fresh("");

    /* any damage */
    unsigned r = 7; int fine = 1; static char hurt[SU_TEXT];
    for (size_t cut = 0; cut <= len; cut++) { memcpy(hurt, buf, cut); n = mine(hurt, cut, &strange); fine &= n >= 0 && n <= rows && strange <= 1; }
    CHECK(fine, "PR26 cut off anywhere: what is whole counts");
    for (int i = 0; i < 6000; i++) {
        memcpy(hurt, buf, len);
        for (int j = 0; j <= i % 40; j++) { r = r * 1103515245u + 12345u; size_t at = (r >> 8) % len; r = r * 1103515245u + 12345u; hurt[at] = (char)(i % 3 ? hurt[at] ^ (1 << (r >> 16 & 7)) : r >> 16); }
        n = mine(hurt, len, &strange); int m = i % 50 ? 0 : su_changes(SU_MINE, it);
        fine &= n >= 0 && n <= SU_ITEMS && m <= n;
        for (int j = 0; j < m; j++) { su_say(&it[j], say, sizeof say); fine &= say[0] != 0; }
    }
    for (int i = 0; i < 300; i++) { for (size_t j = 0; j < sizeof hurt; j++) { r = r * 1103515245u + 12345u; hurt[j] = (char)(i & 1 ? "=\n ax#\r\t"[r >> 16 & 7] : (int)(r >> 16)); } fine &= mine(hurt, sizeof hurt, &strange) >= 0; }
    CHECK(fine, "PR27 6000 damaged files and 300 of noise: read without harm");

    fresh("log_names = off\n");
    int anon = row_of("log_names");
    CHECK(set_now(anon) == 1 && set_default(anon) == 1, "PR84 logs are anonymous by default");
    CHECK(!set_apply(anon, 0) && is("log_names", "on") && set_now(anon) == 0, "PR84 names appear only with anonymisation off");
    CHECK(su_parse("log_names = off\n", 16, it, &strange) == 1 && !strange && it[0].row == anon && it[0].k == 1 &&
          su_parse("log_names = on\n", 15, it, &strange) == 1 && !strange && it[0].row == anon && it[0].k == 0 &&
          !su_parse("log_names = bad\n", 16, it, &strange) && strange == 1, "PR84 existing profiles still use log_names");
    fresh(""); n = su_write(got, sizeof got, &rows); CHECK(n > 0 && strstr(got, "log_names = off\n") && mine(got, n, &strange) == rows && !strange && !su_changes(SU_MINE, it), "PR84 a round trip keeps anonymous logs");
    fresh("custom_sleep = off\nstock_power_off = block\n");
    int sleep_row = row_of("custom_sleep"), power_row = row_of("stock_power_off");
    CHECK(sleep_row >= 239 && power_row > sleep_row, "PR144 sleep rows follow the old profile boundary");
    n = MINE("custom_sleep = 30 min\nstock_power_off = allow\n", &strange);
    CHECK(n == 2 && !strange && has(it, su_changes(SU_MINE, it), "ExtendRR sleep 30 MIN") && has(it, su_changes(SU_MINE, it), "Stock power off ALLOW"), "PR146 a saved profile reads both sleep settings");
    CHECK(su_set(SU_MINE, &bad) == 2 && !bad && is("custom_sleep", "30 min") && is("stock_power_off", "allow"), "PR147 a saved profile sets both sleep settings");
    CHECK(su_undo(&bad) == 2 && !bad && is("custom_sleep", "off") && is("stock_power_off", "block"), "PR148 undo restores both sleep defaults");
    fresh("stems = on\nstems4 = on\n");
    n = su_write(got, sizeof got, &rows); got[n] = 0;
    CHECK(strstr(got, "\nstems = on\nstems4 = on\n") && !strstr(got, "stems = on + 3/4") &&
          mine(got, n, &strange) == rows && !strange && !su_changes(SU_MINE, it), "PR149 four-deck stems round trip as two configuration keys");
    CHECK(MINE("stems4 = off\nstems = on\n", &strange) == 1 && !strange && su_set(SU_MINE, &bad) == 1 && !bad &&
          is("stems", "on") && is("stems4", "off"), "PR150 the order of the switches does not matter");
    CHECK(su_undo(&bad) == 1 && !bad && is("stems4", "on"), "PR151 undo restores all four decks");
    CHECK(MINE("stems = off\nstems4 = on\n", &strange) == 1 && !strange && su_set(SU_MINE, &bad) == 1 && !bad &&
          is("stems", "off") && is("stems4", "off"), "PR152 an extra switch cannot turn stems on by itself");
    /* STOCK */
    fresh("hotcue_protect = on\ntempo_guard = 30\ntempo_own = 12\nbar_numbers = on\ncdjstyle = on\nview = cdj view\nshift_help = on\nwarnings = on\nsample_pad = on\nclub_lock = open\nfx_page = on\nstart = extendrr\n"); t_live[LV_WAVE] = t_live[LV_LIST] = t_live[LV_LIZARD] = 1; was = strdup(all_now());
    n = su_set(SU_STOCK, &bad);
    CHECK(n > 12 && !bad && is("view", "player") && is("screen_keys", "stock") && is("shift_help", "off") && is("warnings", "off") && is("sample_pad", "off") && !t_live[LV_WAVE] && !t_live[LV_LIZARD] && !su_changes(SU_STOCK, it), "PR85 STOCK: stock screens and buttons, our extras off, and then it is set");
    int odd = 0; for (int i = 0; i < set_count(); i++) { const char *k = set_at(i)->key; int st = set_state(i, -1); if (st == SET_ON && k[0] && !set_opens(i) && strcmp(k, "start")) { odd++; printf("     stays on: %s > %s\n", set_at(i)->group, set_at(i)->label); } }
    snprintf(say, sizeof say, "PR86 what is still ours after it is what is kept on purpose (%d rows)", odd); CHECK(odd < 30, say);
    CHECK(!set_club() && !strstr(su_for(SU_STOCK), "Club") && strstr(su_for(SU_STOCK), "SHIFT + MENU"), "PR87 it locks nothing, and its line says how to get back to the menu");
    CHECK(su_undo(&bad) == n && !bad && !strcmp(all_now(), was), "PR88 and one push brings all of it back"); free(was);

    /* a feature that a profile switches on is there a moment later: what else is set of it belongs to the same push */
    fresh(""); strcpy(t_out, "warn_room"); MINE("warnings = on\nwarn_room = on\n", NULL);
    CHECK(su_set(SU_MINE, &bad) == 1 && (t_out[0] = 0, xrr_setups_start(0), !is("warn_room", "on")), "PR89 it is not there yet: left out"); later(800); xrr_setups_start(0);
    CHECK(is("warn_room", "on") && su_undo(&bad) == 2 && !is("warn_room", "on") && !is("warnings", "on"), "PR90 it is there now: set too, and it goes back with the rest");

    /* the names */
    const char *free_[SU_NAMES]; su_own_fill(NULL); CHECK(su_free_names(free_) == SU_NAMES && !strcmp(free_[0], "HOUSE PARTY") && !strcmp(su_file_of("BAR"), "BAR.txt"), "PR91 the names to choose from");
    struct su_files *ff = calloc(1, sizeof *ff); static const char *const FN[] = { "bar.TXT", "a name that is longer than the list has room for.txt", "J\303\266rg \342\230\203 #2.txt", " .txt" };
    ff->n = 4; for (int i = 0; i < 4; i++) strcpy(ff->f[i].file, FN[i]);
    su_own_fill(ff); free(ff); printf("     shown as [%s] [%s] [%s] [%s]\n", su_own_name(1), su_own_name(2), su_own_name(3), su_own_name(4));
    int fits = su_own_n() == 5 && !strcmp(su_own_name(0), "MY OWN") && !su_own_is(0) && su_own_saved() == 4; for (int i = 1; i < 5; i++) { const char *t = su_own_name(i); fits &= t[0] && strlen(t) < SU_NAME; for (; *t; t++) fits &= (unsigned char)*t >= ' '; }
    CHECK(fits && !strcmp(su_own_name(1), "BAR") && strlen(su_own_name(2)) > 15 && su_free_names(free_) == SU_NAMES - 1 && su_own_find("BAR.txt") == 1 && su_own_find("") < 0, "PR92 a file from a computer: its name with the letters there are, cut, and never empty; BAR is taken whatever its case");

    /* the folder */
#define DIR1 "/usb1/sda1/" SU_DIR
    sh("mkdir -p '%s/usb1/sda1' '%s/usb2/sdb1'", t_root, t_root); fresh("shift_help = off\n"); len = su_write(buf, sizeof buf, &rows); buf[len] = 0;
    CHECK(job(su_file_ask(), SUF_NO_STICK) && !su_file_take() && job(su_file_save("BAR.txt", 0, "x", 1), SUF_NO_STICK) && su_file_did() == -1 && strstr(su_file_why(), "no stick"), "PR28 no stick with ExtendRR.txt: not read, not saved, and it says so");
    sh("echo keep > '%s/usb1/sda1/ExtendRR.txt'", t_root);
    CHECK(job(su_file_ask(), SUF_HERE) && !su_file_did() && names("") && sh("test ! -e '%s" DIR1 "'", t_root) == 0, "PR29 there is no folder yet, and to look makes none");
    CHECK(job(su_file_save("BAR.txt", 0, buf, len), SUF_HERE) && su_file_did() == 1 && names("BAR|") && text(DIR1 "/BAR.txt", got, sizeof got) == (int)len && !strcmp(got, buf) && !su_changes(SU_OWN + 1, it) && su_own_items(1, it) == rows, "PR30 saved, and read again it is what is set now");
    CHECK(!strncmp(got, "# A profile of " XRR_PRODUCT, 15 + strlen(XRR_PRODUCT)) && strstr(got, XRR_BUILD) && strstr(got, SU_DIR), "PR31 its first lines say what it is, which build wrote it, and where it goes");
    { static const char N4[] = "number_of_decks = 4\n"; static su_item d[SU_ITEMS]; int was = t_show_count; t_show_count = 2;
      int ok = job(su_file_save("FOUR.txt", 0, N4, sizeof N4 - 1), SUF_HERE), took = names("BAR|FOUR|"), at = su_own_find("FOUR.txt"), free_ = su_changes(SU_OWN + at, d); t_deck3 = XRR_DC_PLAYS; int heard = su_changes(SU_OWN + at, d); t_deck3 = XRR_DC_NONE;
      CHECK(ok && took && at >= 0 && free_ == 1 && !heard, "ED11 a profile with 4 decks reveals them, but changes nothing while an extra deck is heard"); t_show_count = was; job(su_file_delete("FOUR.txt"), SUF_HERE); names(""); }
    CHECK(job(su_file_save("BAR.txt", 0, "a = b\n", 6), SUF_HERE) && su_file_did() == -1 && strstr(su_file_why(), "has that name") && text(DIR1 "/BAR.txt", got, sizeof got) == (int)len, "PR93 a new one never takes the place of one that is there");
    sh("for i in 1 2 3 4 5 6 7 8 9; do echo half > '%s" DIR1 "/profile.new'$i; done", t_root);
    CHECK(job(su_file_save("NINE.txt", 1, "a = b\n", 6), SUF_HERE) && su_file_did() == 1, "AU1 nine halves left by nine pulled sticks: a profile can still be saved");
    sh("rm -f '%s" DIR1 "/profile.new'* '%s" DIR1 "/NINE.txt'", t_root, t_root);
    sh("echo other > '%s" DIR1 "/profile.new1'", t_root);
    CHECK(job(su_file_save("BAR.txt", 1, "a = b\n", 6), SUF_HERE) && su_file_did() == 1 && text(DIR1 "/BAR.txt", got, sizeof got) == 6 && text(DIR1 "/profile.new1", got, sizeof got) == 6 && !strcmp(got, "other\n") && text(DIR1 "/profile.new2", got, 9) < 0, "PR32 over the old one when that was asked for: a file of somebody else stays, nothing is left over");
    CHECK(text("/usb1/sda1/ExtendRR.txt", got, sizeof got) == 5 && !strcmp(got, "keep\n"), "PR33 ExtendRR.txt on the stick is not touched");
    CHECK(job(su_file_rename("BAR.txt", "RADIO.txt"), SUF_HERE) && su_file_did() == 1 && names("RADIO|") && text(DIR1 "/RADIO.txt", got, 99) == 6 && text(DIR1 "/BAR.txt", got, 9) < 0, "PR94 renamed");
    sh("echo two > '%s" DIR1 "/BAR.txt'", t_root);
    CHECK(job(su_file_rename("RADIO.txt", "BAR.txt"), SUF_HERE) && su_file_did() == -1 && names("BAR|RADIO|") && text(DIR1 "/BAR.txt", got, 99) == 4 && text(DIR1 "/RADIO.txt", got, 99) == 6, "PR95 not to a name that is taken: both stay");
    CHECK(job(su_file_delete("RADIO.txt"), SUF_HERE) && su_file_did() == 1 && names("BAR|") && job(su_file_delete("RADIO.txt"), SUF_HERE) && su_file_did() == -1 && strstr(su_file_why(), "no longer"), "PR96 deleted, only that one, and only once");
    sh("echo x > '%s/usb2/sdb1/ExtendRR.txt'", t_root);
    CHECK(job(su_file_ask(), SUF_TWO) && job(su_file_save("BAR.txt", 1, "x", 1), SUF_TWO) && su_file_did() == -1 && strstr(su_file_why(), "two sticks") && job(su_file_delete("BAR.txt"), SUF_TWO) && text(DIR1 "/BAR.txt", got, 99) == 4, "PR34 two such sticks: neither is touched"); sh("rm '%s/usb2/sdb1/ExtendRR.txt'", t_root);
    sh("echo secret > '%s/secret'; cd '%s" DIR1 "' && rm BAR.txt && ln -s ../../../secret BAR.txt", t_root, t_root);
    CHECK(job(su_file_ask(), SUF_HERE) && names("") && job(su_file_save("BAR.txt", 0, "mine\n", 5), SUF_HERE) && su_file_did() == -1 && job(su_file_save("BAR.txt", 1, "mine\n", 5), SUF_HERE) && text("/secret", got, 99) == 7 && !strcmp(got, "secret\n"), "PR35 a link: not read, not written through");
    sh("cd '%s" DIR1 "' && rm -f * && head -c 70000 /dev/zero > zero.txt && printf 'bar_numbers = on\nshift_help = ' > long.txt && head -c 70000 /dev/zero | tr '\\0' 'o' >> long.txt && mkdir 'folder.txt' && echo x > ._BAR.txt && echo x > .txt && echo x > BAR.wav && echo x > notes", t_root);
    CHECK(job(su_file_ask(), SUF_HERE) && names("LONG|ZERO|") && su_own_items(1, it) == 1 && !su_own_items(2, it), "PR36 70 KB of zeros or of one line: 8 KB are looked at, a line that is cut does not count; folders, hidden files and others are passed over");
    sh("cd '%s" DIR1 "' && rm -rf * && for i in 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25; do echo 'shift_help = on' > p$i.txt; done", t_root);
    CHECK(job(su_file_ask(), SUF_HERE) && names("P10|P11|P12|P13|P14|P15|P16|P17|P18|P19|P20|P21|") && su_own_more() == 4, "PR97 16 files: the first 12 by their names, and it knows of the other four");
    sh("echo 'shift_help = on' > '%s" DIR1 "/My Own.TXT'", t_root); CHECK(job(su_file_ask(), SUF_HERE) && names("MY OWN|P10|P11|P12|P13|P14|P15|P16|P17|P18|P19|P20|") && su_own_more() == 5 && su_own_is(0) && su_own_n() == 12, "PR118 MY OWN is the first of them and always has room"); sh("rm '%s" DIR1 "/My Own.TXT'", t_root);
    if (geteuid()) { sh("chmod 555 '%s" DIR1 "'", t_root); CHECK(job(su_file_save("BAR.txt", 0, "x", 1), SUF_HERE) && su_file_did() == -1 && strstr(su_file_why(), "protected") && job(su_file_rename("p10.txt", "BAR.txt"), SUF_HERE) && su_file_did() == -1 && job(su_file_delete("p10.txt"), SUF_HERE) && su_file_did() == -1 && text(DIR1 "/p10.txt", got, 99) == 16, "PR37 write protected: it says so, and every one is still there"); sh("chmod 755 '%s" DIR1 "'", t_root); }

    /* the page */
    sh("rm -rf '%s" DIR1 "'", t_root); fresh(""); su_own_fill(NULL); g_on = G; G->open(); CHECK(both(), "PR38 it draws while the stick is read, in both sizes, and only on its ground"); wait_page();
    CHECK(!su_own_saved() && go("MY OWN") && !push_word()[0] && both() && go("Save current settings") && !strcmp(push_word(), "save") && both() && go("Save as new profile") && !strcmp(push_word(), "choose a name") && both() && go("Edit a profile") && !push_word()[0] && both(), "PR39 none of one's own yet: one can be saved, there is none to change");
    go("DEFAULT"); int m = su_changes(SU_DEFAULT, it);
    CHECK(!strcmp(push_word(), "set") && both() && m == su_changes(SU_DEFAULT, it) && m > 5, "PR40 to stand on it sets nothing");
    G->push(); CHECK(!strcmp(push_word(), "yes") && both(), "PR41 DEFAULT changes warnings and asks first");
    G->push(); CHECK(is("cdjview_phrase", "on") && both() && !strcmp(push_word(), ""), "PR42 the second PUSH sets it");
    go("Undo last profile"); G->push(); CHECK(!strcmp(push_word(), "yes") && both(), "PR43 undo asks too");
    G->push(); CHECK(is("cdjview_phrase", "off") && both(), "PR43b undo restores the settings");
    t_plays[1] = 1; go("CLUB"); G->push();
    CHECK(!set_club() && !strcmp(push_word(), "yes") && both(), "PR44 a deck plays: the first push only asks");
    CHECK(G->back() == 1 && !G->back() && !set_club() && !strcmp(push_word(), "set"), "PR45 BACK: no. BACK again leaves the page");
    G->push(); G->turn(1, 0); G->turn(-1, 0); G->push(); CHECK(!set_club(), "PR46 turning forgets it too"); G->close(); G->open(); wait_page(); G->push(); CHECK(!set_club(), "PR47 and so does leaving the page");
    G->push(); CHECK(set_club() && both(), "PR48 the second push sets it");
    static const char *const SHUT[] = { "STOCK", "CLUB", "MINIMAL", "MY OWN", "Save current settings", "Save as new profile", "Edit a profile" };
    for (int i = 0; i < 7; i++) { int at = go(SHUT[i]); G->push(); G->push(); CHECK(at && !strcmp(G->row(), SHUT[i]) && set_club() && !push_word()[0] && both() && su_file_state() != SUF_BUSY, "PR49 the settings are locked: no other row does anything"); }
    go("DEFAULT"); CHECK(!strcmp(push_word(), "set") && both(), "PR80 but DEFAULT, which unlocks them"); G->push(); CHECK(set_club() && !strcmp(push_word(), "yes") && both(), "PR81 it asks"); G->push(); CHECK(!set_club() && !push_word()[0] && both(), "PR82 and is the way home"); go("Undo last profile"); G->push(); G->push(); CHECK(set_club(), "PR83 taken back: locked again, as before it");
    t_plays[1] = 0; go("Undo last profile"); G->push(); CHECK(set_club() && both(), "PR50 to go back while they are locked takes two, also when no deck plays"); G->push(); CHECK(!set_club(), "PR51 and then they are open");
    /* A saved profile can release the songs held in memory even with the decks stopped. */
    fresh("keep_songs = on\nwarnings = on\nwarn_room = on\n");
    MINE("shift_help = on\nwarn_room = off\nkeep_songs = off\n", NULL);
    go("MY OWN"); G->push();
    CHECK(is("keep_songs", "on") && is("warn_room", "on") && !strcmp(push_word(), "yes") && both(), "PR140 stopped: first PUSH leaves rescue and warnings on");
    later(1100); G->tick(xrr_now_ms()); G->push();
    CHECK(is("keep_songs", "off") && is("warn_room", "off") && both(), "PR141 second PUSH applies the profile");
    go("Undo last profile"); G->push();
    CHECK(is("keep_songs", "off") && !strcmp(push_word(), "yes"), "PR142 undo asks too");
    G->push(); CHECK(is("keep_songs", "on") && is("warn_room", "on"), "PR143 undo restores both");
    fresh(""); su_own_fill(NULL);
    /* STOCK from the page, and the way out with what is left */
    go("STOCK"); CHECK(both(), "PR98 STOCK says what it is"); G->push(); CHECK(is("screen_keys", "stock") && both(), "PR99 it is set, and the page still draws");
    G->close(); G->open(); wait_page(); go("DEFAULT"); G->push();
    CHECK(!strcmp(push_word(), "yes") && G->push() && is("screen_keys", "extendrr") && !su_changes(SU_DEFAULT, it), "PR100 DEFAULT restores the original settings after confirmation");
    /* MY OWN */
    go("Save current settings"); G->push(); wait_page(); CHECK(!strcmp(G->row(), "MY OWN") && su_own_is(0) && su_own_saved() == 1 && !push_word()[0] && both() && text(DIR1 "/MY OWN.txt", got, sizeof got) > 0, "PR119 what is set now goes into MY OWN, without a question when there is none yet");
    xrr_cfg_set("shift_help", "on"); go("Save current settings"); G->push(); CHECK(su_file_state() != SUF_BUSY && !strcmp(push_word(), "yes") && both(), "PR120 another one is there: it asks first"); later(1100); G->tick(xrr_now_ms()); G->push(); wait_page(); CHECK(!strcmp(G->row(), "MY OWN") && text(DIR1 "/MY OWN.txt", got, sizeof got) > 0 && strstr(got, "\nshift_help = on\n") && !su_changes(SU_OWN, it), "PR121 the second push replaces it");
    go("Save current settings"); G->push(); wait_page(); CHECK(su_file_did() == 1, "PR122 the same once more: no question"); go("Edit a profile"); G->push(); G->push(); go("Delete"); G->push(); G->push(); wait_page(); CHECK(!su_own_saved() && go("MY OWN") && !push_word()[0] && both(), "PR123 deleted: its row stays, with nothing in it"); go("DEFAULT"); G->push();
    /* a new one */
    xrr_cfg_set("shift_help", "off"); go("Save as new profile"); G->push(); CHECK(!strcmp(G->row(), "Write a name") && !strcmp(push_word(), "write it") && both() && go("HOUSE PARTY") && !strcmp(push_word(), "save") && both(), "PR52 a name to write, and the ready ones below it"); CHECK(G->back() == 1 && !strcmp(G->row(), "Save as new profile") && !su_own_saved(), "PR53 BACK: one step, nothing is saved");
    G->push(); go("FESTIVAL"); CHECK(both(), "PR101 one of them"); G->push(); CHECK(both(), "PR102 it draws while the stick is written"); wait_page();
    CHECK(!strcmp(G->row(), "FESTIVAL") && su_own_saved() == 1 && !su_changes(SU_OWN + 1, it) && both() && text(DIR1 "/FESTIVAL.txt", got, sizeof got) > 0 && strstr(got, "\nshift_help = off\n"), "PR54 saved without a question, and the cursor is on it");
    go("Save as new profile"); G->push(); go("BAR"); CHECK(!strcmp(G->row(), "BAR") && !go("FESTIVAL"), "PR103 a name that is taken is not in the list"); go("BAR"); G->push(); wait_page(); CHECK(su_own_saved() == 2 && !strcmp(G->row(), "BAR") && both(), "PR104 a second one, in the order of the names");
    xrr_cfg_set("shift_help", "on"); go("FESTIVAL"); G->push(); CHECK(is("shift_help", "off") && !strcmp(su_back_name(), "FESTIVAL") && both(), "PR105 pushing a saved one sets it");
    /* saving into one, its name, and away with it */
    xrr_cfg_set("shift_help", "on"); go("Edit a profile"); G->push(); CHECK(!strcmp(G->row(), "BAR") && both(), "PR106 which one"); go("FESTIVAL"); G->push(); CHECK(!strcmp(G->row(), "Overwrite") && !strcmp(push_word(), "save") && both(), "PR107 what to do with it");
    G->push(); CHECK(su_file_state() != SUF_BUSY && !strcmp(push_word(), "yes") && both() && G->back() == 1 && !strcmp(push_word(), "save"), "PR108 saving over one asks, and BACK is no");
    G->push(); G->push(); wait_page(); CHECK(!strcmp(G->row(), "FESTIVAL") && text(DIR1 "/FESTIVAL.txt", got, sizeof got) > 0 && strstr(got, "\nshift_help = on\n") && both(), "PR109 the second push does it");
    go("Edit a profile"); G->push(); go("FESTIVAL"); G->push(); go("Rename"); G->push(); CHECK(go("RADIO") && both(), "PR110 the names for it"); G->push(); CHECK(su_file_state() != SUF_BUSY && both() && su_own_find("FESTIVAL.txt") >= 0, "PR111 it asks"); G->push(); wait_page();
    CHECK(!strcmp(G->row(), "RADIO") && su_own_saved() == 2 && su_own_find("FESTIVAL.txt") < 0 && text(DIR1 "/RADIO.txt", got, sizeof got) > 0 && both(), "PR112 it has its new name, and what is in it stays"); CHECK(!strcmp(su_back_name(), "FESTIVAL") && su_back(it) >= 0, "PR113 the way back still works, under the name it had then");
    go("Edit a profile"); G->push(); go("RADIO"); G->push(); go("Delete"); G->push(); CHECK(both() && G->turn(1, 0) && su_own_saved() == 2 && !strcmp(push_word(), "delete"), "PR114 deleting asks, and turning is no"); G->push(); G->push(); wait_page();
    CHECK(su_own_saved() == 1 && !strcmp(G->row(), "Edit a profile") && text(DIR1 "/RADIO.txt", got, 9) < 0 && text(DIR1 "/BAR.txt", got, sizeof got) > 0 && both(), "PR115 it is gone, the other one is there");
    CHECK((G->push(), G->push(), G->back()) == 1 && G->back() == 1 && !G->back(), "PR116 BACK is one step each time");
    /* a name of one's own, letter by letter */
    #define TYPE(t) do { for (const char *q_ = t; *q_; q_++) { const int k_ = *q_ == ' ' ? 36 : *q_ == '&' ? 38 : *q_ >= 'A' ? *q_ - 'A' : *q_ - '0' + 26; while (su_p.w.at != k_) G->turn(su_p.w.at < k_ ? 1 : -1, 0); G->push(); } } while (0)
    #define END() do { while (su_p.w.at >= 0) G->shift_turn(-1); G->push(); } while (0)
    go("Save as new profile"); G->push(); G->push(); CHECK(su_p.level == SL_WRITE && !strcmp(push_word(), "add") && both(), "PR124 the letters, and the knob in the middle of the alphabet");
    END(); CHECK(su_file_state() != SUF_BUSY && !su_p.good && strstr(su_p.said, "at least one letter") && both(), "PR125 no letter: it is not saved, and says so");
    TYPE(" NIC & 7"); CHECK(!strcmp(G->row(), "NIC & 7") && both() && !strcmp(push_word(), "add"), "PR126 letters, a figure and a sign; no blank in front");
    CHECK(G->back() == 1 && !strcmp(G->row(), "NIC & ") && su_p.w.at == 33 && both(), "PR127 BACK takes one away, and the knob stands on it"); G->push(); END(); CHECK(both(), "PR128 it draws while the stick is written"); wait_page();
    CHECK(!strcmp(G->row(), "NIC & 7") && text(DIR1 "/NIC & 7.txt", got, sizeof got) > 0 && both(), "PR129 saved under that name, and the cursor is on it");
    go("Save as new profile"); G->push(); G->push(); TYPE("BAR"); END(); CHECK(su_file_state() != SUF_BUSY && strstr(su_p.said, "already") && !strcmp(G->row(), "BAR") && both(), "PR130 a name that is taken: said, and the letters stay");
    G->back(); G->back(); G->back(); TYPE("CLUB"); END(); CHECK(su_file_state() != SUF_BUSY && strstr(su_p.said, "at the top"), "PR131 nor one of the four that are always there");
    for (int i = 0; i < 4; i++) G->back(); CHECK(G->back() == 1 && !strcmp(G->row(), "Write a name") && G->back() == 1 && !strcmp(G->row(), "Save as new profile"), "PR132 BACK with nothing left: one step back");
    go("Edit a profile"); G->push(); go("NIC & 7"); G->push(); go("Rename"); G->push(); CHECK(!strcmp(G->row(), "Write a name") && both(), "PR133 the same for another name"); G->push(); CHECK(!strcmp(G->row(), "NIC & 7") && su_p.w.at < 0 && !strcmp(push_word(), "rename") && both(), "PR134 it starts with the name it has");
    G->push(); CHECK(su_file_state() != SUF_BUSY && strstr(su_p.said, "already has this name"), "PR135 which is no change"); G->back(); TYPE("12345678901234567890"); CHECK(strlen(G->row()) == UI_WRITE_MOST && !push_word()[0] && both(), "PR136 20 letters, then it is full, and it is still drawn on its ground"); END(); wait_page();
    CHECK(!strcmp(G->row(), "NIC & 12345678901234") && text(DIR1 "/NIC & 12345678901234.txt", got, sizeof got) > 0 && text(DIR1 "/NIC & 7.txt", got, 9) < 0 && both(), "PR137 renamed");
    { struct ui_write w; int fine_ = 1; unsigned q = 3; ui_write_start(&w, "  J\303\266rg_#2 / x.."); CHECK(!strcmp(w.t, "JRG2  X") || !strcmp(w.t, "JRG2 X"), "PR138 a name from a computer: what cannot be written is left out");
      for (int i = 0; i < 40000; i++) { q = q * 1103515245u + 12345u; const int a = q >> 16 & 15; if (a < 8) ui_write_turn(&w, a & 1 ? 1 : -1, a & 2); else if (a < 13) ui_write_push(&w); else if (a < 15) ui_write_jump(&w, a & 1 ? 1 : -1); else ui_write_back(&w); fine_ &= strlen(w.t) <= UI_WRITE_MOST && w.at >= -1 && w.at < UI_WRITE_SYMS && w.t[0] != ' ' && !strstr(w.t, "  "); }
      CHECK(fine_, "PR139 40,000 turns and presses: never too long, no blank in front, never two"); }
    go("Edit a profile"); G->push(); go("NIC & 12345678901234"); G->push(); go("Delete"); G->push(); G->push(); wait_page();
    /* what goes wrong */
    sh("rm '%s/usb1/sda1/ExtendRR.txt'", t_root); go("Save as new profile"); G->push(); go("HOUSE PARTY"); G->push(); wait_page(); CHECK(su_file_did() == -1 && !strcmp(G->row(), "HOUSE PARTY") && both(), "PR55 the stick is out: it says so, and stays on the name");
    G->close(); G->open(); wait_page(); CHECK(!su_own_saved() && go("Save current settings") && both() && !push_word()[0] && go("MY OWN") && both() && go("Save as new profile") && both() && !push_word()[0], "PR56 opened again without the stick: none, and it says why"); G->push();
    sh("echo x > '%s/usb1/sda1/ExtendRR.txt'; printf 'nonsense\n\001\002=\003\ncdjview_phrase = on' > '%s" DIR1 "/BAR.txt'", t_root, t_root);
    G->close(); G->open(); wait_page(); CHECK(go("BAR") && su_own_items(1, it) == 1 && su_own_strange(1) == 2 && both(), "PR57 a damaged file: the one line that is known"); G->push(); CHECK(is("cdjview_phrase", "on"), "PR58 and that one is set");
    sh("echo rubbish > '%s" DIR1 "/BAR.txt'", t_root); G->close(); G->open(); wait_page(); CHECK(go("BAR") && !su_own_items(1, it) && both() && !push_word()[0], "PR59 nothing in it is known: it says so");
    sh("cd '%s" DIR1 "' && for i in 10 11 12 13 14 15 16 17 18 19 20 21 22 23; do echo 'shift_help = on' > p$i.txt; done", t_root); G->close(); G->open(); wait_page();
    CHECK(su_own_saved() == 12 && su_own_more() == 3 && go("Save as new profile") && both() && !push_word()[0] && go("P20") && both() && go("Edit a profile") && both(), "PR117 more than the list has room for: it says so, and all rows can be reached");
    static const char *const SOME[] = { "DEFAULT", "P15", "Save as new profile", "Undo last profile" };
    for (int i = 0; i < 60; i++) { G->open(); G->tick(xrr_now_ms()); go(SOME[i % 4]); paint(i & 1); G->close(); }
    wait_page(); CHECK(1, "PR60 opened and closed 60 times while the stick is read");
    { struct timespec a, b; fresh(""); clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < 100; i++) { later(1100); G->tick(xrr_now_ms()); } clock_gettime(CLOCK_MONOTONIC, &b); printf("     one look at all 16: %ld us\n", ((b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000) / 100); }
    g_on = NULL; sh("rm -rf '%s' '%s'", t_root, t_file);
    RESULT();
}
