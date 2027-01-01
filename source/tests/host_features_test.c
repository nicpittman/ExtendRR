/* host_features_test.c -- ExtendRR: host test of `leave_out` (src/core/features.c) and of what the menu makes of it (settings.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The table: every module of the build is in it once, every name and setting in it is one there is. The menu: each feature left
 * out alone, all of them, and 400 groups by chance: no row, page, choice or help line of something that is not there, and no door
 * to an empty page. That no hook, thread or key of it is there: tests/harness_leaveout.c. Run from the source folder (test_host.sh).
 */
#include "host.h"
static char t_leave[1024], t_size[24];
static const char *t_mode = "developer";            /* everything is there; the three modes: host_testmode_test.c */
int xrr_cfg(const char *key, char *out, size_t n)
{
    const char *v = !strcmp(key, "leave_out") ? t_leave : !strcmp(key, "menu_size") ? t_size : !strcmp(key, "test_profile") ? t_mode : "";
    if (!v[0]) return 0;
    size_t i = 0; for (; v[i] && i < n - 1; i++) out[i] = v[i] >= 'A' && v[i] <= 'Z' ? v[i] + 32 : v[i];      /* as the core gives it */
    out[i] = 0; return 1;
}
int xrr_cfg_on(const char *key, int def) { (void)key; return def; }
int xrr_cfg_set(const char *key, const char *val) { (void)key; (void)val; return 0; }
int xrr_mods_on(void) { return 1; }
#include "../src/core/features.c"
static char g_mods[XRR_MAX_MODULES][40]; static int g_nmods;
int xrr_module_switch(const char *name, int *on) { *on = 1; if (xrr_left_out(name)) return -2; for (int i = 0; i < g_nmods; i++) if (!strcmp(g_mods[i], name)) return 1; return -2; }      /* as the core: a setting that is no module's name is nobody */
int xrr_module_count(void) { return g_nmods; }
const char *xrr_module_state(int i, int *st) { *st = 1; return xrr_left_out(g_mods[i]) ? NULL : g_mods[i]; }
int xrr_module_loaded(int i) { (void)i; return 1; }
const char *xrr_cdjview_why(int view) { (void)view; return NULL; }
int xrr_cfx_info(int *b, int *n, int *on) { *b = *on = 0; *n = 1; return 0; }
int xrr_cfx_bank_fx(int bank, const char **fx) { (void)bank; (void)fx; return 0; }
#include "../src/ask/live.h"
int live_now(int l) { (void)l; return 0; }
int live_choices(int l) { (void)l; return 2; }
void live_text(int l, int k, char *out, size_t n) { (void)l; (void)k; snprintf(out, n, "-"); }
int live_apply(int l, int k) { (void)l; (void)k; return 0; }
const char *live_help(int l) { (void)l; return NULL; }
const char *xrr_radio_help(int row) { (void)row; return NULL; }
int xrr_automix_brings(void) { return 0; }
int live_clips(void) { return 0; }                /* menu/live.c: no film on the stick */
#include "../src/mods/menu/settings.c"
static int t_stands; int xrr_poll_stuck(void) { return t_stands; }                       /* core/xrr_watch.c: the poll thread has stood for so many seconds */
static const char *t_arcade; const char *xrr_arcade_why(void) { return t_arcade; }
const menu_page *filled(int page) { (void)page; return NULL; }

static int named_once(const char *module) { int n = 0; for (int i = 0; i < xrr_features_count(); i++) n += in_list(xrr_features[i].modules, module); return n; }
static int each(const char *list, int (*ok)(const char *)) { char w[64]; int all = 1; while (*list) { size_t n = strcspn(list, "|"); snprintf(w, sizeof w, "%.*s", (int)n, list); if (!ok(w)) { printf("     %s\n", w); all = 0; } list += n + (list[n] == '|'); } return all; }
static int is_module_name(const char *w) { for (int i = 0; i < g_nmods; i++) if (!strcmp(g_mods[i], w)) return 1; return 0; }
static int is_feature(const char *w) { for (int i = 0; i < xrr_features_count(); i++) if (xrr_features[i].name[0] && !strcmp(xrr_features[i].name, w)) return 1; return 0; }
static int is_setting(const char *w) { char c[200]; snprintf(c, sizeof c, "grep -rqF '\"%s\"' src/mods src/core/xrr_cpu.c src/core/xrr_core.c src/core/xrr_storage.c || grep -qE '^(# )?%s = ' config/defaults.txt", w, w); return system(c) == 0; }
static void modules_read(void)
{
    char l[160];
    FILE *f = popen("for m in $(sed -n 's/^    &xrr_mod_\\([a-z_0-9]*\\),.*/\\1/p' src/core/modules.c); do grep -rhoE \"const xrr_module xrr_mod_$m = [{] *(\\.name = )?\\\"[a-z_0-9]+\\\"\" src | sed 's/.*\"\\(.*\\)\"/\\1/'; done", "r");
    while (f && g_nmods < XRR_MAX_MODULES && fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; snprintf(g_mods[g_nmods++], sizeof g_mods[0], "%s", l); }
    if (f) pclose(f);
}

