/* host_awake_test.c -- ExtendRR: host test of src/platform/awake.c: the player's screen saver and power off begin anew, its dimming, and
 * that nothing of it is touched when a word is another one.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The two managers are arrays here and their functions are ours; tests/harness_sleep.c has the way into the player's own.
 */
#include <sys/wait.h>
#include "host.h"
#include "../src/abi/rr108.h"
static uintptr_t t_ssm[32], t_pm[32]; static long t_now = 100000; static int t_sets[2], t_offs, t_stops, t_notes, t_msgs, t_permits = 1;
static uint32_t t_bad;                           /* this address holds another word */
static void *t_get_ssm(void) { return t_ssm; }
static void *t_get_pm(void) { return t_pm; }
static int64_t t_clock(void) { return t_now; }
static void t_set(void *o, int on) { (void)o; t_sets[on != 0]++; }
static void t_off(void *o) { (void)o; t_offs++; }
static void t_stop(void *t) { t_stops += (char *)t == (char *)t_ssm + SSM_TIMER; t_ssm[SSM_T_PERIOD / 8] = 0; }
static void t_notify(void *o) { t_notes += o == (void *)t_pm; if (t_permits) t_pm[PM_T_PERIOD / 8] = 1200000; }
static void *t_onmsg(void *mm, void *(*fn)(void *), void *arg) { (void)mm; t_msgs++; return fn(arg); }
static int t_own = 5, t_step, t_steps; static void t_shine(int n) { t_step = n; t_steps++; } static int t_setting(void) { return t_own; }
static void *t_mm = t_ssm;
#undef A_LIGHT
#undef A_LIGHT_SET
#define A_LIGHT ((uintptr_t)t_shine)
#define A_LIGHT_SET ((uintptr_t)t_setting)
#undef A_SSM_GET
#undef A_PM_GET
#undef A_JUCE_NOW
#undef A_SSM_SET
#undef A_SSM_OFF
#undef A_UT_STOP
#undef A_PM_NOTIFY
#undef A_MM_INSTANCE
#undef A_MM_CALLONMSG
#define A_SSM_GET ((uintptr_t)t_get_ssm)
#define A_PM_GET ((uintptr_t)t_get_pm)
#define A_JUCE_NOW ((uintptr_t)t_clock)
#define A_SSM_SET ((uintptr_t)t_set)
#define A_SSM_OFF ((uintptr_t)t_off)
#define A_UT_STOP ((uintptr_t)t_stop)
#define A_PM_NOTIFY ((uintptr_t)t_notify)
#define A_MM_INSTANCE ((uintptr_t)&t_mm)
#define A_MM_CALLONMSG ((uintptr_t)t_onmsg)
int rrp_peek(uint32_t at, void *out, size_t n)   /* the first words of the functions, the code table, or an object */
{
    static const uint32_t FN[][3] = { { A_SSM_GET, PMG_W0, PMG_W1 }, { A_PM_GET, PMG_W0, PMG_W1 }, { A_JUCE_NOW, JUCE_NOW_W0, JUCE_NOW_W1 }, { A_PM_NOTIFY, PMN_W0, PMN_W1 } }, W[][2] = { SSM_CODE, LIGHT_CODE };
    for (int i = 0; i < 4; i++) if (at == FN[i][0]) { uint32_t w[2] = { FN[i][1], at == t_bad ? 1 : FN[i][2] }; memcpy(out, w, n); return 0; }
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (at == W[i][0]) { *(uint32_t *)out = at == t_bad ? 1 : W[i][1]; return 0; }
    if (n == 1) *(uint8_t *)out = *(uint8_t *)at; else *(uint32_t *)out = *(uint32_t *)at;
    return 0;
}
#include "ask_here.h"
#include "../src/platform/awake.c"
static int dark(void)                            /* the same for the light alone */
{
    fflush(stdout); const pid_t p = fork(); int st = 0;
    if (!p) { t_bad = 0xfb36c; const int a = rrp_light(2), b = rrp_light(0); _exit(a == -1 && b == -1 && !t_steps && !t_msgs && h_nlog == 1 && strstr(h_log[0], "AWAKE_REFUSED 0xfb36c") && !rrp_saver_dim() ? 7 : 1); }
    waitpid(p, &st, 0); return WIFEXITED(st) && WEXITSTATUS(st) == 7;
}
static int refused(void)                         /* in a process of its own: what the code is like is looked at once */
{
    fflush(stdout); const pid_t p = fork(); int st = 0;
    if (!p) { t_bad = 0x2da7d0; const int a = rrp_saver_dim(), b = rrp_saver_wake(); _exit(a == -1 && b == -1 && !t_msgs && !t_sets[1] && !t_offs && h_nlog == 1 && strstr(h_log[0], "AWAKE_REFUSED 0x2da7d0") ? 7 : 1); }
    waitpid(p, &st, 0); return WIFEXITED(st) && WEXITSTATUS(st) == 7;
}
int main(void)
{
    struct rrp_saver s;
    t_ssm[0] = SSM_VPTR; t_pm[0] = PM_VPTR; t_ssm[SSM_T_START / 8] = 5000; t_ssm[SSM_T_PERIOD / 8] = 300000; ((uint8_t *)t_ssm)[SSM_CACHED] = 1;
    CHECK(dark(), "AW0 a word of the light is another one: refused, one line, and the dimming still works");
    CHECK(refused(), "AW1 a word of the dimming is another one: refused, one line, nothing called");
    CHECK(rrp_awake_anew(RRP_SAVER | RRP_STANDBY) == RRP_SAVER && t_ssm[SSM_T_START / 8] == 100000 && !t_pm[PM_T_START / 8], "AW2 the one that runs begins anew, the other one is left alone");
    t_now += 1000; CHECK(!rrp_awake_anew(RRP_STANDBY) && t_ssm[SSM_T_START / 8] == 100000, "AW3 only the one that is asked for");
    t_ssm[0]++; CHECK(!rrp_awake_anew(RRP_SAVER) && t_ssm[SSM_T_START / 8] == 100000 && rrp_saver_look(&s) == -1 && rrp_saver_dim() == -1 && !t_msgs, "AW4 an object of another kind: nothing is written, read or called"); t_ssm[0]--;
    t_bad = A_SSM_GET; CHECK(!rrp_awake_anew(RRP_SAVER) && rrp_saver_look(&s) == -1, "AW5 the way to it is another one: the same");
    t_bad = A_JUCE_NOW; CHECK(!rrp_awake_anew(RRP_SAVER), "AW6 the clock is another one: the same"); t_bad = 0;
    CHECK(!rrp_saver_look(&s) && s.runs && s.may, "AW7 it runs, and nobody says no"); ((uint8_t *)t_ssm)[SSM_CACHED] = 0; CHECK(!rrp_saver_look(&s) && !s.may, "AW8 somebody does");
    CHECK(!rrp_saver_dim() && t_stops == 1 && t_sets[1] == 1 && t_msgs == 1, "AW9 dimmed: the timer goes first, or no button would bring the light back; on the message thread");
    CHECK(!rrp_saver_dim() && t_stops == 1 && t_sets[1] == 2, "AW10 once more: there is no timer to stop"); CHECK(!rrp_saver_wake() && t_offs == 1 && t_msgs == 3, "AW11 and the player's own way back");
    CHECK(!rrp_kept_awake(), "AW12 nobody keeps it awake"); t_now += 1000; t_ssm[SSM_T_PERIOD / 8] = 300000; rrp_stay_awake(25000);
    CHECK(rrp_kept_awake() && t_ssm[SSM_T_START / 8] == (uint32_t)t_now, "AW13 somebody does: the player's begins anew, and ours waits"); later(24000); const int still = rrp_kept_awake(); later(1500); CHECK(still && !rrp_kept_awake(), "AW14 for as long as was said");
    CHECK(rrp_standby_begin() == 1 && t_notes == 1, "AW15 POWER MANAGEMENT: the time runs"); t_pm[PM_T_PERIOD / 8] = 0; t_permits = 0; CHECK(rrp_standby_begin() == 0, "AW16 the player does not permit it now");
    t_bad = A_PM_NOTIFY; CHECK(rrp_standby_begin() == -1 && t_notes == 2, "AW17 its code is another one: not called"); t_bad = 0; t_mm = NULL; CHECK(rrp_saver_dim() == -1 && rrp_standby_begin() == -1, "AW18 no message thread yet: nothing");
    t_mm = t_ssm; t_msgs = 0; CHECK(!rrp_light(2) && t_step == 2 && t_msgs == 1, "AW19 the light alone, on the message thread"); CHECK(!rrp_light(0) && t_step == 5, "AW20 0: as the setting says");
    t_own = 3; CHECK(!rrp_light(4) && t_step == 3 && !rrp_light(5) && t_step == 3 && !rrp_light(1) && t_step == 1, "AW21 never brighter than the setting"); t_steps = 0;
    CHECK(rrp_light(6) == -1 && rrp_light(-1) == -1, "AW22 no step: nothing"); t_own = 0; CHECK(rrp_light(2) == -1 && rrp_light(0) == -1, "AW23 the player has no setting yet: nothing"); t_own = 3; t_mm = NULL; CHECK(rrp_light(2) == -1 && !t_steps, "AW24 no message thread: nothing");
    RESULT();
}
