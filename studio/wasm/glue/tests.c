/* The tests of the Tests page in Studio: the stick, the screen and the sound have made-up numbers (only while one of these tests asks: the
 * headroom test asks the same functions), and a test whose module Studio does not run says so instead of nothing. */
static int st_reads;
int (fc_stick_start)(void) { st_reads = 0; return 0; }
void (fc_stick_stop)(void) { }
int (fc_stick_done)(struct fc_answer *a) { if (++st_reads < 8) return 0; a->grade = FC_GOOD; snprintf(a->text, sizeof a->text, "USB 1 21.4 MB/s, made up for Studio"); return 1; }
int (fc_stick_found)(int k, int *usb, int *mb10, int *longest, int *kb) { *usb = 1; *mb10 = 214; *longest = 9; *kb = 1500; return !k; }
int (xrr_prof_start)(void) { return (T.st == SMALL || T.st == ALL) && (T.test == TS_SCREEN || T.test == TS_SOUND) ? 0 : -1; }
void (xrr_prof_count)(struct xrr_prof_count *o) { static unsigned n; memset(o, 0, sizeof *o); if (xrr_span_users <= 0) return; o->writes = n += 41940; o->max_gap_us = 1580; }
void (xrr_prof_fine)(struct xrr_prof_fine *o)
{
    memset(o, 0, sizeof *o);
    if (xrr_span_users <= 0) return;
    o->blocks = 20670; o->us = 20670 * 640; o->longest_us = 1010; o->pics = (unsigned)((xrr_now_ms() - T.from) * 199 / 10000); o->wall_us = o->pics * 18400; o->wall_longest = 41000;
}
/* fullcheck.c hands these on to the Tests page on the unit; it is not here (generate.mjs) */
int (xrr_fullcheck_leads)(void) { return xrr_tests_leads() || ts_box_runs(); }
int (xrr_fullcheck_headroom)(const struct hr_box *b) { return xrr_tests_headroom(b); }
void studio_not_here(const char *name)           /* host.c, every poll of a module that only stands there */
{
    static const struct { const char *key; int test; } W[] = { { "fullcheck", TS_FULL }, { "decktest", TS_DECKTEST }, { "deckdemo", TS_DECKDEMO } };
    char v[24];
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        if (strcmp(name, W[i].key) || !xrr_cfg(name, v, sizeof v) || !strcmp(v, "off")) continue;
        int test = !strcmp(v, "keys") ? TS_CONTROLS : W[i].test;
        xrr_cfg_set(name, "off");
        xrr_tests_said(test, TG_NONE, "it needs the player: not in Studio", 1);
        if (xrr_tests_leads()) continue;
        T.test = test; T.all = 0; over(RESULT, xrr_now_ms());
        return;
    }
}
