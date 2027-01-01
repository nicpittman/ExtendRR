/* harness_autoview.c -- ExtendRR bench: harness modes `automix_stacked`, `automix_double` and `automix_vj`: Automix's window over our views, with the
 * player's own key events. Whoever shows the choice has the knob, alone: MIX NOW, WAIT and OTHER SONG do what they say and
 * leave the layout, the view, the picture and the zoom as they were. Included by harness.c before harness_automix.c, whose
 * player it uses (ax_start_player), and after harness_cdjview.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int ax_tap(unsigned id, unsigned ch, int shift, int ms);
static int ax_until(int (*what)(void), int ms);
static void ax_cfg(const char *more);
static int ax_both(void);
static volatile int ax_loads, ax_plays;            /* tentative: harness_automix.c has them */
#define AV_BEAT 18900                            /* its AX_BEAT */
static int av_loads;
static int av_count(const char *pat)             /* lines of the log with it */
{
    char c[300], n[16] = ""; snprintf(c, sizeof c, "grep -c -E -- '%s' /dev/shm/extendrr/extendrr.log", pat);
    FILE *f = popen(c, "r"); if (!f) return -1;
    if (!fgets(n, sizeof n, f)) n[0] = 0;
    pclose(f); return atoi(n);
}
#define AV_LOOK "SETTING (view|cdjview_layout|cdjview_zoom|vj_picture) = .*.MODS|CDJVIEW_KEY"
static int av_turn(int by) { int n = g_onkey_calls; for (int i = 0; i < abs(by); i++) { mk_key(0x4206, 1, 4, by < 0 ? -1 : 1); cv_play(80); } return g_onkey_calls - n; }      /* -> how much of it the player got */
static int av_long(void) { int n = g_onkey_calls; mk_key(0x4206, 0, 0, 0); cv_play(720); mk_key(0x4206, 0, 1, 0); cv_play(120); mk_key(0x4206, 0, 3, 0); cv_play(300); return g_onkey_calls - n; }
static int av_wait(const char *pat, int more, int ms) { for (; ms > 0; ms -= 200) { if (av_count(pat) >= more) return 1; cv_play(200); } return av_count(pat) >= more; }
static int av_marks(int dash, int gap)           /* CDJ View: columns with a dashed white line, dark beside it: three dashes or more */
{
    static uint16_t p[CV_N]; int n = 0; cv_snap(p);
    for (int x = 1; x < 798; x++) {
        int hits = 0;
        for (int y = 1; y + dash + gap < 480; y++) {
            int ok = p[(y - 1) * 800 + x] != 0xffff;
            for (int i = 0; ok && i < dash + gap; i++) ok = (p[(y + i) * 800 + x] == 0xffff) == (i < dash) && p[(y + i) * 800 + x - 1] == 0;
            if (ok) { hits++; y += dash + gap - 1; }
        }
        n += hits >= 3;
    }
    return n;
}
static int av_flags(void)                        /* the word beside such a line: a hollow white box, two pixels thick. In STACKED's strip of the whole song it hides most of the line */
{
    static uint16_t p[CV_N]; int n = 0; cv_snap(p);
    for (int y = 1; y < 440; y++) for (int x = 1; x < 798; x++) {
        const uint16_t *q = p + y * 800 + x; int l = 0, h = 2, ok = 1, foot = 0;
        if (q[0] != 0xffff) continue;
        while (x + l < 799 && q[l] == 0xffff) l++;
        for (int i = 0; ok && i < l; i++) ok = q[i + 800] == 0xffff && q[i - 800] != 0xffff && (i < 2 || i >= l - 2 || !q[i + 1600]);
        for (; ok && l >= 14 && l <= 70 && h <= 30 && y + h < 479 && !foot && q[h * 800] == 0xffff && q[h * 800 + l - 1] == 0xffff; h++) { foot = 1; for (int i = 0; foot && i < l; i++) foot = q[h * 800 + i] == 0xffff; }
        n += foot && h > 12; x += l;
    }
    return n;
}
static int av_dots(void)                         /* the same in VJ View's strip, whose light goes with the music: three dashes of one grey, four rows on and two off, dark on the left */
{
    static uint16_t p[CV_N]; int n = 0; cv_snap(p);
    for (int x = 1; x < 799; x++) for (int y = 340; y < 480 - 18; y++) {
        const uint16_t *q = p + y * 800 + x; uint16_t c = q[0]; int ok = c >> 11 >= 16 && (c >> 11) - (c & 31) < 3 && (c & 31) - (c >> 11) < 3;
        for (int i = 0; ok && i < 18; i++) ok = q[i * 800] == (i % 6 < 4 ? c : 0) && !q[i * 800 - 1];
        if (ok) { n++; break; }
    }
    return n;
}
static int av_seen(void) { return av_marks(6, 3) + av_flags(); }
/* near its beginning. Never twice to the same sample: f_getpos would not see that as a jump, and hold the position still */
static void av_back(int deck) { static int n; jf_put(deck, 8 * AV_BEAT + ++n, 6); }
static int av_views(int v)                       /* a song plays on deck 1, the stick is read. v: which view, a mode each, so that they run side by side. -> what failed */
{
    static const struct { const char *cfg, *name; } V[] = {
        { "view = cdj view\ncdjview_layout = stacked\n", "STACKED" }, { "view = cdj view\ncdjview_layout = double\n", "double" }, { "view = vj view\nvj_picture = tunnel\n", "VJ View" } };
    int fails = 0, cur = 0, n, l, later, p, on, look; char t[300], what[240];
    {
        snprintf(t, sizeof t, "%sautomix = on\nautomix_style = quick\n", V[v].cfg); ax_cfg(t);
        av_back(cur);
        ax_until(cv_up, 8000); cv_play(800); av_wait("AUTOMIX next: ", 1, 15000); cv_play(1500);
        if (v < 2) {
            int m = av_seen(), gone, back; p = ax_plays; cv_fader(cur, 0); cv_play(5000); gone = av_seen(); cv_fader(cur, 1); for (back = 0, n = 0; n < 20 && !back; n++) { cv_play(400); back = av_seen(); }
            snprintf(what, sizeof what, "AV%d7 %s: the marks of the plan are in the waveforms; the only song pulled down: they are gone and nothing starts; up again: they are back", v, V[v].name);
            MCHECK(m > 0 && !gone && back > 0 && ax_plays == p && !ax_both(), what); printf("INFO lines and words %d, %d, %d\n", m, gone, back);
        }
        cv_play(11000);
        if (v == 2) {                            /* 18 beats before its place, and for five seconds */
            int seen = 0; jf_put(cur, 78 * AV_BEAT, 6); for (int i = 0; i < 25; i++) { cv_play(200); seen += av_dots() > 0; }
            MCHECK(seen > 0 && !ax_both(), "AV29 VJ View's strip of both songs shows the mark as it comes near"); printf("INFO seen %d times of 25\n", seen);
        }
        av_back(cur); cv_play(1500);
        snprintf(what, sizeof what, "AV%d0 %s is up, Automix has a song ready, and its window is one line", v, V[v].name); MCHECK(cv_up() && !ax_both(), what);
        look = av_count(AV_LOOK); av_turn(1); cv_play(1500); n = av_count(AV_LOOK); av_turn(-1); cv_play(1500);
        snprintf(what, sizeof what, "AV%d1 %s, only the line: a turn is the view's (%s)", v, V[v].name, v == 2 ? "the next picture" : "the zoom"); MCHECK(n == look + 1, what);
        n = av_count(AV_LOOK); ax_tap(0x4206, 0, 0, 80); cv_play(1500); p = av_count(AV_LOOK) - n; int set = av_count("CDJVIEW_QUICK "); av_turn(1); cv_play(500); av_turn(-1); cv_play(500); set = av_count("CDJVIEW_QUICK ") - set; cv_back(); cv_play(900);
        snprintf(what, sizeof what, "AV%d2 %s, only the line: a push is the view's: its settings, which TURN changes there and back", v, V[v].name); MCHECK(!p && set == 2 && cv_up(), what); if (p || set != 2) printf("INFO look %d, settings %d\n", p, set);
        ax_cfg(t); cv_play(1500); av_back(cur); cv_play(1500); look = av_count(AV_LOOK);

        ax_tap(0x410a, 1, 1, 60); cv_play(900); l = ax_loads;          /* SHIFT + SYNC: the window with its choice */
        n = av_turn(1) + ax_tap(0x4206, 0, 0, 80); cv_play(200); n += ax_tap(0x4206, 0, 0, 80) + av_turn(1);          /* it opens on WAIT, the next one is OTHER SONG; once more, impatiently, while it loads, and a turn right after it */
        for (int i = 0; i < 80 && ax_loads == l; i++) cv_play(100);
        cv_play(3500);
        snprintf(what, sizeof what, "AV%d3 %s, OTHER SONG, pushed twice: another one is loaded; layout, view, picture and zoom are as they were, the player got nothing", v, V[v].name);
        MCHECK(!n && ax_loads > l && !ax_both() && av_count(AV_LOOK) == look && cv_up(), what); printf("INFO player %d, loads %d, look %d of %d\n", n, ax_loads - l, av_count(AV_LOOK), look);
        if (ax_loads == l) { fflush(stdout); system("grep AUTOMIX /dev/shm/extendrr/extendrr.log | tail -14 | cut -c1-170 | sed 's/^/INFO /'"); }

        later = av_count("AUTOMIX .*later"); av_turn(-3); n = av_turn(1) + ax_tap(0x4206, 0, 0, 80); cv_play(1200);
        snprintf(what, sizeof what, "AV%d4 %s, WAIT: a later place, nothing starts, nothing else changes", v, V[v].name);
        MCHECK(!n && av_count("AUTOMIX .*later") == later + 1 && !ax_both() && av_count(AV_LOOK) == look && cv_up(), what); printf("INFO player %d, later %d, look %d of %d\n", n, av_count("AUTOMIX .*later") - later, av_count(AV_LOOK), look);

        l = ax_loads; n = av_long(); cv_play(900);
        snprintf(what, sizeof what, "AV%d5 %s, a long push in the window: the player gets nothing of it (its GRID ADJUST), no other layout", v, V[v].name);
        MCHECK(!n && av_count(AV_LOOK) == look && cv_up() && !ax_both() && ax_loads == l, what); printf("INFO player %d, look %d of %d\n", n, av_count(AV_LOOK), look);

        av_turn(-3); p = ax_plays; n = ax_tap(0x4206, 0, 0, 80); cv_play(200); n += ax_tap(0x4206, 0, 0, 80); on = 0;
        for (int i = 0; i < 100 && !(on = ax_until(ax_both, 200)); i++) ;          /* at the next bar it can reach */
        cv_play(1500);
        snprintf(what, sizeof what, "AV%d6 %s, MIX NOW, pushed twice: deck %d starts; layout, view, picture and zoom are as they were", v, V[v].name, 2 - cur);
        MCHECK(!n && on && ax_plays == p + 1 && av_count(AV_LOOK) == look && cv_up(), what); printf("INFO player %d, both %d, plays %d, look %d of %d\n", n, on, ax_plays - p, av_count(AV_LOOK), look);
        av_loads = av_count("AUTOMIX next: ");
        for (int i = 0; i < 400 && ax_both(); i++) cv_play(100);
        cv_play(600); look = av_count(AV_LOOK); n = av_turn(1); cv_play(1500); p = av_count(AV_LOOK) - look; ax_tap(0x410a, 1, 1, 60); cv_play(900); av_turn(1); cv_play(1500); on = av_count(AV_LOOK) - look - p; av_turn(-1); cv_play(1500);
        snprintf(what, sizeof what, "AV%d8 %s, the window that SHIFT + SYNC opened stays through the mix and has the knob; SHIFT + SYNC again: only the line, and the knob is the view's", v, V[v].name);
        MCHECK(!n && !p && on == 1 && cv_up(), what); printf("INFO player %d, look %d, then %d\n", n, p, on);
    }
    if (v != 2) return fails;
    /* deck 2 plays, in VJ View; it is pulled down, and PUSH starts the next one */
    av_wait("AUTOMIX next: ", av_loads + 1, 15000); cv_play(3000);
    look = av_count(AV_LOOK); p = ax_plays; cv_fader(1, 0); cv_play(20000); int waits = ax_plays == p && !jf_play && !av_dots(); n = ax_tap(0x4206, 0, 0, 80);
    for (int i = 0; i < 100 && !jf_play; i++) cv_play(100);
    cv_fader(1, 1);
    MCHECK(waits && !n && jf_play && ax_plays == p + 1 && av_count(AV_LOOK) == look && cv_up(), "AV30 the only song is pulled down: nothing starts for 17 seconds and there is no mark, then PUSH starts deck 1 at once, and the view stays as it is");
    printf("INFO waits %d, player %d, plays %d, look %d of %d\n", waits, n, ax_plays - p, av_count(AV_LOOK), look);
    return fails;
}
