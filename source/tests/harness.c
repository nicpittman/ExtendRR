/* harness.c -- qemu-arm test bench for the ExtendRR library (GPL-3.0-or-later). Recreates, at rbp's exact
 * fixed addresses, everything rrfx_ui.so touches: engine-function stubs,
 * the MasterInnards and Mixer vtable slots, the UiObjectManager pointer chain,
 * the JUCE MessageManager. Then dlopen()s the real library and drives every
 * hook path, checking the exact engine-call sequence. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#include "../src/mods/colorfx/cfx_dsp.h"
#ifndef XRR_VER
#error "XRR_VER: build.sh passes -DXRR_VER=\"<XRR_VERSION>\""
#endif
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>
#include <dirent.h>
#include <errno.h>
#include <sys/statvfs.h>
/* Settings exactly as autoexec.sh delivers them (atomic replace). */
/* #bare: only the lines of a mode count, so each has just the modules it asks for (xrr_core.c; the loader takes out what is behind a #, so no stick can say
 * that). A text with "#as shipped" goes as it is: without its line a setting is then what we ship, as on a player */
static void SETCFG(const char *txt)
{
    FILE *f = fopen("/dev/shm/extendrr/config.tmp", "w"); fputs(txt, f);
    if (strstr(txt, "#as shipped")) { if (!strstr(txt, "menu_rows")) fputs("\nmenu_rows = on\n", f); fclose(f); rename("/dev/shm/extendrr/config.tmp", "/dev/shm/extendrr/config"); return; }
    if (!strstr(txt, "#bare\n")) fputs("\n#bare\n", f);
    if (!strstr(txt, "log_names")) fputs("\nlog_names = on\n", f);          /* the checks look for the made-up songs by name (host_logname_test.c has the codes) */
    if (!strstr(txt, "test_profile")) {              /* every test is there; the three modes: harness_testmode.c. The logs that come with it stay off, as in the modes before it */
        fputs("test_profile = developer\n", f);
        if (!strstr(txt, "debug")) fputs("debug = off\n", f);
        if (!strstr(txt, "cpu_log")) fputs("cpu_log = off\n", f);
        if (!strstr(txt, "log_usb")) fputs("log_usb = off\n", f);
    }
    if (!strstr(txt, "splash")) fputs("splash = off\n", f);   /* v1.0.0: the splash has its own mode */
    if (!strstr(txt, "tips")) fputs("tips = off\n", f);   /* their own mode, harness_tips.c */
    if (!strstr(txt, "menu_style")) fputs("menu_style = original\n", f);   /* the pixel checks */
    if (!strstr(txt, "menu_size")) fputs("menu_size = small\n", f);
    if (!strstr(txt, "view = ")) fputs("view = player\n", f);
    if (!strstr(txt, "list_foot")) fputs("list_foot = stock\n", f);
    if (!strstr(txt, "screen_keys")) fputs("screen_keys = stock\n", f);   /* the key rule has harness_keyrule.c; all others open the menu with SHIFT + MENU */
    if (!strstr(txt, "tag_list")) fputs("tag_list = up next\n", f);   /* TAG TRACK is UP NEXT in all but harness_taglist.c */
    if (!strstr(txt, "menu_rows")) fputs("menu_rows = on\n", f);   /* mk_row() below */
    fclose(f);
    rename("/dev/shm/extendrr/config.tmp", "/dev/shm/extendrr/config");
}

static char trace[8192];
static void T(const char *fmt, long a, long b)
{
    char x[128];
    snprintf(x, sizeof x, fmt, a, b);
    strcat(trace, x);
    strcat(trace, ";");
}

static int engine_type;
static char fake_dj[64];
static void *s_getinst(void) { return fake_dj; }
static void s_settype(void *d, int t) { engine_type = t; T("setType(%ld)", t, 0); }
static int  s_gettype(void *d) { return engine_type; }
static void s_maxmin(void *d, int t) { T("maxmin(%ld)", t, 0); }
static int  s_qvalid(void *d) { T("qvalid", 0, 0); return 1; }
static void s_setq(void *d, int q) { T("setQ(%ld)", q, 0); }
static int  s_getbpm(void *d) { return 1285; }
/* d24 fix round: PlayEngine::getQBpmForDisplay(ch, bool): deck 1 x100, deck 2 x10, else none */
static volatile int g_qbpm_tempo_flag = -1;
static unsigned s_qbpm(void *pe, int ch, int withtempo)
{ (void)pe; g_qbpm_tempo_flag = withtempo; return ch == 0 ? 12650u : ch == 1 ? 1740u : 0xffffffffu; }
static int  pct = -50;                     /* engine's Pitch default */
static int  s_getpct(void *d) { return pct; }
static void s_setpct(void *d, int v) { pct = v; T("setPct(%ld)", v, 0); }
static void s_setlevel(void *d, uint32_t bits) { T("setLevel(0x%lx)", (long)bits, 0); }
static int  s_orig_type(void *mi, int sw) { T("ORIG_type(%ld)", sw, 0); return 1; }
static int  s_orig_enable(void *mi, int sw) { T("ORIG_enable(%ld)", sw, 0); return 1; }
static int  s_orig_beat(void *mi, int dir) { T("ORIG_beat(%ld,code60=%ld)", dir, *(int *)((char *)mi + 60)); return 1; }
static int  s_orig_aec(void *mx, const void *k, int *x)
{   /* emulate stock: press -> 0x200e/0x200f, release -> 0 */
    const uint8_t *b = k; uint16_t id = b[8] | (b[9] << 8);
    if ((b[11] & 15) != 0) return 0;
    return id == 0x4491 ? 0x200e : id == 0x4492 ? 0x200f : 0;
}
static __thread int t_on_msg;                    /* only what is called through callOnMsg runs on the message thread (src/platform/msgask.c); the library's start does not (MEASURED: is_msg_thread=0) */
static int  s_ismsg(void *mm) { return t_on_msg > 0; }
static int  stat_refreshes;
static void s_fill_stat(void *mixer) { uint8_t *st = (uint8_t *)mixer + 184; st[10] = (uint8_t)*(int *)(*(char **)((char *)mixer + 0xa0) + 60); st[8] = *((uint8_t *)*(char **)((char *)mixer + 0xa0) + 68); stat_refreshes++; }
static int  s_updmaster(void *mx, int b) { s_fill_stat(mx); return 1; }
static void *s_getmaster(void *mx) { s_fill_stat(mx); return (char *)mx + 184; }
static void *s_getmthunk(void *ifc) { return s_getmaster((char *)ifc - 116); }
static volatile int g_msg_sleep_ms;           /* simulate a busy message thread */
static void *s_callonmsg(void *mm, void *(*fn)(void *), void *d) { T("callOnMsg", 0, 0); if (g_msg_sleep_ms) usleep(g_msg_sleep_ms * 1000); t_on_msg++; void *r = fn(d); t_on_msg--; return r; }

/* ---- Color FX: stock SoundColorFx::adjustParameter and AbstractEffector getters ---- */
typedef void (*vfn)(void *);
static void s_adjust(void *o, int which, uint32_t bits)
{
    float v; memcpy(&v, &bits, 4);
    if (v < 0) v = 0; if (v > 1) v = 1;
    uint32_t *vt = *(uint32_t **)o;
    if (which == 5) { memcpy((char *)o + 16, &v, 4); ((vfn)(uintptr_t)vt[8])(o); }
    if (which == 6) { memcpy((char *)o + 20, &v, 4); ((vfn)(uintptr_t)vt[9])(o); }
}
static int s_getsr(void *o) { return *(int *)((char *)o + 4); }
static int s_getns(void *o) { return *(int *)((char *)o + 12); }
static uint32_t s_getinv(void *o) { return *(uint32_t *)((char *)o + 8); }

/* ---- LEDs: fake uif::LedStat and stock ui::Mixer::checkLedStat ---- */
#define LS_STRIDE 4
static uint16_t ls_tbl[64 * LS_STRIDE];
static uint8_t  ls_recs[100 * 44];
static uint8_t  ls[24];
static long hms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }
static void ls_set(unsigned id, int state, int period)
{   /* like uif::LedStat::setLedState for channel 0: allocate, then setState */
    uint16_t *ix = &ls_tbl[LS_STRIDE * id];
    uint16_t *cnt = (uint16_t *)(ls + 4);
    if (!*ix) { *ix = ++*cnt; }
    uint8_t *r = ls_recs + (*ix - 1) * 44;
    *(uint32_t *)r = id; *(uint32_t *)(r + 4) = 0;       /* channel 0, as the stock helper */
    *(int *)(r + 16) = state; *(int *)(r + 28) = period; *(uint32_t *)(r + 32) = *(uint32_t *)ls;
}
static int s_checkled(void *mx, void *l)
{
    ls_set(41, 2, 250);                            /* D.ECHO selected: blink 250 */
    ls_set(42, 1, 0); ls_set(43, 1, 0); ls_set(38, 1, 0);
    ls_set(10, 1, 0);                              /* some other mixer LED */
    return 0;
}
static void led_refresh(void)
{   /* like uif::LedManager::refStates: clear, time, ask the Mixer via its vtable */
    memset(ls_tbl, 0, sizeof ls_tbl); memset(ls_recs, 0, sizeof ls_recs);
    *(uint16_t *)(ls + 4) = 0; *(uint32_t *)ls = (uint32_t)hms();
    *(uint32_t *)(ls + 8) = (uint32_t)(uintptr_t)ls_recs; *(uint16_t *)(ls + 12) = 59; *(uint16_t *)(ls + 14) = LS_STRIDE;
    *(uint32_t *)(ls + 16) = (uint32_t)(uintptr_t)ls_tbl;
    ((void (*)(void *, void *))(uintptr_t)(*(volatile uint32_t *)(uintptr_t)0x46d3d4))(0, ls);
}
static int led_state(unsigned id) { uint16_t ix = ls_tbl[LS_STRIDE * id]; return ix ? *(int *)(ls_recs + (ix - 1) * 44 + 16) : 0; }
static int led_period(unsigned id) { uint16_t ix = ls_tbl[LS_STRIDE * id]; return ix ? *(int *)(ls_recs + (ix - 1) * 44 + 28) : 0; }
static void led_wait_until(long t0, long at)
{   while (hms() - t0 < at) { led_refresh(); usleep(5000); } led_refresh(); }
static char led_str_buf[64];
static const char *led_str(void)
{   snprintf(led_str_buf, sizeof led_str_buf, "%d/%d %d/%d %d/%d %d/%d x%d",
             led_state(41), led_period(41), led_state(42), led_period(42),
             led_state(43), led_period(43), led_state(38), led_period(38), led_state(10));
    return led_str_buf; }

static int g_onkey_calls, g_mic_calls;
/* fake effect execute for fxeq: out = in + wet (or leave out alone) */
static float g_wet[2 * 1024]; static volatile int g_fx_nowrite; static volatile int g_fx_tail;
static void s_fx_exec(void *o, const float *in, float *out, int n)
{ (void)o; if (g_fx_nowrite) return; for (int i = 0; i < 2 * n; i++) out[i] = (g_fx_tail ? 0.f : in[i]) + g_wet[i]; }
/* fake BeatEffectManager::operateBeatEffect: execute the current object into
 * the manager's buffer, then track = music * G + buffer (G ramps to target) */
static float g_mbuf[2 * 1024];
static void s_operate(void *mgr, float *music, int n, int b)
{
    (void)b; char *m = (char *)mgr; void *obj = *(void **)(m + 8);
    typedef void (*xf)(void *, const float *, float *, int);
    ((xf)(uintptr_t)*(uint32_t *)(*(uint32_t *)obj + 8))(obj, music, g_mbuf, n);
    for (int i = 0; i < n; i++) {
        float G = *(float *)(m + 136);
        music[2 * i] = music[2 * i] * G + g_mbuf[2 * i]; music[2 * i + 1] = music[2 * i + 1] * G + g_mbuf[2 * i + 1];
        if (!m[156]) { int32_t *c = (int32_t *)(m + 144); *(float *)(m + 136) += *(float *)(m + 120);
            if (*c >= *(int32_t *)(m + 148)) { *(float *)(m + 136) = *(float *)(m + 128); m[156] = 1; } (*c)++; }
    }
}
/* fake key functions */
static const uint16_t k_classic[] = { 'A', 'b', 'm', 0 }, k_camelot[] = { '1', 'A', 0 };
static uint32_t s_gkn_rest(int k0, int style) { (void)k0; return (uint32_t)(uintptr_t)(style == 1 ? k_camelot : k_classic); }
static uint16_t k_dbobj[8] = { 'A', 'm', 0 };                 /* the database's UTF-16 key text */
static void k_set(const char *t) { int i = 0; for (; t[i]; i++) k_dbobj[i] = (uint8_t)t[i]; k_dbobj[i] = 0; }
static int s_dkn_c(int id, uint32_t *out) { (void)id; *out = (uint32_t)(uintptr_t)k_dbobj; return 0; }
static int u16eq(uint32_t p, const char *t) { const uint16_t *w = (const uint16_t *)(uintptr_t)p; int i = 0;
    for (; t[i]; i++) if (w[i] != (uint8_t)t[i]) return 0; return w[i] == 0; }
/* fake ui_PlayMode_Wave_SetUpData: records what reached it (s0 via aapcs-vfp) */
static volatile int w_calls; static volatile int w_a[4]; static volatile float w_zoom;
__attribute__((pcs("aapcs-vfp"))) static void s_wave(int d, int c, int f, int e, float z)
{ w_calls++; w_a[0] = d; w_a[1] = c; w_a[2] = f; w_a[3] = e; w_zoom = z; }
/* d27: fake DS_GR_UnlockWindow for the overview fill */
static volatile int g_unlocks; static void *volatile g_unlock_win;
static int s_unlock(void *w) { g_unlocks++; g_unlock_win = w; return 0; }
/* d23 PARAMETER: stock aux handlers and the engine getters */
static volatile int g_aux_sw_calls, g_aux_lvl_calls, g_aux_att = 1, g_aux_last_sw = -1;
static volatile float g_aux_trim = 0.8f, g_aux_last_lvl = -1;
static int s_auxsw(void *mi, int sw) { g_aux_sw_calls++; g_aux_last_sw = sw; g_aux_att = sw <= 2 ? sw : 1; return 1; }
static int s_auxlvl(void *mi, float v) { g_aux_lvl_calls++; g_aux_last_lvl = v; g_aux_trim = v; return 1; }
static int s_getauxatt(void *dj) { return g_aux_att; }
static float s_getdtrim(void *dj, int ch) { return ch == 3 ? g_aux_trim : -1.0f; }
static volatile int g_sp_calls, g_sp_mask; static volatile float g_sp_v[2] = { 0.5f, 0.5f };
static void s_setcfxparam(void *dj, int ch, float v) { g_sp_calls++; if (ch == 0 || ch == 1) { g_sp_v[ch] = v; g_sp_mask |= 1 << ch; } else g_sp_mask |= 0x100; }
static void s_mic(void *mi, uint32_t v) { (void)mi; (void)v; g_mic_calls++; }
static void (*volatile g_onkey_extra)(const uint8_t *key);   /* d30 step 6: the player's own key code (stemsctl) */
static int s_onkey(void *km, void *key) { (void)km; g_onkey_calls++; if (g_onkey_extra && key) g_onkey_extra((const uint8_t *)key); return 7; }
/* fake power manager: getPowerManager() reads holder+0x110 -> mgr, mgr+0x74 -> pm;
 * IPowerManager::onKey = the two stock words, then back to s_pmkey */
static volatile int g_pm_calls; static const void *volatile g_pm_key; static void *volatile g_pm_this;
static uint32_t g_pm_vt[8], g_pm_obj[64];
static int s_pmkey(void *pm, const void *key) { g_pm_calls++; g_pm_key = key; g_pm_this = pm; return 0; }

