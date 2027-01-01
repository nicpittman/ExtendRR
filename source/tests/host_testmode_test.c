/* host_testmode_test.c -- ExtendRR: host test of `test_profile` (src/core/features.c) and of what the menu makes of it (settings.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The table: each module in it is one there is, once, and what a mode does not bring is left out like a feature. The menu in each mode, with
 * and without leave_out: no row, page or help line of what is not there, and all that is no test in every mode. A change: it is written once,
 * nothing else changes until power on, and the help line says how it went. That no hook, thread or key is there: tests/harness_testmode.c.
 * How the line gets into the file: host_saveline_test.c. Run from the source folder (test_host.sh).
 */
#include "host.h"
static char t_leave[1024], t_mode[24], t_next[24], t_debug[8];       /* t_next: what the menu has chosen, until power off */
int xrr_cfg(const char *key, char *out, size_t n)
{
    const char *v = !strcmp(key, "leave_out") ? t_leave : !strcmp(key, "test_profile") ? t_next[0] ? t_next : t_mode : !strcmp(key, "debug") ? t_debug : !strcmp(key, "club_lock") && t_debug[0] == 'l' ? "locked" : "";
    if (!v[0]) return 0;
    snprintf(out, n, "%s", v); return 1;
}
int xrr_cfg_on(const char *key, int def) { (void)key; return def; }
static int t_sets; static char t_set[60];
int xrr_cfg_set(const char *key, const char *val) { t_sets++; snprintf(t_set, sizeof t_set, "%s=%s", key, val); if (!strcmp(key, "test_profile")) snprintf(t_next, sizeof t_next, "%s", val); return 0; }
int xrr_mods_on(void) { return 1; }
uint32_t xrr_cfg_hash(void) { return 0x1a2b3c4d; }
#include "../src/core/features.c"
int xrr_module_switch(const char *name, int *on) { *on = 1; return xrr_left_out(name) ? -2 : 1; }
int xrr_module_count(void) { return 0; }
const char *xrr_module_state(int i, int *st) { (void)i; *st = 1; return NULL; }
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
static unsigned t_stops; unsigned xrr_sound_stops(uint32_t *last_ms, uint32_t *hole_ms) { if (last_ms) *last_ms = 1; if (hole_ms) *hole_ms = 60; return t_stops; }
int live_clips(void) { return 1; }
int xrr_movie_count(void) { return 1; }
#include "../src/mods/menu/settings.c"
#include "../src/ui/ui.h"
#include "../src/ask/page.h"
static const menu_page t_page;
const menu_page *filled(int page) { return page == PG_TESTS ? &t_page : NULL; }      /* it draws itself (tests/tests_page.c) */
static int t_said, t_saves; static char t_text[104], t_saved[80];    /* the saver, as numbers */
int savelog_line(const char *key, const char *val, const char *was) { t_saves++; snprintf(t_saved, sizeof t_saved, "%s=%s was %s", key, val, was); return 0; }
int savelog_line_said(char *out, size_t n) { snprintf(out, n, "%s", t_text); return t_said; }

static void power_on(const char *mode, const char *leave) { snprintf(t_mode, sizeof t_mode, "%s", mode); snprintf(t_leave, sizeof t_leave, "%s", leave); t_next[0] = 0; h_nlog = 0; xrr_features_read(); }
static int row(const char *key) { for (int i = 0; i < N_SET; i++) if (!strcmp(SET[i].key, key)) return i; return -1; }
static int label(const char *l) { for (int i = 0; i < N_SET; i++) if (!strcmp(SET[i].label, l)) return i; return -1; }
static int anywhere(int i) { for (int p = 0; p < PG_ALL; p++) if (set_on_page(i, p)) return 1; return 0; }
static int has(const char *t, const char *w) { for (size_t l = strlen(w); *t; t++) if (!strncasecmp(t, w, l)) return 1; return 0; }
static const char *say(const char *key) { static char h[200]; return set_help(row(key), h, sizeof h); }

