/* host_shipped_test.c -- ExtendRR: a setting whose line is not in ExtendRR.txt is what we ship (config/defaults.txt, core/shipped.h), with the
 * real src/core/xrr_core.c: no file, an empty one, the one page we ship, every setting written out, and the file of an older version.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * See tests/host.h. Run from the source folder (test_host.sh).
 */
#include "host.h"
static void *t_mm; static void *t_dj(void) { return NULL; }
#undef A_MM_INSTANCE
#undef A_DJ_GETINSTANCE
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_DJ_GETINSTANCE ((uintptr_t)t_dj)
static char t_file[64];
#undef XRR_CONFIG
#define XRR_CONFIG t_file
#include "host_core.h"

struct list { int n; struct { char key[32], is[96]; } at[320]; };
static struct list t_all, t_page, t_old; static char t_full[60000], t_short[60000], t_18c[60000];
/* the text as the loader hands it on: no comments, no blanks at the end */
static void loads(const char *path, char *out, struct list *l)
{
    FILE *f = fopen(path, "r"); char s[1024]; size_t n = 0; out[0] = 0; l->n = 0;
    while (f && fgets(s, sizeof s, f)) {
        s[strcspn(s, "#\r\n")] = 0; for (size_t e = strlen(s); e && s[e - 1] == ' '; ) s[--e] = 0;
        char *q = strstr(s, " = "); if (!q) continue;
        n += (size_t)sprintf(out + n, "%s\n", s); *q = 0;
        snprintf(l->at[l->n].key, sizeof l->at[0].key, "%s", s); snprintf(l->at[l->n].is, sizeof l->at[0].is, "%s", q + 3);
        for (char *c = l->at[l->n].is; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
        l->n++;
    }
    if (f) fclose(f);
}
static const char *in(const struct list *l, const char *key) { for (int i = 0; i < l->n; i++) if (!strcmp(l->at[i].key, key)) return l->at[i].is; return NULL; }
static void file_says(const char *s) { FILE *f = fopen(t_file, "w"); fputs(s, f); fclose(f); cfg_load(); }
static int is(const char *key, const char *want) { char v[96]; return xrr_cfg(key, v, sizeof v) ? want && !strcmp(v, want) : !want; }
/* every setting there is: the line of l, or what we ship */
static int as(const struct list *l, const char *what)
{
    int bad = 0;
    for (int i = 0; i < t_all.n; i++) {
        const char *key = t_all.at[i].key, *want = l && in(l, key) ? in(l, key) : t_all.at[i].is;
        char v[96] = "(none)"; xrr_cfg(key, v, sizeof v);
        if (strcmp(v, want) && bad++ < 40) printf("     %s, %s: %s, not %s\n", what, key, v, want);
    }
    return !bad && t_all.n > 180;
}
#define N(a) ((int)(sizeof a / sizeof *a))

int main(void)
{
    snprintf(t_file, sizeof t_file, "/tmp/xrr-ship-%d", (int)getpid());
    loads("config/defaults.txt", t_full, &t_all); loads("config/ExtendRR.txt", t_short, &t_page); loads("tests/settings_18c.txt", t_18c, &t_old);
    int once = t_all.n > 180; for (int i = 0; i < t_all.n; i++) for (int k = 0; k < i; k++) if (!strcmp(t_all.at[i].key, t_all.at[k].key)) { once = 0; printf("     twice: %s\n", t_all.at[i].key); }
    CHECK(once, "SH1 config/defaults.txt has every setting once");

    unlink(t_file); cfg_load(); CHECK(as(NULL, "no file"), "SH2 no file: every setting is what we ship");
    file_says(""); CHECK(as(NULL, "empty"), "SH3 an empty file: the same");
    file_says(t_short); CHECK(as(NULL, "one page"), "SH4 the one page we ship: the same");
    file_says(t_full); CHECK(as(NULL, "all lines"), "SH5 every setting written out: the same");
    int in_all = 1; for (int i = 0; i < t_page.n; i++) if (!in(&t_all, t_page.at[i].key)) { in_all = 0; printf("     only on the page: %s\n", t_page.at[i].key); }
    CHECK(in_all && t_page.n >= 15 && t_page.n <= 25, "SH6 the page has about 20 settings, all of them known");

    file_says(t_18c); CHECK(t_old.n > 180 && as(&t_old, "18c"), "SH7 the file of v0.9.18c: every line of it counts, what it does not know is what we ship");
    CHECK(is("screen_off", "stock") && is("cdjview_key", "off") && is("automix_key", "on") && is("foot_phones", "on") && is("vj_lizard", "off"), "SH8 and by name: old choices stay, new settings are there");
    file_says("Browser = Stock \nwave = off\nwave_look =\n"); CHECK(is("browser", "stock") && is("BROWSER", "stock") && is("wave", "off") && is("wave_look", "") && is("Slip", "on") && xrr_cfg_on("slip", 0) == 1 && xrr_cfg_on("automix_key", 1) == 0, "SH9 a line always wins, also one without a value; any case");

    static const char *const NOT[] = { "mods", "leave_out", "tempo_ranges", "tempo_own", "keys", "set_timer", "rrfx_select", "eqcurve2", "sample_1", "vj_favorites", "tap_timing", "race_colours", "log_usb", "telemetry", "cpu_log", "debug", "sound_guard", "safety_net", "gfxtest", "deckc", "nothing" };
    int none = 1; file_says(""); for (int i = 0; i < N(NOT); i++) if (!is(NOT[i], NULL)) { none = 0; printf("     %s has a value\n", NOT[i]); }
    CHECK(none, "SH10 what is only an example in the list, and what is no setting, has no value without a line");

    /* names from before */
    file_says("lizard = on\nlisten = off\n"); CHECK(is("instant_sample", "on") && is("preview", "off"), "SH11 a line with the older name of a setting counts, not what we ship");
    file_says("cdjview = double\n"); CHECK(is("view", NULL) && is("cdjview_layout", NULL) && is("vj_picture", "aurora"), "SH12 cdjview = double of an older file decides about the view and its layout (cdjview_which.c)");
    file_says("visualiser = lasers\n"); CHECK(is("view", NULL) && is("vj_picture", NULL) && is("cdjview_layout", "stacked"), "SH13 visualiser = lasers: the same");
    file_says("cdjview_waves = classic\n"); CHECK(is("cdjview_look", NULL) && is("view", "cdj view"), "SH14 cdjview_waves = classic: the same");
    file_says("cdjview = double\nview = player\n"); CHECK(is("view", "player"), "SH15 a view line beside it decides");

    /* the menu */
    file_says(t_full); xrr_cfg_set("wave", "off"); xrr_cfg_set("screen_off", "never"); xrr_cfg_set("view", "player");
    file_says(t_short); CHECK(is("wave", "off") && is("screen_off", "never") && is("view", "player"), "SH16 changes of the menu stay when the file goes from all lines to the page: it says the same");
    file_says("screen_off = 5 min\n"); CHECK(is("wave", "off") && is("screen_off", "5 min"), "SH17 and one of them goes when the file has another value for it now");
    file_says("screen_off = 5 min\nwave = on\n"); CHECK(is("wave", "off"), "SH18 a line that says what we ship is no other value");

    /* the tests' own mark */
    file_says("#bare\nslip = on\n"); none = is("slip", "on"); for (int i = 0; i < t_all.n; i++) if (strcmp(t_all.at[i].key, "slip") && !is(t_all.at[i].key, NULL)) none = 0;
    CHECK(none, "SH19 #bare, for tests: only the lines count");
    CHECK(!system("grep -q \"s/#.*//\" src/loader/autoexec.in.sh"), "SH20 the loader takes out what is behind #, so no file on a stick can say that");
    unlink(t_file);
    RESULT();
}