static void map_page(uintptr_t a);
static void stub(uintptr_t a, void *fn);
static void map_page(uintptr_t a)
{
    uintptr_t p = a & ~0xfffu;
    void *r = mmap((void *)p, 4096, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (r != (void *)p) { printf("MAP FAIL %lx\n", (long)p); exit(2); }
}
static void stub(uintptr_t a, void *fn)
{
    uint32_t *w = (uint32_t *)a;
    w[0] = 0xe51ff004u;               /* ldr pc, [pc, #-4] */
    w[1] = (uint32_t)(uintptr_t)fn;
    __builtin___clear_cache((char *)a, (char *)a + 8);
}
#define W32(a) (*(volatile uint32_t *)(uintptr_t)(a))
/* d24 step 6: slip reverse probe -- fake engine state for DjEngineIF slip / reverse calls */
static volatile int g_fslip[2], g_frev[2], g_fset_calls;
static void s_setslip(void *dj, int ch, int on) { (void)dj; g_fset_calls++; if (ch == 0 || ch == 1) g_fslip[ch] = on & 0xff ? 1 : 0; }
static int  s_isslipon(void *dj, int ch) { (void)dj; return ch == 0 || ch == 1 ? g_fslip[ch] : 0; }
static int  s_isslipping(void *dj, int ch) { (void)dj; return ch == 0 || ch == 1 ? g_fslip[ch] && g_frev[ch] : 0; }
static void s_setrev(void *dj, int ch, int on) { (void)dj; g_fset_calls++; if (ch == 0 || ch == 1) g_frev[ch] = on & 0xff ? 1 : 0; }
static int  s_getrev(void *dj, int ch) { (void)dj; return ch == 0 || ch == 1 ? g_frev[ch] : 0; }
static volatile int g_fvsa[2] = { 0, 0 }, g_fvsa_calls;
static void s_setvsa(void *dj, int ch, int v) { (void)dj; g_fvsa_calls++; if ((ch == 0 || ch == 1) && v >= 0 && v <= 255) g_fvsa[ch] = v; }
static int  s_getvsa(void *dj, int ch) { (void)dj; return ch == 0 || ch == 1 ? g_fvsa[ch] : 0; }
/* d27: vinyl brake mode flags per deck (constructor: touch 1, release 1) */
static volatile int g_fmode[2][2] = { { 1, 1 }, { 1, 1 } }, g_fmode_calls;
static void s_setvsamode(void *dj, int ch, int t, int r) { (void)dj; g_fmode_calls++; if (ch == 0 || ch == 1) { g_fmode[ch][0] = t & 0xff ? 1 : 0; g_fmode[ch][1] = r & 0xff ? 1 : 0; } }
static int  s_getvsatouch(void *dj, int ch) { (void)dj; return ch == 0 || ch == 1 ? g_fmode[ch][0] : 0; }
static int  s_getvsarel(void *dj, int ch) { (void)dj; return ch == 0 || ch == 1 ? g_fmode[ch][1] : 0; }
static void slip_engine(void)
{
    map_page(0x44000); map_page(0x48000); map_page(0x278000);
    stub(0x485cc, s_setslip); W32(0x485cc + 8) = 0xe59f6098u; W32(0x485cc + 12) = 0xe1a04002u;
    stub(0x44460, s_setrev);  W32(0x44460 + 8) = 0xe59f6098u; W32(0x44460 + 12) = 0xe1a04002u;
    stub(0x48684, s_isslipon);   W32(0x48684 + 8) = 0xe59f4090u; W32(0x48684 + 12) = 0xe5940000u;
    stub(0x48734, s_isslipping); W32(0x48734 + 8) = 0xe59f4090u; W32(0x48734 + 12) = 0xe5940000u;
    stub(0x44518, s_getrev);     W32(0x44518 + 8) = 0xe59f4090u; W32(0x44518 + 12) = 0xe5940000u;
    map_page(0x45000);                                           /* d26: vinyl speed adjust value */
    stub(0x455e8, s_setvsa);     W32(0x455e8 + 8) = 0xe59f6098u; W32(0x455e8 + 12) = 0xe1a04002u;
    stub(0x456a0, s_getvsa);     W32(0x456a0 + 8) = 0xe59f4090u; W32(0x456a0 + 12) = 0xe5940000u;
    stub(0x453c8, s_setvsamode); W32(0x453c8 + 8) = 0xe59f70a0u; W32(0x453c8 + 12) = 0xe1a04002u;   /* d27 */
    stub(0x45488, s_getvsatouch); W32(0x45488 + 8) = 0xe59f4090u; W32(0x45488 + 12) = 0xe5940000u;
    stub(0x45538, s_getvsarel);  W32(0x45538 + 8) = 0xe59f4090u; W32(0x45538 + 12) = 0xe5940000u;
    { static const float T[] = { 0.1f, 0.05f, 0.025f, 0.016666668f, 0.006666667f };   /* entries 12, 32, 48, 64, 96 */
      static const int I[] = { 12, 32, 48, 64, 96 };
      volatile float *t = (volatile float *)0x3ca090;
      for (int i = 0; i < 5; i++) t[I[i]] = T[i];
      W32(0x3ca090 + 128 * 4) = 0x3b46980cu; W32(0x3ca090 + 255 * 4) = 0x393d460eu; }
    map_page(0x1e2a000);                                         /* d27: deck load records (stTotalWk + 0x1610) */
    /* PlayerInnards::onKey_Vinyl: stock prologue, then count the call at 0x279000 and return 1 */
    static const uint32_t vin[9] = { 0xe92d4038, 0xe1a04000, 0xe59f3010, 0xe5932000, 0xe2822001, 0xe5832000,
                                     0xe3a00001, 0xe8bd8038, 0x00279000 };   /* counter on its own page: the hook makes this one read-only */
    memcpy((void *)0x2781ec, vin, sizeof vin); __builtin___clear_cache((char *)0x2781ec, (char *)0x2781ec + sizeof vin);
    map_page(0x279000); W32(0x279000) = 0;
    /* deck BPM for SLIP_REV_END */
    static uint32_t fpe[8]; fpe[3] = fpe[4] = (uint32_t)(uintptr_t)&fpe[6];
    W32(0x10d68b0) = (uint32_t)(uintptr_t)fpe;
    stub(0x5b51c, s_qbpm); W32(0x5b51c + 8) = 0xe3500000u; W32(0x5b51c + 12) = 0xe24dd014u;
}



/* d29 stems probe: a fake PcmReader::getStreamAt (stub at 0x3c41c) whose output encodes the
 * timeline position, two players with readers, and an OverCue-style bank on a fake stick */
#include <pthread.h>
#include <sys/prctl.h>
static volatile uint32_t g_stm_calls;
static int g_stm_noise;                     /* d30 step 5 (stemsbank): noise per pos, so the timing check can lock */
static inline int16_t stm_nz(uint32_t x)    /* a fixed noise sample per timeline frame */
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return (int16_t)((int16_t)(x & 0xffff) / 4);
}
static uint32_t s_stm_stream(void *self, uint32_t pos, float *out, uint32_t n)
{
    g_stm_calls++;
    for (uint32_t i = 0; i < n; i++) {
        float v = g_stm_noise ? (float)stm_nz(pos + i) / 32768.0f : (float)((pos + i) % 30000) / 32768.0f;
        out[2 * i] = v; out[2 * i + 1] = -v;
    }
    return n;
}
static uint32_t *g_stm_rd[2];               /* fake PcmReaders, full size (d30 step 7: the cue words at +0x42c170...) */
#define STM_RD_BYTES 0x1100000u
static char g_stm_path[2][256] = { "/media/usb1/Contents/x/T3_lame320.mp3", "/media/usb1/Contents/x/T1_wav44.wav" };
static void s_uiled(void *pl, void *ls);
static void stm_engine(int stock)
{
    map_page(0x3a7000); W32(0x3a7cd0) = stock ? 0x3c41cu : 0x3c420u;
    map_page(0x470000); W32(0x470f00) = 0x26e618; map_page(0x26e000); stub(0x26e618, s_uiled);   /* d30 step 6: ui::Player::checkLedStat */
    map_page(0x3c000); stub(0x3c41c, s_stm_stream);
    map_page(0x1e2a000);
    static uint32_t pe[8], players[2], pl[2][64];
    for (int d = 0; d < 2; d++) {
        if (!g_stm_rd[d]) g_stm_rd[d] = mmap(NULL, STM_RD_BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        players[d] = (uint32_t)(uintptr_t)pl[d];
        pl[d][0xc8 / 4] = (uint32_t)(uintptr_t)g_stm_rd[d];
        g_stm_rd[d][1] = (uint32_t)(uintptr_t)g_stm_path[d];     /* ReaderImpl: the path at +0 */
    }
    pe[3] = (uint32_t)(uintptr_t)&players[0]; pe[4] = (uint32_t)(uintptr_t)&players[2];
    W32(0x10d68b0) = (uint32_t)(uintptr_t)pe;
}
typedef uint32_t (*stm_fn)(void *, uint32_t, float *, uint32_t);
static float g_stm_out[2][4096 * 2];
/* play deck d from pos for frames, 512 per block, 3 calls per block as the time-stretch does */
static uint32_t stm_play(int d, uint32_t pos, uint32_t frames, int dir, unsigned us)
{
    stm_fn f = (stm_fn)(uintptr_t)W32(0x3a7cd0);
    for (uint32_t k = 0; k < frames; k += 512) {
        for (int c = 0; c < 3; c++) f(g_stm_rd[d], pos + c * 8, g_stm_out[d], 512);
        pos = dir > 0 ? pos + 512 : pos - 512;
        if (us) usleep(us);
    }
    return pos;
}
static volatile int g_stm_side_run, g_stm_bulk_run;
static void *stm_side(void *a)              /* a second caller, as AutoCue: few calls */
{
    stm_fn f = (stm_fn)(uintptr_t)W32(0x3a7cd0); float o[1024];
    prctl(PR_SET_NAME, "AutoCue", 0, 0, 0);
    while (g_stm_side_run) { f(g_stm_rd[0], 1000000, o, 512); usleep(20000); }
    return NULL;
}
static void *stm_mt(void *a)                /* the Master Tempo worker reads the deck (FGPR:N) */
{
    prctl(PR_SET_NAME, "FGPR:0", 0, 0, 0);                     /* long-lived on the unit: here ~13 s, two full 5 s windows */
    for (int i = 0; i < 160; i++) stm_play(0, 2000 + (i % 20) * 512 * 20, 512 * 20, 1, 4000);
    return NULL;
}
/* d30 run fix: a bulk reader far busier than the audio thread (the unit's cue buffering after a
 * load read ~35,000 calls/s from the track start); it must never be taken for the audio thread */
static void *stm_bulk(void *a)
{
    stm_fn f = (stm_fn)(uintptr_t)W32(0x3a7cd0); static float o[1024]; uint32_t pos = 0;
    prctl(PR_SET_NAME, "CueBuffer", 0, 0, 0);
    while (g_stm_bulk_run) { f(g_stm_rd[0], pos, o, 64); pos = (pos + 64) % 200000; usleep(150); }
    return NULL;
}
/* the bank: <media>/usb1/part/CDJMODS/stems/<b>/stems-sidecar-<role>.s16le.{pgz,wav} */
static int stm_bank(void)
{
    const char *base = "/dev/shm/extendrr/media/usb1/part/CDJMODS/stems";
    system("rm -rf /dev/shm/extendrr/media; mkdir -p /dev/shm/extendrr/media/usb1/part/CDJMODS/stems/aaaa0000aaaa0000 /dev/shm/extendrr/media/usb1/part/CDJMODS/stems/bbbb0000bbbb0000 /dev/shm/extendrr/media/usb1/part/CDJMODS/stems/cccc0000cccc0000");
    static int16_t pcm[32768 * 2];
    /* FLAC pages made by the host's ffmpeg, packed as OVPGZ004 (header, 48-byte entries) */
    enum { NP = 16 };
    static uint8_t page[NP][200000]; static uint32_t plen[NP];
    for (int p = 0; p < NP; p++) {
        for (int i = 0; i < 32768; i++) { int v = (int)(8000 * sin((p * 32768 + i) * 0.031) + 3000 * sin((p * 32768 + i) * 0.0013)); pcm[2 * i] = v; pcm[2 * i + 1] = -v; }
        FILE *o = fopen("/dev/shm/extendrr/sp_page.raw", "wb"); fwrite(pcm, 4, 32768, o); fclose(o);
        if (system("ffmpeg -loglevel error -y -f s16le -ar 44100 -ac 2 -i /dev/shm/extendrr/sp_page.raw -c:a flac /dev/shm/extendrr/sp_page.flac")) return -1;
        FILE *i = fopen("/dev/shm/extendrr/sp_page.flac", "rb"); plen[p] = (uint32_t)fread(page[p], 1, sizeof page[p], i); fclose(i);
    }
    static const char *R[6] = { "vocals-drums", "vocals-harmonics", "vocal", "drums", "harmonics", "full-mix" };
    for (int r = 0; r < 6; r++) {
        char f[200]; snprintf(f, sizeof f, "%s/aaaa0000aaaa0000/stems-sidecar-%s.s16le.pgz", base, R[r]);
        FILE *o = fopen(f, "wb"); uint8_t h[24] = "OVPGZ004"; uint64_t total = (uint64_t)NP * 131072;
        if (r < 2) { fputs("pair file, never timed", o); fclose(o); snprintf(f, sizeof f, "%s/bbbb0000bbbb0000/stems-sidecar-%s.s16le.wav", base, R[r]); o = fopen(f, "wb"); fputs("x", o); fclose(o); continue; }
        #define BE32(b, v) do { (b)[0] = (uint8_t)((v) >> 24); (b)[1] = (uint8_t)((v) >> 16); (b)[2] = (uint8_t)((v) >> 8); (b)[3] = (uint8_t)(v); } while (0)
        BE32(h + 8, 131072u); BE32(h + 12, (uint32_t)NP); BE32(h + 16, (uint32_t)(total >> 32)); BE32(h + 20, (uint32_t)total);
        fwrite(h, 1, 24, o);
        uint64_t off = 24 + 48 * NP;
        for (int p = 0; p < NP; p++) { uint8_t e[48] = {0}; BE32(e, (uint32_t)(off >> 32)); BE32(e + 4, (uint32_t)off); BE32(e + 8, plen[p]); BE32(e + 12, 131072u); fwrite(e, 1, 48, o); off += plen[p]; }
        for (int p = 0; p < NP; p++) fwrite(page[p], 1, plen[p], o);
        fclose(o);
        /* WAV bank: 44-byte header, 25 s */
        snprintf(f, sizeof f, "%s/bbbb0000bbbb0000/stems-sidecar-%s.s16le.wav", base, R[r]);
        o = fopen(f, "wb"); uint32_t data = 25u * 44100 * 4;
        uint8_t w[44] = { 'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0, 1,0, 2,0, 0x44,0xac,0,0, 0x10,0xb1,2,0, 4,0, 16,0, 'd','a','t','a' };
        uint32_t rs = data + 36; memcpy(w + 4, &rs, 4); memcpy(w + 40, &data, 4);
        fwrite(w, 1, 44, o);
        for (int k = 0; k < 25 * 44100 / 32768 + 1; k++) fwrite(pcm, 4, (k + 1) * 32768 <= 25 * 44100 ? 32768 : 25 * 44100 - k * 32768, o);
        fclose(o);
    }
    /* a bundle without the harmonics role: skipped */
    { char f[200]; snprintf(f, sizeof f, "%s/cccc0000cccc0000/stems-sidecar-vocal.s16le.wav", base); FILE *o = fopen(f, "wb"); fputs("x", o); fclose(o); }
    return 0;
}


/* d30 step 2: OverCue banks + index.json on a fake stick for the bank lookup (stemsbank mode) */
#include "../src/mods/stems/sha256.h"
#define SB_ROOT "/dev/shm/extendrr/media"
#define SB_STICK SB_ROOT "/usb1/sda1"
static void sb_hex(const uint8_t d[32], char o[65]) { for (int i = 0; i < 32; i++) sprintf(o + 2 * i, "%02x", d[i]); }
static const char *SB_ROLES[4] = { "vocal", "drums", "harmonics", "full-mix" };
/* FLAC-page role file (pages are dummy bytes: step 2 does not decode); returns the table SHA-256 */
static void sb_pgz(const char *dir, const char *role, const char *magic, uint32_t frames, char sha[65])
{
    char f[300]; snprintf(f, sizeof f, "%s/stems-sidecar-%s.s16le.pgz", dir, role);
    uint64_t total = (uint64_t)frames * 4; uint32_t np = (uint32_t)((total + 131071) / 131072);
    static uint8_t buf[24 + 48 * 64];
    memcpy(buf, magic, 8);
    BE32(buf + 8, 131072u); BE32(buf + 12, np); BE32(buf + 16, (uint32_t)(total >> 32)); BE32(buf + 20, (uint32_t)total);
    uint64_t off = 24 + 48 * np;
    for (uint32_t p = 0; p < np; p++) {
        uint8_t *e = buf + 24 + 48 * p; memset(e, 0, 48);
        uint32_t exp = p + 1 < np ? 131072u : (uint32_t)(total - 131072ull * p), len = 100 + p;
        BE32(e, (uint32_t)(off >> 32)); BE32(e + 4, (uint32_t)off); BE32(e + 8, len); BE32(e + 12, exp); e[16] = (uint8_t)p;
        off += len;
    }
    FILE *o = fopen(f, "wb"); fwrite(buf, 1, 24 + 48 * np, o);
    for (uint32_t p = 0; p < np; p++) { uint8_t pg[200]; memset(pg, (int)p, sizeof pg); fwrite(pg, 1, 100 + p, o); }
    fclose(o);
    uint8_t d[32]; stm_sha(buf, 24 + 48 * np, d); sb_hex(d, sha);
}
static void sb_wav(const char *dir, const char *role, uint32_t frames, long trunc, char sha[65])
{
    char f[300]; snprintf(f, sizeof f, "%s/stems-sidecar-%s.s16le.wav", dir, role);
    uint32_t data = frames * 4, rs = data + 36;
    uint8_t w[44] = { 'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0, 1,0, 2,0, 0x44,0xac,0,0, 0x10,0xb1,2,0, 4,0, 16,0, 'd','a','t','a' };
    memcpy(w + 4, &rs, 4); memcpy(w + 40, &data, 4);
    FILE *o = fopen(f, "wb"); fwrite(w, 1, 44, o); fclose(o);
    if (truncate(f, 44 + (long)data - trunc)) {}
    uint8_t d[32]; stm_sha(w, 44, d); sb_hex(d, sha);
}
/* one bundle: fmt 'F' FLAC (OVPGZ004), '3' OVPGZ003, 'W' WAV, 'T' WAV with a short drums file, 'M' FLAC without drums */
static char g_sb_sha[8][4][65];
static void sb_bundle(int k, const char *name, char fmt, uint32_t frames)
{
    char dir[200]; snprintf(dir, sizeof dir, SB_STICK "/CDJMODS/stems/%s", name);
    char cmd[260]; snprintf(cmd, sizeof cmd, "mkdir -p '%s'", dir); system(cmd);
    for (int r = 0; r < 4; r++) {
        if (fmt == 'W' || fmt == 'T') sb_wav(dir, SB_ROLES[r], frames, fmt == 'T' && r == 1 ? 4 : 0, g_sb_sha[k][r]);
        else if (!(fmt == 'M' && r == 1)) sb_pgz(dir, SB_ROLES[r], fmt == '3' ? "OVPGZ003" : "OVPGZ004", frames, g_sb_sha[k][r]);
        else strcpy(g_sb_sha[k][r], g_sb_sha[k][0]);
    }
}
#define SB_A 0   /* aaaa…  FLAC 15 pages + 1000 frames (shared by 980 and 981) */
#define SB_B 1   /* bbbb…  WAV 300000 frames */
#define SB_D 2   /* dddd…  OVPGZ003 */
#define SB_E 3   /* eeee…  FLAC, drums missing */
#define SB_F 4   /* ffff…  WAV, drums file 4 bytes short */
static const uint32_t SB_FR_A = 15 * 32768 + 1000, SB_FR_B = 300000;
/* one tracks entry; sha_from: which bundle's hashes; extra = more JSON members (or "") */
static int sb_entry(char *o, size_t n, uint32_t id, const char *bundle, const char *fpath, uint32_t frames, int sha_from, const char *extra, int bad_hash)
{
    int w = snprintf(o, n, "    \"%u\": {\"bundle\": \"%s\", \"file_path\": \"%s\", \"frames\": %u, \"three_part\": 1, \"page_bytes\": 131072%s",
                     id, bundle, fpath, frames, extra);
    static const char *K[4] = { "vocal", "drums", "harmonics", "full_mix" };
    for (int r = 0; r < 4; r++) {
        char h[65]; strcpy(h, g_sb_sha[sha_from][r]);
        if (bad_hash && r == 2) h[10] = h[10] == '0' ? '1' : '0';
        w += snprintf(o + w, n - (size_t)w, ", \"%s_sha256\": \"%064d\", \"%s_page_table_sha256\": \"%s\"", K[r], 0, K[r], h);
    }
    w += snprintf(o + w, n - (size_t)w, ", \"source\": {\"x\": [1, 2.5e3, true, null, \"a\\\"b\"]}}");
    return w;
}
/* the index; variant 0 = good, 1 = broken JSON, 2 = wrong schema, 3 = track 980 twice */
static void sb_index(int variant)
{
    static char j[65536]; int w = 0;
    w += snprintf(j + w, sizeof j - w, "{\n  \"schema\": \"%s\",\n  \"keyed_by\": \"export.pdb\",\n  \"updated\": \"2026-11-18T23:00:00Z\",\n  \"tracks\": {\n",
                  variant == 2 ? "overcue-index/2" : "overcue-index/1");
    #define SBE(...) do { w += sb_entry(j + w, sizeof j - w, __VA_ARGS__); w += snprintf(j + w, sizeof j - w, ",\n"); } while (0)
    SBE(980, "aaaaaaaaaaaaaaaa", "/Contents/x/T2_flac44.flac", SB_FR_A, SB_A, "", 0);
    SBE(981, "aaaaaaaaaaaaaaaa", "/Contents/x/T1_wav44.wav", SB_FR_A, SB_A, "", 0);
    SBE(982, "bbbbbbbbbbbbbbbb", "/Contents/x/T4_wav48.wav", SB_FR_B, SB_B, "", 0);
    SBE(983, "bbbbbbbbbbbbbbbb", "/Contents/x/other.mp3", SB_FR_B, SB_B, "", 0);
    SBE(984, "bbbbbbbbbbbbbbbb", "\\/Contents\\/J\\u00f6han \\\"q\\\" \\ud83c\\udfb5\\/T3.mp3", SB_FR_B, SB_B, "", 0);
    SBE(985, "../../../../etc", "/Contents/x/T5.m4a", SB_FR_B, SB_B, "", 0);
    SBE(986, "aaaaaaaaaaaaaaaa", "/Contents/x/T6.flac", SB_FR_A, SB_A, "", 1);
    SBE(987, "dddddddddddddddd", "/Contents/x/T7.flac", SB_FR_A, SB_D, "", 0);
    SBE(988, "eeeeeeeeeeeeeeee", "/Contents/x/T8.flac", SB_FR_A, SB_E, "", 0);
    SBE(989, "aaaaaaaaaaaaaaaa", "/Contents/x/T9.flac", SB_FR_A + 1, SB_A, "", 0);
    SBE(991, "ffffffffffffffff", "/Contents/x/T11.wav", SB_FR_B, SB_F, "", 0);
    SBE(992, "aaaaaaaaaaaaaaaa", "/Contents/x/T12.flac", SB_FR_A, SB_A, ", \"frames\": 5", 0);
    SBE(994, "aaaaaaaaaaaaaaaa", "/Contents/x/T14.flac", SB_FR_A, SB_A, ", \"sample_rate\": 96000, \"page_codec\": \"flac-96k\"", 0);
    SBE(995, "aaaaaaaaaaaaaaaa", "/Contents/x/T15.flac", SB_FR_A, SB_A, ", \"sample_rate\": 44100, \"page_codec\": \"wav-44k1\"", 0);
    SBE(996, "aaaaaaaaaaaaaaaa", "/Contents/x/T16.flac", SB_FR_A, SB_A, ", \"sample_rate\": 44100, \"page_codec\": \"flac-44k1\", \"preparation_profile\": \"cdj2000-44k1/1\"", 0);
    if (variant == 3) SBE(980, "aaaaaaaaaaaaaaaa", "/Contents/x/T2_flac44.flac", SB_FR_A, SB_A, "", 0);
    w += sb_entry(j + w, sizeof j - w, 993, "AAAAAAAAAAAAAAAA", "/Contents/x/T13.flac", SB_FR_A, SB_A, "", 0);
    w += snprintf(j + w, sizeof j - w, "\n  },\n  \"tracks_onelibrary\": {}\n}\n");
    if (variant == 1) j[w - 4] = ' ';                      /* drop the last closing brace of tracks */
    FILE *o = fopen(SB_STICK "/CDJMODS/index.json", "wb"); fwrite(j, 1, (size_t)w, o); fclose(o);
}
static void sb_build(void)
{
    system("rm -rf " SB_ROOT "; mkdir -p " SB_STICK "/CDJMODS/stems " SB_ROOT "/usb2/sdb1/Contents");
    sb_bundle(SB_A, "aaaaaaaaaaaaaaaa", 'F', SB_FR_A);
    sb_bundle(SB_B, "bbbbbbbbbbbbbbbb", 'W', SB_FR_B);
    sb_bundle(SB_D, "dddddddddddddddd", '3', SB_FR_A);
    sb_bundle(SB_E, "eeeeeeeeeeeeeeee", 'M', SB_FR_A);
    sb_bundle(SB_F, "ffffffffffffffff", 'T', SB_FR_B);
    /* d30 step 5: bank bbbb's full mix = the fake player's noise at RR pos = frame + 4 (the 48k
     * WAV's predicted shift); vocal / drums / harmonics stay silent */
    {
        FILE *o = fopen(SB_STICK "/CDJMODS/stems/bbbbbbbbbbbbbbbb/stems-sidecar-full-mix.s16le.wav", "r+b");
        static int16_t pcm[300000 * 2];                       /* SB_FR_B frames */
        for (uint32_t i = 0; i < SB_FR_B; i++) { pcm[2 * i] = stm_nz(i + 4); pcm[2 * i + 1] = (int16_t)-pcm[2 * i]; }
        fseek(o, 44, SEEK_SET); fwrite(pcm, 4, SB_FR_B, o); fclose(o);
    }
    sb_index(0);
    /* d30 step 4: the source files' heads (the shift is predicted from the file kind at load) */
    system("mkdir -p " SB_STICK "/Contents/x");
    static const uint8_t wav44[44] = { 'R','I','F','F', 36,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0, 1,0, 2,0, 0x44,0xac,0,0, 0x10,0xb1,2,0, 4,0, 16,0, 'd','a','t','a', 0,0,0,0 };
    uint8_t wav48[44]; memcpy(wav48, wav44, 44); wav48[24] = 0x80; wav48[25] = 0xbb;
    uint8_t fl[42] = { 'f','L','a','C', 0x80, 0, 0, 34 }; fl[8 + 10] = 0x0a; fl[8 + 11] = 0xc4; fl[8 + 12] = 0x42;
    FILE *o = fopen(SB_STICK "/Contents/x/T1_wav44.wav", "wb"); fwrite(wav44, 1, 44, o); fclose(o);
    o = fopen(SB_STICK "/Contents/x/T4_wav48.wav", "wb"); fwrite(wav48, 1, 44, o); fclose(o);
    o = fopen(SB_STICK "/Contents/x/T2_flac44.flac", "wb"); fwrite(fl, 1, 42, o); fclose(o);
}

/* drive the MODS menu through the patched onKey slot (beatx / keys modes) */
static uint8_t mk_kb[40];
static void mk_key(unsigned id, unsigned ch, unsigned op, int d)
{
    typedef int (*okf)(void *, void *);
    memset(mk_kb, 0, sizeof mk_kb); mk_kb[8] = id & 0xff; mk_kb[9] = id >> 8; mk_kb[10] = (uint8_t)ch; mk_kb[11] = (uint8_t)op;
    memcpy(mk_kb + 12, &d, 4); ((okf)(uintptr_t)*(volatile uint32_t *)(uintptr_t)0x4771d4)((void *)0x1234, mk_kb);
}
static void mk_push(void) { mk_key(0x4206, 0, 0, 0); mk_key(0x4206, 0, 2, 0); usleep(60000); }
static void mk_turn(int d) { mk_key(0x4206, 1, 4, d); usleep(30000); }
#include "harness_rows.c"                                      /* the MODS menu by the names of its rows: mk_open, mk_row, mk_choose, mk_shut */

/* ---- FLAC bench (d14): fake juce stream over a file, fake fileOpen / DBSA / WAV dtors ---- */
#include <sys/stat.h>
#include <fcntl.h>
typedef struct { uint32_t vt; int fd; int64_t len; } fstream;
static int64_t fs_len(fstream *s) { return s->len; }
static int fs_read(fstream *s, void *b, int n) { int r = (int)read(s->fd, b, n); return r < 0 ? 0 : r; }
static int fs_set(fstream *s, int64_t p) { return lseek(s->fd, (off_t)p, SEEK_SET) == (off_t)p; }
static uint32_t *fs_vt = (uint32_t *)(uintptr_t)0x3a7778;
static volatile int g_wav_d1, g_wav_d0, g_fs_d0;
static void fs_delete(fstream *s) { close(s->fd); free(s); __atomic_add_fetch(&g_fs_d0, 1, __ATOMIC_SEQ_CST); }
static void s_wav_stream_delete(void *o)
{
    fstream **slot = (fstream **)((char *)o + 4);
    fstream *s = *slot;
    *slot = NULL;
    if (s) fs_delete(s);
}
static void s_wav_d1(void *o) { s_wav_stream_delete(o); g_wav_d1++; }
static void s_wav_d0(void *o) { s_wav_stream_delete(o); g_wav_d0++; }
/* AbstractFileReader::fileOpen stand-in: open the stream at +4, call analyze (vtable entry 2) */
static int s_fileopen(void *rd, const void *track)
{
    fstream *s = calloc(1, sizeof *s);
    s->fd = open((const char *)track, O_RDONLY); if (s->fd < 0) { free(s); return -2; }
    struct stat st; fstat(s->fd, &st); s->len = st.st_size; s->vt = (uint32_t)(uintptr_t)fs_vt;
    *(uint32_t *)((char *)rd + 4) = (uint32_t)(uintptr_t)s;
    typedef int (*an)(void *, const void *);
    int ok = ((an)(uintptr_t)(*(uint32_t **)rd)[2])(rd, (const char *)track + 816);
    if (!ok) s_wav_stream_delete(rd);
    return ok ? 0 : -1;
}
static int s_wav_analyze(void *rd, const void *v) { (void)rd; (void)v; return 1; }
static int s_dbsa(void *a, const uint16_t *n) { (void)a; (void)n; return -1; }
/* folder-browse parser stand-ins: the WAV parser fails on anything not RIFF; vfs over FILE* */
static int s_wav_parse(void *ctx, uint8_t *info) { (void)ctx; (void)info; return -1; }
static int s_vread(void *buf, int size, int count, void *f, void *c) { (void)c; return (int)fread(buf, (size_t)size, (size_t)count, (FILE *)f); }
static int s_vseek(void *f, long off, int wh, void *c) { (void)c; return fseek((FILE *)f, off, wh ? SEEK_CUR : SEEK_SET); }
static int s_vlen(void *f, uint32_t *len, void *c) { (void)c; long p = ftell((FILE *)f); fseek((FILE *)f, 0, SEEK_END); *len = (uint32_t)ftell((FILE *)f); fseek((FILE *)f, p, SEEK_SET); return 0; }
static int u16is(const uint8_t *p, const char *utf8_expect_ascii_or_e_umlaut)
{   /* compares UTF-16LE text with a test string where "\xe4" means U+00E4 */
    const uint8_t *e = (const uint8_t *)utf8_expect_ascii_or_e_umlaut; int i = 0;
    for (; e[i]; i++) if (p[2*i] != e[i] || p[2*i+1] != 0) return 0;
    return p[2*i] == 0 && p[2*i+1] == 0;
}
static int s_ew(const char *s, const char *suf)
{ size_t a = strlen(s), b = strlen(suf); return a >= b && !strcasecmp(s + a - b, suf); }

#include "harness_pdb.c"                                       /* the bench export.pdb (moved out in d35) */

static int fails;
static void expect(const char *what, const char *want)
{
    int ok = strcmp(trace, want) == 0;
    printf("%s %-34s got: %s\n", ok ? "PASS" : "FAIL", what, trace);
    if (!ok) { printf("     want: %s\n", want); fails++; }
    trace[0] = 0;
}


/* ---- d18b: fake fb1 driver for bench mode "fb1" ----
 * The i.MX "DISP3 FG" plane as the RR shows it at boot (d18 hardware log):
 * smem 460,800, 240x320, virtual 240x960, RGB565. Like the real driver (d16
 * probe: 800x308 -> 492,800, 800x480 -> 768,000) it grows smem when a bigger
 * mode is set, unless ffb_noalloc. The library's ioctl() binds here (the
 * harness exports only this symbol); every other fd goes to the real syscall. */
#include <linux/fb.h>
#include <linux/ioctl.h>
#include <stdarg.h>
#include <sys/syscall.h>
#define FAKEFB1 "/dev/shm/extendrr/fakefb1"
struct ffb_pos { uint16_t x, y; };
struct ffb_alpha { int enable; int alpha; };
static struct fb_var_screeninfo ffb_var; static struct fb_fix_screeninfo ffb_fix;
static volatile int ffb_hang; static ino_t ffb_ino; static int ffb_noalloc, ffb_blank = FB_BLANK_POWERDOWN, ffb_alpha = -1, ffb_x = -1, ffb_y = -1, ffb_puts, ffb_darks, ffb_odd;      /* odd: planes whose width the display unit may not take (display.c, PLANE_STEP) */
static void (*ffb_note)(int lit);                /* somebody lights it, or makes it dark (harness_pairs.c) */
static void ffb_init(void)
{
    memset(&ffb_var, 0, sizeof ffb_var); memset(&ffb_fix, 0, sizeof ffb_fix);
    ffb_var.xres = 240; ffb_var.yres = 320; ffb_var.xres_virtual = 240; ffb_var.yres_virtual = 960; ffb_var.bits_per_pixel = 16;
    strcpy(ffb_fix.id, "DISP3 FG"); ffb_fix.smem_len = 460800; ffb_fix.line_length = 480;
    int fd = open(FAKEFB1, O_RDWR | O_CREAT | O_TRUNC, 0644); ftruncate(fd, ffb_fix.smem_len);
    struct stat st; fstat(fd, &st); ffb_ino = st.st_ino; close(fd);
}
static int ffb_key, ffb_nokey;
int ioctl(int fd, unsigned long req, ...)
{
    va_list ap; va_start(ap, req); void *arg = va_arg(ap, void *); va_end(ap);
    struct stat st;
    if (ffb_ino && fstat(fd, &st) == 0 && st.st_ino == ffb_ino) {
        if (req == FBIOGET_VSCREENINFO) { memcpy(arg, &ffb_var, sizeof ffb_var); return 0; }
        if (req == FBIOGET_FSCREENINFO) { memcpy(arg, &ffb_fix, sizeof ffb_fix); return 0; }
        if (req == FBIOPUT_VSCREENINFO) {
            const struct fb_var_screeninfo *n = arg; ffb_puts++;
            if (n->xres % 8) { ffb_odd++; printf("FAIL a plane of %u x %u: the display unit reads in steps of 8 pixels\n", n->xres, n->yres); fflush(stdout); }
            unsigned line = n->xres_virtual * n->bits_per_pixel / 8, need = line * n->yres_virtual;
            if (need > ffb_fix.smem_len && !ffb_noalloc) { ffb_fix.smem_len = need; truncate(FAKEFB1, need); }
            ffb_var = *n; ffb_fix.line_length = line;
            return 0;
        }
        if (req == FBIOBLANK) { ffb_blank = (int)(intptr_t)arg; ffb_darks += arg != 0; if (ffb_note) ffb_note(!arg); while (ffb_hang && !arg) usleep(5000); return 0; }
        if (req == _IOWR('F', 0x24, struct ffb_pos)) { const struct ffb_pos *q = arg; ffb_x = q->x; ffb_y = q->y; return 0; }
        if (req == _IOW('F', 0x22, struct ffb_alpha)) { if (ffb_nokey) { errno = ENOTTY; return -1; } ffb_key = ((const struct ffb_alpha *)arg)->enable; return 0; }          /* the see-through colour: always 0 */
        if (req == _IOW('F', 0x21, struct ffb_alpha)) { const struct ffb_alpha *q = arg; ffb_alpha = q->enable ? q->alpha : -1; return 0; }
        errno = ENOTTY; return -1;
    }
    return syscall(SYS_ioctl, fd, req, arg);
}

/* d20 shell mode: count / find log lines (basic grep) */
static int shell_count(const char *pat)
{
    char cmd[300]; snprintf(cmd, sizeof cmd, "grep -c -- '%s' /dev/shm/extendrr/extendrr.log", pat);
    FILE *f = popen(cmd, "r"); int n = 0;
    if (f) { if (fscanf(f, "%d", &n) != 1) n = 0; pclose(f); }
    return n;
}
static int shell_log(const char *pat) { return shell_count(pat) > 0; }
/* a thread of this process named so (prctl PR_SET_NAME; qemu passes it to the host); its tid or 0 */
static long thread_named(const char *name)
{
    DIR *d = opendir("/proc/self/task"); struct dirent *e; long tid = 0;
    while (d && (e = readdir(d)) && !tid) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        char p[96], c[32] = ""; snprintf(p, sizeof p, "/proc/self/task/%s/comm", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(c, sizeof c, f)) { c[strcspn(c, "\n")] = 0; if (!strcmp(c, name)) tid = strtol(e->d_name, NULL, 10); }
        fclose(f);
    }
    if (d) closedir(d);
    return tid;
}
/* d22: one rekordbox analysis folder (DAT with PPTH, 2EX with PWV7) for track tp */
static void write_anlz(const char *dir, const char *tp, int C)
{
    char cmd[600], path[600]; snprintf(cmd, sizeof cmd, "mkdir -p '%s'", dir); system(cmd);
    #define BEW(p, v) do { (p)[0] = (uint8_t)((v) >> 24); (p)[1] = (uint8_t)((v) >> 16); (p)[2] = (uint8_t)((v) >> 8); (p)[3] = (uint8_t)(v); } while (0)
    int L = (int)strlen(tp) + 1; uint8_t f[1024] = {0}; int n = 28 + 16 + 2 * L;
    memcpy(f, "PMAI", 4); BEW(f + 4, 28); BEW(f + 8, n);
    memcpy(f + 28, "PPTH", 4); BEW(f + 32, 16); BEW(f + 36, 16 + 2 * L); BEW(f + 40, 2 * L);
    for (int i = 0; i < L; i++) { f[44 + 2 * i] = 0; f[45 + 2 * i] = (uint8_t)tp[i]; }
    snprintf(path, sizeof path, "%s/ANLZ0000.DAT", dir); FILE *o = fopen(path, "wb"); fwrite(f, 1, n, o); fclose(o);
    size_t gn = 28 + 24 + 3 * (size_t)C; uint8_t *g = calloc(1, gn);
    memcpy(g, "PMAI", 4); BEW(g + 4, 28); BEW(g + 8, gn);
    memcpy(g + 28, "PWV7", 4); BEW(g + 32, 24); BEW(g + 36, 24 + 3 * C); BEW(g + 40, 3); BEW(g + 44, C);
    for (int i = 0; i < C; i++) { g[52 + 3 * i] = 60; g[53 + 3 * i] = 40; g[54 + 3 * i] = 20; }
    snprintf(path, sizeof path, "%s/ANLZ0000.2EX", dir); o = fopen(path, "wb"); fwrite(g, 1, gn, o); fclose(o); free(g);
}

/* a thread's allowed cores from the host's /proc (the bench's view of sched_setaffinity), by the player's numbers: harness_deckwrap.c has the pair */
static int dw_cpu(int which);
static int cpus_allowed(int tid, char *out, size_t n)
{
    char p[64], b[4096]; snprintf(p, sizeof p, "/proc/self/task/%d/status", tid);
    out[0] = 0; FILE *f = fopen(p, "r"); if (!f) return 0;
    size_t k = fread(b, 1, sizeof b - 1, f); fclose(f); b[k] = 0;
    char *q = strstr(b, "Cpus_allowed_list:"); if (!q) return 0;
    q += 18; while (*q == ' ' || *q == '\t') q++;
    size_t i = 0; while (q[i] && q[i] != '\n' && i + 1 < n) { out[i] = q[i]; i++; } out[i] = 0;
    if (dw_cpu(1) >= 0) for (int c = 0; c < 2; c++) { char one[12]; snprintf(one, sizeof one, "%d", dw_cpu(c)); if (!strcmp(out, one)) { snprintf(out, n, "%d", c); break; } }
    return 1;
}

/* d28: free Beat FX time -- fake Beat FX engine state (time / button / percent / quantize) */
static volatile int g_ft_time = 500, g_ft_min = 1, g_ft_max = 4000, g_ft_btn = 5, g_ft_pct = 50, g_ft_pmin = 1, g_ft_pmax = 100;
static volatile int g_ft_q = 1, g_ft_set = 0, g_ft_btn_apply = -1, g_ft_btn_calls, g_ft_gray_calls;
static const int FT_T[12] = { 31, 62, 125, 250, 375, 500, 1000, 2000, 4000, 8000, 16000, 32000 };   /* 120 BPM */
static int  s_ft_gettime(void *d) { (void)d; return g_ft_time; }
static int  s_ft_settime(void *d, int v) { (void)d; g_ft_time = v; g_ft_set++; return 0; }
static int  s_ft_maxt(void *d) { (void)d; return g_ft_max; }
static int  s_ft_mint(void *d) { (void)d; return g_ft_min; }
static int  s_ft_getbtn(void *d) { (void)d; return g_ft_btn; }
static int  s_ft_setbtn(void *d, int b, int apply) { (void)d; g_ft_btn_calls++; g_ft_btn = b; g_ft_btn_apply = apply & 0xff; if (apply & 0xff) g_ft_time = FT_T[b]; return 0; }
static int  s_ft_getpct(void *d) { (void)d; return g_ft_pct; }
static int  s_ft_setpct(void *d, int v) { (void)d; g_ft_pct = v; return 0; }
static int  s_ft_maxp(void *d) { (void)d; return g_ft_pmax; }
static int  s_ft_minp(void *d) { (void)d; return g_ft_pmin; }
static int  s_ft_setq(void *d, int q) { (void)d; g_ft_q = q & 0xff; return 0; }
static int  s_ft_isq(void *d) { (void)d; return g_ft_q; }
static int  s_ft_gray(void *mi, long ms, long step)
{
    (void)step; g_ft_gray_calls++;
    int best = 0; for (int i = 1; i < 12; i++) if (labs(FT_T[i] - ms) < labs(FT_T[best] - ms)) best = i;
    ((uint8_t *)mi)[70] = FT_T[best] != ms;
    return best;
}
static void fxtime_engine(void)
{
    map_page(0x2c2000);
    #define FTS(a, f, w2, w3) do { stub(a, f); W32((a) + 8) = (w2); W32((a) + 12) = (w3); } while (0)
    FTS(0x4a898, s_ft_settime, 0xe59f4090u, 0xe5940000u); FTS(0x4aff8, s_ft_setpct, 0xe59f4090u, 0xe5940000u);
    FTS(0x4b350, s_ft_setq, 0xe59f4090u, 0xe5940000u);    FTS(0x4ad48, s_ft_setbtn, 0xe59f6098u, 0xe1a04002u);
    FTS(0x4a948, s_ft_gettime, 0xe5940000u, 0xe3500000u); FTS(0x4aa98, s_ft_maxt, 0xe5940000u, 0xe3500000u);
    FTS(0x4ab40, s_ft_mint, 0xe5940000u, 0xe3500000u);    FTS(0x4ae00, s_ft_getbtn, 0xe5940000u, 0xe3500000u);
    FTS(0x4b0a8, s_ft_getpct, 0xe5940000u, 0xe3500000u);  FTS(0x4b150, s_ft_maxp, 0xe5940000u, 0xe3500000u);
    FTS(0x4b1f8, s_ft_minp, 0xe5940000u, 0xe3500000u);    FTS(0x4b400, s_ft_isq, 0xe5940000u, 0xe3500000u);
    FTS(0x2c255c, s_ft_gray, 0xe59f849cu, 0xe24dd00cu);
}

static void SETKEY(const char *key, const char *val);         /* harness_live.c */
static int live_stems(void), live_jump(void), live_playhead(void), live_mixer(uint32_t *mi, uint32_t hi, uint32_t ml);
#include "harness_stemsctl.c"                                  /* d30 step 6 (stemsctl) */
#include "harness_stemscue.c"                                  /* d30 step 7 (stemsbank: the cue pages) */
#include "harness_stemsmix.c"
#include "harness_prof.c"                                      /* d34: watch-only frame and audio probe */
#include "harness_headroom.c"                                  /* how much is left */
#include "harness_screen.c"                                    /* d31: playhead LEFT, refresh rate */
#include "harness_jump.c"                                      /* d35: beat jump page 3 */
#include "harness_keys.c"                                      /* d36: decks and the KEY category follow the notation */
#include "harness_cdjview.c"                                   /* CDJ View, and who owns fb1 */
#include "harness_joglog.c"                                     /* how a wheel slows down after the hand let go */
#include "harness_jogadjust.c"                                  /* jog_adjust (uses the wheel of harness_joglog.c) */
#include "harness_jogmenu.c"                                    /* its row and page in the menu */
#include "harness_telemetry.c"                                  /* writes down what the DJ does; after harness_cdjview.c, whose player it uses */
#include "harness_terminal.c"
#include "harness_pmwatch.c"                                    /* d42: read-only standby diagnostic */
#include "harness_phrases.c"
#include "harness_sections.c"
#include "harness_autoplay.c"
#include "harness_acue.c"
#include "harness_fixes.c"                                      /* the stability fixes after v1.1.0 */
#include "harness_visual.c"                                    /* the visualiser */
#include "harness_arcade.c"                                    /* RR Arcade */
#include "harness_demo.c"                                      /* demo mode */
#include "harness_bfxeq.c"                                     /* a part of beatx */
#include "harness_shift.c"                                     /* SHIFT held, SHIFT + turn */
#include "harness_asleep.c"                                     /* ExtendRR asleep: the watcher, then the library */
#include "harness_home.c"                                      /* back to the decks */
#include "harness_both.c"
#include "harness_rest.c"
#include "harness_screenrest.c"
#include "harness_tips.c"
#include "harness_observe.c"                                   /* observe with everything else on */
#include "harness_decktest.c"                                   /* the silent test of decks 3 and 4 */
#include "harness_fullcheck.c"
#include "harness_lookinside.c"
#include "harness_preflight.c"
#include "harness_trackmem.c"
#include "harness_testpage.c"                                   /* the Tests page and the profile */
#include "harness_monitor.c"
#include "harness_deckdemo.c"                                   /* 3 and 4 decks on the screen */
#include "harness_mixer.c"                                      /* d40: channel EQ, Beat FX on MIC / AUX, mic peaks */
#include "harness_live.c"                                      /* settings changed while running: each mode's pause */
#include "harness_menu.c"                                      /* the INFO key, Save log */
#include "harness_tempo.c"                                      /* custom tempo ranges */
#include "harness_mixes.c"                                     /* the browser's list BEST MATCHES */
#include "harness_practice.c"                                  /* beatmatch practice */
#include "harness_setlist.c"                                    /* the set list and the set clock */
#include "harness_bars.c"                                       /* bar numbers on the player's waveforms */
#include "harness_launch.c"                            /* launch on the bar */
#include "harness_glide.c"                             /* tempo glide */
#include "harness_padlights.c"                         /* the pad light show */
#include "harness_views.c"
#include "harness_riser.c"                                      /* a mic EQ knob as a noise wash into the master */
#include "harness_reverbrest.c"                                 /* the player's Reverb rests once it has rung out: with the riser's stand-ins */
#include "harness_fx.c"                                         /* the FX page */
#include "harness_fxchain.c"                                    /* two effects in a row on it */
#include "harness_lizard.c"                                     /* SHIFT + INFO plays a recording into the master */
#include "harness_clip.c"                                       /* films from the stick, Rickroll */
#include "harness_pickup.c"                                     /* the borrowed knobs, src/core/pickup.h */
#include "harness_knobs.c"                                      /* both knobs change their use while the player runs */
#include "harness_brwstems.c"                                  /* d30 step 10 (d): the stems mark in the MODS browser */                                  /* d30 step 10 (stemsbank: the mix checks) */
#include "harness_upnext.c"                                    /* UP NEXT: TAG TRACK, SHIFT + TAG LIST, BROWSE */
#include "harness_songlist.c"                                  /* the song list's search and keys, the player's own list */
#include "harness_galaxy.c"                                    /* GALAXY: the stick as a map in the song list */
#include "harness_taglist.c"                                   /* its TAG LIST: tagged, saved, there again */
#include "harness_pagelights.c"                                /* the lamps of the top row and of the sources, on the same sticks */
#include "harness_deckc.c"                                     /* deck C */
#include "harness_groove.c"                                    /* the groovebox, on deck C's player */
#include "harness_stemspage.c"                                 /* the STEMS page: stemsctl's player, the groovebox's screen */
#include "harness_trim.c"                                      /* a song's own correction, on the same stand-ins */
#include "harness_catch.c"
#include "harness_playerset.c"                                 /* the page Player settings */
#include "harness_keep.c"
#include "harness_movies.c"                                     /* long films; beside Song rescue too, so after harness_keep.c */
#include "harness_listen.c"
#include "harness_guard.c"                             /* tempo slider guard */
#include "harness_fade.c"                              /* automix: its fade */
#include "harness_autoview.c"                          /* automix: its window over our views */
#include "harness_automix.c"
#include "harness_byhand.c"                            /* automix: a LOAD by hand while it loads */
#include "harness_fast_load.c"                         /* Fast load: the pauses of a deck's reader */
#include "harness_mtlight.c"                           /* Light Master Tempo refuses another program */
#include "harness_autosync.c"                          /* automix: SYNC holds an old tempo */
#include "harness_deckgive.c"                          /* deck C: its song goes on on deck 2 */
#include "harness_radio.c"                             /* RR Radio */
#include "harness_songs.c"                             /* the tests keep their songs going */
#include "harness_left.c"                              /* the time that is left, and every end */
#include "harness_gfxtest.c"                           /* the player's screen and its graphics chip */
#include "harness_chip.c"                              /* the graphics chip copies VJ View to the screen */
#include "harness_doom.c"                              /* DoomRR in the arcade */
#include "harness_injaudit.c"                          /* the injector audit: it only reads */
#include "harness_warn.c"
#include "harness_songstart.c"                         /* where a song stands after LOAD */
#include "harness_gate.c"                              /* gate cue, hot cue protection */
#include "harness_samples.c"                           /* the sample pad */
#include "harness_last.c"                              /* safety_* */
#include "harness_splash.c"                                    /* the start animation */
#include "harness_sleep.c"                                     /* Auto screen off */
#include "harness_screenfall.c"                                /* a screen of ours fails while the player's rests */
#include "harness_leaveout.c"
#include "harness_testmode.c"
#include "harness_start.c"
#include "harness_setups.c"                             /* the profiles */
#include "harness_keyrule.c"
#include "harness_onepress.c"                           /* one BACK is one thing */

#include "harness_buttons.c"
#include "harness_savings.c"                            /* the player's work that is left out, beside all of that */
#include "harness_pairs.c"                              /* everything with everything else */
static void odd_end(void) { if (ffb_odd) { printf("FAIL %d planes of a width that is no multiple of 8\n", ffb_odd); _exit(1); } }      /* in every mode */
int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "";
    setvbuf(stdout, NULL, _IONBF, 0); atexit(odd_end);
    uintptr_t pages[] = { 0x29000, 0x4a000, 0x4b000, 0x247000, 0x2be000, 0x2bf000, 0x2c0000,
                          0x343000, 0x34a000, 0x46d000, 0x248000, 0x477000, 0x1872000, 0x1876000,
                          0x6b000, 0x9e000, 0x10d6000, 0x2ef000, 0x16e1000, 0x2c4000, 0x2c5000, 0x1f4000,
                          0x171a000, 0x1e32000, 0x1e51000,
                          0x3c3000, 0x3c4000, 0x3c5000, 0x3ca000, 0x3d2000, 0x3d3000, 0x6d000, 0x6e000, 0x70000, 0x71000,
                          0x98000, 0x99000, 0x9d000, 0x9f000, 0xa0000, 0xff000, 0x11c000, 0x49000, 0x4c000, 0x2bd000,
                          0x5b000 /* d24 fix round: PlayEngine::getQBpmForDisplay */ };
    for (unsigned i = 0; i < sizeof pages / sizeof *pages; i++) map_page(pages[i]);
    map_page(0x243000); map_page(0x28d000);
    map_page(0x4d000); stub(0x4d144, s_rs_getvalid); stub(0x4a698, s_rs_getsel); W32(0x4a6a0) = 0xe5940000; W32(0x4a6a4) = 0xe3500000;   /* riser: the same whenever fxeq is on */
    { static const uint32_t get[5] = { 0xe3023d70, 0xe3403187, 0xe5933110, 0xe5930074, 0xe12fff1e };   /* holder+0x110 -> +0x74 */
      memcpy((void *)0x28d2e8, get, sizeof get); __builtin___clear_cache((char *)0x28d2e8, (char *)0x28d2e8 + sizeof get);
      uint32_t key[5] = { 0xe92d4038, 0xe1a04000, 0xe8bd4038, 0xe51ff004, (uint32_t)(uintptr_t)s_pmkey };   /* push; mov r4, r0; pop; -> s_pmkey */
      memcpy((void *)0x24318c, key, sizeof key); __builtin___clear_cache((char *)0x24318c, (char *)0x24318c + sizeof key);
      g_pm_vt[3] = 0x24318c; g_pm_obj[0] = (uint32_t)(uintptr_t)g_pm_vt; }
    stub(0x29ed8, s_getinst); stub(0x4a740, s_settype); stub(0x4a7f0, s_gettype);
    stub(0x4b2a0, s_maxmin); stub(0x4b4d4, s_qvalid); stub(0x4b350, s_setq);
    stub(0x4ac98, s_setlevel); stub(0x4b4cc, s_getbpm); stub(0x2bfa34, s_orig_type); stub(0x2bedfc, s_orig_enable);
    stub(0x2be414, s_auxsw); stub(0x2bdf7c, s_auxlvl); stub(0x4c680, s_getauxatt); stub(0x49960, s_getdtrim); stub(0x4b7b0, s_setcfxparam);
    stub(0x2c0c10, s_orig_beat); stub(0x2475d0, s_orig_aec); stub(0x343414, s_ismsg);
    stub(0x34a930, s_callonmsg); stub(0x4b0a8, s_getpct); stub(0x4aff8, s_setpct);
    stub(0x247a50, s_updmaster); stub(0x247a1c, s_getmaster); stub(0x247a14, s_getmthunk);
    stub(0x248264, s_checkled); stub(0x2ef118, s_onkey); stub(0x2c504c, s_mic); stub(0x2c4e6c, s_mic); stub(0x2c4f5c, s_mic); stub(0x2c5134, s_mic); stub(0x9e208, s_adjust); stub(0x6bf18, s_getsr); stub(0x6bf20, s_getns); stub(0x6bf28, s_getinv);
    /* vtable slots hold the stock function addresses */
    W32(0x4777f8 + 52) = 0x2bfa34; W32(0x4777f8 + 56) = 0x2bedfc; W32(0x4777f8 + 64) = 0x2c0c10;
    W32(0x4777f8 + 84) = 0x2be414; W32(0x4777f8 + 88) = 0x2bdf7c;
    W32(0x4771d4) = 0x2ef118; W32(0x477960) = 0x2c504c; W32(0x477964) = 0x2c4e6c; W32(0x477968) = 0x2c4f5c; W32(0x47795c) = 0x2c5134; W32(0x46d3d4) = 0x248264; W32(0x46d3dc) = 0x2475d0; W32(0x46d3cc) = 0x247a50; W32(0x46d3f4) = 0x247a1c; W32(0x46d438) = 0x247a14;
    /* object chain: holder+0x110 -> mgr; mgr+0xe4 -> mixer; mixer+0xa0 -> mi */
    static uint32_t mgr[128], mixer[128], mi[128], mm[32];
    W32(0x1872d70 + 0x110) = (uint32_t)(uintptr_t)mgr;
    mgr[0x74 / 4] = (uint32_t)(uintptr_t)g_pm_obj;              /* the power manager */
    mgr[0xe4 / 4] = (uint32_t)(uintptr_t)mixer;
    mixer[0xa0 / 4] = (uint32_t)(uintptr_t)mi;
    mi[0] = 0x4777f8; mi[60 / 4] = 3; /* stock: switch at REVERB */ ((uint8_t *)mi)[68] = 0;
    mi[236 / 4] = 1; float lv = 0.5f; memcpy(&mi[228 / 4], &lv, 4);
    W32(0x18764cc) = (uint32_t)(uintptr_t)mm;
    mkdir("/dev/shm/extendrr", 0700);
    unlink("/dev/shm/extendrr/extendrr.log"); unlink("/dev/shm/extendrr/rrfx_req");
    SETCFG("rrfx = on\n");                         /* what autoexec.sh writes from ExtendRR.txt */
    /* Color FX: MixerEngine -> vector of 2 InputChannels, each with 5 stock objects */
    static const uint32_t SV[5] = { 0x3d2ff8, 0x3d2ad8, 0x3d2b78, 0x3d29c8, 0x3d3060 };
    /* real engine order: MixerChannel CH1, CH2, then Mic, Aux, Usb (all have Color FX slots) */
    static const uint32_t CV[5] = { 0x3c9410, 0x3c9410, 0x3c9348, 0x3c5978, 0x3c9500 };
    static uint32_t me[8], vec[8], ic[5][64], so[5][5][40];
    W32(0x10d6500) = (uint32_t)(uintptr_t)me;
    me[0] = (uint32_t)(uintptr_t)&vec[0]; me[1] = (uint32_t)(uintptr_t)&vec[5];
    for (int c = 0; c < 5; c++) {
        vec[c] = (uint32_t)(uintptr_t)ic[c];
        ic[c][0] = CV[c]; ic[c][20 / 4] = c < 2 ? c : 2 + c;
        for (int k = 0; k < 5; k++) {
            float h = 0.5f, inv = 1.0f / 44100;
            so[c][k][0] = SV[k]; so[c][k][1] = 44100; memcpy(&so[c][k][2], &inv, 4); so[c][k][3] = 960;
            memcpy(&so[c][k][4], &h, 4); memcpy(&so[c][k][5], &h, 4); so[c][k][6] = 1;
            ic[c][(44 + 4 * k) / 4] = (uint32_t)(uintptr_t)so[c][k];
        }
        ic[c][40 / 4] = ic[c][44 / 4];                 /* Off active */
    }

#define SLOT(c, k) (ic[c][(44 + 4 * (k)) / 4])
#define STOCK(c, k) ((uint32_t)(uintptr_t)so[c][k])
    /* ---- independence modes (separate runs: the library loads once per process) ---- */
    if (mode[0]) {
        fails = 0;                                       /* the global: the included checks (harness_stems*.c) count too */
        if (!strncmp(mode, "sleep", 5)) return sleep_mode(mode + 5);      /* harness_sleep.c */
        if (!strcmp(mode, "screenrest_falls")) return screenfall_mode();
        if (!strncmp(mode, "screenrest", 10)) return screenrest_mode(mode + 10);      /* before the next line, which takes all that begin with screen */
        if (!strncmp(mode, "screen", 6)) return screen_mode(mode);       /* d31 (harness_screen.c) */
        if (!strcmp(mode, "jogadjust_menu")) return jogadjust_menu_mode();
        if (!strncmp(mode, "jogadjust", 9)) return jogadjust_mode(mode);  /* (harness_jogadjust.c) */
        if (!strncmp(mode, "joglog", 6)) return joglog_mode(mode);        /* (harness_joglog.c) */
        if (!strncmp(mode, "telemetry", 9)) return telemetry_mode(mode); /* (harness_telemetry.c) */
        if (!strcmp(mode, "sections")) return sections_mode(mode); /* (harness_sections.c) */
        if (!strncmp(mode, "pmwatch", 7)) return pmwatch_mode(mode);      /* d42 (harness_pmwatch.c) */
        if (!strncmp(mode, "setlist", 7)) return setlist_mode(mode);     /* (harness_setlist.c) */
        if (!strcmp(mode, "stems_led_refused")) return fix_mode(mode);    /* (harness_fixes.c) */
        if (!strncmp(mode, "tempo", 5)) return tempo_mode(mode);          /* (harness_tempo.c) */
        if (!strncmp(mode, "headroom", 8)) return headroom_mode(mode);   /* (harness_headroom.c) */
        if (!strncmp(mode, "pagelights", 10)) return pl_mode(mode + 10);
        if (!strncmp(mode, "bars", 4)) return bars_mode(mode);            /* (harness_bars.c) */
        if (!strncmp(mode, "gate", 4)) return gate_mode(mode);
        if (!strncmp(mode, "protect", 7)) return protect_mode(mode);
        if (!strncmp(mode, "launch", 6)) return launch_mode(mode);   /* (harness_launch.c) */
        if (!strncmp(mode, "radio", 5)) return radio_mode(mode);   /* (harness_radio.c) */
        if (!strncmp(mode, "listen", 6)) return listen_mode(mode);
        if (!strncmp(mode, "keep", 4) && (!mode[4] || mode[4] == '_')) return keep_mode(mode);
        if (!strncmp(mode, "tguard", 6)) return guard_mode(mode);
        if (!strncmp(mode, "fade", 4)) return fade_mode(mode);
        if (!strcmp(mode, "automix_byhand")) return byhand_mode();   /* (harness_byhand.c) */
        if (!strncmp(mode, "fast_load", 9)) return fast_load_mode(!!strstr(mode, "refused"));         /* (harness_fast_load.c) */
        if (!strcmp(mode, "mtlight_refused")) return mtlight_mode();         /* (harness_mtlight.c) */
        if (!strncmp(mode, "automix_sync", 12)) return autosync_mode(mode);   /* (harness_autosync.c) */
        if (!strncmp(mode, "automix", 7)) return automix_mode(mode);
        if (!strncmp(mode, "warn", 4)) return warn_mode(mode);
        if (!strncmp(mode, "glide", 5)) return glide_mode(mode);   /* (harness_glide.c) */
        if (!strncmp(mode, "padlights", 9)) return padlights_mode(mode);   /* (harness_padlights.c) */
        if (!strncmp(mode, "autoplay", 8)) return autoplay_mode(mode);
        if (!strncmp(mode, "acue", 4)) return acue_mode(mode);
        if (!strncmp(mode, "songstart", 9)) return songstart_mode(mode);
        if (!strncmp(mode, "playerset", 9)) return playerset_mode(mode);
        if (!strncmp(mode, "leaveout", 8)) return leaveout_mode(mode);
        if (!strcmp(mode, "testmode")) return testmode_mode();
        if (!strcmp(mode, "setups")) return setups_mode();
        if (!strncmp(mode, "start", 5)) return start_mode(mode + 5);
        if (!strcmp(mode, "keyrule")) return keyrule_mode();
        if (!strcmp(mode, "onepress")) return onepress_mode();
        if (!strcmp(mode, "onepress_fx")) return onepress_fx_mode();
        if (!strcmp(mode, "soundguard")) return soundguard_mode();
        if (!strcmp(mode, "prof")) return prof_mode();                    /* d34 (harness_prof.c) */
        if (!strncmp(mode, "practice", 8)) return practice_mode(mode);   /* (harness_practice.c) */
        if (!strncmp(mode, "jump", 4)) return jump_mode(mode);           /* d35 (harness_jump.c) */
        if (!strncmp(mode, "cdjview", 7)) return cdjview_mode(mode);     /* harness_cdjview.c */
        if (!strncmp(mode, "views", 5)) return views_mode(mode);
        if (!strncmp(mode, "visual", 6)) return visual_mode(mode);       /* (harness_visual.c) */
        if (!strncmp(mode, "arcade_doom", 11)) return arcade_doom_mode(!strcmp(mode, "arcade_doom_play"));      /* harness_doom.c */
        if (!strcmp(mode, "arcade")) return arcade_mode();               /* (harness_arcade.c) */
        if (!strncmp(mode, "safety_", 7)) return last_mode(mode);
        if (!strcmp(mode, "demo")) return demo_mode();                   /* (harness_demo.c) */
        if (!strncmp(mode, "home", 4)) return home_mode(mode[4] != 0);
        if (!strcmp(mode, "both")) return both_mode();
        if (!strncmp(mode, "splash_", 7)) return splash_mode(mode);       /* (harness_splash.c) */
        if (!strncmp(mode, "pairs", 5)) return pairs_mode(mode);
        if (!strcmp(mode, "buttons")) return buttons_mode();
        if (!strncmp(mode, "rest", 4)) return rest_mode(mode[4] != 0);
        if (!strncmp(mode, "asleep", 6)) return asleep_mode(mode);       /* (harness_asleep.c) */
        if (!strcmp(mode, "shift")) return shift_mode();                 /* (harness_shift.c) */
        if (!strncmp(mode, "tips", 4)) return tips_mode(mode);
        if (!strcmp(mode, "observe_release")) return observe_release_mode();   /* (harness_observe.c) */
        if (!strcmp(mode, "deckdemo")) return deckdemo_mode();
        if (!strncmp(mode, "decktest", 8)) return decktest_mode(mode);    /* (harness_decktest.c) */
        if (!strncmp(mode, "fullcheck", 9)) return fullcheck_mode(mode);
        if (!strncmp(mode, "look_inside", 11)) return look_inside_mode(mode);
        if (!strncmp(mode, "preflight", 9)) return preflight_mode(mode);
        if (!strncmp(mode, "trackmem", 8)) return trackmem_mode(mode);
        if (!strncmp(mode, "terminal", 8)) return terminal_mode(mode);
        if (!strncmp(mode, "testpage", 8)) return testpage_mode(mode);
        if (!strncmp(mode, "testsongs", 9)) return testsongs_mode(mode);
        if (!strncmp(mode, "gfxtest", 7)) return gfxtest_mode(mode);
        if (!strncmp(mode, "vjchip", 6)) return vjchip_mode(mode);
        if (!strcmp(mode, "injaudit")) return injaudit_mode();
        if (!strcmp(mode, "testleft") || !strcmp(mode, "testends")) return left_modes(mode);
        if (!strncmp(mode, "monitor", 7)) return monitor_mode(mode);
        if (!strncmp(mode, "deckc", 5)) return deckc_mode(mode);
        if (!strncmp(mode, "groove", 6)) return groove_mode(mode);
        if (!strncmp(mode, "trim", 4)) return trim_mode(mode);
        if (!strncmp(mode, "catch", 5)) return cc_mode(mode);
        if (!strncmp(mode, "deckgive", 8)) return deckgive_mode(mode);
        if (!strcmp(mode, "keys_deck") || !strcmp(mode, "keys_live_off")) return keys_deck_mode(mode);   /* d36 (harness_keys.c) */
        if (!strncmp(mode, "mixes", 5)) return mixes_mode(mode);
        if (!strncmp(mode, "songlist", 8)) return songlist_mode(mode);
        if (!strncmp(mode, "galaxy", 6)) return galaxy_mode(mode);
        if (!strncmp(mode, "taglist", 7)) return taglist_mode(mode);
#define MCHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
        static const uint32_t SL[7] = { 0x4777f8 + 52, 0x4777f8 + 56, 0x4777f8 + 64, 0x46d3dc, 0x46d3cc, 0x46d3f4, 0x46d438 };
        static const uint32_t OR[7] = { 0x2bfa34, 0x2bedfc, 0x2c0c10, 0x2475d0, 0x247a50, 0x247a1c, 0x247a14 };
        if (!strcmp(mode, "observe")) {
            static uint32_t fake_dfb[64], fake_layer[64];
            for (int i = 0; i < 64; i++) { fake_dfb[i] = 0xdf000000u + i; fake_layer[i] = 0x1a000000u + i; }
            W32(0x16e1c54) = (uint32_t)(uintptr_t)fake_dfb; W32(0x16e1c58) = 2; W32(0x16e1c60) = 1;
            W32(0x16e1bb4) = (uint32_t)(uintptr_t)fake_layer; W32(0x16e13f8 + 36 * 3) = 0x11223344;
            SETCFG("rrfx = on\nobserve = on\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            MCHECK(W32(0x4771d4) != 0x2ef118, "O1 KeyManager::onKey slot patched");
            typedef int (*okf)(void *, void *);
            okf ok = (okf)(uintptr_t)W32(0x4771d4);
            uint8_t key[40] = {0}; uint32_t kvp = 0x47abcd; memcpy(key, &kvp, 4);
            key[8] = 0x34; key[9] = 0x12; key[10] = 1; key[11] = 0; key[32] = 5;
            int r1 = ok(0, key), r2 = ok(0, key);
            key[11] = 2; int r3 = ok(0, key);
            MCHECK(r1 == 7 && r2 == 7 && r3 == 7 && g_onkey_calls == 3, "O2 stock onKey called every time, result passed through");
            usleep(700000);
            MCHECK(system("grep -c 'OBS_KEY id=0x1234 ch=1 op=0 ' /dev/shm/extendrr/extendrr.log | grep -qx 1") == 0 &&
                   system("grep -q 'OBS_KEY id=0x1234 ch=1 op=2 ' /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q 'OBS_KEYCLASS vptr=0x47abcd' /dev/shm/extendrr/extendrr.log") == 0,
                   "O3 keys logged, repeat within 150 ms suppressed, key class logged once");
            MCHECK(system("grep -q 'OBS_SCREEN DS s_dfb=0x' /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q 'layers=2 .*layer_idx=1' /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q 'OBS_SURF\\[03\\] +000: 11223344' /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q 'OBS_IF_DS_DFB +000: df000000 df000001' /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q 'OBS_IF_LAYER0_W0 +000: 1a000000' /dev/shm/extendrr/extendrr.log") == 0,
                   "O4 screen globals, surfaces in use and interface tables dumped");
            MCHECK(system("grep -q 'OBS_SCREEN ui::DirectFbIf s_dfb=0x0' /dev/shm/extendrr/extendrr.log") == 0,
                   "O5 null pointers reported, not followed");
            typedef void (*mf)(void *, uint32_t);
            float h = 0.25f; uint32_t hb; memcpy(&hb, &h, 4);
            ((mf)(uintptr_t)W32(0x477960))(0, hb); ((mf)(uintptr_t)W32(0x477964))(0, hb);
            ((mf)(uintptr_t)W32(0x477968))(0, hb); ((mf)(uintptr_t)W32(0x47795c))(0, 2);
            MCHECK(g_mic_calls == 4 && system("grep -q 'OBS_MIC trim(level)=0.250' /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q 'OBS_MIC switch mode=2' /dev/shm/extendrr/extendrr.log") == 0, "O7 mic knobs + switch: stock called, values logged");
            { int c0 = g_onkey_calls;
              for (int i = 0; i < 10; i++) { key[8] = 0x06; key[9] = 0x42; key[10] = 0; key[11] = i & 1 ? 2 : 0; ok(0, key); }
              MCHECK(g_onkey_calls == c0 + 10, "O8 observe never holds a key back (menu closed): 10 keys -> 10 stock calls"); }
            for (int i = 0; i < 60; i++) { ((mf)(uintptr_t)W32(0x477964))(0, hb); usleep(2000); }
            usleep(200000); ((mf)(uintptr_t)W32(0x477964))(0, hb);
            MCHECK(system("test $(grep -c 'OBS_MIC eq_hi' /dev/shm/extendrr/extendrr.log) -le 4") == 0 &&
                   system("grep -q 'OBS_MIC eq_hi=0.250 (+' /dev/shm/extendrr/extendrr.log") == 0,
                   "O9 mic EQ turned fast (61 calls): at most every 150 ms logged, skipped count noted");
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            system("grep OBS_ /dev/shm/extendrr/extendrr.log | head -30");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "banks")) {
            /* fake engine step, like operateSoundColorFx + switchNextSoundColorFx:
             * running type != selected type -> the selected slot becomes active,
             * gets the old COLOR and is initialized (our objects only). */
            #define ENGINE_STEP(c) do { \
                if (ic[c][16] != ic[c][17]) { \
                    uint32_t *old_ = (uint32_t *)(uintptr_t)ic[c][10]; \
                    uint32_t *nw_ = (uint32_t *)(uintptr_t)ic[c][(44 + 4 * ic[c][17]) / 4]; \
                    ic[c][16] = ic[c][17]; nw_[4] = old_[4]; nw_[5] = old_[5]; \
                    uint32_t vp_ = nw_[0]; int stock_ = 0; \
                    for (int q_ = 0; q_ < 5; q_++) if (vp_ == SV[q_]) stock_ = 1; \
                    if (!stock_) ((vfn)(uintptr_t)((uint32_t *)(uintptr_t)vp_)[7])(nw_); \
                    ic[c][10] = (uint32_t)(uintptr_t)nw_; } } while (0)
            #define SELECT(t) do { ic[0][17] = (t); ic[1][17] = (t); ENGINE_STEP(0); ENGINE_STEP(1); } while (0)
            #define OURS(p) ({ uint32_t p_ = (p); int st_ = 0; for (int c_ = 0; c_ < 2; c_++) for (int q_ = 0; q_ < 5; q_++) if (p_ == STOCK(c_, q_)) st_ = 1; !st_; })
            #define KIND(p) (((uint32_t *)(uintptr_t)(p))[8])
            typedef int (*af)(void *, const void *, int *);
            uint8_t key[40] = {0}; int x = 0;
            #define HOLD(lo, hi, ms) do { key[8] = (lo); key[9] = 0x50; key[10] = 1; key[11] = 0; \
                af a_ = (af)(uintptr_t)W32(0x46d3dc); a_(0, key, &x); long h0_ = hms(); led_wait_until(h0_, (ms)); \
                key[11] = 2; a_(0, key, &x); } while (0)
            SETCFG("rrfx = on\ncolorfx = stock\ncolorfx_bank2 = crush pitch, sweep noise\ncolorfx_bank3 = sweep pitch\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            { int same = 1; for (int c = 0; c < 2; c++) for (int k = 0; k < 5; k++) if (SLOT(c, k) != STOCK(c, k)) same = 0;
              MCHECK(same && W32(0x46d3d4) != 0x248264 && system("grep -q CFX_BANKS_READY /dev/shm/extendrr/extendrr.log") == 0,
                     "B1 bank 1 = stock: slots stock; key + LED hooks in, banks ready"); }
            SELECT(4);                                   /* press PITCH: stock Pitch runs */
            MCHECK(ic[0][10] == STOCK(0, 4) && ic[1][10] == STOCK(1, 4), "B2 PITCH pressed: stock Pitch running on both decks");
            { float c7 = 0.8f; memcpy(&so[0][4][4], &c7, 4); }   /* deck 1 COLOR knob turned */
            HOLD(0xa4, 0x50, 1080);                      /* hold PITCH 1.08 s -> bank 2 */
            led_wait_until(hms(), 30);
            printf("     after hold %s\n", led_str());
            MCHECK(OURS(SLOT(0, 4)) && OURS(SLOT(1, 4)) && OURS(SLOT(0, 2)) && OURS(SLOT(1, 2)) &&
                   KIND(SLOT(0, 4)) == 1 && KIND(SLOT(0, 2)) == 2 && SLOT(0, 1) == STOCK(0, 1) && SLOT(0, 3) == STOCK(0, 3),
                   "B3 hold PITCH 1 s -> bank 2: PITCH = Crush, NOISE = Sweep, FILTER/D.ECHO stock, both decks");
            MCHECK(ic[0][16] != 4 && ic[1][16] != 4 && ic[0][17] == 4 && ic[0][10] == STOCK(0, 4),
                   "B3 running Pitch handed to the engine's switch (running type changed, selection kept)");
            MCHECK(!strcmp(led_str(), "0/0 2/80 0/0 0/0 x1"), "B3 indicator: PITCH blinks 80 ms, the other three dark");
            ENGINE_STEP(0); ENGINE_STEP(1);
            MCHECK(ic[0][10] == SLOT(0, 4) && ic[1][10] == SLOT(1, 4) && ic[0][16] == 4 &&
                   *(float *)&((uint32_t *)(uintptr_t)SLOT(0, 4))[4] == 0.8f,
                   "B4 engine switch: Crush running on both decks, COLOR 0.8 carried over");
            led_wait_until(hms(), 2050);
            MCHECK(!strcmp(led_str(), "2/250 1/0 1/0 1/0 x1"), "B5 after 2 s: LEDs stock again");
            uint32_t crush0 = SLOT(0, 4);
            HOLD(0xa3, 0x50, 1050);                      /* hold FILTER -> bank 4 (not set = stock) */
            SELECT(1);                                   /* the FILTER press, as stock does */
            MCHECK(SLOT(0, 4) == STOCK(0, 4) && SLOT(0, 2) == STOCK(0, 2) && SLOT(1, 4) == STOCK(1, 4),
                   "B6 hold FILTER -> bank 4 (not set): all stock");
            MCHECK(ic[0][10] == STOCK(0, 1), "B6 Filter running");
            led_wait_until(hms(), 2100);
            SELECT(4);
            HOLD(0xa6, 0x50, 1050);                      /* bank 3: sweep on PITCH; Pitch running */
            ENGINE_STEP(0); ENGINE_STEP(1);
            MCHECK(OURS(SLOT(0, 4)) && KIND(SLOT(0, 4)) == 2 && SLOT(0, 2) == STOCK(0, 2) && ic[0][10] == SLOT(0, 4) &&
                   SLOT(0, 4) != crush0, "B7 hold NOISE -> bank 3: PITCH = Sweep (running), NOISE stock");
            led_wait_until(hms(), 2100);
            uint32_t s3 = SLOT(0, 4);
            HOLD(0xa6, 0x50, 300);                       /* short press: no bank change */
            led_wait_until(hms(), 1000);
            MCHECK(SLOT(0, 4) == s3 && !strcmp(led_str(), "2/250 1/0 1/0 1/0 x1"), "B8 short press: no bank change, no indicator");
            HOLD(0xa6, 0x50, 1050);
            MCHECK(system("grep -q 'CFX_BANK_HOLD NOISE -> bank 3 (already)' /dev/shm/extendrr/extendrr.log") == 0 && SLOT(0, 4) == s3,
                   "B9 hold the current bank's button: indicator only, logged as already");
            led_wait_until(hms(), 2100);
            SETCFG("rrfx = on\ncolorfx = off\n"); usleep(700000);
            { int same = 1; for (int c = 0; c < 2; c++) for (int k = 1; k < 5; k++) if (SLOT(c, k) != STOCK(c, k)) same = 0;
              MCHECK(same, "B10 colorfx = off from bank 3: every slot stock"); }
            HOLD(0xa4, 0x50, 1050); led_wait_until(hms(), 30);
            MCHECK(!strcmp(led_str(), "2/250 1/0 1/0 1/0 x1"), "B10 gesture off with colorfx = off (no indicator)");
            SETCFG("rrfx = on\ncolorfx = stock\ncolorfx_bank2 = crush pitch, sweep noise\ncolorfx_bank3 = sweep pitch\n"); usleep(700000);
            { int same = 1; for (int c = 0; c < 2; c++) for (int k = 1; k < 5; k++) if (SLOT(c, k) != STOCK(c, k)) same = 0;
              HOLD(0xa4, 0x50, 1050);
              MCHECK(same && OURS(SLOT(0, 4)) && KIND(SLOT(0, 4)) == 1, "B11 banks back on re-insert: starts in bank 1, hold PITCH -> bank 2"); }
            { int ok = 1; for (int c = 2; c < 5; c++) for (int k = 0; k < 5; k++) if (ic[c][(44 + 4 * k) / 4] != STOCK(c, k)) ok = 0;
              MCHECK(ok, "B12 Mic/Aux/USB channels never touched"); }
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            system("grep -E 'CFX_(BANK|REQ|INST|REV|IDLE)' /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strncmp(mode, "mixer", 5)) return mixer_mode(mode, mi, ic); /* d40, d41 (harness_mixer.c) */
        if (!strncmp(mode, "lizard", 6)) return lizard_mode(mode);       /* harness_lizard.c */
        if (!strncmp(mode, "samples", 7)) return samples_mode(mode);     /* harness_samples.c */
        if (!strncmp(mode, "clip", 4) || !strncmp(mode, "rickroll", 8)) return clip_mode(mode);      /* harness_clip.c */
        if (!strncmp(mode, "movies", 6)) return movies_mode(mode);       /* harness_movies.c */
        if (!strncmp(mode, "riser", 5)) return riser_mode(mode);         /* harness_riser.c */
        if (!strncmp(mode, "reverbrest", 10)) return reverbrest_mode(mode[10] != 0);
        if (!strcmp(mode, "fx") || !strncmp(mode, "fx_", 3)) return fx_mode(mode);         /* harness_fx.c */
        if (!strncmp(mode, "fxchain", 7)) return fxchain_mode(mode);     /* harness_fxchain.c */
        if (!strcmp(mode, "knobs")) return knobs_mode(mi);               /* harness_knobs.c */
        if (!strcmp(mode, "param") || !strcmp(mode, "param_refused")) {
            typedef int (*swf)(void *, int); typedef int (*lvf)(void *, float);
            #define PSW(v)  ((swf)(uintptr_t)W32(0x4777f8 + 84))(mi, (v))
            #define PLV(v)  ((lvf)(uintptr_t)W32(0x4777f8 + 88))(mi, (v))
            #define LOGHAS(t) (system("grep -q '" t "' /dev/shm/extendrr/extendrr.log") == 0)
            if (!strcmp(mode, "param_refused")) {
                W32(0x4777f8 + 88) = 0x2bdf80;                        /* AuxLevel slot not stock */
                SETCFG("rrfx = on\nparameter = on\n");
                if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
                usleep(400000);
                MCHECK(W32(0x4777f8 + 84) == 0x2be414 && W32(0x4777f8 + 88) == 0x2bdf80 &&
                       LOGHAS("PARAM_REFUSED vtable not stock") && LOGHAS("MODULE parameter REFUSED"),
                       "Q1 one aux slot not stock: neither patched, module refused, aux stock");
                MCHECK(W32(0x4777f8 + 52) != 0x2bfa34 && LOGHAS("MODULE rrfx ON"), "Q2 rrfx still installed");
                MCHECK(LOGHAS("CORE_READY"), "M4 core ready");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            g_aux_att = 0; g_aux_trim = 0.8f;                          /* OFF, knob at 0.8 */
            SETCFG("rrfx = on\ncolorfx = crush pitch, sweep noise\nparameter = on\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            float a08 = (0.3f - 0.02f) / 0.48f, s08 = 0.5f + 0.5f * a08;
            MCHECK(W32(0x4777f8 + 84) != 0x2be414 && W32(0x4777f8 + 88) != 0x2bdf7c &&
                   LOGHAS("PARAM_READY att=0 knob=0.800 -> PARAMETER waiting: turn AUX to the centre once"),
                   "P1 both aux slots hooked; the engine's start value 0.8 is not used");
            PLV(0.8f); PLV(0.7f);
            MCHECK(g_sp_calls == 0, "P1b knob not in its centre yet: nothing sent, stock Color FX as without the module (issue #2)");
            PLV(0.5f); PLV(0.8f);
            MCHECK(g_sp_calls == 2 && g_sp_mask == 3 && fabsf(g_sp_v[0] - s08) < 1e-6f && g_sp_v[1] == g_sp_v[0],
                   "P1e been in the centre: stock PARAMETER sent to decks 1 and 2 (0.5 + 0.5 x amount)");
            PSW(1);                                                     /* LINE */
            MCHECK(g_sp_calls == 4 && g_sp_v[0] == 0.5f && g_sp_v[1] == 0.5f, "P1c switch LINE: stock PARAMETER back to exactly 0.5");
            /* our Crush in the PITCH slot of channel 0: run it directly */
            uint32_t *o = (uint32_t *)(uintptr_t)SLOT(0, 4);
            typedef void (*xf)(void *, const float *, float *, int); typedef void (*inf)(void *);
            uint32_t *vt = (uint32_t *)(uintptr_t)o[0];
            static float pin[2 * 4096], pout[2 * 4096];
            for (int i = 0; i < 4096; i++) { pin[2*i] = 0.4f*(float)sin(i * 0.031) + 0.1f*(float)sin(i * 0.77); pin[2*i+1] = pin[2*i]; }
            float col = 0.7f; memcpy(&o[4], &col, 4);
            #define PRUN(hash) do { ((inf)(uintptr_t)vt[7])(o); uint64_t h_ = 1469598103934665603ull; \
                for (int b = 0; b < 16; b++) { ((xf)(uintptr_t)vt[2])(o, pin + 2*256*b, pout + 2*256*b, 256); } \
                const uint8_t *q_ = (const uint8_t *)pout; for (int i = 0; i < 4096 * 8; i++) { h_ ^= q_[i]; h_ *= 1099511628211ull; } hash = h_; } while (0)
            uint64_t h_neutral, h_x;
            PRUN(h_neutral);                                            /* LINE, knob 0.8: neutral */
            int c0 = g_aux_sw_calls;
            { int sc = g_sp_calls; PLV(0.3f); PLV(0.8f);
              MCHECK(g_sp_calls == sc, "P1d knob moved while LINE: nothing sent to the engine"); }
            PSW(0);                                                     /* OFF */
            MCHECK(g_aux_sw_calls == c0 + 1 && g_aux_last_sw == 0, "P2 switch OFF: stock handler ran with the same value");
            MCHECK(g_sp_v[0] == 0.5f && g_sp_v[1] == 0.5f, "P2b switch OFF, knob turned while it was the aux input's: neutral, pick up again");
            PLV(0.5f); PLV(0.8f);
            MCHECK(fabsf(g_sp_v[0] - s08) < 1e-6f && fabsf(g_sp_v[1] - s08) < 1e-6f, "P2c from the centre on: stock PARAMETER follows the knob");
            PRUN(h_x);
            MCHECK(h_x != h_neutral, "P3 switch OFF, knob 0.8: Crush sounds different (PARAMETER active)");
            int l0 = g_aux_lvl_calls;
            PLV(0.5f); PRUN(h_x);
            MCHECK(h_x == h_neutral && g_aux_lvl_calls == l0 + 1 && g_aux_last_lvl == 0.5f && g_sp_v[0] == 0.5f && g_sp_v[1] == 0.5f,
                   "P4 knob at centre: exactly neutral (ours and stock 0.5); stock got the value");
            { int sc = g_sp_calls; PLV(0.515f); PRUN(h_x);
              MCHECK(h_x == h_neutral && g_sp_calls == sc, "P5 knob just off centre (0.515): still neutral (dead zone), nothing sent"); }
            PLV(0.0f);
            MCHECK(g_sp_v[0] == 0.0f && g_sp_v[1] == 0.0f, "P5b knob full left: stock PARAMETER 0.0");
            PLV(1.0f); PRUN(h_x);
            MCHECK(g_sp_v[0] == 1.0f && g_sp_v[1] == 1.0f && !(g_sp_mask & 0x100), "P5c knob full right: stock PARAMETER 1.0, only the deck channels");
            uint64_t h_full = h_x;
            MCHECK(h_x != h_neutral, "P6 knob full right: different");
            PSW(2); PRUN(h_x);                                          /* PORTABLE */
            MCHECK(h_x == h_neutral, "P7 switch PORTABLE: neutral again, knob ignored");
            PSW(1); PSW(0); PRUN(h_x);
            MCHECK(h_x == h_full, "P8 back to OFF, knob not touched: PARAMETER as it stands");
            for (int i = 0; i < 200; i++) { PLV(0.2f + 0.003f * i); usleep(3000); }
            usleep(700000);
            MCHECK(system("test $(grep -c PARAM_KNOB /dev/shm/extendrr/extendrr.log) -le 3") == 0 &&
                   LOGHAS("PARAM_KNOB knob=0.797"), "P9 200 knob events in 0.6 s: at most 3 lines, the last value logged");
            { static uint32_t other[64]; other[0] = 0x123458;          /* not a MasterInnards */
              int c1 = g_aux_sw_calls; ((swf)(uintptr_t)W32(0x4777f8 + 84))(other, 1); usleep(400000);
              MCHECK(g_aux_sw_calls == c1 + 1 && LOGHAS("PARAM_ODD events ignored=1"), "P10 odd object: stock still ran, value ignored, logged"); }
            PRUN(h_x);
            MCHECK(h_x != h_neutral, "P11 the odd event changed nothing (PARAMETER still active)");
            MCHECK(LOGHAS("PARAM_SW sw=0 att=0 -> PARAMETER ACTIVE") && LOGHAS("PARAM_SW sw=2 att=2 -> PARAMETER neutral"),
                   "P12 switch changes logged with sw and att");
            LIVE_PARAM();
            MCHECK(LOGHAS("CORE_READY"), "M4 core ready");
            system("grep PARAM /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "fxeq")) {
            static const uint32_t SL[12][2] = { {0x3c3e98,0x6d2d0},{0x3c3fe8,0x6ec84},{0x3c5110,0x70360},{0x3c51f0,0x712c8},{0x3c53b8,0x7197c},
                {0x3ca830,0x98474},{0x3ca8f8,0x98f80},{0x3ca9a0,0x99c00},{0x3d29c0,0x9d05c},{0x3d2ad0,0x9ea10},{0x3d2b70,0x9f5b4},{0x3d3058,0xa0c04} };
            for (int i = 0; i < 12; i++) { stub(SL[i][1], s_fx_exec); W32(SL[i][0] + 16) = SL[i][1]; W32(SL[i][0] + 24) = 0x6bf18; }
            SETCFG("rrfx = on\nfxeq = on\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(400000);
            int pat = 1; for (int i = 0; i < 12; i++) if (W32(SL[i][0] + 16) == SL[i][1]) pat = 0;
            MCHECK(pat && W32(0x47795c) != 0x2c5134 && W32(0x477964) != 0x2c4e6c && W32(0x477968) != 0x2c4f5c &&
                   system("grep -q 'FXEQ on (d13' /dev/shm/extendrr/extendrr.log") == 0,
                   "F1 12 effect execute slots + 3 mic knob slots wrapped");
            static uint32_t obj[32]; obj[0] = 0x3ca8f8 + 8; obj[1] = 48000;              /* an Echo */
            typedef void (*xf)(void *, const float *, float *, int);
            xf ex = (xf)(uintptr_t)W32(0x3ca8f8 + 16);
            static float in[2 * 64], out[2 * 64];
            double ph1 = 0, ph2 = 0;
            /* measure the 100 Hz / 6 kHz parts of out-in over the last N blocks (quadrature) */
            #define RUN(blocks, a_lo, a_hi) do { double c1=0,s1=0,c2=0,s2=0; int cnt=0; \
                for (int b = 0; b < (blocks); b++) { for (int i = 0; i < 64; i++) { \
                    float w = 0.5f * (float)sin(ph1) + 0.5f * (float)sin(ph2); g_wet[2*i] = g_wet[2*i+1] = w; in[2*i] = in[2*i+1] = 0.f; \
                    ph1 += 2*M_PI*100/48000; ph2 += 2*M_PI*6000/48000; } \
                  ex(obj, in, out, 64); \
                  if (b >= (blocks) - 60) for (int i = 0; i < 64; i++) { double t1 = ph1 - (64-i)*2*M_PI*100/48000, t2 = ph2 - (64-i)*2*M_PI*6000/48000; \
                      c1 += out[2*i]*cos(t1); s1 += out[2*i]*sin(t1); c2 += out[2*i]*cos(t2); s2 += out[2*i]*sin(t2); cnt++; } } \
                a_lo = 2*sqrt(c1*c1+s1*s1)/cnt; a_hi = 2*sqrt(c2*c2+s2*s2)/cnt; } while (0)
            double lo, hi;
            RUN(80, lo, hi);
            MCHECK(fabs(lo - 0.5) < 0.02 && fabs(hi - 0.5) < 0.02, "F2 engine unknown (bench): flat -- effect output untouched");
            typedef int (*mf2)(void *, uint32_t);
            float f0 = 0.f, f1 = 1.f, fh = 0.5f; uint32_t b0, b1, bh; memcpy(&b0, &f0, 4); memcpy(&b1, &f1, 4); memcpy(&bh, &fh, 4);
            ((uint8_t *)mi)[68] = 1;                                                  /* Beat FX ON */
            ((mf2)(uintptr_t)W32(0x47795c))(0, 0);                                   /* mic switch OFF */
            ((mf2)(uintptr_t)W32(0x477968))(0, b0); ((mf2)(uintptr_t)W32(0x477964))(0, b0);   /* both fully left */
            RUN(200, lo, hi);
            MCHECK(fabs(lo - 0.5) < 0.02 && fabs(hi - 0.5) < 0.02, "F2b mic OFF, knobs left but not yet in their centre: the effect as without the module (issue #2)");
            ((mf2)(uintptr_t)W32(0x477968))(0, bh); ((mf2)(uintptr_t)W32(0x477968))(0, b0);   /* EQ LOW centre, then fully left */
            RUN(200, lo, hi);
            printf("     low %.4f (%.1f dB) high %.4f (%.1f dB)\n", lo, 20*log10(lo/0.5), hi, 20*log10(hi/0.5));
            MCHECK(20*log10(lo/0.5) < -20 && fabs(20*log10(hi/0.5)) < 1.0, "F3 mic OFF + EQ LOW left: lows of the effect -20 dB or more, highs unchanged");
            ((mf2)(uintptr_t)W32(0x477964))(0, b1);                                  /* EQ HI fully right */
            RUN(200, lo, hi);
            printf("     low %.4f (%.1f dB) high %.4f (%.1f dB)\n", lo, 20*log10(lo/0.5), hi, 20*log10(hi/0.5));
            MCHECK(fabs(20*log10(hi/0.5) - 6.0) < 1.0, "F4 EQ HI right: highs of the effect about +6 dB");
            { float maxd = 0; for (int b = 0; b < 40; b++) { for (int i = 0; i < 64; i++) { float x = 0.4f*(float)sin(ph1); g_wet[2*i]=g_wet[2*i+1]=0; in[2*i]=in[2*i+1]=x; ph1 += 2*M_PI*100/48000; }
                ex(obj, in, out, 64); if (b > 20) for (int i = 0; i < 128; i++) { float d = fabsf(out[i]-in[i]); if (d > maxd) maxd = d; } }
              MCHECK(maxd < 1e-4f, "F5 the dry music is never filtered (effect adds nothing -> out == in)"); }
            g_fx_nowrite = 1; for (int i = 0; i < 128; i++) out[i] = 0.123f; ex(obj, in, out, 64); g_fx_nowrite = 0;
            { int same = 1; for (int i = 0; i < 128; i++) if (out[i] != 0.123f) same = 0;
              MCHECK(same, "F6 effect did not write its output: left alone"); }
            /* d13b: Beat FX OFF on a type with a tail: the player adds the track itself
             * (dry gain 1) and the effect writes its tail alone. d11/d12 took that output
             * as "music + effect": after-effect / a short bump. Now: the track is never in it. */
            ((uint8_t *)mi)[68] = 0; ((uint8_t *)obj)[76] = 1; ((uint8_t *)obj)[56] = 0; g_fx_tail = 1;
            { float maxd = 0; for (int b = 0; b < 80; b++) { for (int i = 0; i < 64; i++) { float x = 0.4f*(float)sin(ph1); in[2*i]=in[2*i+1]=x;
                  g_wet[2*i] = g_wet[2*i+1] = 0; ph1 += 2*M_PI*100/48000; }               /* tail finished: silent */
                ex(obj, in, out, 64); for (int i = 0; i < 128; i++) { float d = fabsf(out[i]); if (d > maxd) maxd = d; } }
              MCHECK(maxd < 1e-6f, "F9 Beat FX OFF, Echo tail: the track never gets into the effect output (no after-effect, no bump)"); }
            { double c1 = 0, s1 = 0; int cnt = 0;                                     /* the tail itself keeps its EQ */
              for (int b = 0; b < 200; b++) { for (int i = 0; i < 64; i++) { in[2*i]=in[2*i+1]=0.3f*(float)sin(ph2); g_wet[2*i]=g_wet[2*i+1]=0.5f*(float)sin(ph1); ph1 += 2*M_PI*100/48000; ph2 += 2*M_PI*6000/48000; }
                ex(obj, in, out, 64);
                if (b >= 140) for (int i = 0; i < 64; i++) { double t1 = ph1 - (64-i)*2*M_PI*100/48000; c1 += out[2*i]*cos(t1); s1 += out[2*i]*sin(t1); cnt++; } }
              double a = 2*sqrt(c1*c1+s1*s1)/cnt;
              printf("     tail low %.4f (%.1f dB)\n", a, 20*log10(a/0.5));
              MCHECK(20*log10(a/0.5) < -20, "F12 the Echo tail after OFF: still EQ'd (LOW left cuts its lows)"); }
            ((uint8_t *)obj)[76] = 0; g_fx_tail = 0;
            ((uint8_t *)mi)[68] = 1;
            { static uint32_t tobj[8]; tobj[0] = 0x3c53b8 + 8; tobj[1] = 48000;     /* Trans: EQ the whole output */
              xf tx = (xf)(uintptr_t)W32(0x3c53b8 + 16); double c1 = 0, s1 = 0; int cnt = 0;
              for (int b = 0; b < 200; b++) { for (int i = 0; i < 64; i++) { float x = 0.5f*(float)sin(ph1); in[2*i]=in[2*i+1]=x; g_wet[2*i]=g_wet[2*i+1]=0; ph1 += 2*M_PI*100/48000; }
                tx(tobj, in, out, 64);
                if (b >= 140) for (int i = 0; i < 64; i++) { double t1 = ph1 - (64-i)*2*M_PI*100/48000; c1 += out[2*i]*cos(t1); s1 += out[2*i]*sin(t1); cnt++; } }
              double a = 2*sqrt(c1*c1+s1*s1)/cnt;
              printf("     trans low %.4f (%.1f dB)\n", a, 20*log10(a/0.5));
              MCHECK(20*log10(a/0.5) < -15, "F10 Trans: what you hear is EQ'd (lows cut), not the difference"); }
            { static uint32_t fobj[8]; fobj[0] = 0x3d2ad0 + 8; fobj[1] = 48000;     /* Color FX Filter: left alone */
              xf fx = (xf)(uintptr_t)W32(0x3d2ad0 + 16); float maxd = 0;
              for (int b = 0; b < 60; b++) { for (int i = 0; i < 64; i++) { in[2*i]=in[2*i+1]=0.3f*(float)sin(ph1); g_wet[2*i]=g_wet[2*i+1]=0.2f*(float)sin(ph2); ph1 += 2*M_PI*100/48000; ph2 += 2*M_PI*6000/48000; }
                fx(fobj, in, out, 64); for (int i = 0; i < 128; i++) { float d = fabsf(out[i] - (in[i] + g_wet[i])); if (d > maxd) maxd = d; } }
              MCHECK(maxd < 1e-6f, "F11 Color FX Filter: left exactly as the effect made it"); }
            ((mf2)(uintptr_t)W32(0x47795c))(0, 1);                                   /* mic ON */
            RUN(200, lo, hi);
            MCHECK(fabs(lo - 0.5) < 0.02 && fabs(hi - 0.5) < 0.02, "F7 mic ON: FX EQ back to flat");
            ((mf2)(uintptr_t)W32(0x477968))(0, b1); ((mf2)(uintptr_t)W32(0x47795c))(0, 0);   /* EQ LOW turned for the mic, mic OFF */
            RUN(200, lo, hi);
            MCHECK(fabs(lo - 0.5) < 0.02 && fabs(20*log10(hi/0.5) - 6.0) < 1.0, "F7b mic OFF again: EQ LOW was turned for the mic, flat; EQ HI was not touched, still +6 dB");
            ((mf2)(uintptr_t)W32(0x477968))(0, bh); ((mf2)(uintptr_t)W32(0x477964))(0, bh);
            MCHECK(g_mic_calls >= 5, "F8 the mic's own handlers ran for every knob / switch change");
            LIVE_FXEQ();
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            system("grep FXEQ /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strncmp(mode, "beatx", 5)) {
            /* d13: extra Beat FX through the core's shared Beat FX hook */
            static const uint32_t SL[12][2] = { {0x3c3e98,0x6d2d0},{0x3c3fe8,0x6ec84},{0x3c5110,0x70360},{0x3c51f0,0x712c8},{0x3c53b8,0x7197c},
                {0x3ca830,0x98474},{0x3ca8f8,0x98f80},{0x3ca9a0,0x99c00},{0x3d29c0,0x9d05c},{0x3d2ad0,0x9ea10},{0x3d2b70,0x9f5b4},{0x3d3058,0xa0c04} };
            for (int i = 0; i < 12; i++) { stub(SL[i][1], s_fx_exec); W32(SL[i][0] + 16) = SL[i][1]; W32(SL[i][0] + 24) = 0x6bf18; }
            int refused = !strcmp(mode, "beatx_refused");
            { uint32_t *o = (uint32_t *)0x6b59c; o[0] = 0xe92d45f8; o[1] = 0xe1a06001; o[2] = 0xe8bd45f8; o[3] = 0xe51ff004; o[4] = (uint32_t)(uintptr_t)s_operate;
              __builtin___clear_cache((char *)o, (char *)(o + 5)); }
            if (refused) W32(0x3ca8f8 + 16) = 0x98f84;                                /* Echo slot not stock */
            SETCFG("rrfx = on\nfxeq = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nbfx_tail_ms = 400\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(400000);
            #define LOGN(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            if (refused) {
                int same = 1; for (int i = 0; i < 8; i++) if (W32(SL[i][0] + 16) != (i == 6 ? 0x98f84u : SL[i][1])) same = 0;
                MCHECK(same && system("grep -q BFX_REFUSED /dev/shm/extendrr/extendrr.log") == 0 && system("grep -q 'MODULE beatx REFUSED' /dev/shm/extendrr/extendrr.log") == 0,
                       "X0 one Beat FX slot not stock: none of the 8 changed, beatx refused");
                mk_choose("Effects", "Replace Beat FX", 1);
                MCHECK(LOGN("MENU_PUSH Replace Beat FX: not available") && !LOGN("BEATX extra"), "X0 menu: Beat FX extra n/a");
                MCHECK(W32(0x3d29c0 + 16) != 0x9d05c && system("grep -q 'FXEQ Beat FX hook refused' /dev/shm/extendrr/extendrr.log") == 0,
                       "X0 FX EQ still on the Color FX");
                MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            int pat = 1; for (int i = 0; i < 8; i++) if (W32(SL[i][0] + 16) == SL[i][1]) pat = 0;
            MCHECK(pat && LOGN("BEATX ready.*now OFF"),
                   "X1 8 Beat FX slots hooked once (fxeq + beatx), extra OFF");
            static uint32_t obj[32]; obj[0] = 0x3ca8f8 + 8; obj[1] = 48000;               /* the current type: Echo */
            float one = 1.f; memcpy(&obj[6], &one, 4); obj[7] = 100;                        /* depth 1, 100 ms */
            static uint32_t mgr[64]; static float mout[2 * 1024]; (void)mout;
            mgr[2] = (uint32_t)(uintptr_t)obj;                                              /* manager +8: current object */
            #define SETG(g0, tgt, frames) do { float g0_ = (g0), t_ = (tgt); memcpy(&mgr[136/4], &g0_, 4); memcpy(&mgr[128/4], &t_, 4); \
                float st_ = (frames) > 0 ? (t_ - g0_) / (frames) : 0; memcpy(&mgr[120/4], &st_, 4); mgr[144/4] = 0; mgr[148/4] = (frames); \
                ((uint8_t *)mgr)[156] = (frames) > 0 ? 0 : 1; } while (0)
            SETG(0.f, 0.f, 0);
            typedef void (*opf)(void *, float *, int, int);
            opf op = (opf)(uintptr_t)0x6b59c;
            static float in[2 * 64], out[2 * 64];
            static float hist[48000 * 12];                                                  /* the track, per frame */
            uint32_t fr = 0;
            #define BLK(onv) do { ((uint8_t *)obj)[56] = (onv); for (int i = 0; i < 64; i++) { in[2*i] = in[2*i+1] = (float)((fr + i) % 100000) * 1e-5f; g_wet[2*i] = g_wet[2*i+1] = 0.01f; } \
                memcpy(out, in, sizeof in); op(mgr, out, 64, 0); for (int i = 0; i < 64; i++) hist[(fr + i) % (48000 * 12)] = out[2*i]; fr += 64; } while (0)
            BLK(0);
            { int ok = 1; for (int i = 0; i < 128; i++) if (fabsf(out[i] - (in[i] + 0.01f)) > 1e-7f) ok = 0;
              MCHECK(ok, "X2 extra OFF: the stock effect runs exactly as before"); }
            mk_choose("Effects", "Replace Beat FX", 2);
            MCHECK(LOGN("BEATX extra Beat FX -> REV ROLL"), "X3 menu: Beat FX extra -> REV ROLL");
            for (int b = 0; b < 100; b++) BLK(0);
            { int ok = 1; for (int i = 0; i < 128; i++) if (out[i] != in[i]) ok = 0;
              MCHECK(ok, "X3 REV ROLL chosen, Beat FX OFF: the track exactly as it is (stock type silent)"); }
            uint32_t on_at = fr, anchor = fr - 1;
            for (int b = 0; b < 300; b++) BLK(1);                                          /* 400 ms ON */
            { int ok = 1; float worst = 0;
              uint32_t ks[] = { 1000, 2000, 4000, 4800 + 1000, 9600 + 3000, 14400 + 200 };
              for (unsigned j = 0; j < sizeof ks / sizeof *ks; j++) {
                  uint32_t k = ks[j], kk = k % 4800;
                  float want = (float)((anchor - kk) % 100000) * 1e-5f, got = hist[(on_at + k) % (48000 * 12)];
                  if (fabsf(got - want) > 1e-6f) ok = 0;
                  if (fabsf(got - want) > worst) worst = fabsf(got - want);
              }
              printf("     rev roll worst error %.2g\n", worst);
              MCHECK(ok, "X4 REV ROLL ON: the 100 ms just heard plays backwards and repeats"); }
            for (int b = 0; b < 20; b++) BLK(0);
            { int ok = 1; for (int i = 0; i < 128; i++) if (out[i] != in[i]) ok = 0;
              MCHECK(ok, "X5 Beat FX OFF: back to the track (8 ms fade)"); }
            /* backspin, 500 ms, on a 440 Hz tone */
            mk_choose("Effects", "Replace Beat FX", -1);
            MCHECK(LOGN("BEATX extra Beat FX -> BACKSPIN"), "X6 menu: Beat FX extra -> BACKSPIN");
            obj[7] = 500;
            double ph = 0;
            #define BLKS(onv, e) do { ((uint8_t *)obj)[56] = (onv); for (int i = 0; i < 64; i++) { in[2*i] = in[2*i+1] = 0.5f * (float)sin(ph); ph += 2*M_PI*440/48000; } \
                memcpy(out, in, sizeof in); op(mgr, out, 64, 0); for (int i = 0; i < 128; i++) e += out[i] * out[i]; } while (0)
            double e0 = 0, e1 = 0, e2 = 0, e3 = 0;
            for (int b = 0; b < 200; b++) BLKS(0, e0);
            for (int b = 0; b < 225; b++) BLKS(1, e1);                                     /* first 300 ms */
            for (int b = 0; b < 225; b++) BLKS(1, e2);                                     /* 300..600 ms */
            for (int b = 0; b < 150; b++) BLKS(1, e3);                                     /* 600..800 ms: stopped */
            printf("     backspin energy: before %.1f, 0-300 ms %.1f, 300-600 ms %.1f, after %.6f\n", e0 / 200, e1 / 225, e2 / 225, e3);
            MCHECK(e1 / 225 > 1.0 && e2 < e1 && e3 == 0.0, "X7 BACKSPIN ON: the track runs back, slows down, then silence");
            for (int b = 0; b < 20; b++) BLKS(0, e0);
            { int ok = 1; for (int i = 0; i < 128; i++) if (out[i] != in[i]) ok = 0;
              MCHECK(ok, "X8 Beat FX OFF: the track is back"); }
            float half = 0.5f, low = 0.25f; memcpy(&obj[6], &low, 4); mk_choose("Effects", "Replace Beat FX", 1);
            for (int b = 0; b < 50; b++) BLK(0);
            anchor = fr - 1; on_at = fr;
            for (int b = 0; b < 40; b++) BLK(1);
            { uint32_t k = 1000; float dry = (float)((on_at + k) % 100000) * 1e-5f, rev = (float)((anchor - k) % 100000) * 1e-5f;
              float got = hist[(on_at + k) % (48000 * 12)];
              MCHECK(fabsf(got - (0.7599f * dry + 0.7399f * rev)) < 1e-5f, "X9 LEVEL/DEPTH 25 %: track and repeats as the player's own ROLL has them"); }
            FX_BEATX_SWITCH();
            memcpy(&obj[6], &half, 4);
            mk_choose("Effects", "Replace Beat FX", -2);      /* REV ROLL -> OFF */
            for (int b = 0; b < 4; b++) BLK(1);
            { int ok = 1; for (int i = 0; i < 128; i++) if (fabsf(out[i] - (in[i] + 0.01f)) > 1e-7f) ok = 0;
              MCHECK(ok, "X10 extra OFF in the menu: the stock type is back at once"); }
            FX_BEATX_FROM_OFF();
            memcpy(&obj[6], &half, 4);
            /* X11 (d13 hardware): Beat FX OFF on a type with a tail -- the player adds the track
             * itself (dry gain 0 -> 1) and still calls the effect; d13 added the track twice */
            mk_choose("Effects", "Replace Beat FX", 2);      /* -> REV ROLL */
            ((uint8_t *)obj)[76] = 1; obj[7] = 100;
            for (int b = 0; b < 60; b++) BLK(1);
            SETG(0.f, 1.f, 256);
            float worst = 0; for (int b = 0; b < 40; b++) { BLK(0); if (b >= 10) for (int i = 0; i < 128; i++) { float d = fabsf(out[i] - in[i]); if (d > worst) worst = d; } }
            printf("     tail mode: track vs music worst %.2g\n", worst);
            MCHECK(worst < 1e-6f, "X11 Beat FX OFF on Echo with an extra: the track exactly as it is (not added twice)");
            /* X12: types without a tail are not called while OFF; ON again = a new start on fresh audio */
            static uint32_t offvt[4], offobj[8]; offvt[2] = (uint32_t)(uintptr_t)s_fx_exec; offobj[0] = (uint32_t)(uintptr_t)offvt;
            ((uint8_t *)obj)[76] = 0; SETG(0.f, 0.f, 0); memcpy(&obj[6], &one, 4);
            mgr[2] = (uint32_t)(uintptr_t)offobj; for (int b = 0; b < 300; b++) BLK(0);     /* 400 ms with the Off object */
            mgr[2] = (uint32_t)(uintptr_t)obj; anchor = fr - 1; on_at = fr;
            for (int b = 0; b < 40; b++) BLK(1);
            { uint32_t k = 1000; float want = (float)((anchor - k) % 100000) * 1e-5f, got = hist[(on_at + k) % (48000 * 12)];
              MCHECK(fabsf(got - want) < 1e-6f, "X12 ON after a pause: Rev Roll starts again on what was just heard"); }
            /* d22 tail counter (bfx_tail_ms = 400 on the bench, 10 s on the unit) */
            mk_choose("Effects", "Replace Beat FX", -2);      /* extra -> OFF: stock Beat FX */
            ((uint8_t *)obj)[76] = 1; SETG(1.f, 1.f, 0);                                   /* OFF, full dry, tail flag set */
            { long w0 = 0; while (w0 < 1500 && !LOGN("BFX_TAIL .* called after OFF")) { BLK(0); usleep(10000); w0 += 10; }
              MCHECK(LOGN("BFX_TAIL [A-Za-z]* called after OFF: [0-9]* blocks in [0-9]* ms .*tail flag set in [1-9][0-9]*, below full dry in 0; .*dry gain 1.0 in all [1-9][0-9]* OFF blocks"),
                     "B1 tail counter: the object called while OFF is counted, tail flag seen, dry gain 1.0 (same volume)"); }
            SETG(0.9f, 0.9f, 0);                                                           /* a stuck manager: dry below full */
            { long w0 = 0; while (w0 < 1500 && !LOGN("below full dry in [1-9]")) { BLK(0); usleep(10000); w0 += 10; }
              MCHECK(LOGN("below full dry in [1-9][0-9]*; .*dry gain below full in [1-9][0-9]* of [1-9][0-9]* OFF blocks (lowest 0.9000)"),
                     "B2 dry gain settled below 1.0 while OFF: counted and logged with its value"); }
            SETG(1.f, 1.f, 0);
            usleep(1200000);                                                               /* no calls for more than a window */
            MCHECK(LOGN("BFX_TAIL ended: [A-Za-z]* called for about [0-9]* s after OFF, [1-9][0-9]* blocks in all"), "B3 tail stops: one ended line");
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            be_checks(mgr, obj);                                                            /* (harness_bfxeq.c) */
            system("grep -E 'BEATX|BFX' /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "browser_real")) {      /* manual: BRW_REAL=<dir with usb1/, usb2/ export.pdb>; frames -> ./real_*.raw */
            const char *src = getenv("BRW_REAL");
            if (!src) { printf("set BRW_REAL\n"); return 2; }
            uintptr_t bp[] = { 0x1e2a000, 0x1e2f000, 0x1e30000, 0x1e31000, 0x1e32000 };   /* d30 step 10 (d): the stock list lines */
            for (unsigned i = 0; i < sizeof bp / sizeof *bp; i++) map_page(bp[i]);
            char cmd[1024];
            snprintf(cmd, sizeof cmd, "rm -rf /dev/shm/extendrr/rmedia; for u in usb1 usb2; do [ -f %s/$u/export.pdb ] && mkdir -p /dev/shm/extendrr/rmedia/$u/sda1/PIONEER/rekordbox && cp %s/$u/export.pdb /dev/shm/extendrr/rmedia/$u/sda1/PIONEER/rekordbox/; done; true", src, src);
            system(cmd);
            SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nkeys = camelot\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/rmedia\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            sleep(3);
            #define RK(id, op) mk_key(id, 0, op, 0)
            #define RSHOT(n) do { usleep(250000); system("cp /dev/shm/extendrr/menu.raw ./real_" n ".raw"); } while (0)
            #define RPUSH() do { RK(0x4206, 0); RK(0x4206, 2); usleep(150000); } while (0)
            #define RTURN(d) do { mk_key(0x4206, 1, 4, d); usleep(80000); } while (0)
            RK(0x0208, 0); RK(0x0208, 2); RSHOT("1_sources");
            RPUSH(); RSHOT("2_categories");
            RPUSH(); RSHOT("3_tracks");
            RTURN(20); RTURN(20); RTURN(1); RTURN(1); RSHOT("4_tracks_scrolled");
            RK(0x4207, 0); RK(0x4207, 2); usleep(150000); RTURN(1); RPUSH(); RSHOT("5_playlists");
            RPUSH(); RSHOT("6_playlist_or_folder");
            RPUSH(); RSHOT("7_deeper");
            RK(0x4207, 0); RK(0x4207, 2); usleep(150000); RK(0x4207, 0); RK(0x4207, 2); usleep(150000);
            RK(0x4207, 0); RK(0x4207, 2); usleep(150000); RK(0x4207, 0); RK(0x4207, 2); usleep(150000);
            RTURN(1); RPUSH(); RSHOT("8_artists");
            RTURN(10); RPUSH(); RSHOT("9_artist_tracks");
            system("grep -E 'BROWSE_DB /|BROWSE_VIEW|BRW_' /dev/shm/extendrr/extendrr.log");
            return 0;
        }
        if (!strcmp(mode, "cpu")) {
            /* the CPU log against a fake /proc (three windows: busy, then a thread gone, then idle) */
            #define FP "/dev/shm/extendrr/fproc"
            #define CLOG(pat) (system("grep -q -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            long hz = sysconf(_SC_CLK_TCK); if (hz <= 0) hz = 100;
            system("rm -rf " FP "; mkdir -p " FP "/self/task");
            SETCFG("rrfx = on\ncpu_log = off\ncpu_log_ms = 1000\ncpu_proc = " FP "\n");   /* on once the fake /proc is written */
            /* thread table: tid, comm, ticks at A, B, C (-1 = absent); in units of hz/100 */
            struct ft { long tid; const char *comm; long a, b, c; } T[] = {
                { 100, "rbp", 500, 560, -1 }, { 101, "audio (x) 1", 300, 330, 330 }, { 0, "xrr-mem", 10, 30, 30 },
                { 103, "old", 50, -1, -1 }, { 104, "idle", 7, 7, 7 }, { 105, "newthr", -1, 5, 5 }, { 106, "reused", 900, 4, 4 },
                { 200, "w0", 1, 4, 4 }, { 201, "w1", 1, 4, 4 }, { 202, "w2", 1, 4, 4 }, { 203, "w3", 1, 4, 4 }, { 204, "w4", 1, 4, 4 },
                { 205, "w5", 1, 4, 4 }, { 206, "w6", 1, 4, 4 }, { 207, "w7", 1, 4, 4 }, { 208, "w8", 1, 4, 4 } };
            int NT = (int)(sizeof T / sizeof *T);
            #define WFILE(path, ...) do { FILE *f_ = fopen(path ".tmp", "w"); fprintf(f_, __VA_ARGS__); fclose(f_); rename(path ".tmp", path); } while (0)
            void write_proc(int w) {
                long pt = w == 0 ? 1000 : w == 1 ? 1120 : 1120;
                long u = pt * hz / 100;
                WFILE(FP "/self/stat", "4242 (rbp) S 1 1 1 0 -1 4202752 100 0 0 0 %ld %ld 0 0 20 0 15 0\n", u - u / 4, u / 4);
                /* cpu0: +40 busy (30 user, 10 system), +50 idle, +10 iowait; cpu1: +10 busy, +90 idle */
                long c0u = 100 + (w ? 30 : 0), c0s = 100 + (w ? 10 : 0), c0i = 700 + (w ? 50 : 0), c0w = 100 + (w ? 10 : 0);
                long c1u = 100 + (w ? 10 : 0), c1i = 800 + (w ? 90 : 0);
                if (w == 2) { c0u += 10; c0i += 90; c1i += 100; }
                WFILE(FP "/stat", "cpu  1 2 3 4 5 6 7 8 0 0\ncpu0 %ld 0 %ld %ld %ld 0 0 0 0 0\ncpu1 %ld 0 100 %ld 0 0 0 0 0 0\nintr 1 2 3\nctxt 99\n",
                      c0u, c0s, c0i, c0w, c1u, c1i);
                for (int i = 0; i < NT; i++) {
                    long v = w == 0 ? T[i].a : w == 1 ? T[i].b : T[i].c;
                    char dir[96], cmd[160]; snprintf(dir, sizeof dir, FP "/self/task/%ld", T[i].tid);
                    if (v < 0) { snprintf(cmd, sizeof cmd, "rm -rf %s", dir); system(cmd); continue; }
                    mkdir(dir, 0700);
                    char pth[128], tmp[140]; snprintf(pth, sizeof pth, "%s/stat", dir); snprintf(tmp, sizeof tmp, "%s.tmp", pth);
                    long t = v * hz / 100;
                    /* d20 step 6: fields 22-39, field 39 = the core it last ran on (tid % 2); rbp's line stops at 21 (core unknown) */
                    FILE *f = fopen(tmp, "w"); fprintf(f, "%ld (%s) S 1 1 1 0 -1 4202752 100 0 0 0 %ld %ld 0 0 20 0 15 0", T[i].tid, T[i].comm, t - t / 3, t / 3);
                    if (T[i].tid != 100) fprintf(f, " 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 %ld", T[i].tid % 2);
                    fprintf(f, "\n"); fclose(f);
                    rename(tmp, pth);
                }
            }
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            for (int i = 0; i < 40 && !(T[2].tid = thread_named("xrr-mem")); i++) usleep(50000);
            MCHECK(T[2].tid > 0, "C0 the core's poll thread is named xrr-mem (prctl)");
            write_proc(0);
            SETCFG("rrfx = on\ncpu_log = on\ncpu_log_ms = 1000\ncpu_proc = " FP "\n");
            for (int i = 0; i < 60 && !CLOG("CPU log on"); i++) usleep(50000);
            write_proc(1);                                   /* right after the baseline: window 1 */
            for (int i = 0; i < 60 && shell_count(" CPU [0-9]") < 1; i++) usleep(50000);
            write_proc(2);                                   /* window 2: rbp's thread gone, nothing busy */
            for (int i = 0; i < 60 && shell_count(" CPU [0-9]") < 2; i++) usleep(50000);
            usleep(100000);
            system("grep -E ' CPU|CPU_T' /dev/shm/extendrr/extendrr.log");
            MCHECK(CLOG("CPU log on: every 1 s (60 s after 30 minutes), 2 cores, [0-9]* ticks/s, 15 threads now (/dev/shm/extendrr/fproc)"),
                   "C1 CPU log on: interval, cores and threads from the (fake) /proc");
            /* window 1 */
            FILE *lf = fopen("/dev/shm/extendrr/extendrr.log", "r"); char ln[512]; int win = 0, nt[3] = { 0, 0, 0 }; char tl[3][10][200]; char cl[3][400];
            memset(tl, 0, sizeof tl); memset(cl, 0, sizeof cl);
            while (lf && fgets(ln, sizeof ln, lf)) {
                char *p = strstr(ln, " CPU ");
                if (p && p[5] >= '0' && p[5] <= '9') { if (win < 3) snprintf(cl[win], sizeof cl[win], "%s", p + 1); win++; continue; }
                p = strstr(ln, " CPU_T ");
                if (p && win >= 1 && win <= 3) { int w = win - 1; if (nt[w] < 10) snprintf(tl[w][nt[w]], sizeof tl[w][0], "%s", p + 1); nt[w]++; }
            }
            if (lf) fclose(lf);
            int pp = -1, pt = -1; char *q = strstr(cl[0], "player "); if (q) pp = atoi(q + 7);
            MCHECK(win >= 2 && pp >= 75 && pp <= 121 && strstr(cl[0], "cpu0 busy 40.0 % iowait 10.0 %, cpu1 busy 10.0 % iowait 0.0 %") &&
                   strstr(cl[0], "threads 15 (1 ended)") && strstr(cl[0], "nothing of ours shown, Waveform") && strstr(cl[0], "Song list ExtendRR") && strstr(cl[0], "cost "),
                   "C2 CPU line: the player's share over the window (120 ticks in ~1 s), per core busy / iowait, threads and ended ones, the state, its own cost");
            q = tl[0][0][0] ? strstr(tl[0][0], "' ") : NULL; if (q) pt = atoi(q + 2);
            MCHECK(nt[0] == 8 && strstr(tl[0][0], "CPU_T tid 100 'rbp' ") && pt >= 37 && pt <= 61 && strstr(tl[0][1], "tid 101 'audio (x) 1' ") &&
                   strstr(tl[0][2], "'xrr-mem'") && strstr(tl[0][2], "[mem]"),
                   "C3 CPU_T: busiest first, 8 at most, a name with spaces and a ')' read whole; our thread carries its tag");
            int fresh5 = 0, fresh6 = 0, idle = 0, w8 = 0;
            for (int i = 0; i < nt[0] && i < 10; i++) {
                if (strstr(tl[0][i], "tid 105 ") && strstr(tl[0][i], "(new in this window)")) fresh5 = 1;
                if (strstr(tl[0][i], "tid 106 ") && strstr(tl[0][i], "(new in this window)")) fresh6 = 1;
                if (strstr(tl[0][i], "tid 104 ")) idle = 1;
                if (strstr(tl[0][i], "'w")) w8++;
            }
            { char want_mem[40]; snprintf(want_mem, sizeof want_mem, "[mem] cpu%ld", T[2].tid % 2);
              MCHECK(strstr(tl[0][1], "tid 101 'audio (x) 1' ") && strstr(tl[0][1], " % cpu1") && !strstr(tl[0][0], " cpu") && strstr(tl[0][2], want_mem),
                     "C7 CPU_T: the core each thread last ran on (field 39) as cpuN after the tag; none when the line has no field 39 (d20 step 6)"); }
            MCHECK(fresh5 && fresh6 && !idle && w8 == 3, "C4 a thread that appeared and one whose counter went back (tid reused) counted from zero, marked new; an idle thread not listed");
            MCHECK(win >= 2 && strstr(cl[1], "player 0.0 %") && strstr(cl[1], "threads 14 (1 ended)") && strstr(cl[1], "cpu0 busy 10.0 % iowait 0.0 %, cpu1 busy 0.0 %") && nt[1] == 0,
                   "C5 next window: nothing busy, no CPU_T lines; the ended thread counted");
            SETCFG("rrfx = on\ncpu_log = off\ncpu_log_ms = 1000\ncpu_proc = " FP "\n");
            usleep(700000); int c0 = shell_count(" CPU [0-9]"); sleep(2);
            MCHECK(shell_count(" CPU [0-9]") == c0, "C6 cpu_log = off: no more CPU lines");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "fb1")) {
            /* d18b: the real fb1 path (no menu_dump) against the fake driver above,
             * starting from the hardware's boot state (smem 460,800). */
            uintptr_t bp[] = { 0x1e2a000, 0x1e2f000 };
            for (unsigned i = 0; i < sizeof bp / sizeof *bp; i++) map_page(bp[i]);
            #define FLOG(pat) (system("grep -q -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            system("rm -rf /dev/shm/extendrr/fmedia; mkdir -p /dev/shm/extendrr/fmedia/usb1/sda1/PIONEER/rekordbox");
            make_pdb("/dev/shm/extendrr/fmedia/usb1/sda1/PIONEER/rekordbox/export.pdb");
            ffb_init();
            SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/fmedia\nmenu_fb = " FAKEFB1 "\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            sleep(2);
            #define FKEY(id, ch, op) mk_key(id, ch, op, 0)
            #define FPRESS(id) do { FKEY(id, 0, 0); usleep(150000); FKEY(id, 0, 2); usleep(150000); } while (0)
            #define FBOOT() (ffb_var.xres == 240 && ffb_var.yres == 320 && ffb_var.xres_virtual == 240 && ffb_var.yres_virtual == 960)
            MCHECK(FLOG("MENU ready: .* Song list = ExtendRR$") && ffb_fix.smem_len == 460800 && FBOOT(), "F1 start: Song list = ExtendRR, fake fb1 in the RR's boot state (smem 460800, 240x320 virt 240x960)");
            /* 1. a driver that does not grow smem: refused after the set, old mode back, BROWSE falls back to stock */
            ffb_noalloc = 1;
            int oc = g_onkey_calls;
            FPRESS(0x0208);
            MCHECK(FLOG("MENU_FB1 too little memory after set 800x310: smem=460800 line=1600 need 496000") && FLOG("BRW_NOT_OPENED") && FLOG("BRW_FALLBACK"),
                   "F2 driver without growth: checked after the set, browser refused, fallback logged");
            MCHECK(FBOOT() && ffb_blank == FB_BLANK_POWERDOWN, "F3 refused: old mode restored, plane stays blanked");
            oc = g_onkey_calls; FPRESS(0x0208);
            MCHECK(g_onkey_calls == oc + 2, "F4 after the fallback, BROWSE press and release reach the player (not swallowed)");
            /* 2. the MODS menu still opens (400x316 fits the boot smem); switching Song list (ExtendRR -> PIONEER, d22) clears the fallback */
            ffb_noalloc = 0;
            mk_open(); usleep(200000);
            MCHECK(FLOG("MENU_FB1 shown 400x316 at 200,82") && ffb_var.xres == 400 && ffb_x == 200 && ffb_y == 82 && ffb_blank == FB_BLANK_UNBLANK && ffb_fix.smem_len == 460800,
                   "F5 MODS menu on fb1: 400x316 at 200,82, unblanked, no growth needed");
            mk_row("MODS", "Song list"); mk_flip(); usleep(100000);
            for (int i = 0; i < 4 && mr.open; i++) { FKEY(0x4207, 0, 0); FKEY(0x4207, 0, 2); usleep(300000); mr_read(0); }      /* BACK from its page, page by page */
            MCHECK(FLOG("MENU_SET Song list -> STOCK") && !FLOG("MODERN") && FLOG("MENU_CLOSED (BACK)") && FBOOT() && ffb_blank == FB_BLANK_POWERDOWN,
                   "F6 Song list ExtendRR -> PIONEER in the menu; menu closed, fb1 back in its boot mode and blanked");
            /* MODS again only from the stick's settings: the value changes (stock, then mods), as on two re-inserts */
            SETCFG("rrfx = on\nbrowse = on\nbrowser = stock\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/fmedia\nmenu_fb = " FAKEFB1 "\n"); usleep(900000);
            SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nbrowse_settle_ms = 200\nbrowse_media = /dev/shm/extendrr/fmedia\nmenu_fb = " FAKEFB1 "\n"); usleep(900000);
            MCHECK(FLOG("MENU Song list from ExtendRR.txt -> ExtendRR"), "F6b browser = mods read again from the settings: Song list = ExtendRR (the fallback cleared)");
            /* 3. the real driver: smem grows, the browser shows at 800x310, 0,0, opaque */
            truncate(FAKEFB1, 0); truncate(FAKEFB1, ffb_fix.smem_len);   /* clear the menu's pixels: F9 sees only the browser */
            oc = g_onkey_calls; int puts0 = ffb_puts;
            FKEY(0x0208, 0, 0); usleep(400000); FKEY(0x0208, 0, 2); usleep(200000);
            MCHECK(g_onkey_calls == oc && FLOG("MENU_FB1 set 800x310: driver grew smem 460800 -> 496000") && FLOG("MENU_FB1 shown 800x310 at 0,0"),
                   "F7 BROWSE (from the boot smem, no Screenshot first): mode set, driver grows smem, browser shown; key kept from the player");
            MCHECK(ffb_var.xres == 800 && ffb_var.yres == 310 && ffb_x == 0 && ffb_y == 0 && ffb_alpha == 255 && ffb_blank == FB_BLANK_UNBLANK && ffb_puts == puts0 + 1,
                   "F8 plane: 800x310 at 0,0, alpha 255, unblanked, one mode set");
            { int fd = open(FAKEFB1, O_RDONLY); static uint16_t row[800]; int nz = 0;
              for (int y = 0; y < 310 && fd >= 0; y += 31) { pread(fd, row, sizeof row, (off_t)y * 1600); for (int x = 0; x < 800; x++) nz += row[x] != 0; }
              if (fd >= 0) close(fd);
              MCHECK(nz > 200, "F9 the browser's pixels are in fb1's memory (line 1600)"); }
            FPRESS(0x0208);
            MCHECK(FLOG("BRW_CLOSED") && FBOOT() && ffb_blank == FB_BLANK_POWERDOWN && ffb_x == 0 && ffb_y == 0, "F10 BROWSE again closes: blanked, 0,0, boot mode restored");
            FKEY(0x0208, 0, 0); usleep(400000); FKEY(0x0208, 0, 2); usleep(200000);
            MCHECK(system("grep -c 'MENU_FB1 shown 800x310 at 0,0' /dev/shm/extendrr/extendrr.log | grep -qx 2") == 0 && ffb_fix.smem_len == 496000,
                   "F11 reopen works; smem stays grown (no second growth)");
            FPRESS(0x0208);
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        int ap = !strcmp(mode, "browse_ap");         /* the same start, then AUTO PLAY MODE in the song list; ends there */
        if (ap || !strcmp(mode, "browse")) {
            uintptr_t bp[] = { 0x1e2a000, 0x1e2f000 };
            for (unsigned i = 0; i < sizeof bp / sizeof *bp; i++) map_page(bp[i]);
            #define BLOG(pat) (system("grep -q -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            const char *M = "/dev/shm/extendrr/bmedia";
            system("rm -rf /dev/shm/extendrr/bmedia /dev/shm/extendrr/shot-*.raw /dev/shm/extendrr/usb[12].pdb; mkdir -p /dev/shm/extendrr/bmedia/usb2/sdb1/PIONEER/rekordbox "
                   "/dev/shm/extendrr/bmedia/usb1/sda/.PIONEER/rekordbox /dev/shm/extendrr/bmedia/usb1/mfi/PIONEER/rekordbox /dev/shm/extendrr/bmedia/usb3/sdc1");
            make_pdb("/dev/shm/extendrr/bmedia/usb2/sdb1/PIONEER/rekordbox/export.pdb");
            brw_stems_index(M);                                      /* d30 step 10 (d): index.json lists track 303 */
            system("cp /dev/shm/extendrr/bmedia/usb2/sdb1/PIONEER/rekordbox/export.pdb /dev/shm/extendrr/bmedia/usb1/sda/.PIONEER/rekordbox/; "
                   "cp /dev/shm/extendrr/bmedia/usb2/sdb1/PIONEER/rekordbox/export.pdb /dev/shm/extendrr/bmedia/usb1/mfi/PIONEER/rekordbox/");
            /* deck 1 plays track 202 from usb2/sdb1, device kind 3; deck 2 empty */
            static uint32_t pe[8], vec[2], player[2][64], ro[2][4]; static char impl[2][256];
            W32(0x10d68b0) = (uint32_t)(uintptr_t)pe; pe[3] = (uint32_t)(uintptr_t)&vec[0]; pe[4] = (uint32_t)(uintptr_t)&vec[2];
            for (int d = 0; d < 2; d++) { vec[d] = (uint32_t)(uintptr_t)player[d]; player[d][0xc8 / 4] = (uint32_t)(uintptr_t)ro[d]; ro[d][1] = (uint32_t)(uintptr_t)impl[d]; }
            snprintf(impl[0], sizeof impl[0], "%s/usb2/sdb1/Contents/\xc3\x89t\xc3\xa9 \xe6\x9d\xb1\xe4\xba\xac.flac", M);
            uint8_t *rec0 = (uint8_t *)(0x1e291a4 + 0x1610), *rec1 = rec0 + 0x5c;
            rec0[0] = 3; rec0[8] = 0; rec0[9] = 3; rec0[10] = 1; rec0[11] = 0; p32(rec0, 12, 202);
            W32(0x1e2f67c) = 1; W32(0x1e2f67c + 4) = 3; W32(0x1e2f67c + 0x14) = 0; W32(0x1e2f67c + 0x24) = 0; *(uint16_t *)(0x1e2f67c + 0x4c) = 2;
            { static uint16_t fb[800 * 480]; for (int i = 0; i < 800 * 480; i++) fb[i] = (uint16_t)(i * 2654435761u >> 16);
              FILE *o = fopen("/dev/shm/extendrr/fakefb0", "wb"); fwrite(fb, 2, 800 * 480, o); fclose(o); }
            if (ap) ap_standins();
            if (ap) SETCFG("rrfx = on\nautoplay = on\nbrowse = on\nbrowser = stock\nbrowse_settle_ms = 500\nbrowse_media = /dev/shm/extendrr/bmedia\nbrowse_fb0 = /dev/shm/extendrr/fakefb0\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
            else SETCFG("rrfx = on\nbrowse = on\nbrowser = stock\nbrowse_settle_ms = 500\nbrowse_media = /dev/shm/extendrr/bmedia\nbrowse_fb0 = /dev/shm/extendrr/fakefb0\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
            uint32_t slots_before[13]; static const uint32_t SLOTS[13] = { 0x4777f8 + 52, 0x4777f8 + 56, 0x4777f8 + 64, 0x46d3dc, 0x46d3cc, 0x46d3f4, 0x46d438,
                0x477960, 0x477964, 0x477968, 0x47795c, 0x46d3d4, 0x4771d4 };
            for (int i = 0; i < 13; i++) slots_before[i] = W32(SLOTS[i]);
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            sleep(4);
            MCHECK(BLOG("BROWSE on: libraries under"), "B1 browse module on (reads libraries; patches nothing)");
            MCHECK(system("grep -q -E 'BROWSE_CPU worker: (SCHED_IDLE, (on cpu1|core move refused)|SCHED_IDLE refused)' /dev/shm/extendrr/extendrr.log") == 0,
                   "B1b d33: the library worker asks for cpu1 idle time (logged, or why not)");
            MCHECK(BLOG("bmedia/usb2/sdb1/PIONEER/rekordbox/export.pdb: .* device kind 3, open rc=0, tracks 4 (rc=0), playlists 3 + folders 2 (rc=0), histories 1 (rc=0), corrupt pages 0, io errors 0"),
                   "B2 export.pdb read: 4 tracks, 3 playlists + 2 folders, 1 history, no corrupt pages; usb2 = device kind 3");
            MCHECK(BLOG("sample id=101 .* art=./PIONEER/Artwork/00001/a106.jpg."), "B2b full artwork page (rekordbox's short last index group) is read, not rejected");
            MCHECK(BLOG("usb1/sda/.PIONEER/rekordbox/export.pdb: .* device kind 2, open rc=0, tracks 4") && !BLOG("usb1/mfi"), "B3 hidden .PIONEER found too (usb1 = device kind 2); the phone folder (mfi) is skipped");
            MCHECK(BLOG("sample id=202 bpm=123.45 key=.11B. 301s .* title=.\xc3\x89t\xc3\xa9 \xe6\x9d\xb1\xe4\xba\xac. artist=.Second Artist."), "B4 fields come through: BPM, key, length, Unicode title, artist");
            MCHECK(BLOG("BROWSE_REC deck=1 state=3 music_id node=0 kind=3 browse=1 b3=0 id=202 |") && BLOG("BROWSE_REC deck=2 state=0"), "B5 deck load records logged (music_id decoded)");
            MCHECK(BLOG("BROWSE_ID deck=1 device kind 3 track id 202 -> /dev/shm/extendrr/bmedia/usb2/sdb1 MATCH"), "B6 id matched to the stick holding the deck's file");
            MCHECK(BLOG("BROWSE_ID deck=1 device kind 3 track id 202 -> /dev/shm/extendrr/bmedia/usb1/sda same id, other file"), "B7 same id on the other stick is told apart (path differs)");
            MCHECK(BLOG("BROWSE_UI mode=1 device=3 menu=0 songinfo=0 depth=2"), "B8 browser state logged");
            p32(rec1, 0, 3); rec1[9] = 2; rec1[10] = 1; p32(rec1, 12, 999); strcpy(impl[1], "/media/usb1/sda1/x.mp3");
            *(uint16_t *)(0x1e2f67c + 0x4c) = 3; usleep(800000);
            MCHECK(BLOG("BROWSE_ID deck=2 device kind 2 track id 999: not in any parsed library") && BLOG("BROWSE_UI mode=1 device=3 menu=0 songinfo=0 depth=3"),
                   "B9 changes logged; an unknown id is reported, nothing guessed");
            /* d22: the XZ shell is parked: no shell model lines, no RAM copies of the exports */
            MCHECK(!BLOG("SHELL_MODEL") && !BLOG("BROWSE_XZ") && access("/dev/shm/extendrr/usb1.pdb", F_OK) != 0 && access("/dev/shm/extendrr/usb2.pdb", F_OK) != 0 &&
                   system("test -z \"$(find /dev/shm/extendrr/bmedia -type f ! -name export.pdb ! -path */CDJMODS/*)\" && ! ls /dev/shm/extendrr/*.tmp >/dev/null 2>&1") == 0,
                   "L1 lean: no shell model, no XZ library, no RAM copy of an export; nothing written under the sticks");
            MCHECK(BLOG("BROWSE_ID deck=1 device kind 3 track id 202 -> /dev/shm/extendrr/bmedia/usb2/sdb1 MATCH (library ./Contents/"),
                   "L2 BROWSE_ID comes from our own table again (same line as B6/B7)");
            /* Screenshot through the MODS menu: More... > Logs and tests */
            if (ap) { mk_open(); mk_row("Decks", "Autoplay"); mk_push(); usleep(150000);          /* ON (in the player's table) -> OFF */
            { int off = ap_table[35 + 34]; mk_push(); usleep(150000);
              MCHECK(off == 144 && ap_table[35 + 34] == 145 && BLOG("AUTOPLAY_SET OFF in the MODS menu: the player.s setting is now OFF") && BLOG("AUTOPLAY_SET ON in the MODS menu: the player.s setting is now ON"),
                     "AP0 menu row Autoplay: shows the player's own setting and changes it through the player's own function, both ways"); }
            mk_shut(); }
            mk_open(); mk_row("Logs and tests", "Screenshot"); usleep(100000);
            system("cp /dev/shm/extendrr/menu.raw ./menu_browse.raw");
            struct stat mst; int msz = stat("/dev/shm/extendrr/menu.raw", &mst) == 0 && mst.st_size == 400 * 316 * 2;
            mk_push(); sleep(2);
            MCHECK(msz && BLOG("MENU_CLOSED (Screenshot)") && BLOG("MENU_FB1_PROBE bench: skipped") && BLOG("MENU_SHOT screenshot of the screen in 0.7 s rc=0"),
                   "B10 menu: Screenshot (the same 400x316 box) closes the menu and asks for a shot");
            MCHECK(system("cmp -s /dev/shm/extendrr/shot-1.raw /dev/shm/extendrr/fakefb0") == 0 && BLOG("BROWSE_SHOT /dev/shm/extendrr/shot-1.raw written"),
                   "B11 screenshot = the screen's pixels, 800x480 RGB565");
            /* it waits for the stick with ExtendRR.txt, and goes there as a picture (shot_file.c; its rules one by one: host_shot_test.c) */
            { int waits = BLOG("SHOT_WAITS 1 in memory: no stick with ExtendRR.txt"), ms = 0;
              system("mkdir -p /dev/shm/extendrr/bmedia/usb1/shot1 && echo > /dev/shm/extendrr/bmedia/usb1/shot1/ExtendRR.txt");
              while (!BLOG("SHOT_SAVED .*/usb1/shot1/ExtendRR_LOG/screenshots/shot-1.png: ") && ms < 40000) { usleep(500000); ms += 500; }
              MCHECK(waits && ms >= 6000 && ms < 40000 && system("head -c 8 /dev/shm/extendrr/bmedia/usb1/shot1/ExtendRR_LOG/screenshots/shot-1.png | od -An -tx1 | grep -q '89 50 4e 47 0d 0a 1a 0a' && ! [ -e /dev/shm/extendrr/shot-1.raw ] && [ $(ls /dev/shm/extendrr/bmedia/usb1/shot1/ExtendRR_LOG/screenshots | wc -l) -eq 1 ]") == 0,
                     "B11b without that stick it waits; put in, it is left alone at first, then the picture is on it and the memory free");
              system("rm -rf /dev/shm/extendrr/bmedia/usb1/shot1; rmdir /dev/shm/extendrr/bmedia/usb1 2>/dev/null"); }
            /* ---- d18 MODS browser ---- */
            { static const uint32_t code[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001,   /* stock guard words */
                  0xe59f3020, 0xe5834000, 0xe5832008, 0xe5901000, 0xe583100c, 0xe5901004, 0xe5831010,
                  0xe28dd048, 0xe3a00001, 0xe8bd81f0, 0x00138f00 };                                 /* record deck, mode, music_id; return 1 */
              map_page(0x138000); memcpy((void *)0x138ae4, code, sizeof code); __builtin___clear_cache((char *)0x138ae4, (char *)0x138ae4 + sizeof code); }
            volatile uint32_t *got = (volatile uint32_t *)0x138f00; got[0] = 0xffffffffu;
            p32(rec1, 0, 18);
            #define BKEY(id, ch, op) mk_key(id, ch, op, 0)
            #define BPRESS(id, ch) do { BKEY(id, ch, 0); BKEY(id, ch, 2); usleep(150000); } while (0)
            #define BTURN(d) do { mk_key(0x4206, 1, 4, d); usleep(60000); } while (0)
            #define BPUSH() do { BKEY(0x4206, 0, 0); BKEY(0x4206, 0, 2); usleep(120000); } while (0)
            #define BBACK() do { BKEY(0x4207, 0, 0); BKEY(0x4207, 0, 2); usleep(120000); } while (0)
            #define DUMPSZ(n) (stat("/dev/shm/extendrr/menu.raw", &mst) == 0 && mst.st_size == (n))
            #define SAVE(f) system("cp /dev/shm/extendrr/menu.raw ./" f)
            #define SAMEDUMP(f) (system("cmp -s /dev/shm/extendrr/menu.raw ./" f) == 0)
            #define BCOUNT(pat, n) (system("grep -c '" pat "' /dev/shm/extendrr/extendrr.log | grep -qx " #n) == 0)
            int oc = g_onkey_calls;
            BPRESS(0x0208, 0);
            MCHECK(g_onkey_calls == oc + 2 && !BLOG("BRW_OPEN"), "B21 Song list = PIONEER: BROWSE press and release reach the player, nothing opens");
            /* Song list = ExtendRR from the stick's settings */
            SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nstems = on\nbrowse_settle_ms = 500\nbrowse_media = /dev/shm/extendrr/bmedia\nbrowse_fb0 = /dev/shm/extendrr/fakefb0\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
            usleep(900000);
            MCHECK(BLOG("MENU Song list from ExtendRR.txt -> ExtendRR") && !BLOG("MENU_SET Song list -> ExtendRR"), "B14 browser = mods in ExtendRR.txt (read again when it changes): Song list = ExtendRR");
            oc = g_onkey_calls;
            BKEY(0x0208, 0, 0); usleep(200000); BKEY(0x0208, 0, 2); usleep(100000);
            MCHECK(g_onkey_calls == oc && BLOG("BRW_OPEN_KEY BROWSE") && DUMPSZ(800 * 310 * 2) && BLOG("MENU_SHOWN bench: drawing 800x310"),
                   "B22 Song list = ExtendRR: BROWSE press and release kept from the player; browser drawn 800x310");
            for (int i = 0; i < 40 && !BLOG("BRW_VIEW level=0"); i++) usleep(100000);          /* the line comes after the picture, on a busy computer a while after */
            MCHECK(BLOG("BRW_VIEW level=0 src=0 cat=0 n=6 cur=3 .USB1."), "B23 two sticks: on USB1, of BEST MATCHES, USB1, USB2, UP NEXT");
            SAVE("brw_src.raw");
            oc = g_onkey_calls;
            BTURN(1);
            MCHECK(g_onkey_calls == oc && !SAMEDUMP("brw_src.raw"), "B24 knob turn held back from the player; cursor moves (frame changes)");
            BTURN(-20); BPUSH();
            MCHECK(BLOG("BRW_VIEW level=1 src=2 cat=0 n=11 cur=0 .TRACK."), "B25 push on USB1: the categories; of the places only those with songs (KEY, BPM, RATING, DATE ADDED)");
            BPUSH();
            MCHECK(BLOG("BRW_VIEW level=3 src=2 cat=0 n=4 cur=0 .Alpha Night."), "B26 TRACK: all 4 tracks, title order");
            SAVE("brw_tracks.raw");
            if (ap) { sleep(2); BTURN(1); BTURN(-1); }     /* the stems list is read every 2 s; the menu row above moved that moment */
            brw_stems_checks();                                      /* d30 step 10 (d): tests/harness_brwstems.c */
            BTURN(1); oc = g_onkey_calls;
            BPRESS(0x4310, 2); usleep(200000);
            MCHECK(got[0] == 1 && got[2] == 3 && got[3] == 0x00010200u && got[4] == 303 && g_onkey_calls == oc,
                   "B27 LOAD 2 on the 2nd track: load function called with deck 2 (1), mode 3, music_id {0, USB1 = 2, library 1, 0, id 303}; LOAD kept from stock");
            MCHECK(BLOG("BRW_LOAD deck=2 USB1 track id 303 .Beta.: asked the player (rc=1)"), "B15 load logged");
            rec1[9] = 2; p32(rec1, 12, 303); usleep(700000);
            MCHECK(BLOG("BRW_LOAD deck=2 confirmed: load record shows USB1 id 303"), "B16 confirmed from the deck's load record");
            SAVE("brw_marked.raw");
            MCHECK(!SAMEDUMP("brw_tracks.raw"), "B28 deck 2 marker drawn on the loaded track");
            /* d18c: one pending load per deck. LOAD 1 (deck 1 never shows it, as on a playing deck),
             * then LOAD 2 at once (deck 2 already shows it): both results arrive */
            BPRESS(0x4310, 1); BPRESS(0x4310, 2); usleep(600000);
            MCHECK(BCOUNT("BRW_LOAD deck=2 confirmed: load record shows USB1 id 303", 2), "B47 two LOADs in a row: deck 2's result is not lost to deck 1's pending load");
            usleep(1000000);
            MCHECK(BLOG("BRW_LOAD deck=1 NOT loaded: after 1[0-9][0-9][0-9] ms .*(XZ.s 1 s rule) -- deck playing?"),
                   "B48 ... and deck 1's refusal is reported about 1 s after LOAD (XZ's 1 s rule; shown in the browser)");
            got[0] = 0xffffffffu; p32(rec0, 0, 7);
            BPRESS(0x4310, 1); usleep(200000);
            MCHECK(got[0] == 0xffffffffu && BLOG("BRW_LOAD deck=1 id 303 by hand: the deck is loading (state 7), kept until it can take it"), "B17 deck still loading: not asked, the press is kept");
            BBACK(); usleep(200000); MCHECK(BLOG("BRW_LOAD deck=1 the kept press for id 303 is over after .*: taken back") && got[0] == 0xffffffffu, "B17b BACK takes it back, and the list stays");
            p32(rec0, 0, 18); *(volatile uint32_t *)0x138af0 = 0xe1a00000u;
            BPRESS(0x4310, 1); usleep(200000);
            MCHECK(got[0] == 0xffffffffu && BLOG("BRW_LOAD refused: load function at 0x138ae4 is not stock"), "B18 load function not stock: not called");
            *(volatile uint32_t *)0x138af0 = 0xe1a00001u;
            /* the library is re-read while the browser is open: same place, by id */
            system("dd if=/dev/zero bs=4096 count=1 >> /dev/shm/extendrr/bmedia/usb1/sda/.PIONEER/rekordbox/export.pdb 2>/dev/null");
            for (int i = 0; i < 60 && !BLOG("BRW_RELOAD library changed: level 3, 4 items, cursor 1"); i++) usleep(200000);
            MCHECK(BLOG("BRW_RELOAD library changed: level 3, 4 items, cursor 1") && BLOG("BRW_VIEW level=3 src=2 cat=0 n=4 cur=1 .Beta."),
                   "B29 library re-read while open: the view stays on the same track (by id)");
            /* playlists: BACK to categories (cursor on TRACK), PLAYLIST, folder Sets, playlist Opening */
            BBACK();
            MCHECK(BLOG("BRW_VIEW level=1 src=2 cat=0 n=11 cur=0 .TRACK."), "B30 BACK: up to the categories, cursor on where we came from");
            BTURN(1); BPUSH();
            MCHECK(BLOG("BRW_VIEW level=2 src=2 cat=1 n=2 cur=0 .Sets."), "B31 PLAYLIST: root has folder Sets and playlist Empty, in order");
            BPUSH();
            MCHECK(BLOG("BRW_VIEW level=2 src=2 cat=1 n=2 cur=0 .Summer."), "B32 into folder Sets: Summer (folder), Opening");
            BTURN(1); BPUSH();
            MCHECK(BLOG("BRW_VIEW level=3 src=2 cat=1 n=2 cur=0 .Alpha Night."), "B33 playlist Opening: its 2 tracks in playlist order");
            SAVE("brw_playlist.raw");
            BTURN(1); got[0] = 0xffffffffu;
            BPRESS(0x4310, 1); usleep(200000);
            MCHECK(got[0] == 0 && got[3] == 0x00010200u && got[4] == 202, "B34 LOAD 1 in a playlist: deck 1, USB1 id 202 (Unicode title)");
            if (ap) {
            ap_n = 0; ap_rc = -1;                                    /* AUTO PLAY MODE in that playlist (2 songs) */
            BTURN(-1); got[0] = 0xffffffffu; BPRESS(0x4310, 1); for (int i = 0; i < 30 && got[0] == 0xffffffffu; i++) usleep(50000);      /* the record never showed the LOAD before it: this one is kept for up to a second */
            { uint32_t first = got[4]; got[0] = 0xffffffffu; p32(rec0, 0, 18); rec0[9] = 2; rec0[10] = 1; p32(rec0, 12, first); p32(rec0, 16, 1); p32(rec0, 20, 50); p32(rec0, 24, 0);      /* as the unit writes a load by id */
              usleep(600000); int r = AP_ASK(1);                     /* a song by hand has just come: it does not end within half a second */
              MCHECK(first != 202 && !r && got[0] == 0 && got[2] == 3 && got[3] == 0x00010200u && got[4] == 202 && !ap_n,
                     "AP1 the first song ends: the playlist's second is asked for on the same deck; the player is told no next song, its own function is not asked");
              p32(rec0, 12, 202); usleep(600000); got[0] = 0xffffffffu; r = AP_ASK(1);
              MCHECK(!r && got[0] == 0xffffffffu && ap_n == 1 && BLOG("AUTOPLAY deck 1: song 2 of 2 of our list is loaded") && BLOG("AUTOPLAY deck 1: that was the last song"),
                     "AP2 it arrives, and after it the list is at its end: the player's own function answers");
              { int c = g_onkey_calls; mk_key(0x4212, 1, 0, 0); mk_key(0x4212, 1, 2, 0); usleep(400000); MCHECK(g_onkey_calls == c && got[0] == 0 && got[4] == first && BLOG("TRACK_KEY deck 1: to song 1 of 2"), "AP2b TRACK SEARCH <: the song above it in our list, and the player does not see the key"); }
              p32(rec0, 12, first); p32(rec0, 16, 4); p32(rec0, 20, 5); p32(rec0, 24, 26); got[0] = 0xffffffffu; ap_rc = 0; r = AP_ASK(1);
              MCHECK(r == 1 && ap_n == 2 && got[0] == 0xffffffffu, "AP3 the same song from the player's own list (track number 4): the player goes on in its own list");
              p32(rec1, 12, 9999); r = AP_ASK(2); MCHECK(r == 1 && ap_n == 3 && got[0] == 0xffffffffu, "AP4 the other deck plays a song that is not from our list: the player's own function");
              /* that stick is pulled: its songs are not asked for any more */
              BPRESS(0x4310, 1); usleep(200000); p32(rec0, 12, first); p32(rec0, 16, 1); p32(rec0, 20, 50); p32(rec0, 24, 0); system("rm -rf /dev/shm/extendrr/bmedia/usb1"); sleep(3);
              got[0] = 0xffffffffu; ap_rc = -1; r = AP_ASK(1);
              MCHECK(!r && ap_n == 4 && got[0] == 0xffffffffu && BLOG("usb1/sda/.PIONEER/rekordbox/export.pdb: gone -- dropped"), "AP5 the stick is pulled: nothing of its list is asked for any more"); }
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
            }
            BBACK();
            MCHECK(BLOG("BRW_VIEW level=2 src=2 cat=1 n=2 cur=1 .Opening."), "B35 BACK from the playlist: cursor on Opening");
            BBACK(); BBACK();
            MCHECK(BLOG("BRW_VIEW level=1 src=2 cat=1 n=11 cur=1 .PLAYLIST."), "B36 BACK through the folder to the categories");
            BTURN(1); BPUSH();
            MCHECK(BLOG("BRW_VIEW level=2 src=2 cat=2 n=2 cur=0 .Night Artist."), "B37 ARTIST: 2 artists");
            BTURN(1); BPUSH();
            MCHECK(BLOG("BRW_VIEW level=3 src=2 cat=2 n=2 cur=0 ."), "B38 artist's tracks");
            BBACK(); BBACK(); BBACK(); oc = g_onkey_calls;
            MCHECK(BLOG("BRW_VIEW level=0 src=2 cat=2 n=6 cur=3 .USB1."), "B39 BACK to the sources, cursor on USB1");
            BBACK();
            MCHECK(BLOG("BRW_CLOSED (BACK)") && g_onkey_calls == oc, "B40 BACK at the top closes the browser (press kept)");
            oc = g_onkey_calls; BTURN(1); BPRESS(0x4310, 1);
            MCHECK(g_onkey_calls == oc + 3, "B19 browser closed: knob and LOAD are stock again");
            /* BROWSE while open: ours closes */
            BPRESS(0x0208, 0); oc = g_onkey_calls;
            MCHECK(BLOG("BRW_VIEW level=0 src=2 cat=2 n=6 cur=3") && BCOUNT("BRW_OPEN_KEY", 2), "B41 opened again where it was left");
            BPRESS(0x0208, 0);
            MCHECK(g_onkey_calls == oc && BLOG("BRW_CLOSED (top-row button)"), "B42 BROWSE again: our browser closes, and that is all: the player does not get it");
            /* SHIFT + BACK leaves the browser from any level, on the press; holding it does nothing more */
            BPRESS(0x0208, 0); BPUSH(); BPUSH(); oc = g_onkey_calls;
            { int before = LIVECOUNT("BRW_CLOSED .SHIFT . BACK.");
              mk_key(0x4103, 1, 0, 0); mk_key(0x4207, 0, 0, 0); usleep(150000);
              MCHECK(!before && LIVECOUNT("BRW_CLOSED .SHIFT . BACK.") == 1 && g_onkey_calls == oc + 1, "B43 SHIFT + BACK in the browser, some levels deep: all of it closes on the press, BACK is kept"); }
            mk_key(0x4207, 0, 1, 0); usleep(1000000);
            MCHECK(LIVECOUNT("MENU_OPEN") == 1 && !BLOG("BRW_CLOSED (MODS menu opened)"), "B49 held for longer: no MODS menu any more (only the one opened for B10)");
            mk_key(0x4207, 0, 3, 0); mk_key(0x4103, 1, 2, 0); usleep(150000);
            MCHECK(g_onkey_calls == oc + 2 && LIVECOUNT("MENU_OPEN") == 1, "B50 ... BACK's long press and release are kept too (only SHIFT reached the player)");
            BPRESS(0x0208, 0); mk_shift_menu(); usleep(250000);
            MCHECK(BLOG("BRW_CLOSED (MODS menu opened)") && LIVECOUNT("MENU_OPEN .SHIFT . MENU.") == 2 && DUMPSZ(400 * 316 * 2), "B50b SHIFT + MENU in the browser: it closes, the MODS menu opens");
            mk_shut();
            /* the screenshot is a row of the menu only. In the list SHIFT + push is the list's own, and SHIFT + TAG LIST its UP NEXT (a build without: the player's) */
            BPRESS(0x0208, 0); usleep(300000); oc = g_onkey_calls;
            { int shots = LIVECOUNT("BROWSE_SHOT .* written");
            mk_key(0x4103, 1, 0, 0); BKEY(0x4206, 0, 0); BKEY(0x4206, 0, 2); mk_key(0x4103, 1, 2, 0); usleep(800000);
            MCHECK(LIVECOUNT("BROWSE_SHOT .* written") == shots && g_onkey_calls == oc + 2 && BCOUNT("BRW_CLOSED (top-row button)", 1),
                   "B51 SHIFT + push in the browser: no screenshot, the push kept from the player, the browser stays open");
            mk_shift_menu(); usleep(250000); mk_row("Logs and tests", "Screenshot"); BKEY(0x4206, 0, 0); BKEY(0x4206, 0, 2); usleep(1300000);
            MCHECK(BLOG("BROWSE_SHOT /dev/shm/extendrr/shot-2.raw written") && system("cmp -s -n 768000 /dev/shm/extendrr/shot-2.raw /dev/shm/extendrr/fakefb0") == 0,
                   "B52 the menu's row, after the list: written, and it is what was on the screen then"); }
            BPRESS(0x0208, 0); usleep(300000);
            BPRESS(0x0208, 0);
            /* INFO in the browser: a tap is the list's own where it has a use for it, else as before: it closes, and the player gets INFO */
            BPRESS(0x0208, 0); usleep(150000); oc = g_onkey_calls;
            { int closed = LIVECOUNT("BRW_CLOSED .top-row button."), opened = LIVECOUNT("BRW_OPEN_KEY");
              BKEY(0x0205, 0, 0); usleep(150000);
              int waits = g_onkey_calls == oc && LIVECOUNT("BRW_CLOSED .top-row button.") == closed;
              BKEY(0x0205, 0, 2); usleep(150000);
#if __has_include("../src/mods/browse/browser_info.c")
              MCHECK(waits && g_onkey_calls == oc && LIVECOUNT("BRW_CLOSED .top-row button.") == closed && LIVELOG("MENU_KEY INFO tap of .* the song list.s own") && LIVECOUNT("BRW_INFO on") == 1,
                     "B45 INFO tap in the browser: its song info, the list stays, the player sees nothing");
              BKEY(0x0205, 0, 0); usleep(100000); BKEY(0x0205, 0, 2); usleep(150000);
              MCHECK(LIVECOUNT("BRW_INFO off") == 1 && LIVECOUNT("BRW_CLOSED .top-row button.") == closed && g_onkey_calls == oc, "B45b the next tap takes it away again");
#else
              MCHECK(waits && g_onkey_calls == oc + 2 && LIVECOUNT("BRW_CLOSED .top-row button.") == closed + 1, "B45 INFO tap in the browser: nothing until it is let go, then the browser closes and the player gets INFO");
              BPRESS(0x0208, 0); usleep(150000); oc = g_onkey_calls; opened++;
#endif
              int infos = LIVECOUNT("BRW_INFO ");
              BKEY(0x0205, 0, 0); usleep(800000); BKEY(0x0205, 0, 1); usleep(200000); BKEY(0x0205, 0, 3); usleep(100000);
              MCHECK(g_onkey_calls == oc && LIVECOUNT("MENU_OPEN .INFO hold.") == 1 && DUMPSZ(400 * 316 * 2) && LIVECOUNT("BRW_INFO ") == infos, "B46 ... and holding it opens the MODS menu (press, hold and release kept), the list hears nothing of it");
              mr_read(0); mk_row("MODS", "Song list"); mk_flip(); mk_shut(); oc = g_onkey_calls;      /* d22: ExtendRR -> PIONEER */
              BPRESS(0x0208, 0);
              MCHECK(BLOG("MENU_SET Song list -> STOCK") && !BLOG("MODERN") && g_onkey_calls == oc + 2 && LIVECOUNT("BRW_OPEN_KEY") == opened,
                     "B44 Song list ExtendRR -> PIONEER: BROWSE is the player's again"); }
            brw_stock_badge_checks();                                /* d30 step 10 (d): tests/harness_brwstems.c */
            upnext_checks();
            fails += savelog_checks(M);                              /* harness_menu.c */
            /* the player rewrites export.pdb (history): read again only after it settles, keep the old one meanwhile */
            system("dd if=/dev/zero bs=4096 count=1 >> /dev/shm/extendrr/bmedia/usb2/sdb1/PIONEER/rekordbox/export.pdb 2>/dev/null");
            usleep(250000);
            int kept = !BLOG("usb2/sdb1/PIONEER/rekordbox/export.pdb: 73728 bytes") && !BLOG("usb2/sdb1/PIONEER/rekordbox/export.pdb: gone");
            sleep(2);
            MCHECK(kept && BLOG("bmedia/usb2/sdb1/PIONEER/rekordbox/export.pdb: 73728 bytes"), "B20 changed export: old library kept until it settles, then read again");
            upnext_browse_held();
            system("rm -rf /dev/shm/extendrr/bmedia/usb2/sdb1"); sleep(2);
            upnext_browse_let_go();
            MCHECK(BLOG("usb2/sdb1/PIONEER/rekordbox/export.pdb: gone -- dropped"), "B12 stick removed: its library is dropped");
            LIVE_BROWSE();
            (void)slots_before;   /* rrfx and the menu patch their own slots; the probe adds none */
            MCHECK(system("test $(grep -c PATCHED /dev/shm/extendrr/extendrr.log) -eq 8") == 0 && !BLOG("HOOKED"),
                   "B13 the probe patches and hooks nothing (only rrfx's 7 slots and the menu's onKey, as without it)");
            MCHECK(BLOG("CORE_READY"), "M4 core ready");
            system("grep -E 'BROWSE|MENU_SHOT|MENU_FB1_PROBE' /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "flac")) {
            uintptr_t fp[] = { 0x3d000, 0x40000, 0x2e000, 0x21e000, 0x35000, 0x36000, 0x3a7000, 0x1c5000, 0x14a000 };
            for (unsigned i = 0; i < sizeof fp / sizeof *fp; i++) map_page(fp[i]);
            #define HOOKSITE(a, w0, w1, popw, fn) do { uint32_t *o_ = (uint32_t *)(a); o_[0] = (w0); o_[1] = (w1); o_[2] = (popw); o_[3] = 0xe51ff004; \
                o_[4] = (uint32_t)(uintptr_t)(fn); __builtin___clear_cache((char *)o_, (char *)(o_ + 5)); } while (0)
            HOOKSITE(0x40220, 0xe92d4070, 0xe1a05001, 0xe8bd4070, s_ew);
            HOOKSITE(0x2ec34, 0xe92d45f0, 0xe3002694, 0xe8bd45f0, s_fileopen);
            HOOKSITE(0x21e884, 0xe92d4030, 0xe1a00001, 0xe8bd4030, s_dbsa);
            HOOKSITE(0x1c5b7c, 0xe92d4ff0, 0xe1a05000, 0xe8bd4ff0, s_wav_parse);
            stub(0x14a2f8, s_vread); stub(0x14a3cc, s_vseek); stub(0x14aaf4, s_vlen);
            { uint32_t *t = (uint32_t *)0x3d288; t[0] = 0xe52de004; /* push {lr} */
              t[1] = 0xeb000000u | ((((int32_t)0x40220 - (int32_t)(0x3d28c + 8)) >> 2) & 0xffffff); /* bl endsWithIgnoreCase */
              t[2] = 0xe49df004; /* pop {pc} */ __builtin___clear_cache((char *)t, (char *)(t + 3)); }
            static const uint32_t WV[10] = { 0, 0x3a7678, 0x36088, 0x36104, 0x35cd8, 0x359a0, 0x2db30, 0x2db34, 0x36230, 0x2db38 };
            for (int i = 0; i < 10; i++) W32(0x3a7638 + 4 * i) = WV[i];
            stub(0x36088, s_wav_d1); stub(0x36104, s_wav_d0); stub(0x35cd8, s_wav_analyze);
            stub(0x36900, (void *)fs_delete); fs_vt[1] = 0x36900;
            fs_vt[2] = (uint32_t)(uintptr_t)fs_len; fs_vt[4] = (uint32_t)(uintptr_t)fs_read; fs_vt[23] = (uint32_t)(uintptr_t)fs_set;
            SETCFG("rrfx = on\nflac = on\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(400000);
            #define LOGF(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            MCHECK(LOGF("FLAC on") && LOGF("HOOKED 0x40220") && LOGF("HOOKED 0x2ec34") && LOGF("HOOKED 0x21e884"), "L1 three hooks in, FLAC on");
            typedef int (*ewf)(const char *, const char *);
            int via_load = ((ewf)(uintptr_t)0x3d288)("/x/Track One.FLAC", ".WAV");
            int other = ((ewf)(uintptr_t)0x40220)("/x/Track One.FLAC", ".WAV");
            int wav = ((ewf)(uintptr_t)0x3d288)("/x/a.wav", ".WAV"), mp3 = ((ewf)(uintptr_t)0x3d288)("/x/a.mp3", ".WAV");
            MCHECK(via_load == 1 && other == 0 && wav == 1 && mp3 == 0, "L2 only loadFile's .WAV test sees .flac as WAV; everything else unchanged");
            typedef int (*ftf)(void *, const uint16_t *);
            static const uint16_t n1[] = { 'S','o','n','g','.','F','l','A','c',0 }, n2[] = { 'a','.','o','g','g',0 };
            MCHECK(((ftf)(uintptr_t)0x21e884)(0, n1) == 11 && ((ftf)(uintptr_t)0x21e884)(0, n2) == -1, "L3 folder listing: .flac listed (as WAV), other unknown types still hidden");
            /* load: reader = a FileReadWav, as loadFile builds it */
            typedef int (*fof)(void *, const void *);
            typedef void (*frf)(void *, unsigned long, float *, unsigned long);
            typedef void (*dtf)(void *);
            static float buf[2 * 4096];
            struct { const char *file; int rate, ch; double f1, a1, f2, a2; } T[3] = {
                { "t44.flac", 44100, 2, 440, 0.5, 1000, 0.25 }, { "t96.flac", 48000, 2, 440, 0.5, 30000, 0.3 }, { "t48m.flac", 48000, 1, 700, 0.6, 0, 0 } };
            for (int ti = 0; ti < 3; ti++) {
                static uint8_t rd[0x6f0], track[0x694];
                memset(rd, 0, sizeof rd); memset(track, 0, sizeof track);
                *(uint32_t *)rd = 0x3a7640; strcpy((char *)track, T[ti].file);
                int rc = ((fof)(uintptr_t)0x2ec34)(rd, track);
                uint32_t frames = *(uint32_t *)(rd + 20), rate = *(uint32_t *)(rd + 24); uint16_t ch = *(uint16_t *)(rd + 28);
                printf("     %s: rc=%d rate %u frames %u ch %u vptr %s\n", T[ti].file, rc, rate, frames, ch, *(uint32_t *)rd != 0x3a7640 ? "ours" : "WAV");
                MCHECK(rc == 0 && rate == (uint32_t)T[ti].rate && frames == (uint32_t)T[ti].rate * 3 && ch == 2 && *(uint32_t *)rd != 0x3a7640,
                       ti == 0 ? "L4 44.1 kHz 16-bit FLAC opens: rate, length, stereo" : ti == 1 ? "L5 96 kHz 24-bit FLAC opens as 48 kHz (halved)" : "L6 48 kHz mono FLAC opens as stereo");
                frf rdf = (frf)(uintptr_t)(*(uint32_t **)rd)[3];
                double worst = 0, c1 = 0, s1 = 0, c2 = 0, s2 = 0; int cnt = 0;
                uint32_t positions[] = { 0, 4096, 50000, 8192, (uint32_t)T[ti].rate * 3 - 4096 };   /* in order, then a jump back, then the end */
                for (unsigned pi = 0; pi < sizeof positions / sizeof *positions; pi++) {
                    uint32_t p0 = positions[pi]; rdf(rd, p0, buf, 4096);
                    for (int i = 0; i < 4096; i++) {
                        double t = (double)(p0 + i) / T[ti].rate;
                        double wl = T[ti].a1 * sin(2 * M_PI * T[ti].f1 * t);
                        if (ti == 0) { double wr = T[ti].a2 * sin(2 * M_PI * T[ti].f2 * t);
                            double d = fabs(buf[2*i] - wl) > fabs(buf[2*i+1] - wr) ? fabs(buf[2*i] - wl) : fabs(buf[2*i+1] - wr); if (d > worst) worst = d; }
                        else if (ti == 2) { double d = fabs(buf[2*i] - wl) + fabs(buf[2*i] - buf[2*i+1]); if (d > worst) worst = d; }
                        else if (p0 == 50000 && i > 200) { c1 += buf[2*i] * cos(2*M_PI*440*t); s1 += buf[2*i] * sin(2*M_PI*440*t);
                            c2 += buf[2*i] * cos(2*M_PI*30000*t); s2 += buf[2*i] * sin(2*M_PI*30000*t); cnt++; }
                    }
                }
                if (ti == 1) { double a = 2*sqrt(c1*c1+s1*s1)/cnt, b = 2*sqrt(c2*c2+s2*s2)/cnt;
                    double peak = 0; for (int i = 0; i < 8192; i++) if (fabs(buf[i]) > peak) peak = fabs(buf[i]);
                    printf("     96k: 440 Hz %.4f, 30 kHz left %.5f\n", a, b);
                    MCHECK(fabs(a - 0.5) < 0.01 && b < 0.005, "L7 96 kHz: music kept, content above 24 kHz filtered out before halving"); }
                else { printf("     worst sample error %.2g\n", worst);
                    MCHECK(worst < (ti == 0 ? 1.0 / 16384 : 1.0 / 8192), ti == 0 ? "L8 44.1k samples exact, both channels, also after a jump back and near the end" : "L9 mono on both sides, exact"); }
                rdf(rd, (uint32_t)T[ti].rate * 3 + 100, buf, 64);
                { int z = 1; for (int i = 0; i < 128; i++) if (buf[i] != 0.f) z = 0; MCHECK(z, "L10 past the end: silence"); }
                int d0 = g_wav_d0; ((dtf)(uintptr_t)(*(uint32_t **)rd)[1])(rd);
                MCHECK(g_wav_d0 == d0 + 1, "L11 delete: our state freed, then the player's own destructor runs");
            }
            { static uint8_t rd[0x6f0], track[0x694]; memset(rd, 0, sizeof rd); memset(track, 0, sizeof track);
              *(uint32_t *)rd = 0x3a7640; strcpy((char *)track, "notreally.flac");
              int rc = ((fof)(uintptr_t)0x2ec34)(rd, track);
              MCHECK(rc != 0 && LOGF("FLAC_LOAD failed"), "L12 a broken .flac: load refused cleanly (the player shows its own error)"); }
            /* d29 step 2: a FLAC with an ID3v2 tag in front (6,846 bytes, as the c2pa stamp on T2_flac44.flac) */
            { FILE *a = fopen("t44.flac", "rb"), *o = fopen("t44id3.flac", "wb"); static uint8_t buf[1 << 20]; size_t n = fread(buf, 1, sizeof buf, a); fclose(a);
                uint32_t tl = 6846 - 10; uint8_t hd[10] = { 'I', 'D', '3', 3, 0, 0, (uint8_t)(tl >> 21 & 127), (uint8_t)(tl >> 14 & 127), (uint8_t)(tl >> 7 & 127), (uint8_t)(tl & 127) };
                fwrite(hd, 1, 10, o); static uint8_t pad[6836]; memcpy(pad, "GEOB", 4); fwrite(pad, 1, tl, o); fwrite(buf, 1, n, o); fclose(o); }
            { static uint8_t rd[0x6f0], track[0x694]; memset(rd, 0, sizeof rd); memset(track, 0, sizeof track);
              *(uint32_t *)rd = 0x3a7640; strcpy((char *)track, "t44id3.flac");
              int rc = ((fof)(uintptr_t)0x2ec34)(rd, track);
              uint32_t frames = *(uint32_t *)(rd + 20), rate = *(uint32_t *)(rd + 24);
              double worst = 1;
              if (rc == 0) { frf rdf = (frf)(uintptr_t)(*(uint32_t **)rd)[3]; worst = 0;
                  uint32_t positions[] = { 0, 50000, 4096 };
                  for (unsigned pi = 0; pi < 3; pi++) { rdf(rd, positions[pi], buf, 4096);
                      for (int i = 0; i < 4096; i++) { double t = (double)(positions[pi] + i) / 44100;
                          double d = fabs(buf[2*i] - 0.5 * sin(2 * M_PI * 440 * t)); if (d > worst) worst = d; } }
                  ((dtf)(uintptr_t)(*(uint32_t **)rd)[1])(rd); }
              printf("     t44id3: rc=%d rate %u frames %u worst %.2g\n", rc, rate, frames, worst);
              MCHECK(rc == 0 && rate == 44100 && frames == 44100 * 3 && worst < 1.0 / 16384, "L19 FLAC with an ID3 tag in front: loads and plays exactly (tag skipped)"); }
            { static uint8_t rd[0x6f0], track[0x694]; memset(rd, 0, sizeof rd); memset(track, 0, sizeof track);
              *(uint32_t *)rd = 0x3a7640; strcpy((char *)track, "t44.wav");
              ((fof)(uintptr_t)0x2ec34)(rd, track);
              MCHECK(*(uint32_t *)rd == 0x3a7640 && LOGF("LOAD .wav source 0"), "L13 a WAV load is left exactly as stock (logged once)"); }
            fx_flac();                                                        /* (harness_fixes.c) */
            /* d15: folder browsing reads title / length of a .flac through the WAV parser's slot */
            { typedef int (*waf)(void *, uint8_t *);
              static uint8_t info[2048]; uint32_t ctx[8] = { 0 };
              FILE *f = fopen("t44.flac", "rb"); ctx[1] = (uint32_t)(uintptr_t)f; memset(info, 0, sizeof info);
              int r = ((waf)(uintptr_t)0x1c5b7c)(ctx, info);
              printf("     info: r=%d len75=%u rate code %u ch %u fmt %u kbps %u flags79 0x%x\n", r, *(uint32_t *)(info + 8), info[78] & 15, (info[77] >> 3) & 7, info[77] & 7,
                     *(uint16_t *)(info + 70), info[79]);
              MCHECK(r == 0 && *(uint32_t *)(info + 8) == 226 && (info[78] & 15) == 4 && ((info[77] >> 3) & 7) == 2 && (info[77] & 7) == 5 && info[74] == 3 && (info[76] & 15) == 1,
                     "L14 folder FLAC: length, rate, channels filled in the player's track info");
              MCHECK(u16is(info + 80, "Test Title \xe4") && u16is(info + 592, "Some Artist") && u16is(info + 336, "An Album") && u16is(info + 1360, "Techno")
                     && (info[79] & 0x2e) == 0x2e, "L15 folder FLAC: title, artist, album, genre from the Vorbis comments (UTF-16, with \xe4)");
              fclose(f);
              f = fopen("t96.flac", "rb"); ctx[1] = (uint32_t)(uintptr_t)f; memset(info, 0, sizeof info);
              r = ((waf)(uintptr_t)0x1c5b7c)(ctx, info); fclose(f);
              MCHECK(r == 0 && (info[78] & 15) == 3 && info[80] == 0 && info[81] == 0, "L16 96 kHz FLAC listed as 48 kHz (what it plays at); no tags = empty title");
              f = fopen("notreally.flac", "rb"); ctx[1] = (uint32_t)(uintptr_t)f; memset(info, 0, sizeof info);
              r = ((waf)(uintptr_t)0x1c5b7c)(ctx, info); fclose(f);
              MCHECK(r == -1, "L17 not a FLAC: the WAV parser's answer stays");
              /* d29 step 2: an ID3v2 tag in front of fLaC (as the c2pa stamp on T2_flac44.flac: 6,846 bytes) */
              f = fopen("t44id3.flac", "rb"); ctx[1] = (uint32_t)(uintptr_t)f; memset(info, 0, sizeof info);
              r = ((waf)(uintptr_t)0x1c5b7c)(ctx, info); fclose(f);
              MCHECK(r == 0 && *(uint32_t *)(info + 8) == 226 && (info[78] & 15) == 4 && u16is(info + 80, "Test Title \xe4") && *(uint32_t *)(info + 16) > 6846,
                     "L18 FLAC with a 6,846-byte ID3 tag in front: read as FLAC (tag skipped, tags and length as L14-L15)"); }
            LIVE_FLAC();
            MCHECK(LOGF("CORE_READY"), "M4 core ready");
            system("grep -E 'FLAC|LOAD' /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strncmp(mode, "keys_", 5)) {
            uint32_t *k = (uint32_t *)0x11c6cc; k[0] = 0xe92d4070; k[1] = 0xe2505000; k[2] = 0xe8bd4070; k[3] = 0xe51ff004; k[4] = (uint32_t)(uintptr_t)s_dkn_c;
            __builtin___clear_cache((char *)k, (char *)(k + 5));
            int ok_mode = !strcmp(mode, "keys_openkey");
            SETCFG(ok_mode ? "rrfx = on\nkeys = openkey\nmenu_dump = /dev/shm/extendrr/menu.raw\n" : "rrfx = on\nkeys = camelot\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(400000);
            typedef int (*df)(int, uint32_t *);
            static const char *const T[][3] = {   /* database text, camelot, openkey */
                {"Am","8A","1m"}, {"C","8B","1d"}, {"G#m","1A","6m"}, {"Abm","1A","6m"}, {"F#","2B","7d"}, {"Gb","2B","7d"},
                {"5A","5A","10m"}, {"11B","11B","4d"}, {"12A","12A","5m"}, {"1m","8A","1m"}, {"12d","7B","12d"}, {"Dbm","12A","5m"}, {"C#m","12A","5m"} };
            int good = 1;
            for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
                k_set(T[i][0]); uint32_t o = 0; int rc = ((df)(uintptr_t)0x11c6cc)((int)i, &o);
                int g = rc == 0 && u16eq(o, T[i][ok_mode ? 2 : 1]);
                printf("     %-4s -> %s%s\n", T[i][0], T[i][ok_mode ? 2 : 1], g ? "" : "   WRONG");
                good &= g;
            }
            MCHECK(good, ok_mode ? "K5 Open Key: classic, Camelot and Open Key texts all shown as 1m..12d" : "K4 Camelot: classic, Camelot and Open Key texts all shown as 1A..12B");
            k_set("x?"); uint32_t o = 0; ((df)(uintptr_t)0x11c6cc)(99, &o);
            MCHECK(o == (uint32_t)(uintptr_t)k_dbobj, "K6 text that is not a key: left exactly as it was");
            { uint32_t o1 = 0, o2 = 0; k_set("Am");
              mk_choose("Display", "Keys", ok_mode ? -3 : -1); ((df)(uintptr_t)0x11c6cc)(1, &o1);       /* Keys: -> AS EXPORTED */
              mk_choose("Display", "Keys", ok_mode ? 1 : 3); ((df)(uintptr_t)0x11c6cc)(1, &o2);         /* -> CAMELOT / OPEN KEY */
              MCHECK(o1 == (uint32_t)(uintptr_t)k_dbobj && u16eq(o2, ok_mode ? "8A" : "1m") &&
                     system("grep -q 'MENU_SET Keys' /dev/shm/extendrr/extendrr.log") == 0,
                     "K7 MODS menu Keys: live switch to AS EXPORTED, then to another notation"); }
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "keys")) {
            uint32_t *g = (uint32_t *)0xfff50; g[0] = 0xe2400001; g[1] = 0xe3500017; g[2] = 0xe51ff004; g[3] = (uint32_t)(uintptr_t)s_gkn_rest;
            uint32_t *k = (uint32_t *)0x11c6cc; k[0] = 0xe92d4070; k[1] = 0xe2505000; k[2] = 0xe8bd4070; k[3] = 0xe51ff004; k[4] = (uint32_t)(uintptr_t)s_dkn_c;
            __builtin___clear_cache((char *)g, (char *)(g + 4)); __builtin___clear_cache((char *)k, (char *)(k + 5));
            SETCFG("rrfx = on\nkeys = probe\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(400000);
            typedef uint32_t (*gf)(int, int); typedef int (*df)(int, uint32_t *);
            uint32_t r1 = 0, r2 = ((gf)(uintptr_t)0xfff50)(5, 0), o = 0;
            for (int i = 0; i < 3; i++) r1 = ((gf)(uintptr_t)0xfff50)(5, 1);   /* same caller three times */
            int rc = ((df)(uintptr_t)0x11c6cc)(7, &o);
            MCHECK(r1 == (uint32_t)(uintptr_t)k_camelot && r2 == (uint32_t)(uintptr_t)k_classic && rc == 0 && o == (uint32_t)(uintptr_t)k_dbobj,
                   "K1 originals run unchanged through both hooks (results identical)");
            MCHECK(system("grep -q \"KEYS GetKeyName(key=5, style=1) from 0x.*utf16='1A'\" /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q \"KEYS GetKeyName(key=5, style=0) from 0x.*utf16='Abm'\" /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q \"KEYS DsqlKey_GetName(id=7) from 0x.*utf16='Am'\" /dev/shm/extendrr/extendrr.log") == 0,
                   "K2 each caller/argument logged with the returned text");
            MCHECK(system("test $(grep -c 'KEYS GetKeyName(key=5, style=1)' /dev/shm/extendrr/extendrr.log) -eq 1") == 0, "K3 repeated calls logged once");
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            system("grep KEYS /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strncmp(mode, "wave", 4)) {
#include "harness_wave.c"
        }
        if (!strcmp(mode, "slip") || !strcmp(mode, "slip_refused")) {
            /* d26: slip controls on SHIFT (module `slip`) */
            #define CLOG(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            slip_engine();
            typedef int (*okf2)(void *, void *);
            static uint8_t kb2[40];
            #define CKEY(id, ch, op, d) do { okf2 ok_ = (okf2)(uintptr_t)W32(0x4771d4); memset(kb2, 0, sizeof kb2); kb2[8] = (id) & 0xff; kb2[9] = (id) >> 8; \
                kb2[10] = (ch); kb2[11] = (op); int32_t d_ = (d); memcpy(kb2 + 12, &d_, 4); ok_((void *)0x1234, kb2); } while (0)
            if (!strcmp(mode, "slip_refused")) {
                W32(0x455e8 + 12) = 0xe1a04003u;                 /* setVinylSpeedAdjustValue not stock */
                SETCFG("rrfx = on\nslip = on\nbrowse = off\n");
                if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
                usleep(700000);
                int c = g_onkey_calls;
                CKEY(0x4103, 1, 0, 0); CKEY(0x4125, 1, 0, 0); CKEY(0x4125, 1, 2, 0); CKEY(0x4103, 1, 2, 0);
                MCHECK(CLOG("SLIP_CTL_REFUSED engine calls not stock") && CLOG("MODULE slip REFUSED") && g_onkey_calls == c + 4 &&
                       g_fslip[0] == 0 && g_fset_calls == 0, "L6 one engine call not stock: controls refused, SHIFT + MEMORY goes to stock");
                MCHECK(CLOG("CORE_READY"), "M4 core ready");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            g_aux_att = 0;
            SETCFG("rrfx = on\nslip = on\nbrowse = off\nparameter = on\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            MCHECK(CLOG("SLIP_CTL_READY SHIFT + MEMORY = SLIP") && CLOG("MODULE slip ON") && CLOG("MODULE slipprobe OFF") && CLOG("MODULE pmwatch OFF"),
                   "L1 controls ready without the probe; pmwatch off by default (d42)");
            int c = g_onkey_calls;
            CKEY(0x4125, 1, 0, 0); CKEY(0x4125, 1, 2, 0);                                   /* MEMORY alone: stock */
            CKEY(0x4103, 1, 0, 0); CKEY(0x4125, 1, 0, 0); CKEY(0x4125, 1, 1, 0); CKEY(0x4125, 1, 2, 0); CKEY(0x4103, 1, 2, 0);
            MCHECK(g_fslip[0] == 1 && g_fslip[1] == 0 && g_onkey_calls == c + 4 && CLOG("SLIP_CTL deck 1 SHIFT + MEMORY: slip mode OFF -> ON (read back)"),
                   "L2 SHIFT + MEMORY: slip on for deck 1; press, hold and release held back; MEMORY alone and SHIFT go to stock");
            c = g_onkey_calls;
            CKEY(0x4103, 1, 0, 0); CKEY(0x4124, 1, 0, 0);
            int on = g_frev[0];
            CKEY(0x4124, 1, 1, 0); CKEY(0x4124, 1, 2, 0);
            MCHECK(on == 1 && g_frev[0] == 0 && CLOG("SLIP_CTL deck 1 SHIFT + DELETE: reverse OFF -> ON (read back), slip mode ON") &&
                   CLOG("SLIP_CTL deck 1 DELETE let go, slip mode ON: reverse ON -> OFF"), "L3 SHIFT + DELETE with slip on: hold to reverse");
            CKEY(0x4124, 1, 0, 0); CKEY(0x4103, 1, 2, 0); CKEY(0x4124, 1, 2, 0);       /* SHIFT let go first */
            MCHECK(g_frev[0] == 0 && g_onkey_calls == c + 2, "L3 SHIFT let go before DELETE: the release is still held back and ends the reverse");
            c = g_onkey_calls;
            CKEY(0x4103, 2, 0, 0); CKEY(0x4124, 2, 0, 0); CKEY(0x4124, 2, 2, 0);
            int on2 = g_frev[1];
            CKEY(0x4124, 2, 0, 0); CKEY(0x4124, 2, 2, 0); CKEY(0x4103, 2, 2, 0);
            MCHECK(on2 == 1 && g_frev[1] == 0 && g_frev[0] == 0 && g_onkey_calls == c + 2, "L4 deck 2, slip off: SHIFT + DELETE toggles reverse (on, then off)");
            CKEY(0x4124, 2, 0, 0); CKEY(0x4124, 2, 2, 0);
            MCHECK(g_onkey_calls == c + 4 && g_frev[1] == 0, "L4 DELETE alone: stock");
            c = g_onkey_calls;
            CKEY(0x4408, 0, 5, 600);                                                        /* AUX alone: stock (PARAMETER) */
            CKEY(0x4103, 1, 0, 0); CKEY(0x4408, 0, 5, 300); CKEY(0x4408, 0, 5, 301); CKEY(0x4408, 0, 5, 1023); CKEY(0x4103, 1, 2, 0);
            int calls = g_fvsa_calls;
            usleep(700000);
            MCHECK(g_fvsa[0] == 255 && g_fvsa[1] == 0 && calls == 2 && g_onkey_calls == c + 3 &&
                   CLOG("SLIP_BRAKE deck 1 vinyl speed adjust value 255"),
                   "L5 SHIFT + AUX: deck 1 brake value 1023 >> 2 = 255 (one call per new value), AUX held back while SHIFT is held, logged");
            MCHECK(pickup_shift_aux(mi), "L5b the AUX knob moved with SHIFT: PARAMETER stays, no jump, until the knob comes by there");
            /* d27: SLIP back on after a load (deck 1 wants it from L2; deck 2 never had it) */
            #define REC(d) (*(volatile uint32_t *)(uintptr_t)(0x1e291a4 + 0x1610 + (d) * 0x5c))
            MCHECK(CLOG("SLIP_DECK_READY SLIP after load ON, Needle Lock LOCK (stored; needle search later), brake times from the player") &&
                   CLOG("SLIP_BRAKE_MODE the player.s own setting: TOUCH & RELEASE"), "L7 d27 deck settings ready; the player's brake mode read once");
            REC(0) = 18; REC(1) = 18; usleep(300000);
            int sc = g_fset_calls;
            REC(0) = 7; REC(1) = 7; usleep(300000);
            g_fslip[0] = 0;                                              /* the player drops it on the load */
            usleep(600000);
            MCHECK(g_fslip[0] == 0 && g_fset_calls == sc, "L8 not at once: waits for the load (1 s after the drop)");
            usleep(900000);
            MCHECK(g_fslip[0] == 1 && g_fset_calls == sc + 1 && CLOG("SLIP_KEEP deck 1 load started with SLIP wanted on") &&
                   CLOG("SLIP_KEEP deck 1 slip mode back on after the load: OFF -> ON (read back)"), "L8 deck 1: slip mode back on 1 s after the player dropped it");
            REC(0) = 18; g_fslip[0] = 0; usleep(1300000);               /* dropped again as the load settles */
            MCHECK(g_fslip[0] == 1 && g_fset_calls == sc + 2, "L9 dropped again when the load settles: on again");
            usleep(3500000);
            MCHECK(CLOG("SLIP_KEEP deck 1 load done: slip mode ON after 2 tries") && !CLOG("SLIP_KEEP deck 2") && g_fslip[1] == 0,
                   "L10 load done logged; deck 2 (SLIP never wanted) left alone");
            CKEY(0x4103, 1, 0, 0); CKEY(0x4125, 1, 0, 0); CKEY(0x4125, 1, 2, 0); CKEY(0x4103, 1, 2, 0);   /* SLIP off by hand */
            usleep(200000); sc = g_fset_calls;
            REC(0) = 7; usleep(1800000); REC(0) = 18; usleep(600000);
            MCHECK(g_fslip[0] == 0 && g_fset_calls == sc, "L11 SLIP turned off with SHIFT + MEMORY: the next load leaves it off");
            fails += live_slip();
            MCHECK(CLOG("CORE_READY"), "M4 core ready");
            system("grep SLIP /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "splash")) {
            /* v1.0.0: the load splash on the menu plane (drawn into a file), once, 3 s */
            #define SP "/dev/shm/extendrr/sp.raw"
            #define SPX(x, y) (sp_[(y) * 384 + (x)])
            unlink(SP);
            SETCFG("rrfx = on\nbrowse = off\nsplash = on\nautomix_key = on\ntest_profile = standard\nmenu_dump = " SP "\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(1000000);
            struct stat st; static uint16_t sp_[384 * 172];
            /* no engine here: these look at the player's code first, and have to refuse. A new one: does it start in its own mode? */
            static const char *const NO_ENGINE = "automix autoplay bar_numbers beatx deckc fast_load fx_chains fx_more fx_page fxtime gate_cue groove hotcue_protect jogadjust keep_songs keys launch_bar pad_lights pagelights practice preview radio reverb_rest sample_pad screen_rest set_list song_start sound_guard stock_rest telemetry tempo_glide tempo_guard tempo_ranges warnings ";
            char who[600] = "", line[160]; int n_who = 0;
            FILE *w_ = popen("grep -o 'MODULE [a-z0-9_]* REFUSED' /dev/shm/extendrr/extendrr.log | cut -d' ' -f2 | LC_ALL=C sort | tr '\\n' ' '", "r");
            if (w_) { if (!fgets(who, sizeof who, w_)) who[0] = 0; pclose(w_); }
            for (const char *c = who; *c; c++) n_who += *c == ' ';
            snprintf(line, sizeof line, "grep -q -- 'SPLASH shown 384x172 at 208,96: ExtendRR v" XRR_VER ", 7 modules loaded, %d refused' /dev/shm/extendrr/extendrr.log", n_who);
            printf("refused here: %s\n", who); fflush(stdout);
            MCHECK(!system("w=$(grep -o 'MODULE [a-z0-9_]* ON' /dev/shm/extendrr/extendrr.log | cut -d' ' -f2 | LC_ALL=C sort | tr '\n' ' '); echo \"loaded here: $w\"; [ \"$w\" = 'arcade graphics_chip menu rrfx safety_net sleep terminal ' ]"),
                   "S0 who loads without being asked, by name");
            MCHECK(!strcmp(who, NO_ENGINE), "S0 who refuses without an engine, by name");
            MCHECK(FLOG("CORE_READY") && system(line) == 0,
                   "S1 splash shown after CORE_READY: 384 x 172 at 208,96; bench: rrfx menu terminal sleep graphics_chip on (colorfx wave cdjview READY but not asked for: not counted), fxtime keys beatx refused (no fake engine here)");
            MCHECK(stat(SP, &st) == 0 && st.st_size == 384 * 172 * 2, "S2 splash drawn on the menu plane (384 x 172)");
            FILE *f = fopen(SP, "rb"); int rd = f ? (int)fread(sp_, 2, 384 * 172, f) : 0; if (f) fclose(f);
            uint16_t edge = (uint16_t)(((0 >> 3) << 11) | ((150 >> 2) << 5) | (230 >> 3)), green = (uint16_t)(((90 >> 3) << 11) | ((255 >> 2) << 5) | (140 >> 3));
            MCHECK(rd == 384 * 172 && SPX(0, 0) == edge && SPX(383, 171) == edge && SPX(29, 158) == green,
                   "S3 frame in the menu edge colour, the green bar present at its left end");
            int bar1 = 0; for (int x = 28; x < 356; x++) bar1 += SPX(x, 158) == green;
            usleep(1000000);
            f = fopen(SP, "rb"); rd = f ? (int)fread(sp_, 2, 384 * 172, f) : 0; if (f) fclose(f);
            int bar2 = 0; for (int x = 28; x < 356; x++) bar2 += SPX(x, 158) == green;
            printf("bar %d -> %d px\n", bar1, bar2);
            MCHECK(rd == 384 * 172 && bar2 > bar1 && bar2 < 328, "S4 d35: the bar fills from left to right while the splash shows");
            usleep(1600000);
            MCHECK(FLOG("SPLASH hidden after [0-9]* ms (3 s)"), "S5 hidden after 3 s");
            SETCFG("rrfx = on\nbrowse = off\nsplash = on\ntest_profile = standard\nmenu_dump = " SP "\n"); usleep(1500000);
            MCHECK(system("test $(grep -c 'SPLASH shown' /dev/shm/extendrr/extendrr.log) -eq 1") == 0, "S6 a new insert (settings again) shows no second splash");
            /* MODS menu > More... > Info, PUSH: the splash again (the menu closes first) */
            mk_open(); mk_row("More", "Info"); mk_push(); mk_turn(1); mk_push(); usleep(800000);
            MCHECK(FLOG("SPLASH again from MODS menu > Info") && FLOG("MENU_CLOSED (splash again)") &&
                   system("test $(grep -c 'SPLASH shown' /dev/shm/extendrr/extendrr.log) -eq 2") == 0,
                   "S7 d35: MODS menu > Info, PUSH: the menu closes and the splash shows again");
            system("grep SPLASH /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "fxtime") || !strcmp(mode, "fxtime_refused")) {
            /* d28: free Beat FX time on SHIFT + LEVEL/DEPTH (module fxtime; readout on the menu plane, drawn into a file) */
            #define FLOG(pat) (system("grep -q -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            fxtime_engine();
            typedef int (*okf4)(void *, void *);
            static uint8_t kb4[40];
            #define FKEY(id, ch, op, d) do { okf4 ok_ = (okf4)(uintptr_t)W32(0x4771d4); memset(kb4, 0, sizeof kb4); kb4[8] = (id) & 0xff; kb4[9] = (id) >> 8; \
                kb4[10] = (ch); kb4[11] = (op); int32_t d_ = (d); memcpy(kb4 + 12, &d_, 4); ok_((void *)0x1234, kb4); } while (0)
            #define RO "/dev/shm/extendrr/ro.raw"
            unlink(RO);
            if (!strcmp(mode, "fxtime_refused")) {
                W32(0x2c255c + 12) = 0xe24dd010u;                 /* checkBeatGrayOut not stock */
                SETCFG("rrfx = on\nbrowse = off\n");
                if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
                usleep(700000);
                int c = g_onkey_calls;
                FKEY(0x4103, 1, 0, 0); FKEY(0x448e, 0, 5, 500); FKEY(0x448e, 0, 5, 700); FKEY(0x4103, 1, 2, 0);
                MCHECK(FLOG("FXTIME_REFUSED engine calls not stock") && FLOG("MODULE fxtime REFUSED") && g_onkey_calls == c + 4 && g_ft_set == 0,
                       "T9 one call not stock: fxtime refused, SHIFT + LEVEL/DEPTH goes to the player (level as stock)");
                MCHECK(FLOG("CORE_READY") && FLOG("MODULE rrfx ON"), "M4 core ready, other modules on");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            SETCFG("rrfx = on\nbrowse = off\nmenu_dump = " RO "\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            MCHECK(FLOG("FXTIME_READY SHIFT + LEVEL/DEPTH") && FLOG("ms readout on the MODS menu plane") && FLOG("MODULE fxtime ON"), "T1 fxtime ready (default on), readout on");
            MCHECK(FLOG("SPLASH off"), "T0 splash = off: no splash (v1.0.0)");
            mi[60 / 4] = 1;                                              /* Echo */
            int c = g_onkey_calls;
            FKEY(0x448e, 0, 5, 512); FKEY(0x448e, 0, 5, 520);            /* no SHIFT: the level, stock */
            MCHECK(g_onkey_calls == c + 2 && g_ft_set == 0, "T2 LEVEL/DEPTH alone reaches the player; no time change");
            c = g_onkey_calls;
            FKEY(0x4103, 2, 0, 0); FKEY(0x448e, 0, 5, 776);              /* deck 2 SHIFT, +256 = x2 */
            MCHECK(g_ft_time == 1000 && g_onkey_calls == c + 1 && g_ft_gray_calls == 1 && g_ft_btn == 6 && g_ft_btn_apply == 0 &&
                   g_ft_q == 0 && mi[220 / 4] == 12, "T3 SHIFT + a quarter turn: 500 -> 1000 ms; nearest button 1 beat... set without its time; quantize off; +220 = 12; knob kept");
            FKEY(0x448e, 0, 5, 777);                                     /* +1: at least 1 ms */
            MCHECK(g_ft_time == 1003 || g_ft_time == 1001 || g_ft_time == 1002, "T4 the smallest move changes the time (at least 1 ms)");
            int t0 = g_ft_time;
            FKEY(0x448e, 0, 5, 521);                                     /* -256: /2 */
            MCHECK(g_ft_time >= t0 / 2 - 1 && g_ft_time <= t0 / 2 + 1 && ((uint8_t *)mi)[70] == 1, "T5 back a quarter: half the time; between buttons flagged by checkBeatGrayOut");
            for (int i = 0; i < 3; i++) {                                /* sweep down, SHIFT up, knob back up, again */
                FKEY(0x448e, 0, 5, 0); FKEY(0x4103, 2, 2, 0); FKEY(0x448e, 0, 5, 1023); FKEY(0x4103, 2, 0, 0); }
            MCHECK(g_ft_time == g_ft_min, "T6 far down (three sweeps): clamped at the type's minimum (1 ms)");
            for (int i = 0; i < 4; i++) {
                FKEY(0x4103, 2, 2, 0); FKEY(0x448e, 0, 5, 0); FKEY(0x4103, 2, 0, 0); FKEY(0x448e, 0, 5, 1023); }
            MCHECK(g_ft_time == g_ft_max, "T6 far up (four sweeps): clamped at the type's maximum (4000 ms)");
            usleep(200000);
            struct stat st;
            MCHECK(stat(RO, &st) == 0 && st.st_size == 104 * 28 * 2, "T7 readout drawn on the menu plane (104 x 28)");
            system("cp " RO " ./fxtime_readout.raw");
            FKEY(0x4103, 2, 2, 0);
            c = g_onkey_calls; int set = g_ft_set;
            FKEY(0x448e, 0, 5, 300); FKEY(0x448e, 0, 5, 600); int held = g_onkey_calls == c;       /* the sweeps took the level to 0 */
            FKEY(0x448e, 0, 5, 5);
            printf("held %d, %d to the player, %d changes of the time\n", held, g_onkey_calls - c, g_ft_set - set);
            MCHECK(held && g_onkey_calls == c + 1 && g_ft_set == set, "T8 SHIFT up: LEVEL/DEPTH waits until it comes by the old level, then it is the player's again");
            FKEY(0x448e, 0, 5, 300);
            usleep(2300000);
            MCHECK(FLOG("FXTIME Echo [0-9]* ms (was 500 ms), [0-9]* changes; beat button") && FLOG("FX quantize OFF") &&
                   FLOG("FXTIME_READOUT shown [0-9]* ms, [0-9]* updates (1.5 s after the last change)"), "T8 one FXTIME line after the knob rested; readout hidden after 1.5 s");
            mi[60 / 4] = 3; g_ft_pct = 50;                               /* Reverb: percent */
            int gc = g_ft_gray_calls;
            FKEY(0x4103, 1, 0, 0); FKEY(0x448e, 0, 5, 400); FKEY(0x4103, 1, 2, 0);
            MCHECK(g_ft_pct == 59 && g_ft_gray_calls == gc, "T10 Reverb: +100 of 1023 = +9 of its 1-100 range; no beat button work");
            FKEY(0x4103, 1, 0, 0); FKEY(0x448e, 0, 5, 1023); FKEY(0x448e, 0, 5, 1023); FKEY(0x4103, 1, 2, 0);
            MCHECK(g_ft_pct == 100, "T10 clamped at 100");
            /* the menu takes the plane: readout hidden first, no readout while the menu is open */
            FKEY(0x4103, 1, 0, 0); FKEY(0x448e, 0, 5, 900); usleep(100000);
            FKEY(0x020a, 0, 0, 0); FKEY(0x020a, 0, 2, 0); FKEY(0x4103, 1, 2, 0); usleep(300000);
            MCHECK(FLOG("FXTIME_READOUT shown [0-9]* ms, [0-9]* updates (menu or browser opened)") && FLOG("MENU_OPEN (SHIFT + MENU)"),
                   "T11 SHIFT + MENU while the readout shows: readout hidden, menu opens");
            MCHECK(stat(RO, &st) == 0 && st.st_size == 400 * 316 * 2, "T11 the plane now holds the menu (400 x 316)");
            FKEY(0x4103, 1, 0, 0); FKEY(0x448e, 0, 5, 500); FKEY(0x4103, 1, 2, 0); usleep(200000);
            MCHECK(stat(RO, &st) == 0 && st.st_size == 400 * 316 * 2, "T11 SHIFT + LEVEL/DEPTH with the menu open: the time changes, no readout over the menu");
            fails += live_fxtime(mi);
            MCHECK(FLOG("CORE_READY"), "M4 core ready");
            system("grep -E 'FXTIME' /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "stemsbank")) {
            /* d30 step 2: bank lookup at load (index.json → bundle → role checks), log only */
            stm_engine(1); g_stm_noise = 1;
            BREC(0) = 1; BREC(1) = 1;
            sb_build();
            SETCFG("rrfx = on\nstems = on\nstems_media = " SB_ROOT "\nbrowse = off\nstems_mix = sum\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(500000);
            MCHECK(BLOGQ("STEMS on \\(d30 step [0-9]+\\)") && W32(0x3a7cd0) != 0x3c41cu && W32(0x470f00) != 0x26e618, "K1 stems on; getStreamAt and ui::Player::checkLedStat hooked (step 4: the mix, step 5: the timing check, step 6: the controls)");
            /* load deck d with (kind, id, path below the media root) and wait for the worker */
            BLOAD(0, 2, 980, "/usb1/sda1/Contents/x/T2_flac44.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 980: FLAC bundle aaaaaaaaaaaaaaaa, 4 roles checked, 0:11.1 \\(492520 frames, 16 pages\\), three_part 1, [0-9]+ ms; index.json [0-9]+ KB read$"), "K2 FLAC bank found: index entry, path match, 4 role headers + tables (16 pages, last one partial)");
            BLOAD(1, 2, 981, "/usb1/sda1/Contents/x/T1_wav44.wav");
            MCHECK(BLOGQ("STEMS_BANK deck 2 id 981: FLAC bundle aaaaaaaaaaaaaaaa, .* index.json [0-9]+ KB cached$"), "K3 deck 2: a second track sharing the bundle (OverCue's shared bundles); index.json from the cache");
            BLOAD(0, 2, 982, "/usb1/sda1/Contents/x/T4_wav48.wav");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 982: WAV bundle bbbbbbbbbbbbbbbb, 4 roles checked, 0:06.8 \\(300000 frames\\), three_part 1"), "K4 WAV bank found: canonical headers, header SHA-256, file sizes");
            MCHECK(BLOGQ("STEMS_CACHE deck 1 refused: vocal page 0: no STREAMINFO") && BLOGQ("STEMS_CACHE deck 1 done \\(page refused\\): 0 pages \\(0 for cues\\), .* 1 failed"),
                   "K4b step 3: the FLAC bank's dummy pages fail the page check (fail closed); the refusal disarms the pads and logs the summary");
            MCHECK(BLOGQ("STEMS_CACHE deck 1 ready: play page 0 in [0-9]+ ms, window \\([0-9]+ pages x 4 roles\\)"), "K4c step 3: the WAV bank's window (all pages, 4 roles) is cached after the load");
            /* d30 step 4: the mix on the hook (WAV bank bbbb: silent PCM, so a muted stem = silence) */
            MCHECK(BLOGQ("STEMS_MIX deck 1 ready: WAV 48 kHz \\(shift unconfirmed\\), shift 4 frames \\(predicted\\), headroom 1.0000 \\(no manifest: 1.0\\)") &&
                   BLOGQ("STEMS_MIX deck 1 ready: FLAC 44.1 kHz, shift 0 frames"), "KM1 at load: the source kind and shift (48k WAV: 4, FLAC: 0) and the headroom (no manifest: 1.0)");
            stems_mix_checks();                                  /* KM2-KM11, step 10 KM12-KM14: tests/harness_stemsmix.c */
            BLOAD(0, 2, 984, "/usb1/sda1/Contents/J\xc3\xb6han \"q\" \xf0\x9f\x8e\xb5/T3.mp3");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 984: WAV bundle bbbbbbbbbbbbbbbb"), "K6 JSON escapes in file_path (\\/, \\\", \\u00f6, a surrogate pair) match the UTF-8 path");
            BLOAD(0, 2, 985, "/usb1/sda1/Contents/x/T5.m4a");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 985: refused \\(entry: bundle is not 16 hex digits\\)"), "K7 a bundle name that could leave CDJMODS/stems: refused");
            BLOAD(0, 2, 993, "/usb1/sda1/Contents/x/T13.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 993: refused \\(entry: bundle is not 16 hex digits\\)"), "K8 upper-case bundle: refused (FORMAT: 16 lowercase hex)");
            BLOAD(0, 2, 986, "/usb1/sda1/Contents/x/T6.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 986: refused \\(bundle aaaaaaaaaaaaaaaa harmonics: page table SHA-256 differs from index.json\\)"), "K9 page table hash wrong: refused");
            BLOAD(0, 2, 987, "/usb1/sda1/Contents/x/T7.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 987: refused \\(bundle dddddddddddddddd vocal: 96 kHz profile \\(OVPGZ003\\), not read yet\\)"), "K10 96 kHz bank: refused for now");
            BLOAD(0, 2, 988, "/usb1/sda1/Contents/x/T8.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 988: refused \\(bundle eeeeeeeeeeeeeeee drums: no .pgz file\\)"), "K11 a role file missing: refused");
            BLOAD(0, 2, 989, "/usb1/sda1/Contents/x/T9.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 989: refused \\(bundle aaaaaaaaaaaaaaaa vocal: header 131072 bytes x 16 pages, total 1970080 \\(index: 492521 frames\\)\\)"), "K12 frames in index.json differ from the role header: refused");
            BLOAD(0, 2, 991, "/usb1/sda1/Contents/x/T11.wav");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 991: refused \\(bundle ffffffffffffffff drums: file 1200040 bytes, want 1200044\\)"), "K13 a short WAV role: refused");
            BLOAD(0, 2, 992, "/usb1/sda1/Contents/x/T12.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 992: refused \\(entry: bad frames\\)"), "K14 a field given twice in one entry: refused");
            BLOAD(0, 2, 990, "/usb1/sda1/Contents/x/T10.flac");
            BLOAD(0, 2, 994, "/usb1/sda1/Contents/x/T14.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 994: refused \\(sample_rate 96000: 44.1 kHz banks only for now\\)"), "K14b sample_rate 96000 in the entry: refused before any file is opened");
            BLOAD(0, 2, 995, "/usb1/sda1/Contents/x/T15.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 995: refused \\(bundle aaaaaaaaaaaaaaaa: page_codec wav-44k1 but the role files are .pgz\\)"), "K14c page_codec and the role files disagree: refused");
            BLOAD(0, 2, 996, "/usb1/sda1/Contents/x/T16.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 996: FLAC bundle aaaaaaaaaaaaaaaa"), "K14d the real banks' fields (sample_rate 44100, page_codec flac-44k1): found");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 990: none \\(track 990 not in index.json\\)"), "K15 track not in the index: none (stock)");
            BLOAD(0, 3, 980, "/usb1/sda1/Contents/x/T2_flac44.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 980: refused \\(device kind 3 but the file is on usb1\\)"), "K16 device kind and mount disagree: refused");
            BLOAD(1, 3, 5, "/usb2/sdb1/Contents/y.mp3");
            MCHECK(BLOGQ("STEMS_BANK deck 2 id 5: none \\(no STEMS or CDJMODS folder with an index.json on this stick\\), [0-9]+ ms$"), "K17 a stick without stems: none");
            BREC(1) = 7; usleep(300000); snprintf(g_stm_path[1], sizeof g_stm_path[1], "/tmp/elsewhere/T1.wav"); BID(1) = 6; BREC(1) = 18; usleep(700000);
            MCHECK(BLOGQ("STEMS_BANK deck 2 id 6: none \\(not on a stick\\)"), "K17b a file outside the stick mounts: none");
            /* index changes: broken JSON, wrong schema, a track listed twice; then good again (cache re-read) */
            sleep(1); sb_index(1);
            BLOAD(0, 2, 980, "/usb1/sda1/Contents/x/T2_flac44.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 980: refused \\(index.json: bad JSON"), "K18 broken index.json (changed on the stick): re-read and refused");
            sleep(1); sb_index(2);
            BLOAD(0, 2, 980, "/usb1/sda1/Contents/x/T2_flac44.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 980: refused \\(index.json: schema is not overcue-index/1\\)"), "K19 another schema: refused");
            sleep(1); sb_index(3);
            BLOAD(0, 2, 980, "/usb1/sda1/Contents/x/T2_flac44.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 980: refused \\(index.json: track 980 listed twice\\)"), "K20 a track listed twice: ambiguous, refused");
            sleep(1); sb_index(0); system("mkdir -p " SB_STICK "/CDJMODS/index-v2 && head -c 64 /dev/zero > " SB_STICK "/CDJMODS/index-v2/current");
            BLOAD(0, 2, 980, "/usb1/sda1/Contents/x/T2_flac44.flac");
            MCHECK(BLOGQ("STEMS_BANK deck 1 id 980: FLAC bundle aaaaaaaaaaaaaaaa, .* index.json [0-9]+ KB read, index-v2 present \\(not read\\)$"), "K21 good index again: found; index-v2 noted, not read");
            /* the same track again on the same deck (state 18 → 18, same id): no second lookup */
            usleep(600000);
            int n980 = 0; { FILE *l = popen("grep -c 'STEMS_BANK deck 1 id 980' /dev/shm/extendrr/extendrr.log", "r"); if (l) { if (fscanf(l, "%d", &n980) != 1) n980 = 0; pclose(l); } }
            MCHECK(n980 == 6, "K22 one lookup per load, none while the track stays loaded");
            MCHECK(BLOGQ("CORE_READY") && !BLOGQ("STEMS refused"), "K23 core ready, module on");
            (void)nload;
            system("grep -E 'STEMS' /dev/shm/extendrr/extendrr.log | cut -c1-240");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "stemspage")) return stemspage_mode();
        if (!strcmp(mode, "stemsctl")) return run_stemsctl();     /* d30 step 6: tests/harness_stemsctl.c */
        if (!strcmp(mode, "stemsbank_probe")) {
            /* d30 step 4: stems and stemprobe hook the same slot; with both on, stems refuses */
            #define PLOGQ(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            stm_engine(1);
            SETCFG("rrfx = on\nstems = on\nstemprobe = on\nbrowse = off\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(500000);
            MCHECK(PLOGQ("STEMS refused: stemprobe is on") && PLOGQ("STEM_PROBE on") && W32(0x3a7cd0) != 0x3c41cu, "P1 stems and stemprobe both on: stems refuses, stemprobe keeps the hook");
            MCHECK(PLOGQ("CORE_READY"), "P2 the other modules carry on");
            system("grep -iE 'stem' /dev/shm/extendrr/extendrr.log | cut -c1-200");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "stems") || !strcmp(mode, "stems_refused")) {
            /* d29: stems probe (watch only): getStreamAt summary, captures on the timeline, decode timing */
            #define SLOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            int refused = !strcmp(mode, "stems_refused");
            stm_engine(!refused);
            #define SREC(d) (*(volatile uint32_t *)(uintptr_t)(0x1e291a4 + 0x1610 + (d) * 0x5c))
            #define SID(d) (*(volatile uint32_t *)(uintptr_t)(0x1e291a4 + 0x1610 + (d) * 0x5c + 12))
            SREC(0) = 1; SREC(1) = 1;
            if (!refused && stm_bank()) { printf("FAIL bank (ffmpeg)\n"); return 1; }
            system("rm -f /dev/shm/extendrr/stem-*.s16le");
            SETCFG("rrfx = on\nstemprobe = on\nstemprobe_fast = on\nstemprobe_media = /dev/shm/extendrr/media\nbrowse = off\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            if (refused) {
                MCHECK(W32(0x3a7cd0) == 0x3c420u && SLOG("PATCH_GROUP_REFUSED PcmReader::getStreamAt slot=0x3a7cd0 has 0x3c420") && SLOG("MODULE stemprobe REFUSED"), "R1 slot not stock: nothing patched, the module refuses");
                MCHECK(SLOG("CORE_READY") && !SLOG("STEM_PROBE on"), "R2 the other modules carry on");
                system("grep -iE 'stem|getStreamAt' /dev/shm/extendrr/extendrr.log");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            MCHECK(W32(0x3a7cd0) != 0x3c41cu && SLOG("STEM_PROBE on"), "S1 getStreamAt slot patched, probe on");
            MCHECK(SLOG("STEM_READER deck 1 PcmReader") && SLOG("STEM_READER deck 2 PcmReader"), "S2 deck readers found (Player + 0xc8)");
            /* before any load: a side caller (AutoCue-like) and the audio thread (main); the audio thread is learned */
            g_stm_side_run = 1; pthread_t th; pthread_create(&th, NULL, stm_side, NULL);
            uint32_t p0 = 0;
            for (int i = 0; i < 80; i++) p0 = stm_play(0, p0 > 300000 ? 0 : p0, 512 * 20, 1, 4000);   /* ~7 s, wraps near the start */
            MCHECK(SLOG("STEM_THREADS audio thread [0-9a-f]+ ") && !SLOG("STEM_CAP"), "S3 the audio thread is learned (the most calls in 5 s); no capture without a load");
            SID(0) = 22; SID(1) = 23; SREC(0) = 18; SREC(1) = 18; usleep(600000);
            MCHECK(SLOG("STEM_LOAD deck 1 kind 0 id 22 path /media/usb1/Contents/x/T3_lame320.mp3") && SLOG("STEM_LOAD deck 2 kind 0 id 23 "), "S3b loads seen with the track path");
            /* load capture: armed at the load, starts at the first audio-thread call */
            uint32_t a = 0; p0 = stm_play(0, a, 44100 * 4, 1, 0); usleep(600000);
            MCHECK(SLOG("STEM_CAP 1 deck 1 load at pos [0-9]+ .* frames 132300 missing 0 kind 0 id 22 file /dev/shm/extendrr/stem-1.s16le path /media/usb1/Contents/x/T3_lame320.mp3"), "S4 load capture: 3 s, nothing missing, track named");
            /* the file holds the timeline: sample k = start + k */
            int okf = 0; { FILE *f = fopen("/dev/shm/extendrr/stem-1.s16le", "rb"); static int16_t b[132300 * 2];
              char line[512] = ""; FILE *l = popen("grep -o 'STEM_CAP 1 deck 1 load at pos [0-9]*' /dev/shm/extendrr/extendrr.log | grep -o '[0-9]*$'", "r"); if (l) { fgets(line, sizeof line, l); pclose(l); }
              uint32_t st = (uint32_t)atol(line);
              if (f && fread(b, 4, 132300, f) == 132300) { okf = 1; for (uint32_t k = 0; k < 132300; k++) { int v = (int)((st + k) % 30000); if (b[2 * k] != v || b[2 * k + 1] != -v) { okf = 0; printf("  sample %u: %d %d want %d\n", k, b[2 * k], b[2 * k + 1], v); break; } } }
              if (f) fclose(f); }
            MCHECK(okf, "S5 capture 1 = the stock output on the track timeline (all 132300 frames)");
            /* jump to 1:00 (hot cue), play 4 s */
            p0 = stm_play(0, 2646000, 44100 * 4, 1, 0); usleep(600000);
            MCHECK(SLOG("STEM_CAP 2 deck 1 jump at pos 2646000 \\(from [0-9]+\\) frames 132300 missing 0"), "S6 jump to 1:00: capture 2 starts at the new position");
            /* jump back to 0:00 */
            p0 = stm_play(0, 0, 44100 * 4, 1, 0); usleep(600000);
            MCHECK(SLOG("STEM_CAP 3 deck 1 jump at pos 0 \\(from 2[0-9]+\\) frames 132300 missing 0"), "S7 jump back to 0:00: capture 3");
            /* reverse for 1 s, then pause: a capture that cannot fill is written after 20 s quiet */
            p0 = stm_play(0, 1323000, 44100, 1, 0); p0 = stm_play(0, p0, 44100, -1, 0);
            usleep(21500000);
            MCHECK(SLOG("STEM_CAP 4 deck 1 jump at pos 1323000 .* frames 4[4-6][0-9]{3} missing 0 "), "S8 a capture that stops filling (reverse, pause) is written after 20 s without new frames");
            MCHECK(SLOG("STEM_N deck 1 calls [0-9]+ n 512:[0-9]+ 0:0 0:0 0:0 other 0 back [1-9][0-9]* jumps [3-9][0-9]*"), "S9 summary: n = 512 only, reverse counted as back, jumps counted");
            /* per-load budget: 4 used, a fifth jump makes no capture */
            p0 = stm_play(0, 400000, 44100 * 4, 1, 0); usleep(600000);
            MCHECK(!SLOG("STEM_CAP 5 "), "S10 4 captures per load");
            /* a new load re-arms (deck 2 too) */
            SID(0) = 24; SREC(0) = 7; usleep(400000); SREC(0) = 18; usleep(600000);
            p0 = stm_play(0, 5000, 44100 * 4, 1, 0); usleep(600000);
            MCHECK(SLOG("STEM_CAP 5 deck 1 load at pos 5000 .* id 24 "), "S11 the next load makes a new load capture");
            stm_play(1, 100000, 44100 * 2, 1, 0); usleep(500000);
            MCHECK(!SLOG("STEM_CAP [0-9]+ deck 2"), "S12 deck 2: its load capture waits until 3 s have played");
            stm_play(1, 188200, 44100 * 2, 1, 0); usleep(600000);
            MCHECK(SLOG("STEM_CAP 6 deck 2 load at pos 100000 .* frames 132300 missing 0 kind 0 id 23 "), "S13 deck 2 capture (both decks share the audio thread)");
            g_stm_side_run = 0; pthread_join(th, NULL);
            /* decode timing (stemprobe_fast: rounds at 0.45 s, 1.8 s, 3.6 s) */
            MCHECK(SLOG("STEM_T round 1 FLAC 3 roles x 10.4 s: read [0-9]+ ms, decode [0-9]+ ms .* bank /dev/shm/extendrr/media/usb1/part/CDJMODS/stems/aaaa0000aaaa0000"), "S14 FLAC bank: 3 roles x 14 pages read and decoded, timed");
            MCHECK(SLOG("STEM_T round 2 FLAC 3 roles x 1.5 s") && SLOG("STEM_T round 3 FLAC 3 roles x 10.4 s"), "S15 round 2 reads the next stretch (pages 14-15), round 3 starts again");
            MCHECK(SLOG("STEM_T round 1 WAV 3 roles x 10.0 s: read [0-9]+ ms .* bank /dev/shm/extendrr/media/usb1/part/CDJMODS/stems/bbbb0000bbbb0000") &&
                   SLOG("STEM_T round 2 WAV 3 roles x 10.0 s") && SLOG("STEM_T round 3 WAV 3 roles x 5.0 s"), "S16 WAV bank: 10 s per role, the next stretch each round; the incomplete bundle skipped");
            MCHECK(!SLOG("STEM_T .* refused"), "S17 no refusals");
            MCHECK(SLOG("CORE_READY") && !SLOG("STEMS on"), "S18 core ready; stems (d30) stays off unless set");
            system("grep -E 'STEM' /dev/shm/extendrr/extendrr.log | cut -c1-220");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "deck")) {
            /* d27: MODS menu > More... > Decks (slip controls + slip probe, menu draws into a file) */
            #define DLOG(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            slip_engine();
            typedef int (*okf3)(void *, void *);
            static uint8_t kb3[40];
            #define DKEY(id, ch, op, d) do { okf3 ok_ = (okf3)(uintptr_t)W32(0x4771d4); memset(kb3, 0, sizeof kb3); kb3[8] = (id) & 0xff; kb3[9] = (id) >> 8; \
                kb3[10] = (ch); kb3[11] = (op); int32_t d_ = (d); memcpy(kb3 + 12, &d_, 4); ok_((void *)0x1234, kb3); } while (0)
            #define DWAIT() usleep(120000)
            #define DPUSH() do { DKEY(0x4206, 0, 0, 0); DKEY(0x4206, 0, 2, 0); DWAIT(); } while (0)
            #define DTURN(n) do { for (int i_ = 0; i_ < ((n) < 0 ? -(n) : (n)); i_++) { DKEY(0x4206, 1, 4, (n) < 0 ? -1 : 1); usleep(30000); } DWAIT(); } while (0)
            #define DBACK() do { DKEY(0x4207, 0, 0, 0); DKEY(0x4207, 0, 2, 0); DWAIT(); } while (0)
            SETCFG("rrfx = on\nslip = on\nslipprobe = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nbrowse = off\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            mk_open(); mk_row("Decks", "SLIP after load"); DPUSH();      /* ON -> OFF */
            MCHECK(DLOG("MENU_SET SLIP after load -> OFF rc=0") && DLOG("SLIP_KEEP SLIP after load OFF (MODS menu)"), "D1 More... > Decks: SLIP after load switched off");
            mk_row("Decks", "Brake mode"); DPUSH(); DTURN(1); DPUSH();    /* TOUCH & RELEASE -> TOUCH */
            MCHECK(g_fmode[0][0] == 1 && g_fmode[0][1] == 0 && g_fmode[1][0] == 1 && g_fmode[1][1] == 0 && g_fmode_calls == 2 &&
                   DLOG("MENU_SET Brake mode -> TOUCH rc=0") && DLOG("SLIP_BRAKE_MODE TOUCH on both decks: read back deck 1 TOUCH, deck 2 TOUCH"),
                   "D2 Brake mode TOUCH: setVinylSpeedAdjustMode(ch, 1, 0) on both decks, read back");
            mk_row("Decks", "Brake deck 1"); DPUSH(); DTURN(6); DPUSH();      /* instant -> step 6 = 128 */
            MCHECK(g_fvsa[0] == 128 && g_fvsa[1] == 0 && DLOG("MENU_SET Brake deck 1 -> 330 MS rc=0"), "D3 Brake deck 1 = 128, shown as 330 ms (the player's table)");
            mk_row("Decks", "Brake deck 2"); DPUSH(); DTURN(20); DPUSH();     /* stops at the last step */
            MCHECK(g_fvsa[1] == 255 && g_fvsa[0] == 128 && DLOG("MENU_SET Brake deck 2 -> 5.54 S rc=0"), "D4 Brake deck 2: the chooser stops at 255 (5.54 s)");
            MCHECK(!mk_row("Decks", "Needle Lock"), "D5 no Needle Lock row: it does nothing yet");
            { int on_more, on_first; DBACK(); mr_read(0); on_more = mr.open && !strcmp(mr.page, "MODS") && !strcmp(mr.row, "Decks"); DBACK(); mr_read(0); on_first = !mr.open;
              MCHECK(on_more && on_first && DLOG("MENU_CLOSED (BACK)") && !DLOG("MENU_SET Slip probe"), "D6 BACK goes up a level at a time, each where it was left, and closes the menu; nothing else ran"); }
            if (brake_readout_checks(fails) != 0) fails++;                /* d42 (harness_pmwatch.c) */
            /* SLIP after load is OFF: a load leaves slip mode off */
            DKEY(0x4103, 1, 0, 0); DKEY(0x4125, 1, 0, 0); DKEY(0x4125, 1, 2, 0); DKEY(0x4103, 1, 2, 0); usleep(200000);
            REC(0) = 18; usleep(300000); REC(0) = 7; usleep(300000); g_fslip[0] = 0; usleep(1500000); REC(0) = 18; usleep(600000);
            MCHECK(g_fslip[0] == 0 && !DLOG("SLIP_KEEP deck 1"), "D7 SLIP after load OFF: the load leaves slip mode off");
            /* probe label fix: DELETE let go after SHIFT went up, press taken by the controls */
            DKEY(0x4103, 2, 0, 0); DKEY(0x4124, 2, 0, 0); DKEY(0x4103, 2, 2, 0); DKEY(0x4124, 2, 2, 0); usleep(200000);
            MCHECK(DLOG("SLIP_KEY DELETE ch=2 op=2 no SHIFT (KeyManager::onKey; the slip controls take it (their press, SHIFT already up))") &&
                   DLOG("SLIP_KEY DELETE ch=2 op=0 with SHIFT (KeyManager::onKey; the slip controls take it)"), "D8 probe label: the release of the controls' press is labelled as theirs");
            DKEY(0x4124, 2, 0, 0); DKEY(0x4124, 2, 2, 0); usleep(200000);
            MCHECK(DLOG("SLIP_KEY DELETE ch=2 op=2 no SHIFT (KeyManager::onKey; passed on to stock)"), "D8 a plain DELETE release still says stock");
            MCHECK(DLOG("CORE_READY"), "M4 core ready");
            system("grep -E 'SLIP|MENU' /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "slipprobe") || !strcmp(mode, "slipprobe_refused")) {
            /* d24 step 6: slip reverse probe through the MODS menu (menu draws into a file) */
            #define SLOG(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            slip_engine();
            typedef int (*okf)(void *, void *);
            static uint8_t kb[40];
            #define SKEY(id, ch, op, d) do { okf ok_ = (okf)(uintptr_t)W32(0x4771d4); memset(kb, 0, sizeof kb); kb[8] = (id) & 0xff; kb[9] = (id) >> 8; \
                kb[10] = (ch); kb[11] = (op); int32_t d_ = (d); memcpy(kb + 12, &d_, 4); ok_((void *)0x1234, kb); } while (0)
            #define SWAIT() usleep(120000)
            #define SPUSH() do { SKEY(0x4206, 0, 0, 0); SKEY(0x4206, 0, 2, 0); SWAIT(); } while (0)
            #define SOPEN() do { mk_open(); mk_row("Logs and tests", "Slip probe"); } while (0)
            typedef int (*vinf)(void *, const void *);
            static uint8_t pi[64], vk[40];
            if (!strcmp(mode, "slipprobe_refused")) {
                W32(0x44460 + 12) = 0xe1a04003u;                 /* setReverse not stock */
                SETCFG("rrfx = on\nslipprobe = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nbrowse = off\n");
                if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
                usleep(700000);
                MCHECK(SLOG("SLIP_REFUSED engine calls not stock") && SLOG("MODULE slipprobe REFUSED") && W32(0x2781ec) == 0xe92d4038u,
                       "S9 one engine call not stock: probe refused, onKey_Vinyl untouched");
                { int there = (mk_open(), mk_row("Logs and tests", "Slip probe"));
                MCHECK(SLOG("MENU_OPEN"), "S9 menu still opens");
                MCHECK(!there && !strcmp(mr.page, "Logs and tests") && g_fset_calls == 0, "S9 its page has no Slip probe row then: no engine call"); }
                MCHECK(SLOG("MODULE menu ON") && SLOG("CORE_READY"), "M4 core and menu ready");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            SETCFG("rrfx = on\nslipprobe = on\nmenu_dump = /dev/shm/extendrr/menu.raw\nbrowse = off\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            MCHECK(SLOG("SLIP_READY probe") && SLOG("onKey_Vinyl hooked (log only)") && W32(0x2781ec) != 0xe92d4038u,
                   "S1 probe ready: engine calls stock, onKey_Vinyl hooked");
            MCHECK(SLOG("SLIP_STATE deck 1: slip mode 0, slipping 0, reverse 0") && SLOG("SLIP_STATE deck 2: slip mode 0, slipping 0, reverse 0"),
                   "S1 start state logged once per deck");
            SOPEN();
            SPUSH();                                                   /* chooser: D1 SLIP */
            int c0 = g_onkey_calls;
            SPUSH();                                                   /* run D1 SLIP */
            MCHECK(g_fslip[0] == 1 && g_fslip[1] == 0 && SLOG("MENU_SET Slip probe -> D1 SLIP rc=0") &&
                   SLOG("SLIP_SET deck 1 slip mode OFF -> ON (read back)"), "S2 menu D1 SLIP: slip mode on for deck 1 only, read back");
            SPUSH(); SKEY(0x4206, 1, 4, 1); usleep(30000); SPUSH();    /* the chooser again: D1 REV */
            MCHECK(g_frev[0] == 1 && SLOG("SLIP_SET deck 1 reverse OFF -> ON (read back), slip mode ON, slipping 1"),
                   "S3 menu D1 REV with slip on: reverse on, slipping reported");
            MCHECK(g_onkey_calls == c0, "S3 the menu's knob presses stay with the menu");
            usleep(400000);
            MCHECK(SLOG("SLIP_STATE deck 1: slip mode 1, slipping 1, reverse 1"), "S4 poll logs the change once");
            usleep(300000);
            g_frev[0] = 0;                                             /* the engine ends it (8 beats) */
            usleep(400000);
            MCHECK(SLOG("SLIP_REV_END deck 1: reverse on") && SLOG("slip mode was ON; 8 beats at 126.50 BPM = 3794 ms") &&
                   SLOG("SLIP_STATE deck 1: slip mode 1, slipping 0, reverse 0"), "S5 reverse ended by the engine: length and 8 beats at the deck BPM logged");
            #define D2REV() do { SPUSH(); for (int i_ = 0; i_ < 3; i_++) { SKEY(0x4206, 1, 4, 1); usleep(30000); } SPUSH(); } while (0)
            D2REV();                                                   /* (slip off) */
            usleep(400000);
            D2REV();                                                   /* again: off */
            usleep(400000);
            MCHECK(g_frev[1] == 0 && SLOG("SLIP_SET deck 2 reverse OFF -> ON") && SLOG("SLIP_SET deck 2 reverse ON -> OFF") &&
                   SLOG("SLIP_REV_END deck 2"), "S6 D2 REV twice (slip off): plain reverse on, then off, logged");
            /* control input: SHIFT + VINYL is logged and passed on; plain VINYL only counted */
            int c1 = g_onkey_calls;
            SKEY(0x4104, 1, 0, 0); SKEY(0x4104, 1, 2, 0);             /* plain VINYL */
            SKEY(0x4103, 1, 0, 0); SKEY(0x4104, 1, 0, 0); SKEY(0x4104, 1, 1, 0); SKEY(0x4104, 1, 2, 0);
            pi[0x26] = 1; vk[11] = 0;
            ((vinf)(uintptr_t)0x2781ec)(pi, vk);                       /* the player handler with SHIFT held */
            SKEY(0x4103, 1, 2, 0);
            ((vinf)(uintptr_t)0x2781ec)(pi, vk);                       /* without SHIFT */
            MCHECK(g_onkey_calls == c1 + 7 && SLOG("SLIP_KEY VINYL ch=1 op=0 with SHIFT") && SLOG("SLIP_KEY VINYL ch=1 op=2 with SHIFT") &&
                   !SLOG("SLIP_KEY VINYL ch=1 op=1"), "S7 SHIFT + VINYL: down and up logged, hold not; every key still reaches the player");
            MCHECK(W32(0x279000) == 2 && system("test $(grep -c 'SLIP_KEY onKey_Vinyl deck 1 op=0 with SHIFT' /dev/shm/extendrr/extendrr.log) -eq 1") == 0,
                   "S7 onKey_Vinyl: stock ran both times, logged only with SHIFT");
            usleep(5300000);
            MCHECK(SLOG("SLIP_STAT VINYL presses 1 plain, 1 with SHIFT; onKey_Vinyl calls 2 (1 with SHIFT)"), "S8 counts in SLIP_STAT");
            /* d25: SHIFT on both decks, DELETE / MEMORY with and without SHIFT, knobs with SHIFT (log only) */
            int c2 = g_onkey_calls;
            SKEY(0x4103, 2, 0, 0); SKEY(0x4124, 2, 0, 0); SKEY(0x4124, 2, 1, 0); SKEY(0x4124, 2, 2, 0);
            SKEY(0x4408, 0, 5, 300); SKEY(0x4408, 0, 5, 310); SKEY(0x4103, 2, 2, 0);
            SKEY(0x4125, 1, 0, 0); SKEY(0x4125, 1, 2, 0); SKEY(0x4408, 0, 5, 320); SKEY(0x448e, 0, 5, 500);
            usleep(1300000);
            MCHECK(g_onkey_calls == c2 + 11 && SLOG("SLIP_KEY SHIFT ch=2 down") && SLOG("SLIP_KEY SHIFT ch=2 up") &&
                   SLOG("SLIP_KEY DELETE ch=2 op=0 with SHIFT") && SLOG("SLIP_KEY DELETE ch=2 op=2 with SHIFT") && !SLOG("SLIP_KEY DELETE ch=2 op=1") &&
                   SLOG("SLIP_KEY MEMORY ch=1 op=0 no SHIFT"), "S9 d25: SHIFT on deck 2, DELETE with SHIFT, MEMORY without, logged; every key still reaches the player");
            MCHECK(SLOG("SLIP_KNOB AUX 0x4408: 3 events (0 with deck 1 SHIFT held, 2 with deck 2 SHIFT held), value 320; 3 in all") &&
                   SLOG("SLIP_KNOB LEVEL/DEPTH 0x448e: 1 events (0 with deck 1 SHIFT held, 0 with deck 2 SHIFT held), value 500"),
                   "S9 d25: knob events summed with the SHIFT state of each deck");
            MCHECK(SLOG("CORE_READY"), "M4 core ready");
            system("grep SLIP /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strncmp(mode, "menu", 4)) {
            /* MODS menu (d06). Keys go through the patched onKey slot; the menu
             * draws into a file (menu_dump) because the bench has no fb1. */
            #define LOGHAS(pat) (system("grep -q '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
            #define LOGCOUNT(pat, n) (system("grep -c '" pat "' /dev/shm/extendrr/extendrr.log | grep -qx " #n) == 0)
            if (!strcmp(mode, "menu_pm_refused")) {
                W32(0x24318c) = 0xe1a00000;               /* the power manager's onKey not stock */
                SETCFG("rrfx = on\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
                if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
                usleep(700000);
                mk_open();
                int c0 = g_onkey_calls;
                mk_turn(1); mk_turn(-1);
                MCHECK(LOGHAS("PM_ONKEY stock check REFUSED") && LOGHAS("MENU_OPEN (SHIFT + MENU)") && g_onkey_calls == c0 && g_pm_calls == 0,
                       "P4 power manager's onKey not stock: logged REFUSED, nothing called; the menu and the kept keys work as before");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            if (!strcmp(mode, "menu_refused")) {
                W32(0x4771d4) = 0x2ef11c;                 /* onKey slot not stock */
                SETCFG("rrfx = on\n");
                if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
                usleep(600000);
                MCHECK(W32(0x4771d4) == 0x2ef11c, "N0 onKey slot not stock: left exactly as found");
                MCHECK(LOGHAS("MENU_REFUSED") && LOGHAS("MODULE menu REFUSED"), "N0 log: MENU_REFUSED, MODULE menu REFUSED");
                MCHECK(W32(0x4777f8 + 52) != 0x2bfa34 && LOGHAS("MODULE rrfx ON"), "N0 rrfx still installed");
                MCHECK(LOGHAS("CORE_READY"), "M4 core ready");
                printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
                return fails ? 1 : 0;
            }
            const char *DUMP = "/dev/shm/extendrr/menu.raw";
            unlink(DUMP);
            SETCFG("rrfx = on\ncolorfx = stock\ncolorfx_bank2 = crush pitch, sweep noise\n"
                   "menu_alpha = 200\nmenu_dump = /dev/shm/extendrr/menu.raw\nbrowse = off\nbrowser = mods\n");
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            usleep(700000);
            typedef int (*okf)(void *, void *);
            okf ok = (okf)(uintptr_t)W32(0x4771d4);
            static uint8_t kb[40];
            #define KEY(id, ch, op, d) do { memset(kb, 0, sizeof kb); kb[8] = (id) & 0xff; kb[9] = (id) >> 8; \
                kb[10] = (ch); kb[11] = (op); int32_t d_ = (d); memcpy(kb + 12, &d_, 4); ok((void *)0x1234, kb); } while (0)
            #define WAIT() usleep(120000)
            #define SAVE(name) system("cp /dev/shm/extendrr/menu.raw ./menu_" name ".raw")
            #define TURN(d) KEY(0x4206, 1, 4, d)
            #define PUSH() do { KEY(0x4206, 0, 0, 0); KEY(0x4206, 0, 2, 0); } while (0)
            #define BACKP() do { KEY(0x4207, 0, 0, 0); KEY(0x4207, 0, 2, 0); } while (0)
            #define OPEN() do { mk_open(); WAIT(); } while (0)
            MCHECK(W32(0x4771d4) != 0x2ef118 && LOGHAS("MENU ready") && LOGHAS("MODULE menu ON"), "N1 onKey slot patched, menu ready");
            int c0 = g_onkey_calls;
            KEY(0x0208, 0, 0, 0); KEY(0x0208, 0, 2, 0); WAIT();
            MCHECK(LOGHAS("MODULE browse OFF") && !LOGHAS("BROWSE on") && g_onkey_calls == c0 + 2 && !LOGHAS("BRW_OPEN"),
                   "N1b d22: browse = off keeps the library reader off (any value used to start it); browser = mods without it: BROWSE stays stock");
            c0 = g_onkey_calls;
            TURN(1); PUSH(); BACKP(); KEY(0x4207, 0, 1, 0);
            KEY(0x4103, 1, 0, 0); KEY(0x4207, 0, 0, 0); usleep(800000); KEY(0x4207, 0, 1, 0); KEY(0x4207, 0, 3, 0); KEY(0x4103, 1, 2, 0); WAIT();
            MCHECK(g_onkey_calls == c0 + 11 && access(DUMP, F_OK) != 0,
                   "N2 menu closed: knob turn/push, BACK, BACK hold, and SHIFT + BACK however long, all reach the player; no menu");
            c0 = g_onkey_calls;
            OPEN();
            struct stat st;
            MCHECK(g_onkey_calls == c0 + 2 && LOGHAS("MENU_OPEN (SHIFT + MENU)") && stat(DUMP, &st) == 0 && st.st_size == 400 * 316 * 2,
                   "N3 SHIFT + MENU opens the menu (400x316 picture); only SHIFT reaches the player");
            { int first = !strcmp(mr.page, "MODS"); char at[32]; snprintf(at, sizeof at, "%s", mr.row); for (int i_ = 0; i_ < 30; i_++) mk_turn(1); mr_read(0); int last = !strcmp(mr.row, "Logs and tests"); for (int i_ = 0; i_ < 30; i_++) mk_turn(-1); mr_read(0);
              MCHECK(first && last && !strcmp(mr.row, at), "N3b it starts on the first row and stops at both ends, Advanced the last"); }
            SAVE("list");
            mk_row("Effects", "Beat FX now"); c0 = g_onkey_calls; int pm0 = g_pm_calls;
            PUSH(); TURN(1); WAIT();
            SAVE("edit");
            MCHECK(g_onkey_calls == c0, "N4 menu open: knob turns and push held back from the player");
            MCHECK(LOGHAS("PM_ONKEY stock check OK") && g_pm_calls == pm0 + 3 && g_pm_key == kb && g_pm_this == g_pm_obj,
                   "P1 the kept keys (push, release, turn) each went to the power manager's own onKey, same key, its own object");
            KEY(0x4101, 1, 0, 0); KEY(0x4101, 1, 2, 0); KEY(0x4306, 1, 0, 0);
            MCHECK(g_onkey_calls == c0 + 3, "N5 menu open: PLAY and jog still reach the player");
            MCHECK(g_pm_calls == pm0 + 3, "P2 keys that reach the player are not passed again (stock's own key manager hands them on)");
            mgr[0x74 / 4] = 0; TURN(1); TURN(-1); mgr[0x74 / 4] = (uint32_t)(uintptr_t)g_pm_obj;
            MCHECK(g_pm_calls == pm0 + 3 && g_onkey_calls == c0 + 3, "P3 no power manager yet (NULL, early boot): kept keys stay kept, nothing called");
            trace[0] = 0;
            PUSH(); WAIT();                               /* apply Beat FX = Trans */
            MCHECK(strstr(trace, "callOnMsg") && strstr(trace, "maxmin(2)") && mi[60 / 4] == 4 &&
                   LOGHAS("MENU_SET Beat FX now -> TRANS rc=0"), "N6 Beat FX now: Reverb -> turn -> Trans applied via the message thread");
            mk_row("MODS", "Color FX"); PUSH(); TURN(1); PUSH(); WAIT();   /* BANK 1 -> 2 */
            MCHECK(OURS(SLOT(0, 4)) && KIND(SLOT(0, 4)) == 1 && OURS(SLOT(1, 2)) && KIND(SLOT(1, 2)) == 2 &&
                   LOGHAS("MENU_CFX_BANK 1 -> 2"), "N7 Color FX -> BANK 2: PITCH = Crush, NOISE = Sweep");
            PUSH(); TURN(-1); TURN(-1); PUSH(); WAIT();   /* OFF */
            { int same = 1; for (int c = 0; c < 2; c++) for (int k = 1; k < 5; k++) if (SLOT(c, k) != STOCK(c, k)) same = 0;
              MCHECK(same && LOGHAS("MENU_CFX OFF"), "N8 Color FX OFF from the menu: every slot stock"); }
            SAVE("cfxoff");
            PUSH(); TURN(1); TURN(1); PUSH(); WAIT();
            MCHECK(OURS(SLOT(0, 4)) && KIND(SLOT(0, 4)) == 1 && LOGHAS("MENU_CFX ON bank 2"), "N8 BANK 2 again: on, and bank 2 is back");
            mk_row("Effects", "Beat FX now"); trace[0] = 0; PUSH(); TURN(-1); TURN(-1); PUSH(); WAIT();      /* STOCK */
            MCHECK(mi[60 / 4] == 3 && strstr(trace, "maxmin(1)") && LOGHAS("RRFX_OFF_RESTORED type=1(Reverb) code60=3"),
                   "N9 Beat FX now, STOCK: back to the switch's type (Reverb, code 3)");
            { typedef int (*af)(void *, const void *, int *); af aec = (af)(uintptr_t)W32(0x46d3dc);
              uint8_t k2[40] = {0}; int x = 0; k2[8] = 0x91; k2[9] = 0x44; k2[10] = 0; k2[11] = 0;
              int r1 = aec(mixer, k2, &x); k2[8] = 0x92; int r2 = aec(mixer, k2, &x);
              MCHECK(r1 == 0x200e && r2 == 0x200f, "N9 with the mod off, both BEAT arrows act as stock (no chord swallowed)");
              k2[11] = 2; aec(mixer, k2, &x); k2[8] = 0x91; aec(mixer, k2, &x); }
            PUSH(); TURN(1); PUSH(); WAIT();
            MCHECK(LOGHAS("MENU_RRFX ON") && LOGHAS("MENU_SET Beat FX now -> REVERB rc=0"), "N9 one of the eight again: the mod is on again");
            mk_row("More", "Info"); PUSH(); WAIT(); usleep(1200000);
            SAVE("info");
            MCHECK(system("cmp -s menu_info.raw menu_list.raw") != 0 && system("cmp -s menu_info.raw menu_edit.raw") != 0,
                   "N10 More... > Info opens the info page (new picture)");
            BACKP(); WAIT(); mr_read(0); { int more = !strcmp(mr.page, "Help"); BACKP(); WAIT(); mr_read(0); MCHECK(more && !strcmp(mr.page, "MODS"), "N10b BACK goes up a level at a time"); }
            c0 = g_onkey_calls;
            KEY(0x4207, 0, 0, 0); WAIT();                 /* BACK on the list: close */
            MCHECK(LOGHAS("MENU_CLOSED (BACK)") && g_onkey_calls == c0, "N11 BACK on the list closes; that press is held back");
            KEY(0x4207, 0, 2, 0);
            MCHECK(g_onkey_calls == c0, "N11 ... and so is its release (press owned by the menu)");
            TURN(1); PUSH();
            MCHECK(g_onkey_calls == c0 + 3, "N12 closed: knob turn and push reach the player again at once");
            OPEN(); mk_row("More", "Display"); c0 = g_onkey_calls;
            KEY(0x4206, 0, 0, 0);                         /* push down (menu's) */
            KEY(0x4310, 1, 0, 0); WAIT();                 /* LOAD 1 */
            MCHECK(g_onkey_calls == c0 + 1 && !LOGHAS("MENU_CLOSED (LOAD)"), "N13 LOAD loads (reaches the player), and the menu stays");
            KEY(0x4206, 0, 2, 0); KEY(0x4310, 1, 2, 0);
            MCHECK(g_onkey_calls == c0 + 2, "N13 the push release stays with the menu; LOAD release to the player");
            KEY(0x0203, 0, 0, 0); WAIT();
            MCHECK(LOGHAS("MENU_CLOSED (source button)"), "N14 USB1 source button closes the menu");
            OPEN(); KEY(0x020a, 0, 0, 0); WAIT();
            MCHECK(LOGHAS("MENU_CLOSED (SHIFT + MENU)"), "N14 MENU button closes the menu");
            OPEN(); c0 = g_onkey_calls;
            usleep(24500000);
            TURN(1);
            MCHECK(g_onkey_calls == c0 && !LOGHAS("MENU_RELEASED"), "N15 24 s without a key: the menu is still there, and the knob is its own");
            KEY(0x020a, 0, 0, 0); WAIT();
            fails += info_key_checks() + menu_place_checks();      /* harness_menu.c */
            /* d28: SHIFT + MENU opens / closes the menu; press and release kept; plain MENU stock */
            int no = LIVECOUNT("MENU_OPEN .SHIFT . MENU."), nx = LIVECOUNT("MENU_CLOSED .SHIFT . MENU.");
            c0 = g_onkey_calls;
            KEY(0x4103, 2, 0, 0); KEY(0x020a, 0, 0, 0); KEY(0x020a, 0, 1, 0); KEY(0x020a, 0, 2, 0); KEY(0x4103, 2, 2, 0); WAIT();
            MCHECK(LIVECOUNT("MENU_OPEN .SHIFT . MENU.") == no + 1 && g_onkey_calls == c0 + 2,
                   "N22 d28: deck 2 SHIFT + MENU opens the menu; MENU press, hold and release kept from the player (the player sees none of it)");
            c0 = g_onkey_calls; TURN(1);
            MCHECK(g_onkey_calls == c0, "N22 menu open: knob held back");
            KEY(0x4103, 1, 0, 0); KEY(0x020a, 0, 0, 0); KEY(0x4103, 1, 2, 0); KEY(0x020a, 0, 2, 0); WAIT();
            MCHECK(LIVECOUNT("MENU_CLOSED .SHIFT . MENU.") == nx + 1 && g_onkey_calls == c0 + 2,
                   "N23 SHIFT + MENU while open closes it; MENU's release stays kept after SHIFT went up first");
            OPEN(); no++; mk_row("Display", "Keys"); PUSH(); WAIT(); c0 = g_onkey_calls;
            KEY(0x4103, 1, 0, 0); BACKP(); KEY(0x4103, 1, 2, 0); WAIT();
            MCHECK(LIVECOUNT("MENU_CLOSED .SHIFT . BACK.") == 1 && g_onkey_calls == c0 + 2, "N23b SHIFT + BACK closes it from any page, also in the middle of a choice; BACK is kept");
            c0 = g_onkey_calls; KEY(0x020a, 0, 0, 0); KEY(0x020a, 0, 1, 0); KEY(0x020a, 0, 2, 0); WAIT();
            MCHECK(g_onkey_calls == c0 + 3 && LIVECOUNT("MENU_OPEN .SHIFT . MENU.") == no + 1, "N24 plain MENU (press, hold, release) stays stock, no menu");
            c0 = g_onkey_calls; KEY(0x020a, 0, 0, 0); KEY(0x4103, 1, 0, 0); KEY(0x020a, 0, 2, 0); KEY(0x4103, 1, 2, 0); WAIT();
            MCHECK(g_onkey_calls == c0 + 4 && LIVECOUNT("MENU_OPEN .SHIFT . MENU.") == no + 1, "N24 MENU down before SHIFT: the press stays the player's");
            c0 = g_onkey_calls; KEY(0x4103, 1, 0, 0); KEY(0x0209, 0, 0, 0); KEY(0x0209, 0, 2, 0); KEY(0x4103, 1, 2, 0); WAIT();
            MCHECK(g_onkey_calls == c0 + 4 && !LOGHAS("MENU_SHOT SHIFT"), "N25 SHIFT + TAG LIST: no screenshot; without browse it is the player's");
            c0 = g_onkey_calls; KEY(0x0209, 0, 0, 0); KEY(0x0209, 0, 2, 0); WAIT();
            MCHECK(g_onkey_calls == c0 + 2, "N25 plain TAG LIST stays stock");
            FX_CFX_OFF_PLAYING();
            LIVE_SETTINGS();
            /* menu thread stuck (message thread busy 2.5 s while applying a Beat FX) */
            OPEN(); mk_row("Effects", "Beat FX now"); PUSH(); TURN(1);
            g_msg_sleep_ms = 2500; KEY(0x4206, 0, 0, 0); usleep(1800000);
            c0 = g_onkey_calls; TURN(1); KEY(0x4206, 0, 2, 0); KEY(0x4207, 0, 0, 0); KEY(0x4207, 0, 2, 0);
            MCHECK(g_onkey_calls == c0 + 3 && LOGHAS("MENU_RELEASED by the key thread"),
                   "N18 menu thread stuck 1.5 s: the key thread hands knob and BACK back to the player");
            fails += info_key_stuck();
            usleep(1200000); g_msg_sleep_ms = 0;
            MCHECK(LOGHAS("MENU_CLOSED (released by the key watchdog)"), "N18 menu picture closes once its thread runs again");
            /* fb1 missing (the bench has none): the menu must not open, keys stay stock */
            SETCFG("rrfx = on\ncolorfx = stock\ncolorfx_bank2 = crush pitch, sweep noise\n"); usleep(400000);
            OPEN(); c0 = g_onkey_calls; TURN(1); PUSH(); BACKP();
            MCHECK(LOGHAS("MENU_FB1 open failed") && LOGHAS("MENU_NOT_OPENED") && g_onkey_calls == c0 + 5,
                   "N17 screen layer missing: menu not opened, knob and BACK stay the player's");
            fails += info_key_no_plane();
            MCHECK(LOGHAS("CORE_READY"), "M4 core ready");
            system("grep MENU /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strncmp(mode, "ledtest", 7)) {
            int refused = !strcmp(mode, "ledtest_refused");
            SETCFG("rrfx = on\nledtest = on\nledtest_speed = 10\n");
            if (refused) W32(0x46d3d4) = 0x248268;      /* LED slot not stock */
            long t0 = hms();
            if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
            if (refused) {
                usleep(600000);
                MCHECK(W32(0x46d3d4) == 0x248268, "L0 LED slot not stock: left exactly as found");
                MCHECK(system("grep -q 'PATCH_GROUP_REFUSED Mixer::checkLedStat' /dev/shm/extendrr/extendrr.log") == 0 &&
                       system("grep -q 'MODULE ledtest REFUSED' /dev/shm/extendrr/extendrr.log") == 0,
                       "L0 log names the slot and MODULE ledtest REFUSED");
                MCHECK(W32(0x4777f8 + 52) != 0x2bfa34 && system("grep -q 'MODULE rrfx ON' /dev/shm/extendrr/extendrr.log") == 0,
                       "L0 rrfx still installed");
            } else {
                const char *STOCKS = "2/250 1/0 1/0 1/0 x1";
                MCHECK(W32(0x46d3d4) != 0x248264 && W32(0x46d3dc) != 0x2475d0, "L1 LED and key slots patched");
                led_wait_until(t0, 200);  printf("     t=2s   %s\n", led_str());
                MCHECK(!strcmp(led_str(), STOCKS), "L2 before the cycle: LEDs exactly stock");
                led_wait_until(t0, 600);  printf("     t=6s   %s\n", led_str());
                MCHECK(!strcmp(led_str(), "0/0 0/0 0/0 0/0 x1"), "L3 step 1: all four dark, other LED untouched");
                led_wait_until(t0, 850);  printf("     t=8.5s %s\n", led_str());
                MCHECK(!strcmp(led_str(), STOCKS), "L4 gap after a step: exactly stock again");
                led_wait_until(t0, 1100); printf("     t=11s  %s\n", led_str());
                MCHECK(!strcmp(led_str(), "2/25 2/25 2/25 2/25 x1"), "L5 step 2: blink 25 ms");
                led_wait_until(t0, 1600); MCHECK(!strcmp(led_str(), "2/50 2/50 2/50 2/50 x1"), "L6 step 3: blink 50 ms");
                led_wait_until(t0, 2100); MCHECK(!strcmp(led_str(), "2/100 2/100 2/100 2/100 x1"), "L7 step 4: blink 100 ms");
                led_wait_until(t0, 2450); printf("     t=24.5s %s\n", led_str());
                MCHECK(!strcmp(led_str(), "0/0 1/0 1/0 1/0 x1"), "L8 chase 1: only D.ECHO dark");
                led_wait_until(t0, 2550); MCHECK(!strcmp(led_str(), "2/250 0/0 1/0 1/0 x1"), "L8 chase 2: only PITCH dark");
                led_wait_until(t0, 2650); MCHECK(!strcmp(led_str(), "2/250 1/0 0/0 1/0 x1"), "L8 chase 3: only NOISE dark");
                led_wait_until(t0, 2750); MCHECK(!strcmp(led_str(), "2/250 1/0 1/0 0/0 x1"), "L8 chase 4: only FILTER dark");
                led_wait_until(t0, 8900);
                MCHECK(!strcmp(led_str(), STOCKS) && system("grep -q 'LEDTEST part 2' /dev/shm/extendrr/extendrr.log") == 0 &&
                       system("grep -c 'LEDTEST round . step 1' /dev/shm/extendrr/extendrr.log | grep -qx 3") == 0,
                       "L9 after 3 rounds: hold mode, LEDs stock");
                typedef int (*af)(void *, const void *, int *);
                af aec = (af)(uintptr_t)W32(0x46d3dc);
                uint8_t key[40] = {0}; int x = 0;
                key[8] = 0xa4; key[9] = 0x50; key[10] = 0x01; key[11] = 0x00;   /* PITCH press */
                long tp = hms(); aec(0, key, &x);
                led_wait_until(tp, 60);
                MCHECK(!strcmp(led_str(), STOCKS), "L10 PITCH held 0.6 s: nothing yet");
                led_wait_until(tp, 140);  printf("     held 1.4s %s\n", led_str());
                MCHECK(!strcmp(led_str(), "2/250 0/0 1/0 1/0 x1"), "L10 PITCH held 1 s: PITCH LED dark (bank 2 preview)");
                key[11] = 0x02; aec(0, key, &x);                                  /* release */
                led_wait_until(tp, 230);
                MCHECK(!strcmp(led_str(), "2/250 0/0 1/0 1/0 x1"), "L11 still dark after release (1.5 s indicator)");
                led_wait_until(tp, 280);
                MCHECK(!strcmp(led_str(), STOCKS), "L11 after 1.5 s: exactly stock again");
                key[11] = 0x00; tp = hms(); aec(0, key, &x); led_wait_until(tp, 50);
                key[11] = 0x02; aec(0, key, &x); led_wait_until(tp, 250);
                MCHECK(!strcmp(led_str(), STOCKS) && system("grep -q 'LEDTEST key PITCH release held=' /dev/shm/extendrr/extendrr.log") == 0,
                       "L12 short press (0.5 s): no preview, press/release logged");
                led_wait_until(tp, 400);
                MCHECK(system("grep -q 'LED_STOCK D.ECHO(41) state=2 period=250' /dev/shm/extendrr/extendrr.log") == 0,
                       "L13 stock LED records logged");
            }
            MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
            system("cat /dev/shm/extendrr/extendrr.log");
            printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
            return fails ? 1 : 0;
        }
        if (!strcmp(mode, "rrfx_off")) SETCFG("rrfx = off\ncolorfx = crush pitch\n");
        if (!strcmp(mode, "rrfx_refused")) {        /* one Beat FX slot isn't stock */
            SETCFG("rrfx = on\ncolorfx = crush pitch\n");
            W32(0x4777f8 + 64) = 0x2c0c14;
        }
        if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
        usleep(900000);
        int stock = 1;
        for (int i = 0; i < 7; i++)
            if (W32(SL[i]) != (i == 2 && !strcmp(mode, "rrfx_refused") ? 0x2c0c14u : OR[i])) stock = 0;
        if (!strcmp(mode, "rrfx_off")) {
            MCHECK(stock, "M1 rrfx = off: all 7 Beat FX/mixer slots stock (nothing patched)");
            MCHECK(system("grep -q 'MODULE rrfx OFF' /dev/shm/extendrr/extendrr.log") == 0, "M1 log says MODULE rrfx OFF");
        } else {
            MCHECK(stock, "M2 one Beat FX slot not stock: rrfx refuses, the other 6 slots untouched");
            MCHECK(system("grep -q 'PATCH_GROUP_REFUSED MasterInnards::onEv_BeatFxBeat' /dev/shm/extendrr/extendrr.log") == 0 &&
                   system("grep -q 'MODULE rrfx REFUSED' /dev/shm/extendrr/extendrr.log") == 0, "M2 log names the slot and MODULE rrfx REFUSED");
            fx_rrfx_refused(mixer);
        }
        MCHECK(SLOT(0, 4) != STOCK(0, 4) && SLOT(1, 4) != STOCK(1, 4) &&
               system("grep -q 'CFX_INSTALLED ch=1 id=1 slot=pitch -> CRUSH' /dev/shm/extendrr/extendrr.log") == 0,
               "M3 colorfx still installs without rrfx");
        MCHECK(system("grep -q CORE_READY /dev/shm/extendrr/extendrr.log") == 0, "M4 core ready");
        system("cat /dev/shm/extendrr/extendrr.log");
        printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
        return fails ? 1 : 0;
    }

    void *h = dlopen("./" XRR_LIB, RTLD_NOW);
    if (!h) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    printf("%s vtable patched: type=%x enable=%x beat=%x aec=%x\n",
           (W32(0x4777f8 + 52) != 0x2bfa34 && W32(0x46d3dc) != 0x2475d0) ? "PASS" : "FAIL",
           W32(0x4777f8 + 52), W32(0x4777f8 + 56), W32(0x4777f8 + 64), W32(0x46d3dc));
    trace[0] = 0;
    typedef int (*mf)(void *, int);
    mf v_type = (mf)(uintptr_t)W32(0x4777f8 + 52), v_en = (mf)(uintptr_t)W32(0x4777f8 + 56),
       v_beat = (mf)(uintptr_t)W32(0x4777f8 + 64);
    typedef int (*af)(void *, const void *, int *);
    af v_aec = (af)(uintptr_t)W32(0x46d3dc);

#define CHECK(cond, what) do { int ok_ = (cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if (!ok_) fails++; } while (0)
#define REQ(s) do { FILE *f = fopen("/dev/shm/extendrr/rrfx_req", "w"); fputs(s, f); fclose(f); usleep(700000); } while (0)
    /* 1. select Trans while FX OFF: stock-off path = switchMaxMin, code60 = 4 */
    REQ("Trans\n");
    expect("select Trans (FX off)", "callOnMsg;maxmin(2);qvalid;setQ(1);setLevel(0x3f000000);");
    printf("%s code60=%d (want 4 -> TRANS name)\n", mi[15] == 4 ? "PASS" : "FAIL", (int)mi[15]); if (mi[15] != 4) fails++;
    /* 2. press FX ON: override path sets engine type 2 */
    v_en(mi, 1);
    expect("FX ON with override", "setType(2);setLevel(0x3f000000);");
    printf("%s fxon=%d engine=%d\n", ((uint8_t *)mi)[68] == 1 && engine_type == 2 ? "PASS" : "FAIL", ((uint8_t *)mi)[68], engine_type);
    /* 3. arrows on Trans: stock beat path, code60 untouched */
    v_beat(mi, 1);
    expect("arrow on Trans", "ORIG_beat(1,code60=4);");
    /* 4. select Pitch while FX ON: setType, code60 = 6; arrows use percent (3) */
    REQ("8");
    expect("select Pitch (FX on)", "callOnMsg;setType(8);qvalid;setQ(1);setLevel(0x3f000000);");
    /* 4b. Pitch ladder: -50 is the bottom; < does nothing and returns 0 */
    { int r = v_beat(mi, -1);
      expect("P1 Pitch < at -50: no change", "");
      CHECK(r == 0 && pct == -50, "P1 returns 0 at the bottom (stock limit behaviour)"); }
    { static const int up[] = { -25, -10, 10, 25, 50, 75, 100 }; int ok = 1;
      for (int i = 0; i < 7; i++) { v_beat(mi, 1); if (pct != up[i]) ok = 0; }
      trace[0] = 0;
      CHECK(ok, "P2 Pitch > walks -25,-10,+10,+25,+50,+75,+100");
      int r = v_beat(mi, 1);
      CHECK(r == 0 && pct == 100, "P3 Pitch > at +100: no change, returns 0"); trace[0] = 0; }
    { static const int dn[] = { 75, 50, 25, 10, -10, -25, -50 }; int ok = 1;
      for (int i = 0; i < 7; i++) { v_beat(mi, -1); if (pct != dn[i]) ok = 0; }
      trace[0] = 0;
      CHECK(ok, "P4 Pitch < walks back down to -50"); }
    pct = 37; v_beat(mi, 1);
    expect("P5 off-ladder 37 > snaps to 50", "setPct(50);");
    pct = 37; v_beat(mi, -1);
    expect("P6 off-ladder 37 < snaps to 25", "setPct(25);");
    pct = 0; v_beat(mi, 1);
    expect("P7 0 > goes to +10 (no 0 step)", "setPct(10);");
    CHECK(mi[15] == 6, "P8 code60 stays 6 (PITCH name), never swapped");
    CHECK(engine_type == 8, "P9 engine type still Pitch");
    /* 5. select Reverb: stock forces quantize off without asking engine */
    REQ("reverb");
    expect("select Reverb (quantize forced off)", "callOnMsg;setType(1);setQ(0);setLevel(0x3f000000);");
    /* 6. FX OFF goes to stock handler */
    ((uint8_t *)mi)[68] = 1; v_en(mi, 0);
    expect("FX OFF -> stock", "ORIG_enable(0);");
    /* 7. physical switch moved: stock handler runs, override cleared */
    v_type(mi, 1);
    ((uint8_t *)mi)[68] = 0; v_en(mi, 1);
    expect("switch moved then FX ON -> stock", "ORIG_type(1);ORIG_enable(1);");
    /* 8. garbage request refused, nothing called */
    REQ("banana");
    expect("garbage request refused", "");
    /* ---------------- gesture tests ---------------- */
    uint32_t *vt_upd = (uint32_t *)0x46d3cc;
    typedef int (*uf)(void *, int); uf v_upd = (uf)(uintptr_t)*vt_upd;
    typedef void *(*gf)(void *); gf v_getm = (gf)(uintptr_t)W32(0x46d3f4), v_thunk = (gf)(uintptr_t)W32(0x46d438);
    uint8_t *st = (uint8_t *)mixer + 184;
    uint8_t key[64]; int x = -1;
    /* drive one key event the way MixerSkeleton::onKey would: aec, then dispatch */
#define KEY(id, act) do { memset(key, 0, sizeof key); key[8] = (id) & 0xff; key[9] = (id) >> 8; key[11] = (act); \
        int ev = v_aec(mixer, key, &x); if (ev == 0x200e) v_beat(mi, -1); else if (ev == 0x200f) v_beat(mi, 1); } while (0)
#define L 0x4491
#define R 0x4492
    /* start: physical switch on ECHO, FX on, no override */
    v_type(mi, 1); mi[15] = 1; ((uint8_t *)mi)[68] = 1; trace[0] = 0;
    /* G1: normal single taps still step the parameter */
    KEY(L, 0); KEY(L, 2);
    expect("G1 normal tap < steps param", "ORIG_beat(-1,code60=1);");
    /* G2: short chord (< 1.2 s): 2nd press swallowed, 1st step undone, no mode */
    KEY(L, 0); usleep(30000); KEY(R, 0); usleep(300000); KEY(L, 2); KEY(R, 2);
    expect("G2 short chord: undo, no mode", "ORIG_beat(-1,code60=1);ORIG_beat(1,code60=1);");
    /* G3: hold both 1.7 s -> nothing on screen changes while held; select mode on release */
    KEY(L, 0); usleep(4000); KEY(R, 0); usleep(1700000);
    v_upd(mixer, 1); usleep(300000);
    *(int32_t *)(st + 12) = 1285;
    CHECK(*(int32_t *)(st + 12) == 1285 && st[8] == 1, "G3 holding both: BPM and name colour untouched");
    KEY(L, 2); KEY(R, 2);
    trace[0] = 0;
    /* G4: browse: > > shows Flanger.. from Echo(5): 6 Delay, 7 Spiral; params untouched */
    KEY(R, 0); KEY(R, 2); KEY(R, 0); KEY(R, 2);
    expect("G4 browse swallows arrows (no param step)", "");
    { st[8] = 1; *(int32_t *)(st + 12) = 1285; usleep(400000);
      CHECK(*(int32_t *)(st + 12) == 1285, "G4b BPM never touched in select mode");
      CHECK(st[8] == 1, "G4b FX-on byte (name colour) never touched");
      CHECK(st[10] == 2, "G4b candidate name shown with no refresh calls"); }
    v_getm(mixer);
    CHECK(st[10] == 2, "G4 display shows Spiral code 2 while browsing (getMasterStat)");
    v_thunk((char *)mixer + 116);
    CHECK(st[10] == 2, "G4 thunk path overlays too");
    CHECK(mi[15] == 1, "G4 real code60 untouched while browsing");
    /* G5: < once -> Delay(6); then hold both 1.6 s -> commit Delay */
    KEY(L, 0); KEY(L, 2);
    KEY(L, 0); usleep(5000); KEY(R, 0); usleep(1600000); KEY(R, 2); KEY(L, 2);
    expect("G5 commit Delay (FX on)", "setType(6);qvalid;setQ(1);setLevel(0x3f000000);");
    CHECK(mi[15] == 0, "G5 code60=0 -> DELAY name");
    v_upd(mixer, 1);
    usleep(300000);
    CHECK(st[10] == 0 && st[8] == 1 && *(int32_t *)(st + 12) == 1285, "G5 after commit: real name, colour, BPM restored");
    /* G6: enter, then 10 s idle -> timeout, nothing changed */
    KEY(L, 0); KEY(R, 0); usleep(1600000); KEY(L, 2); KEY(R, 2); trace[0] = 0;
    KEY(R, 0); KEY(R, 2);
    printf("     (waiting 10.5 s for select-mode timeout)\n"); fflush(stdout);
    st[10] = 2; usleep(10500000);
    CHECK(st[10] == 0 && st[8] == 1 && *(int32_t *)(st + 12) == 1285, "G6 timeout: real name + BPM restored with NO refresh call");
    KEY(R, 0); KEY(R, 2);
    expect("G6 after timeout arrows step param again", "ORIG_beat(1,code60=0);");
    /* G7: enter, then physical switch moved -> cancelled */
    KEY(L, 0); KEY(R, 0); usleep(1600000); KEY(L, 2); KEY(R, 2);
    v_type(mi, 3); trace[0] = 0;
    KEY(R, 0); KEY(R, 2);
    expect("G7 switch cancels select mode (stub switch leaves code60)", "ORIG_beat(1,code60=0);");
    v_type(mi, 1); KEY(L, 0); usleep(30000); KEY(R, 0); usleep(600000); v_type(mi, 3); usleep(900000); KEY(L, 2); KEY(R, 2); trace[0] = 0;
    KEY(R, 0); KEY(R, 2);
    expect("G7b switch moved while both arrows are held: no select mode on release", "ORIG_beat(1,code60=0);");
    /* G8: 1.3 s hold now enters select mode (HOLD_MS 1200) */
    v_type(mi, 1); mi[15] = 1; ((uint8_t *)mi)[68] = 1; trace[0] = 0;
    KEY(L, 0); usleep(4000); KEY(R, 0); usleep(1300000); KEY(L, 2); KEY(R, 2);
    trace[0] = 0; KEY(R, 0); KEY(R, 2);
    expect("G8 1.3 s hold entered select mode (arrow swallowed)", "");
    usleep(10500000); trace[0] = 0;            /* let it time out */
    /* G9: 1.1 s is still too short */
    KEY(L, 0); usleep(4000); KEY(R, 0); usleep(1100000); KEY(L, 2); KEY(R, 2);
    trace[0] = 0; KEY(R, 0); KEY(R, 2);
    expect("G9 1.1 s hold too short: arrow steps param", "ORIG_beat(1,code60=1);");
    /* G10: Pitch chord undo restores the exact previous percent */
    REQ("pitch"); trace[0] = 0; pct = 25;
    KEY(L, 0); usleep(30000); KEY(R, 0); usleep(300000); KEY(L, 2); KEY(R, 2);
    expect("G10 Pitch short chord: step then exact undo", "setPct(10);setPct(25);");
    CHECK(pct == 25, "G10 Pitch value back to 25 after the chord");
    /* G11: other keys pass through unchanged; logged ONLY with the debug flag */
    { memset(key, 0, sizeof key); key[8] = 0x20; key[9] = 0x50; int ev = v_aec(mixer, key, &x);
      CHECK(ev == 0, "G11 non-BEAT key passes through unchanged (stub returns 0)");
      CHECK(system("grep -q KEYLOG /dev/shm/extendrr/extendrr.log") != 0, "G11 debug off by default: no KEYLOG");
      SETCFG("rrfx = on\ndebug = on\n"); usleep(600000);
      key[8] = 0xa5; ev = v_aec(mixer, key, &x);
      CHECK(ev == 0 && system("grep -q 'KEYLOG id=0x50a5' /dev/shm/extendrr/extendrr.log") == 0,
            "G12 debug flag present: key logged, event unchanged");
      key[8] = 0x08; key[9] = 0x44; key[11] = 5; { int32_t v = 731; memcpy(key + 12, &v, 4); } v_aec(mixer, key, &x);
      CHECK(system("grep -q 'KEYLOG id=0x4408 b10=00 b11=05 v12=731' /dev/shm/extendrr/extendrr.log") == 0,
            "G12b analog key (AUX knob 0x4408, op 5): value from key+12 logged");
      key[11] = 0; memset(key + 12, 0, 4); key[9] = 0x50;
      SETCFG("rrfx = on\ndebug = off\n"); usleep(600000);
      key[8] = 0xa4; v_aec(mixer, key, &x);
      CHECK(system("grep -q 'KEYLOG id=0x50a4' /dev/shm/extendrr/extendrr.log") != 0, "G13 debug flag removed: logging stops"); }

    /* ---------------- Color FX (opt-in Crush in a stock slot) ---------------- */
#define CFXREQ(str) do { SETCFG("rrfx = on\ncolorfx = " str "\n"); usleep(700000); } while (0)
#define CFXOFF() do { SETCFG("rrfx = on\ncolorfx = off\n"); usleep(700000); } while (0)
    { int same = 1;
      for (int c = 0; c < 2; c++) for (int k = 0; k < 5; k++) if (SLOT(c, k) != STOCK(c, k)) same = 0;
      CHECK(same, "C1 no RRFX_COLORFX: all 10 Color FX slots untouched"); }
    CFXREQ("crush\n");
    uint32_t *o0 = (uint32_t *)(uintptr_t)SLOT(0, 4), *o1 = (uint32_t *)(uintptr_t)SLOT(1, 4);
    CHECK(SLOT(0, 4) != STOCK(0, 4) && SLOT(1, 4) != STOCK(1, 4), "C2 'crush' -> Pitch slot (+60) swapped on both channels");
    { int others = 1;
      for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) if (SLOT(c, k) != STOCK(c, k)) others = 0;
      CHECK(others && ic[0][10] == STOCK(0, 0), "C2 other slots and the active pointer untouched"); }
    { uint32_t *vt = (uint32_t *)(uintptr_t)o0[0];
      CHECK(o0[1] == 44100 && o0[3] == 960 && o0[6] == 1 && *(float *)&o0[4] == 0.5f,
            "C2 object header copied from stock Pitch (fs, block size, COLOR) + status 1");
      CHECK(vt[3] == 0x9e208 && vt[4] == 0x6bf18 && vt[5] == 0x6bf20 && vt[6] == 0x6bf28 && vt[-1] == 0x3d2990,
            "C2 vtable: stock adjustParameter, getters and typeinfo in slots 3..6"); }
    /* the engine selects Pitch (type 4) on CH1, the way switchNextSoundColorFx does */
    { uint32_t *old = (uint32_t *)(uintptr_t)ic[0][10], *nw = (uint32_t *)(uintptr_t)SLOT(0, 4);
      uint32_t *vt = (uint32_t *)(uintptr_t)nw[0];
      typedef void (*adjf)(void *, int, uint32_t);
      ((adjf)(uintptr_t)vt[3])(nw, 5, old[4]); ((adjf)(uintptr_t)vt[3])(nw, 6, old[5]);
      nw[1] = old[1]; nw[3] = old[3]; nw[2] = old[2];
      ((vfn)(uintptr_t)vt[7])(nw);
      ic[0][10] = (uint32_t)(uintptr_t)nw; ic[0][64 / 4] = 4; }
    usleep(400000);
    CHECK(system("grep -q 'CFX_STATE ch=0 id=0 type=4 running=CRUSH' /dev/shm/extendrr/extendrr.log") == 0,
          "C3 state log: CH1 type 4 running CRUSH");
    /* execute through the vtable: centre = exact copy, full = bit-identical to the core */
    { enum { N = 44100 };
      static float in[2 * N], out[2 * N], ref[2 * N];
      for (int i = 0; i < N; i++) { in[2 * i] = 0.6f * __builtin_sinf(i * 0.0712f); in[2 * i + 1] = 0.5f * __builtin_sinf(i * 0.0313f); }
      uint32_t *vt = (uint32_t *)(uintptr_t)o0[0];
      typedef void (*exf)(void *, const float *, float *, int);
      typedef void (*adjf)(void *, int, uint32_t);
      for (int i = 0; i < N; i += 960) ((exf)(uintptr_t)vt[2])(o0, in + 2 * i, out + 2 * i, N - i < 960 ? N - i : 960);
      CHECK(memcmp(in, out, sizeof in) == 0, "C4 COLOR at centre: output == input, bit for bit");
      float one = 1.0f; uint32_t b1; memcpy(&b1, &one, 4);
      ((adjf)(uintptr_t)vt[3])(o0, 5, b1);           /* COLOR knob full right */
      ((vfn)(uintptr_t)vt[7])(o0);                    /* re-select: fresh state at full */
      for (int i = 0; i < N; i += 960) ((exf)(uintptr_t)vt[2])(o0, in + 2 * i, out + 2 * i, N - i < 960 ? N - i : 960);
      static cfx_crush rc; cfx_crush_init(&rc, 44100, 1.0f);
      for (int i = 0; i < N; i += 960) { cfx_crush_set(&rc, 1.0f); cfx_crush_process(&rc, in + 2 * i, ref + 2 * i, N - i < 960 ? N - i : 960); }
      CHECK(memcmp(out, ref, sizeof out) == 0 && memcmp(out, in, sizeof out) != 0,
            "C4 COLOR full: output bit-identical to the Crush core (and not dry)");
      ((exf)(uintptr_t)vt[2])(o0, in, in, 960);       /* in-place call is safe too */
      CHECK(in[0] == in[0], "C4 in-place execute finite"); }
    printf("     (waiting 5.5 s for the CPU report)\n"); fflush(stdout);
    usleep(5500000);
    CHECK(system("grep -q 'CFX_CPU CRUSH id=0 blocks=' /dev/shm/extendrr/extendrr.log") == 0, "C5 CPU report logged for CH1");
    CHECK(system("grep -q 'CFX_CPU CRUSH id=1' /dev/shm/extendrr/extendrr.log") != 0, "C5 no CPU report for CH2 (never ran)");
    CHECK(system("grep -q -E 'CFX_CPU CRUSH id=0 blocks=.* timed=[1-9][0-9]* avg=' /dev/shm/extendrr/extendrr.log") == 0, "C5b one block in 17 timed");
    /* remove the file: stock pointers back; the engine switches CH1 over (type running != selected) */
    ic[0][17] = 4;
    CFXOFF();
    CHECK(SLOT(0, 4) == STOCK(0, 4) && SLOT(1, 4) == STOCK(1, 4), "C6 file removed: both Pitch slots stock again");
    CHECK(ic[0][10] == (uint32_t)(uintptr_t)o0 && ic[0][16] == 0 && ic[0][17] == 4 && o0[8] == 1 &&
          system("grep -q 'slot=pitch CRUSH -> stock, running: engine switches it over now (colorfx = off)' /dev/shm/extendrr/extendrr.log") == 0,
          "C6 CH1 plays Crush: the engine is told to switch to stock Pitch, the object left valid");
    CFXREQ("crush");                                 /* re-arm while CH1 still plays the old object */
    CHECK(SLOT(0, 4) != STOCK(0, 4) && SLOT(0, 4) != (uint32_t)(uintptr_t)o0,
          "C6 re-arm while the old object still plays: accepted, fresh object");
    CFXOFF();
    ic[0][10] = STOCK(0, 0); ic[0][16] = ic[0][17] = 0;   /* CH1 back to Off */
    /* all-or-nothing: one wrong vptr on CH2 -> nothing changes anywhere */
    so[1][2][0] = 0x12345678;
    CFXREQ("crush");
    CHECK(SLOT(0, 4) == STOCK(0, 4) && SLOT(1, 4) == STOCK(1, 4) &&
          system("grep -q 'CFX_REFUSED channel 1' /dev/shm/extendrr/extendrr.log") == 0,
          "C7 one non-stock vptr on CH2 -> refused, CH1 untouched too");
    so[1][2][0] = 0x3d2b78;
    CFXOFF();
    CFXREQ("banana");
    { int same = 1; for (int c = 0; c < 2; c++) for (int k = 0; k < 5; k++) if (SLOT(c, k) != STOCK(c, k)) same = 0;
      CHECK(same && system("grep -q \"CFX_REQUEST bank 1 'banana' -> INVALID\" /dev/shm/extendrr/extendrr.log") == 0,
            "C8 invalid request refused, nothing changed"); }
    CFXREQ("crush noise");
    CHECK(SLOT(0, 2) != STOCK(0, 2) && SLOT(1, 2) != STOCK(1, 2) && SLOT(0, 4) == STOCK(0, 4),
          "C9 'crush noise' -> Noise slot (+52) instead, Pitch stock");
    CFXOFF();
    CHECK(SLOT(0, 2) == STOCK(0, 2) && SLOT(1, 2) == STOCK(1, 2), "C9 removed: Noise slots stock again");
    /* two effects at once: Crush on PITCH, Sweep on NOISE (the RRFX_COLORFX.txt default) */
    CFXREQ("crush pitch;sweep noise;");
    CHECK(SLOT(0, 4) != STOCK(0, 4) && SLOT(0, 2) != STOCK(0, 2) && SLOT(1, 4) != STOCK(1, 4) && SLOT(1, 2) != STOCK(1, 2) &&
          SLOT(0, 1) == STOCK(0, 1) && SLOT(0, 3) == STOCK(0, 3),
          "C11 'crush pitch;sweep noise' -> Pitch and Noise swapped on both decks, Filter/DubEcho stock");
    { enum { N = 22016 };   /* multiple of the 64-frame block */
      static float in[2 * N], out[2 * N], ref[2 * N];
      for (int i = 0; i < N; i++) { in[2 * i] = 0.3f * __builtin_sinf(i * 0.05f); in[2 * i + 1] = 0.3f * __builtin_sinf(i * 0.021f); }
      uint32_t *o = (uint32_t *)(uintptr_t)SLOT(1, 2), *vt = (uint32_t *)(uintptr_t)o[0];
      typedef void (*exf)(void *, const float *, float *, int);
      typedef void (*adjf)(void *, int, uint32_t);
      float v = 0.9f; uint32_t b; memcpy(&b, &v, 4);
      ((adjf)(uintptr_t)vt[3])(o, 5, b); ((vfn)(uintptr_t)vt[7])(o);
      for (int i = 0; i < N; i += 64) ((exf)(uintptr_t)vt[2])(o, in + 2 * i, out + 2 * i, 64);
      static cfx_sweep rs; cfx_sweep_init(&rs, 44100, 0.9f);
      for (int i = 0; i < N; i += 64) { cfx_sweep_set(&rs, 0.9f); cfx_sweep_process(&rs, in + 2 * i, ref + 2 * i, 64); }
      { float md = 0; int at = -1; for (int i = 0; i < 2 * N; i++) { float d = __builtin_fabsf(out[i] - ref[i]); if (d > md) { md = d; at = i; } }
        printf("     C11 sweep max diff %g at %d (out %g ref %g)\n", md, at, at >= 0 ? out[at] : 0, at >= 0 ? ref[at] : 0); }
      CHECK(memcmp(out, ref, sizeof out) == 0 && memcmp(out, in, sizeof out) != 0,
            "C11 CH2 NOISE slot runs Sweep, bit-identical to the core"); }
    /* ---- d24: banks 2-3 effects (all eight kinds), TRIM link, BPM, parser words ---- */
    { float *tc = (float *)0x3d2ba8;                     /* fake DigitalTrimCurve with stock guards */
      for (int i = 0; i < 256; i++) tc[i] = (float)i / 255.0f;
      W32(0x3d2ba8 + 127 * 4) = 0x3eba1e18u; tc[255] = 1.0f;
      float tv = 0.75f;
      for (int c = 0; c < 2; c++) { memcpy(&ic[c][192 / 4], &tv, 4); so[c][2][7] = (uint32_t)(uintptr_t)&ic[c][192 / 4]; }
      /* d24 fix round: deck BPM through PlayEngine::getQBpmForDisplay (stubbed, guards at +8/+12) */
      static uint32_t fpe[8]; fpe[3] = fpe[4] = (uint32_t)(uintptr_t)&fpe[6];
      W32(0x10d68b0) = (uint32_t)(uintptr_t)fpe;
      stub(0x5b51c, s_qbpm); W32(0x5b51c + 8) = 0xe3500000u; W32(0x5b51c + 12) = 0xe24dd014u; }
    CFXOFF();
    CFXREQ("noise");
    CHECK(SLOT(0, 2) == STOCK(0, 2) && system("grep -q \"CFX_REQUEST bank 1 'noise' -> INVALID\" /dev/shm/extendrr/extendrr.log") == 0,
          "C12 a slot name alone is not an effect");
    CFXREQ("sweepnoise");
    CHECK(system("grep -q \"CFX_REQUEST bank 1 'sweepnoise' -> INVALID\" /dev/shm/extendrr/extendrr.log") == 0, "C12 'sweepnoise' (no space) refused");
    CFXREQ("sweep noiseplus");
    CHECK(system("grep -q \"CFX_REQUEST bank 1 'sweep noiseplus' -> INVALID\" /dev/shm/extendrr/extendrr.log") == 0,
          "C12 'sweep noiseplus': an effect name is not read as a slot");
    CFXREQ("Jet, PitchPlus");
    CHECK(SLOT(0, 1) != STOCK(0, 1) && SLOT(0, 4) != STOCK(0, 4) && SLOT(0, 2) == STOCK(0, 2) &&
          system("grep -q 'slot=filter -> JET' /dev/shm/extendrr/extendrr.log") == 0 &&
          system("grep -q 'slot=pitch -> PITCHPLUS' /dev/shm/extendrr/extendrr.log") == 0,
          "C12 names in any case, default buttons: Jet -> FILTER, Pitch+ -> PITCH");
    CFXREQ("filterecho dubecho, pitchplus pitch, noiseplus noise, gatecomp filter");
    { int all = 1; for (int c = 0; c < 2; c++) for (int k = 1; k < 5; k++) if (SLOT(c, k) == STOCK(c, k)) all = 0;
      CHECK(all && system("grep -q 'slot=dubecho -> FILTERECHO' /dev/shm/extendrr/extendrr.log") == 0 &&
            system("grep -q 'slot=filter -> GATECOMP' /dev/shm/extendrr/extendrr.log") == 0 &&
            system("grep -q 'slot=noise -> NOISEPLUS' /dev/shm/extendrr/extendrr.log") == 0,
            "C13 bank 2 layout installed in all four slots on both decks"); }
    CHECK(system("grep -q 'CFX_TRIM Noise+ follows each channel' /dev/shm/extendrr/extendrr.log") == 0 &&
          system("grep -q 'CFX_MEM delay memory' /dev/shm/extendrr/extendrr.log") == 0,
          "C13 TRIM link found (stock pointer and table guards) and delay memory logged");
    { enum { N = 8192 };
      static float in[2 * N], out[2 * N], ref[2 * N];
      for (int i = 0; i < N; i++) { in[2 * i] = 0.3f * __builtin_sinf(i * 0.05f); in[2 * i + 1] = 0.3f * __builtin_sinf(i * 0.021f); }
      uint32_t *o = (uint32_t *)(uintptr_t)SLOT(0, 2), *vt = (uint32_t *)(uintptr_t)o[0];
      typedef void (*exf)(void *, const float *, float *, int);
      typedef void (*adjf)(void *, int, uint32_t);
      float v = 0.2f; uint32_t b; memcpy(&b, &v, 4);
      ((adjf)(uintptr_t)vt[3])(o, 5, b); ((vfn)(uintptr_t)vt[7])(o);
      for (int i = 0; i < N; i += 64) ((exf)(uintptr_t)vt[2])(o, in + 2 * i, out + 2 * i, 64);
      static cfx_noise rn; cfx_noise_init(&rn, 44100, 0.2f); cfx_noise_trim(&rn, 191.0f / 255.0f);
      for (int i = 0; i < N; i += 64) { cfx_noise_set(&rn, 0.2f); cfx_noise_trim(&rn, 191.0f / 255.0f); cfx_noise_process(&rn, in + 2 * i, ref + 2 * i, 64); }
      CHECK(memcmp(out, ref, sizeof out) == 0 && memcmp(out, in, sizeof out) != 0,
            "C14 Noise+ on CH1 = the core with stock's TRIM gain (TRIM 0.75 -> curve[191]), bit-identical"); }
    usleep(400000);
    CHECK(system("grep -q 'CFX_BPM ch=0 id=0 player 0: 126.50 BPM (raw 12650, x100) (first reading)' /dev/shm/extendrr/extendrr.log") == 0 &&
          system("grep -q 'CFX_BPM ch=1 id=1 player 1: 174.00 BPM (raw 1740, x10)' /dev/shm/extendrr/extendrr.log") == 0 &&
          g_qbpm_tempo_flag == 1,
          "C15 Filter Echo: player BPM with tempo (bool true), x100 and x10 read by range, per deck");
    { enum { N = 22050 };
      static float in[2 * N], out[2 * N];
      memset(in, 0, sizeof in); in[0] = in[1] = 0.5f;
      uint32_t *o = (uint32_t *)(uintptr_t)SLOT(0, 3), *vt = (uint32_t *)(uintptr_t)o[0];
      typedef void (*exf)(void *, const float *, float *, int);
      typedef void (*adjf)(void *, int, uint32_t);
      float v = 0.3f; uint32_t b; memcpy(&b, &v, 4);
      ((adjf)(uintptr_t)vt[3])(o, 5, b); ((vfn)(uintptr_t)vt[7])(o);
      for (int i = 0; i < N; i += 64) ((exf)(uintptr_t)vt[2])(o, in + 2 * i, out + 2 * i, N - i < 64 ? N - i : 64);
      int at = 0; float m = 0; for (int i = 2000; i < N; i++) if (__builtin_fabsf(out[2 * i]) > m) { m = __builtin_fabsf(out[2 * i]); at = i; }
      printf("     C15 first repeat at frame %d (want %d)\n", at, (int)(30.0 * 44100 / 126.5 + 0.5));
      CHECK(at > 10440 && at < 10480, "C15 Filter Echo repeats after half a beat at the deck's 126.5 BPM"); }
    CFXREQ("space dubecho, crush pitch, sweep noise, jet filter");
    { int all = 1; for (int c = 0; c < 2; c++) for (int k = 1; k < 5; k++) if (SLOT(c, k) == STOCK(c, k)) all = 0;
      enum { N = 4096 }; static float in[2 * N], out[2 * N]; int fin = 1;
      for (int i = 0; i < N; i++) in[2 * i] = in[2 * i + 1] = 0.3f * __builtin_sinf(i * 0.07f);
      for (int k = 1; k < 5; k += 2) {                       /* Jet (filter) and Space (dubecho) run */
          uint32_t *o = (uint32_t *)(uintptr_t)SLOT(1, k), *vt = (uint32_t *)(uintptr_t)o[0];
          typedef void (*exf)(void *, const float *, float *, int);
          typedef void (*adjf)(void *, int, uint32_t);
          float v = 0.9f; uint32_t b; memcpy(&b, &v, 4);
          ((adjf)(uintptr_t)vt[3])(o, 5, b); ((vfn)(uintptr_t)vt[7])(o);
          for (int i = 0; i < N; i += 64) ((exf)(uintptr_t)vt[2])(o, in + 2 * i, out + 2 * i, 64);
          for (int i = 0; i < 2 * N; i++) if (!(__builtin_fabsf(out[i]) < 4.0f)) fin = 0;
          if (!memcmp(in, out, sizeof in)) fin = 0;
      }
      CHECK(all && fin, "C16 bank 3 layout (Space, Crush, Sweep, Jet) installed; Jet and Space run on CH2"); }
    /* d25: bank 4 kinds, default buttons; 'classicsweep' is its own word, not 'sweep' */
    CFXREQ("Tremolo, zip, classicsweep, VOWEL");
    { int all = 1; for (int c = 0; c < 2; c++) for (int k = 1; k < 5; k++) if (SLOT(c, k) == STOCK(c, k)) all = 0;
      enum { N = 8192 }; static float in[2 * N], out[2 * N]; int fin = 1;
      for (int i = 0; i < N; i++) in[2 * i] = in[2 * i + 1] = 0.3f * __builtin_sinf(i * 0.07f);
      for (int k = 1; k < 5; k++) {                          /* all four run on CH1 */
          uint32_t *o = (uint32_t *)(uintptr_t)SLOT(0, k), *vt = (uint32_t *)(uintptr_t)o[0];
          typedef void (*exf)(void *, const float *, float *, int);
          typedef void (*adjf)(void *, int, uint32_t);
          float v = k & 1 ? 0.1f : 0.9f; uint32_t b; memcpy(&b, &v, 4);
          ((adjf)(uintptr_t)vt[3])(o, 5, b); ((vfn)(uintptr_t)vt[7])(o);
          for (int i = 0; i < N; i += 64) ((exf)(uintptr_t)vt[2])(o, in + 2 * i, out + 2 * i, 64);
          for (int i = 0; i < 2 * N; i++) if (!(__builtin_fabsf(out[i]) < 4.0f)) fin = 0;
          if (!memcmp(in, out, sizeof in)) fin = 0;
      }
      CHECK(all && fin && system("grep -q 'slot=dubecho -> TREMOLO' /dev/shm/extendrr/extendrr.log") == 0 &&
            system("grep -q 'slot=pitch -> ZIP' /dev/shm/extendrr/extendrr.log") == 0 &&
            system("grep -q 'slot=noise -> CLASSICSWEEP' /dev/shm/extendrr/extendrr.log") == 0 &&
            system("grep -q 'slot=filter -> VOWEL' /dev/shm/extendrr/extendrr.log") == 0,
            "C17 d25 bank 4 (Tremolo, Zip, Classic Sweep, Vowel) on their default buttons; all four run on CH1"); }
    CFXOFF();
    CFXREQ("sweep pitch;crush pitch");
    CHECK(SLOT(0, 4) == STOCK(0, 4) && SLOT(0, 2) == STOCK(0, 2) &&
          system("grep -q \"CFX_REQUEST bank 1 'sweep pitch;crush pitch' -> INVALID\" /dev/shm/extendrr/extendrr.log") == 0,
          "C11 two effects for one button refused (after the previous request was reverted)");
    CFXOFF();
    { int ok = 1; for (int c = 2; c < 5; c++) for (int k = 0; k < 5; k++) if (SLOT(c, k) != STOCK(c, k)) ok = 0;
      CHECK(ok, "C10 Mic/Aux/USB channels never touched during all of the above"); }
    CHECK(system("grep -q 'CFX_ENGINE entry 2: .* MicChannel' /dev/shm/extendrr/extendrr.log") == 0 &&
          system("grep -c 'CFX_ENGINE entry' /dev/shm/extendrr/extendrr.log | grep -qx 5") == 0,
          "C10 channel list logged once with class names");
    (void)o1;
    CHECK(W32(0x46d3d4) == 0x248264, "L14 ledtest off: Mixer::checkLedStat slot stays stock");
    CHECK(W32(0x477960) == 0x2c504c && W32(0x47795c) == 0x2c5134, "O6 observe off: mic slots stay stock");
    CHECK(W32(0x4771d4) != 0x2ef118 && system("grep -q 'MODULE menu ON' /dev/shm/extendrr/extendrr.log") == 0,
          "O6 menu on by default: onKey slot patched (pass-through while closed)");
    trace[0] = 0;
    printf("\n--- /dev/shm/rrfx_ui.log ---\n"); fflush(stdout);
    system("cat /dev/shm/extendrr/extendrr.log");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails != 0;
}