/* what each mode adds: rows of the menu by their key, modules by their name, and the words no help line may have before it */
static const char *const ROWS[3][8] = { { NULL }, { "fullcheck", "headroom", "profile", "find_savings", NULL }, { "decktest", "deckdemo", NULL } };
static const char *const MODS[3][12] = { { NULL }, { "headroom", "prof", "profile", NULL }, { "decktest", "deckdemo", "gfxtest", "slipprobe", "stemprobe", "ledtest", "observe", "pmwatch", "joglog", NULL } };
static const char *const NAMES[3][8] = { { NULL }, { "Full check", "Headroom test", "Performance profile", "Find savings", NULL }, { "Deck test", "Deck demo", "Graphics chip", "Slip probe", NULL } };
static int as_it_should(int mode)
{
    int bad = 0;
    for (int m = 0; m < 3; m++) {
        for (int i = 0; ROWS[m][i]; i++) if (anywhere(row(ROWS[m][i])) != (m <= mode)) { printf("     mode %d: the row %s is %s\n", mode, ROWS[m][i], m <= mode ? "missing" : "there"); bad++; }
        for (int i = 0; MODS[m][i]; i++) if (!xrr_left_out(MODS[m][i]) != (m <= mode)) { printf("     mode %d: the module %s\n", mode, MODS[m][i]); bad++; }
        for (int w = 0; m > mode && NAMES[m][w]; w++) for (int i = 0; i < N_SET; i++) {
            char h[200]; const char *t;
            if (!anywhere(i) || !strcmp(SET[i].key, "test_profile")) continue;
            t = set_help(i, h, sizeof h);
            if (has(t, NAMES[m][w]) || has(set_name(i), NAMES[m][w])) { printf("     mode %d: %s names %s: %s\n", mode, SET[i].label, NAMES[m][w], t); bad++; }
        }
    }
    return !bad;
}