static int has(const char *text, const char *word)      /* capitals do not count, whole words do */
{
    for (size_t l = strlen(word); *text; text++) if (!strncasecmp(text, word, l) && !((text[l] | 32) >= 'a' && (text[l] | 32) <= 'z')) return 1;
    return 0;
}
/* what the menu shows with this group left out; 0 = as it should be */
static int look(void)
{
    static const char *const WORDS[] = { "Menu", "Keys", "Waveform", "Song list", "Mixer", "Color FX", "Beat FX", "Channel EQ", "Bar numbers",      /* also said of the player's own */
        "Tests", "Demo", "Performance" };                                /* the pages "Logs and tests" and "Deck demo" and the test "Performance profile" have these words too, and belong to no one feature */
    int bad = 0, pages[PG_ALL] = { 0 };
    for (int p = 0; p < PG_ALL; p++) for (int i = 0; i < set_count(); i++) {
        if (!set_on_page(i, p)) continue;
        char h[96], t[24]; pages[p]++;
        const char *help = set_help(i, h, sizeof h);
        if (gone(SET[i].module) || xrr_left_out_key(SET[i].key)) { printf("     %s > %s is there\n", page_name(p), SET[i].label); bad++; }
        for (int f = 0; f < xrr_features_count(); f++) {
            int common = 0; for (unsigned w = 0; w < sizeof WORDS / sizeof *WORDS; w++) common |= !strcmp(xrr_features[f].label, WORDS[w]);
            if (!g_out[f] || common) continue;
            int choice = 0; for (int k = 0; !SET[i].live && !set_door(i) && k < set_choices(i); k++) { set_text(i, k, t, sizeof t); choice |= has(t, xrr_features[f].label); }
            if ((!strcmp(SET[i].label, "Pads and cues") && !strcmp(xrr_features[f].label, "Stems")) || (!strcmp(SET[i].label, "This menu") && !strcmp(xrr_features[f].label, "Tips"))) continue;      /* "Pads, stems and cues", "Menu and tips": the name of the page, whatever is left on it */
            if (choice || has(set_name(i), xrr_features[f].label) || has(help, xrr_features[f].label)) { printf("     %s > %s names %s: %s\n", page_name(p), SET[i].label, xrr_features[f].label, help); bad++; }
        }
    }
    for (int i = 0; i < set_count(); i++) { int d = set_door(i); if (d && d != PG_INFO && set_on_page(i, tree_home(i)) && !pages[d]) { printf("     the door %s opens an empty page\n", SET[i].label); bad++; } }
    if (!pages[PG_MAIN] || !pages[PG_HELP] || !pages[PG_LOGS]) { printf("     a page that has to stay is empty\n"); bad++; }
    return bad;
}
static int closed(const unsigned char *asked)       /* left out is what was asked for and what needs it, no more */
{
    int n = xrr_features_count(); unsigned char want[128]; memcpy(want, asked, sizeof want);
    for (int k = 0; k < n; k++) for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) if (want[j] && in_list(xrr_features[i].needs, xrr_features[j].name)) want[i] = 1;
    return !memcmp(want, g_out, (size_t)n);
}
static int leave(const unsigned char *asked, int style)
{
    t_leave[0] = 0;
    for (int i = 0; i < xrr_features_count(); i++) if (asked[i]) {
        char w[40]; snprintf(w, sizeof w, "%s", xrr_features[i].name);
        for (char *c = w; *c; c++) { if (*c == ' ' && style) *c = style == 1 ? '_' : '-'; if (style == 2 && *c >= 'a' && *c <= 'z') *c -= 32; }
        size_t at = strlen(t_leave); snprintf(t_leave + at, sizeof t_leave - at, "%s%s", at ? style == 1 ? "," : ", " : "", w);
    }
    xrr_features_read();
    return closed(asked);
}

