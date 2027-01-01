/* The performance profile in Studio (in place of pf_run.c, pf_cal.c and pf_proc.c): Studio has no player to measure, so the
 * screens change and the box counts as on the unit, five times as fast, and every number is made up. The log, the box and the page say so.
 * The names stand in brackets: generate.mjs then makes no second stand-in of them, which would not know the struct. */
#include "../../ask/settings.h"
#include "../rest/savings.h"
#include "pf_save.h"
#define STUDIO_STEP 1900                         /* 9.5 s on the unit */
static struct { char view[12], key[20], word[24], text[48]; } st_step[24];
static int st_n, st_i, st_on, st_done, st_how, st_quick; static long st_at; static char *st_text; static struct pf_result st_r; static struct pf_show st_show;
void (pf_say)(const char *fmt, ...)
{
    char b[384]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    xrr_log("%s", b);
    size_t n = st_text ? strlen(st_text) : 0;
    if (st_text && n + strlen(b) + 2 < 16384) { snprintf(st_text + n, 16384 - n, "%s\n", b); }
}
static void st_add(const char *view, const char *key, const char *word, size_t n, const char *text)
{
    if (st_n >= 24) return;
    snprintf(st_step[st_n].view, sizeof st_step[0].view, "%s", view); snprintf(st_step[st_n].key, sizeof st_step[0].key, "%s", key);
    snprintf(st_step[st_n].word, sizeof st_step[0].word, "%.*s", (int)n, word); snprintf(st_step[st_n].text, sizeof st_step[0].text, "%s%.*s", text, *text && text[strlen(text) - 1] == ' ' ? (int)n : 0, word);
    for (char *p = st_step[st_n].text; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    st_n++;
}
static void st_all(const char *view, const char *key, const char *text)
{
    for (int i = 0; i < set_count(); i++) for (const char *p = strcmp(set_at(i)->key, key) ? "" : set_at(i)->choices; *p;) { size_t n = strcspn(p, "|"); if (strncmp(p, "auto", 4) && strncmp(p, "off", 3)) st_add(view, key, p, n, text); p += n + (p[n] == '|'); }
}
static void st_sum(int bad, const char *t) { pf_say("PROFILE_SUMMARY look=%d text=\"%s\"", bad, t); if (st_r.lines < PF_LINES) { st_r.line[st_r.lines].bad = bad; snprintf(st_r.line[st_r.lines++].text, sizeof st_r.line[0].text, "%s", t); } }
static void st_end(int how)
{
    static const char *const HOW[] = { "done", "stopped", "song ended" };
    st_sum(0, "Made up: Studio has no player to measure");
    if (how == PF_DONE) { st_sum(0, "Sound: no gap. 56 % to spare, 30 % at the worst moment"); st_sum(1, "Fullest screen: CDJ VIEW VERTICAL. Processor 1 has 9 % free"); st_sum(0, "Most work: the player's own screen, 58 % of processor 1"); st_sum(0, "Processor speed: 996 MHz, always the same"); st_sum(0, "Sticks: USB 1 21.4 MB/s"); }
    pf_say("PROFILE_END how=\"%s\" steps=%d of=%d seconds=%d", HOW[how], st_i, st_n, st_i * 2);
    st_r.how = how; st_r.measured = st_i; st_r.of = st_n; st_on = 0; st_done = 1;
}
/* "Find savings": two seconds for each saving, and every number is made up */
static int st_parts;
static void st_saved(int i)
{
    static const int GAIN[] = { 23, 90, 57 }; const struct xrr_saving *s = &xrr_saving[i]; int g = GAIN[i % 3], c = i != 1;
    pf_say("PROFILE_SAVING key=%s name=\"%s\" how=\"measured\" gain0=%d.%d gain1=%d.%d spread0=0.4 spread1=0.6 proven0=%d proven1=%d block_us=0 sound=\"as good\" same_place=1", s->key, s->name, c ? 0 : g / 10, c ? 0 : g % 10, c ? g / 10 : 0, c ? g % 10 : 0, !c, c);
}
static void st_saves_end(int how)
{
    static const char *const L[][2] = { { "C0", "the player alone" }, { "C2", "CDJ View" }, { "C4", "CDJ View, SWEEP, FILTER ECHO" }, { "C5", "CDJ View, SPACE, NOISE RISER" }, { "C8", "CDJ View, Deck 3" }, { "C10", "CDJ View, Deck 3, SWEEP, SPACE, Groovebox" }, { "C0end", "the player alone" } };
    st_sum(0, "Made up: Studio has no player to measure");
    if (how == PF_DONE && st_parts & PA_LOAD) for (int i = 0; i < 7; i++) { int u = 640 + (i % 6) * 45; pf_say("PROFILE_LOAD nr=\"%s\" name=\"%s\" is=1 busy0=%d.0 busy1=%d.0 blocks=41000 mean_us=%d most999_us=%d longest_us=%d close=0 late=0 gap_us=1580 mhz=996 memory_mb=214 s=60", L[i][0], L[i][1], 58 + i % 6, 52 + 4 * (i % 6), u, u + 100, u + 180); }
    if (how == PF_DONE && st_parts & PA_SWITCHES) { st_sum(0, "Pause hidden screen: 9.0 points, processor 1, sound as good"); st_sum(0, "Quick waveform: 5.7 points, processor 2, sound as good"); st_sum(0, "Pause silent REVERB: 2.3 points, processor 2, sound as good"); }
    if (how == PF_DONE && st_parts & PA_LOAD) st_sum(0, "Load test: sound as good as stock up to C10. 1045 us, stock 820 us");
    pf_say("PROFILE_END how=\"%s\" steps=%d of=%d seconds=%d", how == PF_DONE ? "done" : "stopped", st_i, st_n, st_i * 2);
    snprintf(st_r.say, sizeof st_r.say, "Made up: Studio has no player to measure");
    st_r.how = how; st_r.measured = st_i; st_r.of = st_n; st_on = 0; st_done = 1;
}
int (pf_graphics)(void) { return 0; }
int (pf_saves_wants)(void) { return 3; }         /* two songs, Master Tempo */
int (pf_saves_takes)(int parts, int *steps)
{
    int n = 0; while (parts & PA_SWITCHES && xrr_saving[n].key) n++;
    if (parts & PA_LOAD) n += 7;
    if (parts & PA_FACTS || !n) n++;
    if (steps) *steps = n;
    return n * 2;
}
void (pf_saves_poll)(int over) { (void)over; }
int (pf_deck3)(int on) { (void)on; return D3_OFF; }
static int st_saves_go(long now)
{
    if (!st_on || !st_parts) return st_parts;
    if (now - st_at < STUDIO_STEP * (long)st_quick / 1000) return 1;
    if (st_parts & PA_SWITCHES && st_i < 3 && xrr_saving[st_i].key) st_saved(st_i);
    st_i++; st_at = now;
    if (st_i >= st_n) { st_saves_end(PF_DONE); return 1; }
    snprintf(st_step[0].text, sizeof st_step[0].text, "%.40s", st_parts & PA_SWITCHES && st_i < 3 ? xrr_saving[st_i].name : "The sound with more and more work");
    if (pf_set("view", st_i & 1 ? "cdj view" : "player")) st_saves_end(PF_STOPPED);
    return 1;
}
static void st_go(void)                          /* asked by the box, every poll */
{
    long now = xrr_now_ms();
    if (st_saves_go(now)) return;
    if (!st_on || now - st_at < STUDIO_STEP * (long)st_quick / 1000) return;
    int nr = st_i, w = nr % 7;                   /* the step that ends */
    pf_say("PROFILE_STEP nr=%d name=\"%s\" s=8.0 busy0=%d.%d user0=%d.0 system0=12.4 irq0=3.1 soft0=1.2 busy1=%d.%d user1=%d.0 system1=6.0 irq1=0.0 soft1=0.1 mhz=996 switches=5210 interrupts=3022 wants=1.%d stuck=0.0", nr + 1, st_step[nr].text, 62 + 4 * w, w, 45 + 4 * w, 28 + 5 * w, w, 21 + 5 * w, w);
    pf_say("PROFILE_SOUND nr=%d blocks=5512 mean_us=%d longest_us=%d longest_at_ms=%d gap_us=1580 per_100us=0,0,0,0,0,310,4800,390,12", nr + 1, 632 + 3 * w, 900 + 18 * w, 700 * w);
    pf_say("PROFILE_SCREEN nr=%d a_second=19.9 ms=%d.4 own_ms=%d.1 longest_ms=41.0 own_longest_ms=33.2 to_screen_ms=3.1", nr + 1, 17 + w, 14 + w);
    st_i++; st_at = now;
    if (st_i >= st_n) { st_end(PF_DONE); return; }
    if ((st_step[st_i].key[0] && pf_set(st_step[st_i].key, st_step[st_i].word)) || pf_set("view", st_step[st_i].view)) st_end(PF_STOPPED);
}
int (pf_start)(int quick, int parts)
{
    int on;
    st_parts = parts;
    memset(&st_r, 0, sizeof st_r); st_n = st_i = 0; st_done = 0; st_quick = quick; st_at = xrr_now_ms();
    free(st_text); st_text = calloc(1, 16384);
    if (parts) {
        pf_saves_takes(parts, &st_n); snprintf(st_step[0].text, sizeof st_step[0].text, "%.40s", parts & PA_SWITCHES ? xrr_saving[0].name : "The sound");
        pf_say("PROFILE_BEGIN form=1 kind=savings build=\"%s\" mods=on parts=%d", XRR_BUILD, parts);
        xrr_log("STUDIO every number of this profile is made up");
        st_on = 1; pf_set("view", "player");
        return 0;
    }
    st_add("player", "", "", 0, "the player alone");
    if (xrr_module_switch("cdjview", &on) >= 0) st_all("cdj view", "cdjview_layout", "cdj view ");
    if (xrr_module_switch("visualiser", &on) >= 0) st_all("vj view", "vj_picture", "vj view ");
    pf_say("PROFILE_BEGIN form=1 build=\"%s\" mods=on", XRR_BUILD);
    xrr_log("STUDIO every number of this profile is made up");
    st_on = 1; pf_set("view", "player");
    return 0;
}
void (pf_stop)(void) { if (st_on && st_parts) st_saves_end(PF_STOPPED); else if (st_on) st_end(PF_STOPPED); }
int (pf_busy)(void) { return st_on; }
void (pf_look)(struct pf_show *o)
{
    st_go();
    memset(&st_show, 0, sizeof st_show); st_show.part = PF_LOOKS; st_show.step = st_i + 1; st_show.steps = st_n; st_show.all_s = st_n * 2; st_show.done_s = st_i * 2;
    snprintf(st_show.what, sizeof st_show.what, "%s", st_step[!st_parts && st_i < st_n ? st_i : 0].text); *o = st_show;
}
int (pf_take)(struct pf_result *r, char **text) { if (!st_done) return 0; st_done = 0; *r = st_r; *text = st_text; st_text = NULL; return 1; }