int main(void)
{
    static const char *const MODE[] = { "standard", "support", "developer" };
    char v[256]; int ok = 1, n = 0;

    for (const xrr_profile_row *p = xrr_profile_rows; p->from; p++) {
        char w[64]; ok &= (p->from == 1 || p->from == 2) && p->what[0]; n++;
        for (const char *l = p->modules; *l; l += strcspn(l, "|"), l += *l == '|') { int in = 0; snprintf(w, sizeof w, "%.*s", (int)strcspn(l, "|"), l); for (int i = 0; i < xrr_features_count(); i++) in += in_list(xrr_features[i].modules, w); if (in != 1) { printf("     %s\n", w); ok = 0; } }
    }
    CHECK(ok && n == 2, "M1 the table of the test modes: every module in it is in the table of features too, once");

    ok = 1; for (int m = 0; m < 3; m++) { power_on(MODE[m], ""); ok &= xrr_test_profile() == m && !strcmp(xrr_test_profile_name(), MODE[m]) && as_it_should(m) && !log_has("there is no") && !log_has("LEAVE_OUT"); }
    CHECK(ok, "M2 standard, support, developer: each has its own rows and modules, and no word of the next");
    static const char *const ODD[] = { "", "developr", "develop", "developers", "on", "2", "standard, developer", "support developer", "-" };
    ok = 1; for (unsigned i = 0; i < sizeof ODD / sizeof *ODD; i++) { power_on(ODD[i], ""); ok &= xrr_test_profile() == 0 && as_it_should(0) && set_now(row("test_profile")) == 0 && (!ODD[i][0] || log_has("there is no \"")); }
    CHECK(ok, "M3 no line, and nine words that are none: standard, in the menu too, and the log says so");
    power_on("developer", ""); CHECK(h_nlog == 1 && !strcmp(h_log[0], "TEST_PROFILE developer, settings 1a2b3c4d") && !strcmp(xrr_test_head(), "developer, settings 1a2b3c4d"), "M4 one line in the log, with the number of the settings");

    /* everything that is no test is in every mode */
    char all[N_SET], now[N_SET]; ok = 1; n = 0;
    power_on("developer", ""); for (int i = 0; i < N_SET; i++) all[i] = (char)anywhere(i);
    power_on("standard", ""); for (int i = 0; i < N_SET; i++) { now[i] = (char)anywhere(i); if (now[i] != all[i]) { int is = 0; for (int m = 1; m < 3; m++) for (int k = 0; ROWS[m][k]; k++) is |= !strcmp(SET[i].key, ROWS[m][k]); is |= !strcmp(SET[i].label, "Slip probe"); if (!is) { printf("     %s\n", SET[i].label); ok = 0; } n++; } }
    CHECK(ok && n >= 6 && n <= 7, "M5 between standard and developer only the rows of the tests differ");
    ok = 1; for (int i = 0; i < xrr_features_count(); i++) { char w[40]; int in = 0; snprintf(w, sizeof w, "%.*s", (int)strcspn(xrr_features[i].modules, "|"), xrr_features[i].modules); for (int m = 1; m < 3; m++) for (int k = 0; MODS[m][k]; k++) in |= !strcmp(MODS[m][k], w); if (!in && xrr_left_out(w)) { printf("     %s\n", w); ok = 0; } }
    CHECK(ok && !xrr_left_out("fullcheck") && xrr_left_out_key("fullcheck") && !xrr_left_out("tests"), "M6 no feature goes with it; Full check goes, its module stays for Controls");

    /* the help lines in standard are those somebody wrote, not lists */
    ok = 1; for (int m = 0; m < 3; m++) { power_on(MODE[m], ""); int d = label("Logs and tests"), t = label("Tests"); char h[200]; ok &= !set_lists(d) && !set_lists(t) && !strcmp(set_help(d, h, sizeof h), set_says(d)); }
    CHECK(ok, "M7 the doors Tools and Tests keep their own help line in every mode");
    power_on("standard", ""); CHECK(!has(say("debug"), "jog"), "M8 Debug log promises no line about the jog wheel in standard"); power_on("developer", ""); CHECK(has(say("debug"), "jog"), "M8 and does in developer");
    power_on("support", ""); CHECK(has(say("fullcheck"), "9 minutes"), "M9 Full check without the deck test says how long it takes");

    ok = 1; for (int m = 0; m < 3; m++) { static const char *const L[] = { "log_usb", "cpu_log", "debug", "gfxtest" }; power_on(MODE[m], ""); for (int k = 0; k < 4; k++) ok &= xrr_profile_on(L[k]) == (m == 2) && (k == 3 || set_default(row(L[k])) == (m == 2)); ok &= xrr_profile_on("tests") == -1 && xrr_profile_on("") == -1; }
    CHECK(ok, "M25 the three logs and the graphics test are on without a line in developer only, and the menu names that as their default");

    /* with leave_out: neither writes the other, and both count */
    ok = 1; for (int m = 0; m < 3; m++) {
        power_on(MODE[m], "arcade, tests"); ok &= xrr_left_out("arcade") && xrr_left_out("tests") && xrr_left_out("fullcheck") && xrr_left_out("profile") && xrr_left_out_names(v, sizeof v) == 2 && !strcmp(v, "RR Arcade, Tests") && xrr_test_profile() == m && anywhere(row("test_profile"));
        power_on(MODE[m], "headroom test, deck test, probes"); ok &= xrr_left_out("headroom") && xrr_left_out("decktest") && xrr_left_out("gfxtest") && !xrr_left_out("tests") && xrr_left_out("profile") == (m < 1) && xrr_left_out_names(v, sizeof v) == 3;
        power_on(MODE[m], "none"); ok &= !xrr_left_out_names(v, sizeof v) && as_it_should(m);
    }
    CHECK(ok, "M10 leave_out with each mode: left out stays left out, its names are the DJ's own and none of the mode's");

    /* the row */
    const int r = row("test_profile"); ok = 1;
    power_on("standard", ""); CHECK(r >= 0 && set_on_page(r, PG_LOGS) && set_on_page(label("Tests"), PG_LOGS) && set_choices(r) == 3 && set_usable(r) == 1 && !xrr_left_out_key("test_profile"), "M11 the row is on the page Tools, beside the door Tests, in every mode");
    for (int k = 0; k < 3; k++) { set_text(r, k, v, sizeof v); ok &= !strcmp(v, k == 0 ? "STANDARD" : k == 1 ? "SUPPORT" : "DEVELOPER"); } CHECK(ok, "M12 its three words");
    t_sets = t_saves = 0; CHECK(!set_apply(r, 0) && !t_saves && !t_sets, "M13 the one that is on already: nothing is written");
    CHECK(!set_apply(r, 2) && t_saves == 1 && t_sets == 1 && !strcmp(t_saved, "test_profile=developer was standard"), "M14 DEVELOPER: one line for the stick, and what it was before");
    CHECK(xrr_test_profile() == 0 && as_it_should(0) && set_now(r) == 2, "M15 and until power off nothing else changes: no row, no module");
    t_said = SL_NOTHING; CHECK(has(say("test_profile"), "DEVELOPER from the next power-on. Until then: STANDARD"), "M16 the help says when it counts, also where there is no stick at all");
    t_said = SL_AT_WORK; snprintf(t_text, sizeof t_text, "Saving to ExtendRR.txt. Leave the stick in"); CHECK(!strcmp(say("test_profile"), t_text), "M17 while it is written");
    t_said = SL_SAVED; snprintf(t_text, sizeof t_text, "Saved. Counts from the next power-on"); CHECK(!strcmp(say("test_profile"), "Saved. DEVELOPER from the next power-on. Until then: STANDARD"), "M18 saved");
    CHECK(!set_apply(r, 0) && t_saves == 2 && !strcmp(t_saved, "test_profile=standard was developer") && !strcmp(say("test_profile"), "Saved. STANDARD is on now, and stays"), "M19 and back again");
    t_said = SL_NOT; snprintf(t_text, sizeof t_text, "Not saved: the stick is full"); CHECK(!strcmp(say("test_profile"), t_text), "M20 not saved: why");
    t_said = SL_NOTHING; t_text[0] = 0; power_on("developer", ""); CHECK(xrr_test_profile() == 2 && as_it_should(2) && !strcmp(say("test_profile"), SET[r].help), "M21 the next power-on: it counts");
    power_on("nonsense", ""); t_saves = 0; CHECK(!set_apply(r, 0) && t_saves == 1 && !strcmp(t_saved, "test_profile=standard was nonsense"), "M22 a word that is none is written over");
    snprintf(t_debug, sizeof t_debug, "l"); t_saves = 0; CHECK(set_apply(r, 1) && !t_saves && has(say("test_profile"), "locked"), "M23 Lock settings: it cannot be changed, and says so");
    for (int i = 0; i < N_SET; i++) if (!strcmp(SET[i].key, "test_profile")) { size_t l = strlen(SET[i].help); CHECK(l <= 100 && SET[i].help[l - 1] != '.', "M24 the help line fits"); }
    t_debug[0] = 0; power_on("standard", ""); char calm[200]; snprintf(calm, sizeof calm, "%s", say("sound_guard")); t_stops = 1; const int once = !strcmp(say("sound_guard"), "Restarted the sound 1 time since power-on. Last silence: 60 ms");
    t_stops = 2; CHECK(!strstr(calm, "Restarted the sound") && once && strstr(say("sound_guard"), " 2 times ") || (printf("  \"%s\" \"%s\"\n", calm, say("sound_guard")), 0), "SG1 Sound guard says how often it restarted the sound, and nothing of it while it never did"); t_stops = 0;
    RESULT();
}