int main(void)
{
    int n = xrr_features_count(), ok = 1, bad = 0; unsigned char a[128]; char v[512];
    modules_read();
    for (int i = 0; i < g_nmods; i++) if (named_once(g_mods[i]) != 1) { printf("     the module %s is in %d lines of src/core/features.c: it needs one\n", g_mods[i], named_once(g_mods[i])); ok = 0; }
    CHECK(g_nmods > 40 && ok, "F1 every module of the build belongs to one feature");
    ok = 1; for (int i = 0; i < n; i++) ok &= each(xrr_features[i].modules, is_module_name) & each(xrr_features[i].needs, is_feature) & each(xrr_features[i].keys, is_setting) & (xrr_features[i].label[0] && xrr_features[i].what[0]);
    CHECK(ok, "F2 every module, feature and setting that the table names is one there is");
    ok = 1; for (int i = 0; i < N_SET; i++) if (SET[i].module && named_once(SET[i].module) != 1) { printf("     row %s: %s\n", SET[i].label, SET[i].module); ok = 0; }
    CHECK(ok, "F3 every row of the menu with a module belongs to a feature");

    xrr_features_read(); CHECK(!xrr_left_out("arcade") && !xrr_left_out_names(v, sizeof v) && !look(), "F4 no line: nothing is left out");
    snprintf(t_leave, sizeof t_leave, "nonsense, , menu, none;Arcade"); xrr_features_read();
    CHECK(xrr_left_out("arcade") && !xrr_left_out("menu") && xrr_left_out_names(v, sizeof v) == 1 && !strcmp(v, "RR Arcade") && log_has("no feature \"nonsense\"") && log_has("no feature \"menu\"") && !log_has("no feature \"none\""), "F5 an unknown name does nothing and is in the log; the menu cannot be left out");

    int all = 1, word = 1;
    for (int i = 1; i < n; i++) { memset(a, 0, sizeof a); a[i] = 1; for (int s = 0; s < 3; s++) word &= leave(a, s); if (look()) { printf("     ^ without %s\n", xrr_features[i].label); bad++; } }
    CHECK(word, "F6 each feature alone, written in three ways: it goes, and only what needs it goes too");
    CHECK(!bad, "F7 ... and the menu has nothing of it: no row, choice, page or word");
    memset(a, 1, sizeof a); a[0] = 0; all = leave(a, 0) && !look();
    for (int i = 0; i < g_nmods; i++) all &= xrr_left_out(g_mods[i]) == !in_list(xrr_features[0].modules, g_mods[i]);
    CHECK(all, "F8 all of them: only the core is left, with the player's own settings and Save log");
    srand(20261224); bad = 0;
    for (int r = 0; r < 400; r++) { memset(a, 0, sizeof a); for (int i = 1; i < n; i++) a[i] = rand() % (2 + r % 5) == 0; snprintf(t_size, sizeof t_size, "%s", r & 1 ? "small" : ""); bad += !leave(a, r % 3) || look(); }
    CHECK(!bad, "F9 400 groups by chance: the same");
    /* What needs the poll thread while that stands: a module on or off, a game. The row says so and the menu stays open; every other setting works as ever */
    memset(a, 0, sizeof a); leave(a, 0); int deck = 0, look_ = row_of("deckc_teach"), arc = 0; char t[24]; for (int i = 0; i < N_SET; i++) if (SET[i].live == LV_ARCADE) arc = i; else if (SET[i].live == LV_DECKS) deck = i;
    t_size[0] = 0;
    ok = set_apply(deck, 0) == 0 && set_apply(arc, 0) == 0; set_text(deck, -1, t, sizeof t); ok &= strcmp(t, "STOPPED. RESTART") != 0;
    t_stands = 7; t_arcade = "STOPPED. RESTART"; ok &= set_apply(deck, 0) == -1; set_text(deck, -1, t, sizeof t); ok &= !strcmp(t, "STOPPED. RESTART"); set_text(arc, -1, t, sizeof t); ok &= strcmp(t, "STOPPED. RESTART") != 0;
    ok &= set_apply(arc, 0) == -1; set_text(arc, -1, t, sizeof t); ok &= !strcmp(t, "STOPPED. RESTART"); set_text(deck, -1, t, sizeof t); ok &= strcmp(t, "STOPPED. RESTART") != 0;
    ok &= set_apply(look_, 0) == 0; t_stands = 0; t_arcade = NULL; ok &= set_apply(deck, 0) == 0 && set_apply(arc, 0) == 0;
    CHECK(ok, "F10 the poll thread stands: Deck 3 and RR Arcade say STOPPED. RESTART on their own row, and nothing else changes");
    RESULT();
}
