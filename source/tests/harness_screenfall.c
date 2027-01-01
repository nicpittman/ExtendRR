/* harness_screenfall.c -- ExtendRR bench: a screen of ours fails while the player's rests under it (src/platform/screenrest.c), mode
 * `screenrest_falls`. Every kind of fault harness_safety.c can make, in CDJ View. At the moment ours goes away the player's screen has to be
 * whole and of now, as harness_screenrest.c looks at it. Included after both.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SCF_MORE "screen_rest = on\nstock_covered = rest\n"
static int screenfall_mode(void)
{
    char say[160]; fails = 0;
    sf_ready(); rs_code(0); wu_code(0); wu_start();
    sf_start("view = cdj view\n" SCF_MORE); ffb_note = wu_note; cv_play(3500);
    for (int kind = SF_ZERO; kind <= SF_COPY; kind++) {
        snprintf(say, sizeof say, "WF1 before %s: ours covers it, and it rests", SF_KIND[kind]); CV(cv_up() && wu_rests(), say);
        const int seen = sf_lines(SF_LOG, "", "; CAUGHT: ", "; CAUGHT: ");
        wu_mark(); sf_set("CDJ View", kind); wu_way(SF_KIND[kind], 20000);
        for (int i = 0; i < 100 && sf_lines(SF_LOG, "", "; CAUGHT: ", "; CAUGHT: ") == seen; i++) cv_play(100);      /* a hang: ours goes first, and it is caught a little later */
        snprintf(say, sizeof say, "WF2 %s was caught", SF_KIND[kind]); CV(sf_lines(SF_LOG, "", "; CAUGHT: ", "; CAUGHT: ") == seen + 1, say);
        cv_cfg("off", "splash = off\n" SCF_MORE); cv_play(900); sf_again(); cv_play(700); cv_cfg("off", "splash = off\nview = cdj view\n" SCF_MORE); cv_play(2000);
    }
    CV(wu_bad == 0, "WF3 the player's own words went through as they were"); wu_end();
    system("grep -E 'SCREEN_REST|CAUGHT' /dev/shm/extendrr/extendrr.log | tail -24 | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
