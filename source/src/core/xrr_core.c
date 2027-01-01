/* xrr_core.c -- ExtendRR core: load, log, settings, poll thread, patches, keys.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "logname.h"
#include "xrr.h"
#include "features.h"
#include "shipped.h"
#include "../platform/meminfo.h"
#include "../platform/stocktext.h"

extern const xrr_module *const xrr_modules[];    /* modules.c, NULL-terminated */
XRR_MAY_LACK(xrr_at_ready);           /* mods/rest/savings.c */
XRR_MAY_LACK(xrr_features_read);      /* features.c; some host tests do without it */
XRR_MAY_LACK(xrr_left_out);
XRR_MAY_LACK(xrr_profile_on);
XRR_MAY_LACK(rrp_stocktext_read);     /* platform/stocktext_read.c; the same */
int rrp_computer_mode(void);
#pragma weak rrp_computer_mode                           /* platform/computer.c: not in every test */
#pragma weak xrr_mt_tick                                 /* xrr_mt.c; the same */
#pragma weak xrr_log_names_stay                          /* logname.c; the same */
#pragma weak xrr_log_without_names
#pragma weak xrr_mt_press
#pragma weak xrr_storage_tick
static int left_out(const char *module) { return xrr_left_out && xrr_left_out(module); }

/* --------------------------------- log ----------------------------------- */
static int g_log = -1;                            /* opened once, at the start; O_APPEND */
static long g_logged;                             /* bytes in it, written by all threads */

/* Raw ARM EABI clock_gettime (nr 263, 32-bit timespec): avoids the time64
 * symbol redirects of modern headers, which glibc 2.13 on the device lacks. */
#ifdef XRR_JUMP_BENCH
/* Only the separate timing-test library has an externally driven clock. */
static long bench_ms = 1000000;
__attribute__((visibility("default"))) void xrr_jump_bench_time(long ms) { bench_ms = ms; }
#endif
long xrr_now_ms(void)
{
#ifdef XRR_JUMP_BENCH
    return bench_ms;
#else
    struct { int32_t sec, nsec; } ts = {0, 0};
    syscall(263, 1 /* CLOCK_MONOTONIC */, &ts);
    return (long)ts.sec * 1000L + ts.nsec / 1000000L;
#endif
}

/* The log lives in the player's memory, so it has an end: 8 MB of the 217 MB that were free on the test player with everything on
 * (test10). It must last a whole night. The rest makes about 10 KB a minute, keys as lines (debug and observe) 1 to 10 KB more. Those have
 * 1 MB of their own, wherever they stand: until test14 they ended when the whole log had 1 MB, after a hundred minutes. What was written
 * first is never lost, the end is what stops. A fault near the end must still be in it: from 6 MB on no more keys and statistics, from
 * 7 MB on only starts and what went wrong. */
enum { LOG_KEYS_MOST = 1024 * 1024, LOG_NO_STATS = 6 * 1024 * 1024, LOG_FAULTS = 7 * 1024 * 1024, LOG_FULL = 8 * 1024 * 1024 };
static long g_logged_keys;                       /* bytes of lines that say a key */
static int log_is_key(const char *m)
{
    static const char *const KEYS[] = { "KEYLOG", "OBS_KEY", "OBS_SURF", "OBS_MAP" };
    for (unsigned i = 0; i < sizeof KEYS / sizeof *KEYS; i++) if (!strncmp(m, KEYS[i], strlen(KEYS[i]))) return 1;
    return 0;
}
static int log_keeps(const char *m, long at)      /* m: a finished line, from its first word */
{
    static const char *const STAT[] = { "MEM ", "CPU", "CFX_CPU ", "PROF_AUDIO ", "PROF_SCREEN ", "JOGSPIN" };
    static const char *const FAULT[] = { "REFUSED", "refused", "FAIL", "fail", "ERROR", "error", "errno", "WARN", "STALL", "XRUN", "UNDONE", "NOT ", "NOT_", "not ", "off until",
                                         "LOG_", "extendrr v", "MODULE ", "CORE_READY" };
    if (log_is_key(m)) return at < LOG_NO_STATS && __atomic_load_n(&g_logged_keys, __ATOMIC_RELAXED) < LOG_KEYS_MOST;
    if (at < LOG_NO_STATS) return 1;
    for (unsigned i = 0; i < sizeof STAT / sizeof *STAT; i++) if (!strncmp(m, STAT[i], strlen(STAT[i]))) return 0;
    size_t word = strcspn(m, " ");
    const char *s = strstr(m, "_STAT"), *u = strstr(m, "_SUM");
    if ((s && s < m + word) || (u && u < m + word)) return 0;
    for (unsigned i = 0; i < sizeof FAULT / sizeof *FAULT; i++) if (strstr(m, FAULT[i])) return 1;
    return at < LOG_FAULTS;
}

/* No lock: the key thread logs too, and must not wait for a background thread that was put aside in the middle of a
 * line. A line is made on the caller's own stack and goes out whole in one write, after everybody else's (O_APPEND). */
void xrr_log(const char *fmt, ...)
{
    char s[768];
    va_list ap;
    long at = __atomic_load_n(&g_logged, __ATOMIC_RELAXED);
    if (g_log < 0 || at > LOG_FULL) return;
    int n = snprintf(s, sizeof s, "%ld tid=%ld ", xrr_now_ms(), (long)syscall(SYS_gettid));
    const char *m = s + n;
    va_start(ap, fmt);
    n += vsnprintf(s + n, sizeof s - (size_t)n, fmt, ap);
    va_end(ap);
    if (!log_keeps(m, at)) return;
    if (xrr_log_without_names) { xrr_log_without_names(s + (m - s)); n = (int)strlen(s); }
    if (n > (int)sizeof s - 1) n = sizeof s - 1;
    s[n++] = '\n';
    if (write(g_log, s, (size_t)n) <= 0) return;
    at = __atomic_add_fetch(&g_logged, n, __ATOMIC_RELAXED);        /* only one line steps over each mark: it says so */
    if (log_is_key(m)) { const long k = __atomic_add_fetch(&g_logged_keys, n, __ATOMIC_RELAXED); if (k >= LOG_KEYS_MOST && k - n < LOG_KEYS_MOST) xrr_log("LOG_KEYS 1 MB of keys: from here on they are no longer written down one by one, everything else is"); }
    if (at >= LOG_NO_STATS && at - n < LOG_NO_STATS) xrr_log("LOG_SHORT 6 MB are full: no more keys and statistics (_STAT, CPU, MEM) from here on");
    else if (at >= LOG_FAULTS && at - n < LOG_FAULTS) xrr_log("LOG_SHORT 7 MB are full: only starts, refusals and errors from here on");
}

int xrr_is_msg_thread(void)
{
    void *mm = *(void **)(uintptr_t)A_MM_INSTANCE;
    return mm ? CALL(fn_ismsg, A_MM_ISMSGTHREAD)(mm) : -1;
}

void *xrr_dj(void) { return CALL(fn_getinst, A_DJ_GETINSTANCE)(); }

/* ------------------------------- settings -------------------------------- */
/* file is ExtendRR.txt as the loader left it; only the poll thread takes a new one in. What the MODS
 * menu changes goes on top of it (set), for this power-on only: nothing is ever written to
 * the file. A key stays changed until ExtendRR.txt itself gives it another value (a stick with
 * an edited file goes in): then the file counts again. */
#define XRR_MAXSET 256                            /* more than there are settings: a full table would refuse the next change, `mods = off` too */

/* the value in this one line, lower-case and trimmed: 1 = the line is about key */
static int cfg_line(const char *line, const char *key, char *out, size_t n)
{
    const char *end = line + strcspn(line, "\n"), *p = line; const size_t kl = strlen(key);
    while (p < end && (*p == ' ' || *p == '\t')) p++;
    if ((size_t)(end - p) <= kl || strncasecmp(p, key, kl)) return 0;
    const char *q = p + kl;
    while (q < end && (*q == ' ' || *q == '\t')) q++;
    if (q == end || *q++ != '=') return 0;
    while (q < end && (*q == ' ' || *q == '\t')) q++;
    while (end > q && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
    size_t L = (size_t)(end - q); if (L >= n) L = n - 1;
    for (size_t i = 0; i < L; i++) out[i] = q[i] >= 'A' && q[i] <= 'Z' ? (char)(q[i] + 32) : q[i];
    out[L] = 0;
    return 1;
}
/* the same in a whole settings text: the last line with it counts */
static int cfg_find(const char *text, const char *key, char *out, size_t n)
{
    int found = 0;
    for (const char *line = text; *line; ) { found |= cfg_line(line, key, out, n); line += strcspn(line, "\n"); line += *line != 0; }
    return found;
}
/* Some hundred settings are asked for each second, most of them by threads that only look whether something has changed. So where the line of a key
 * begins is worked out once, when the text is taken in. full: more keys than it holds, then the text itself is looked through as before */
#define INDEX 1024
struct cfg_index { int full; uint16_t line[INDEX]; };          /* 1 + where the last line of that key begins; 0 = none */
static uint32_t cfg_hash(const char *key, size_t n)            /* any case is the same key */
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ (uint32_t)(key[i] >= 'A' && key[i] <= 'Z' ? key[i] + 32 : key[i])) * 16777619u;
    return h ^ h >> 15;
}
static uint32_t cfg_slot(const struct cfg_index *x, const char *text, const char *key, size_t n)      /* where key is, or the free place for it */
{
    for (uint32_t at = cfg_hash(key, n) % INDEX;; at = (at + 1) % INDEX) {
        if (!x->line[at]) return at;
        const char *p = text + x->line[at] - 1; p += strspn(p, " \t");
        if (!strncasecmp(p, key, n) && p[n + strspn(p + n, " \t")] == '=') return at;
    }
}
static void cfg_index(struct cfg_index *x, const char *text)
{
    int n = 0; memset(x, 0, sizeof *x);
    for (const char *line = text; *line; ) {
        const char *p = line + strspn(line, " \t"), *e = p + strcspn(p, "=\n");
        if (*e == '=') {
            while (e > p && (e[-1] == ' ' || e[-1] == '\t')) e--;
            const uint32_t at = cfg_slot(x, text, p, (size_t)(e - p));
            n += !x->line[at]; x->line[at] = (uint16_t)(line - text + 1);
            if (n > INDEX * 3 / 4) { x->full = 1; return; }
        }
        line += strcspn(line, "\n"); line += *line != 0;
    }
}

/* All settings in one finished copy; g_now is the one that counts. A copy that others may read is never changed: a
 * change is made in a free one, which then takes its place in one step. So nobody ever waits for anybody, however long
 * a thread is put aside in the middle: the key thread reads and changes settings too, and must not wait for a
 * background thread. A copy is free again when it does not count any more and its last reader has left it. */
#define COPIES 8
#define FILLING 0x10000                           /* in g_users: a writer has it */
struct settings { int bare, n; struct { char key[24], val[24]; } set[XRR_MAXSET]; char file[6144]; };      /* the number itself: Studio reads it here */
_Static_assert(sizeof((struct settings *)0)->file == XRR_CFG_BYTES, "xrr.h has another number");
static struct settings g_copy[COPIES]; static struct cfg_index g_index[COPIES];
static int g_users[COPIES], g_now;
static uint32_t g_turn = 1;                       /* counts what cfg_swap put in place */
uint32_t xrr_cfg_turn(void) { return __atomic_load_n(&g_turn, __ATOMIC_ACQUIRE); }

static void cfg_leave(int k, int what) { __atomic_sub_fetch(&g_users[k], what, __ATOMIC_SEQ_CST); }
static int cfg_enter(void)                        /* the copy that counts, to read; cfg_leave(it, 1) after it */
{
    for (;;) {
        int k = __atomic_load_n(&g_now, __ATOMIC_SEQ_CST);
        __atomic_add_fetch(&g_users[k], 1, __ATOMIC_SEQ_CST);
        if (k == __atomic_load_n(&g_now, __ATOMIC_SEQ_CST)) return k;
        cfg_leave(k, 1);                          /* it was replaced in between */
    }
}
static int cfg_blank(void)                        /* a free copy to fill; -1 = readers sit on all of them */
{
    for (int k = 0; k < COPIES; k++) {
        int nobody = 0;
        if (k == __atomic_load_n(&g_now, __ATOMIC_SEQ_CST) || !__atomic_compare_exchange_n(&g_users[k], &nobody, FILLING, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) continue;
        if (k != __atomic_load_n(&g_now, __ATOMIC_SEQ_CST)) return k;
        cfg_leave(k, FILLING);
    }
    return -1;
}
static int cfg_swap(int old, int k)               /* 1 = k counts now; 0 = somebody else changed something meanwhile: again, on top of that */
{
    int ok = __atomic_compare_exchange_n(&g_now, &old, k, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    if (ok) __atomic_add_fetch(&g_turn, 1, __ATOMIC_ACQ_REL);
    cfg_leave(k, FILLING);
    return ok;
}

/* The loader's first line says for which version the settings are: "#for v0.9.18c". Once we had ours, only ours count: a stick with another
 * version that goes in meanwhile may write its own over them (the loaders until test18b do), and what a setting means there is not what it means here.
 * No such line and never had one: an older loader, or a test. */
static int cfg_ours(const char *text)
{
    static int had, told; const size_t n = strcspn(text, "\n"); int ours;
    if (!strncmp(text, "#for ", 5)) { ours = n - 5 == strlen(XRR_BUILD) && !strncmp(text + 5, XRR_BUILD, n - 5); had |= ours; } else ours = !had;
    if (!ours && !told) { told = 1; xrr_log("SETTINGS_NOT_OURS a stick with another version of ExtendRR is in: its settings are not taken, and nothing of it runs before the next power-on"); }
    return ours;
}

static int cfg_text(int k, const char *key, char *out, size_t n)      /* as cfg_find in the text of copy k, which the caller has entered */
{
    const struct cfg_index *x = &g_index[k]; const char *text = g_copy[k].file;
    if (x->full) return cfg_find(text, key, out, n);
    const int line = x->line[cfg_slot(x, text, key, strlen(key))];
    return line && cfg_line(text + line - 1, key, out, n);
}
/* Older names. is: the line of the older name is the value. Else the module reads that line itself and works out what it means (cdjview_which.c,
 * cdjview.c), so there the setting has to be missing, as it was then */
static const struct { const char *key, *old; int is; } BEFORE[] = {
    { "instant_sample", "lizard", 1 },            /* until 25 December 2026 */
    { "preview", "listen", 1 },                   /* until 27 December 2026 */
    { "view", "cdjview", 0 }, { "view", "visualiser", 0 }, { "cdjview_layout", "cdjview", 0 }, { "vj_picture", "visualiser", 0 },
    { "cdjview_look", "cdjview_waves", 0 },
};
/* What ExtendRR.txt says about a key: its line, or that of its older name, or else what we ship (shipped.h). So a line that is missing changes
 * nothing. "#bare" in the text: only the lines count. That is for our tests; the loader takes out all that is behind a #, so no stick can say it */
static int cfg_says(int k, const char *key, char *out, size_t n)
{
    int found = cfg_text(k, key, out, n), told = g_copy[k].bare;
    for (unsigned i = 0; i < sizeof BEFORE / sizeof *BEFORE && !found; i++) if (!strcasecmp(BEFORE[i].key, key)) {
        char v[96]; const int there = cfg_text(k, BEFORE[i].old, v, sizeof v);
        if (there && BEFORE[i].is) { snprintf(out, n, "%s", v); found = 1; }
        told |= there;
    }
    for (int lo = 0, hi = (int)(sizeof SHIPPED / sizeof *SHIPPED); !found && !told && lo < hi; ) {
        const int at = (lo + hi) / 2, way = strcasecmp(key, SHIPPED[at].key);
        if (!way) { snprintf(out, n, "%s", SHIPPED[at].is); found = 1; } else if (way < 0) hi = at; else lo = at + 1;
    }
    return found;
}

static int cfg_load(void)                         /* 1 if the content changed */
{
    char buf[sizeof g_copy[0].file], was[96], is[96];
    ssize_t n = 0;
    int fd = open(XRR_CONFIG, O_RDONLY);
    if (fd >= 0) { n = read(fd, buf, sizeof buf - 1); close(fd); }
    buf[n > 0 ? n : 0] = 0;
    if (!cfg_ours(buf)) return 0;
    static int full; if (n == (ssize_t)sizeof buf - 1 && !full) { full = 1; xrr_log("SETTINGS_FULL only the first %u bytes of ExtendRR.txt count", (unsigned)n); }
    for (;;) {
        int old = cfg_enter(), k = strcmp(buf, g_copy[old].file) ? cfg_blank() : -1, done = 0;
        if (k < 0) { cfg_leave(old, 1); return 0; }      /* the same; or no free copy: the next look has it */
        const struct settings *a = &g_copy[old]; struct settings *b = &g_copy[k];
        b->n = 0; strcpy(b->file, buf); cfg_index(&g_index[k], b->file); b->bare = !strncmp(buf, "#bare\n", 6) || strstr(buf, "\n#bare\n");
        for (int i = 0; i < a->n; i++) {          /* not those the file has another value for now: there it counts again */
            int x = cfg_says(old, a->set[i].key, was, sizeof was), y = cfg_says(k, a->set[i].key, is, sizeof is);
            if (x == y && (!x || !strcmp(was, is))) b->set[b->n++] = a->set[i];
        }
        done = cfg_swap(old, k);
        cfg_leave(old, 1);
        if (done) return 1;
    }
}

uint32_t xrr_cfg_hash(void)                      /* FNV-1a of the settings as they were read: the same number, the same settings */
{
    uint32_t h = 2166136261u; int k = cfg_enter();
    const char *p = g_copy[k].file; if (!strncmp(p, "#for ", 5)) p += strcspn(p, "\n") + (strchr(p, '\n') != NULL);      /* not the loader's own line */
    for (; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    cfg_leave(k, 1);
    return h;
}

int xrr_cfg(const char *key, char *out, size_t n)
{
    if (left_out(key)) { snprintf(out, n, "off"); return 1; }      /* a module that is left out is off for whoever asks, whatever the file says */
    int found = 0, k = cfg_enter();
    const struct settings *a = &g_copy[k];
    for (int i = 0; i < a->n && !found; i++)
        if (!strcasecmp(a->set[i].key, key)) { snprintf(out, n, "%s", a->set[i].val); found = 1; }
    if (!found) found = cfg_says(k, key, out, n);
    if (!found && xrr_profile_on && xrr_profile_on(key) > 0) { snprintf(out, n, "on"); found = 1; }      /* no line about it, and the test mode has a word: the logs of developer */
    if (found && n > 8 && (!strcmp(out, "rrmods") || !strcmp(out, "rrmodx"))) strcpy(out, "extendrr");      /* OLD_NAME: "ours" in the settings of an older stick (start, screen_keys, tag_list ...) */
    cfg_leave(k, 1);
    return found;
}

int xrr_cfg_set(const char *key, const char *val)
{
    if (strlen(key) >= sizeof g_copy[0].set[0].key || strlen(val) >= sizeof g_copy[0].set[0].val) return -1;
    int ok = 0;
    for (int done = 0, again = 0; !done; ) {
        int old = cfg_enter(), k = cfg_blank(), i = 0;
        if (k < 0 && again++ < 25) { cfg_leave(old, 1); usleep(200); continue; }      /* readers sit on all of them, for microseconds: at most 5 ms, never for ever */
        if (k >= 0) {
            struct settings *b = &g_copy[k];
            *b = g_copy[old]; g_index[k] = g_index[old];
            while (i < b->n && strcasecmp(b->set[i].key, key)) i++;
            ok = i < XRR_MAXSET;
            if (ok) { strcpy(b->set[i].key, key); strcpy(b->set[i].val, val); if (i == b->n) b->n++; }
            done = cfg_swap(old, k);
        } else done = 1;
        cfg_leave(old, 1);
    }
    xrr_log("SETTING %s = %s (MODS menu, until power off)%s", key, val, ok ? "" : " NOT TAKEN: no room");
    return ok ? 0 : -1;
}

int xrr_cfg_on(const char *key, int def)
{
    char v[16];
    if (!xrr_cfg(key, v, sizeof v)) return def;
    if (!strcmp(v, "on") || !strcmp(v, "yes") || !strcmp(v, "1") || !strcmp(v, "true")) return 1;
    if (!strcmp(v, "off") || !strcmp(v, "no") || !strcmp(v, "0") || !strcmp(v, "false")) return 0;
    return def;
}

/* -------------------------------- patches -------------------------------- */
static pthread_mutex_t g_code_mx = PTHREAD_MUTEX_INITIALIZER;
void xrr_code_lock(void) { pthread_mutex_lock(&g_code_mx); }
void xrr_code_unlock(void) { pthread_mutex_unlock(&g_code_mx); }
/* whose each changed word is. Written under the lock, a line whole before it counts; read without one */
#define CODE_NOTES 768                            /* everything switched on: about 200 */
static struct { uint32_t at; const char *who, *what; } g_note[CODE_NOTES];
static int g_nnote;
static const char *g_who = "core"; static uintptr_t g_who_is;      /* the module whose init or poll runs, and the thread that runs it */
static void at_work(const char *who) { __atomic_store_n(&g_who, who ? who : "core", __ATOMIC_RELAXED); __atomic_store_n(&g_who_is, (uintptr_t)pthread_self(), __ATOMIC_RELAXED); }
void xrr_code_note(uint32_t at, const char *what)
{
    for (int i = 0; i < g_nnote; i++) if (g_note[i].at == at) return;
    if (g_nnote == CODE_NOTES) return;            /* the audit then says that nobody owns it */
    g_note[g_nnote].at = at; g_note[g_nnote].what = what; g_note[g_nnote].who = (uintptr_t)pthread_self() == __atomic_load_n(&g_who_is, __ATOMIC_RELAXED) ? __atomic_load_n(&g_who, __ATOMIC_RELAXED) : "later";
    __atomic_store_n(&g_nnote, g_nnote + 1, __ATOMIC_RELEASE);
}
int xrr_code_owner(uint32_t at, const char **who, const char **what)
{
    for (int i = 0, n = __atomic_load_n(&g_nnote, __ATOMIC_ACQUIRE); i < n; i++) if (g_note[i].at == at) { *who = g_note[i].who; *what = g_note[i].what; return 1; }
    return 0;
}
static int patch_slot(uint32_t slot, uint32_t expect, void *fn)
{
    uint32_t *p = (uint32_t *)(uintptr_t)slot;
    if (*p != expect) { xrr_log("PATCH_REFUSED slot=0x%x has 0x%x expected 0x%x", slot, *p, expect); return -1; }
    uintptr_t pg = slot & ~0xfffu;
    if (mprotect((void *)pg, 4096, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        xrr_log("MPROTECT_RW_FAILED slot=0x%x errno=%d", slot, errno); return -1;
    }
    __atomic_store_n(p, (uint32_t)(uintptr_t)fn, __ATOMIC_SEQ_CST);
    mprotect((void *)pg, 4096, PROT_READ | PROT_EXEC);
    xrr_log("PATCHED slot=0x%x 0x%x -> %p", slot, expect, fn);
    return 0;
}

static volatile int g_keys_on;

static int patch_all(const xrr_patch *p, int n)   /* under the lock: what is looked at is still so when it is written */
{
    for (int i = 0; i < n; i++) {                 /* all-or-nothing gate */
        uint32_t have = *(uint32_t *)(uintptr_t)p[i].slot;
        if (have != p[i].expect) {
            xrr_log("PATCH_GROUP_REFUSED %s slot=0x%x has 0x%x expected 0x%x -- nothing patched",
                    p[i].what, p[i].slot, have, p[i].expect);
            return -1;
        }
    }
    for (int i = 0; i < n; i++) {
        xrr_code_note(p[i].slot, p[i].what);
        if (patch_slot(p[i].slot, p[i].expect, p[i].fn) == 0) continue;
        int stuck = 0;                            /* this one could not be written: put the earlier ones back */
        for (int k = i - 1; k >= 0; k--)
            if (patch_slot(p[k].slot, (uint32_t)(uintptr_t)p[k].fn, (void *)(uintptr_t)p[k].expect) != 0) {
                stuck++;
                if (p[k].slot == MX_SLOT_AEC) g_keys_on = 1;   /* still ours */
            }
        xrr_log("PATCH_GROUP_UNDONE %s slot=0x%x could not be written: %d slots put back to stock, %d could not be",
                p[i].what, p[i].slot, i - stuck, stuck);
        return stuck ? -2 : -1;
    }
    for (int i = 0; i < n; i++) if (p[i].slot == MX_SLOT_AEC) g_keys_on = 1;
    return 0;
}
int xrr_patch_all(const xrr_patch *p, int n)
{
    xrr_code_lock();
    const int rc = patch_all(p, n);
    xrr_code_unlock();
    return rc;
}

/* ---------------------------------- keys --------------------------------- */
#define XRR_MAXKEYFN XRR_MAX_MODULES           /* one for every module */
static xrr_key_fn g_keyfn[XRR_MAXKEYFN];
static int g_nkeyfn;
/* Registration can come from different control threads. Dispatch stays lock-free. */
static pthread_mutex_t g_key_mx = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_debug;

/* the hook may be live already: the key thread must not see the count before the handler */
void xrr_key_subscribe(xrr_key_fn fn)
{
    pthread_mutex_lock(&g_key_mx);
    int n = __atomic_load_n(&g_nkeyfn, __ATOMIC_RELAXED);
    if (n < XRR_MAXKEYFN) {
        g_keyfn[n] = fn;
        __atomic_store_n(&g_nkeyfn, n + 1, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_key_mx);
    if (n >= XRR_MAXKEYFN) xrr_log("KEYS_FULL a module's mixer keys are NOT connected: all %d places are taken", XRR_MAXKEYFN);
}

/* DEBUG ONLY (debug = on): record every unhandled mixer key. A repeat of the same key and action within 250 ms is not
 * logged, and no more than KEYLOG_SEC lines in one second, whatever moves: the busiest second on a unit had 8. How many were
 * left out is said with the next one. Written at once, on the key thread: after a crash the last key is the one that counts.
 * Never changes the event. */
#define KEYLOG_N 64
#define KEYLOG_NEAR 8                             /* so many places are looked at: two knobs that fell on the same one took turns there, and every step of both was a line */
#define KEYLOG_SEC 20
static struct { uint16_t id; uint8_t act; long ms; } g_kl[KEYLOG_N];
static struct { long sec; int n, less; } g_kls;
static int keylog_takes(uint16_t id, uint8_t act, long now, int *less)       /* less: left out before this one */
{
    unsigned at = (id * 2654435761u) >> 26, best = at;        /* 0..63 */
    for (unsigned k = 0; k < KEYLOG_NEAR; k++) {
        const unsigned i = (at + k) % KEYLOG_N;
        if (g_kl[i].id == id && g_kl[i].act == act) { best = i; if (now - g_kl[i].ms < 250) return 0; break; }
        if (g_kl[i].ms < g_kl[best].ms) best = i;
    }
    g_kl[best].id = id; g_kl[best].act = act; g_kl[best].ms = now;
    if (now / 1000 != g_kls.sec) { g_kls.sec = now / 1000; g_kls.n = 0; }
    if (g_kls.n >= KEYLOG_SEC) { g_kls.less++; return 0; }
    g_kls.n++; *less = g_kls.less; g_kls.less = 0;
    return 1;
}
static void keylog(uint16_t id, const uint8_t *b, int r)
{
    int less = 0;
    if (!keylog_takes(id, b[11], xrr_now_ms(), &less)) return;
    if (less) xrr_log("KEYLOG_LESS %d lines left out: more than %d keys in a second", less, KEYLOG_SEC);
    /* the value is at key+12 (op 5 analog, op 4 rotate delta; as PcControl*Data::updateValue
     * reads it). d22 printed key+32, which is always 0. */
    xrr_log("KEYLOG id=0x%04x b10=%02x b11=%02x v12=%d -> ev=0x%x", id, b[10], b[11],
            *(const int32_t *)(b + 12), r);
}

static int h_aec(void *mixer, const void *key, int *x)
{
    int r = CALL(fn_aec, MX_ORIG_AEC)(mixer, key, x);
    const uint8_t *b = (const uint8_t *)key;
    unsigned id = *(const uint16_t *)(b + 8);
    int handled = 0;
    int n = __atomic_load_n(&g_nkeyfn, __ATOMIC_ACQUIRE);
    for (int i = 0; i < n && !handled; i++) r = g_keyfn[i](mixer, id, b, r, &handled);
    if (!handled && g_debug) keylog((uint16_t)id, b, r);
    return r;
}

xrr_patch xrr_key_patch(void)
{
    xrr_patch p = { MX_SLOT_AEC, MX_ORIG_AEC, (void *)h_aec, "Mixer::asEventCode" };
    return p;
}

int xrr_keys_install(void)
{
    if (g_keys_on) return 0;
    xrr_patch p = xrr_key_patch();
    return xrr_patch_all(&p, 1);
}

/* ------------------------------ central keys ------------------------------- */
#define XRR_MAXONKEY XRR_MAX_MODULES           /* one for every module (9 subscribe today) */
static xrr_onkey_fn g_onkeyfn[XRR_MAXONKEY];
static int g_nonkeyfn, g_onkey_on;
typedef int (*fn_onkey)(void *km, void *key);
static xrr_onkey_watch_fn g_onkey_watch, g_onkey_touch;
void xrr_onkey_watch(xrr_onkey_watch_fn fn) { __atomic_store_n(&g_onkey_watch, fn, __ATOMIC_RELEASE); }
void xrr_onkey_touch(xrr_onkey_watch_fn fn) { __atomic_store_n(&g_onkey_touch, fn, __ATOMIC_RELEASE); }
/* The last presses and knob steps, and what became of them: menu/stockscreen.c names them when the player's screen changes. Written by the
 * key thread alone; a reader that comes in between two words may see a wrong time in the log, nothing else */
static struct { unsigned id; int got; long at; } g_lastkey[4];
static unsigned g_nlastkey;
#define LK_SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELAXED)
#define LK_GET(x) __atomic_load_n(&(x), __ATOMIC_RELAXED)
static int lk_counts(const uint8_t *b) { return (b[11] & 0x0f) == 0 || (*(const uint16_t *)(b + 8) == 0x4206u && (b[11] & 0x0f) == 4); }
static void lk_down(const uint8_t *b)
{
    unsigned id = *(const uint16_t *)(b + 8), n = __atomic_load_n(&g_nlastkey, __ATOMIC_RELAXED);
    if (!lk_counts(b)) return;
    LK_SET(g_lastkey[n % 4].id, id); LK_SET(g_lastkey[n % 4].got, 0); LK_SET(g_lastkey[n % 4].at, xrr_now_ms());
    __atomic_store_n(&g_nlastkey, n + 1, __ATOMIC_RELEASE);
}
static void lk_got(unsigned as) { unsigned n = __atomic_load_n(&g_nlastkey, __ATOMIC_ACQUIRE); if (n) LK_SET(g_lastkey[(n - 1) % 4].got, as ? (int)as : 1); }
unsigned xrr_key_count(void) { return __atomic_load_n(&g_nlastkey, __ATOMIC_ACQUIRE); }
int xrr_key_last(unsigned back, unsigned *id, long *at)
{
    unsigned n = __atomic_load_n(&g_nlastkey, __ATOMIC_ACQUIRE);
    if (back >= 4 || back >= n) return -1;
    *id = LK_GET(g_lastkey[(n - 1 - back) % 4].id); *at = LK_GET(g_lastkey[(n - 1 - back) % 4].at);
    return LK_GET(g_lastkey[(n - 1 - back) % 4].got);
}

static void watch(const uint8_t *b)
{
    if (b) lk_down(b);
    if (b && *(const uint16_t *)(b + 8) == RRP_KEY_MASTER_TEMPO && !(b[11] & 0x0f) && xrr_mt_press) xrr_mt_press(b[10]);
    xrr_onkey_watch_fn fn = __atomic_load_n(&g_onkey_watch, __ATOMIC_ACQUIRE);
    if (fn && b) fn(*(const uint16_t *)(b + 8), b[10], b[11] & 0x0f, b);
    fn = __atomic_load_n(&g_onkey_touch, __ATOMIC_ACQUIRE);
    if (fn && b) fn(*(const uint16_t *)(b + 8), b[10], b[11] & 0x0f, b);
}

void xrr_onkey_subscribe(xrr_onkey_fn fn)
{
    pthread_mutex_lock(&g_key_mx);
    int n = __atomic_load_n(&g_nonkeyfn, __ATOMIC_RELAXED);
    if (n < XRR_MAXONKEY) {
        g_onkeyfn[n] = fn;
        __atomic_store_n(&g_nonkeyfn, n + 1, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_key_mx);
    if (n >= XRR_MAXONKEY) xrr_log("KEYS_FULL a module's keys are NOT connected: all %d places are taken", XRR_MAXONKEY);
}

/* The player's own handler for a press of this key and for its release, on this (the key) thread, as for any other key. It copies
 * what it needs from the key and keeps no pointer to it; which of the two it is stands in the key's op byte. */
static void tap(void *km, void *key, unsigned as)
{
    uint8_t *op = (uint8_t *)key + 11, was = *op;
    uint16_t *id = (uint16_t *)((uint8_t *)key + 8), pressed = *id;
    lk_got(as);
    if (as) *id = (uint16_t)as;       /* another of its screen keys: of those it asks for the number and the op alone (ui::BrowseUiIfDpl::onKey 0x2b1c4c) */
    *op = was & 0xf0; CALL(fn_onkey, KM_ORIG_ONKEY)(km, key);
    *op = (was & 0xf0) | 2; CALL(fn_onkey, KM_ORIG_ONKEY)(km, key);
    *op = was; *id = pressed;
}

/* Kept keys still count as activity. The player's power manager is
 * one of the key manager's listeners: on each key it restarts the auto-standby
 * and screen-saver timers (and wakes a dimmed screen). A key a mod keeps never
 * reaches the listeners, so it is handed to the power manager's own onKey, on
 * this (the key) thread as stock does. Nothing is re-implemented: which key
 * restarts which timer stays the player's rule. Stock-checked at install. */
typedef void *(*fn_pmget)(void);
typedef int (*fn_pmkey)(void *pm, const void *key);
static int g_pm_ok, g_pm_obj;                     /* functions checked; object: 0 not yet, 1 ok, -1 not stock */
static volatile unsigned g_pm_passed;

unsigned xrr_pm_passed(void) { return g_pm_passed; }

static void pm_check(void)
{
    const uint32_t *g = (const uint32_t *)(uintptr_t)A_PM_GET, *k = (const uint32_t *)(uintptr_t)A_PM_ONKEY;
    g_pm_ok = g[0] == PMG_W0 && g[1] == PMG_W1 && k[0] == PMK_W0 && k[1] == PMK_W1;
    if (g_pm_ok) xrr_log("PM_ONKEY stock check OK: keys kept by a mod are passed to the player's power manager (screen saver, auto standby)");
    else xrr_log("PM_ONKEY stock check REFUSED (getPowerManager 0x%x 0x%x, onKey 0x%x 0x%x) -- kept keys do not reach the power manager",
                 g[0], g[1], k[0], k[1]);
}

static void pm_pass(void *key)
{
    if (!g_pm_ok || g_pm_obj < 0) return;
    void *pm = CALL(fn_pmget, A_PM_GET)();
    if (!pm) return;                              /* early boot: not made yet */
    if (!g_pm_obj) {                              /* once: the object's onKey slot (vtable +0xc) is stock's */
        uint32_t vt = *(const uint32_t *)pm, slot = vt ? ((const uint32_t *)(uintptr_t)vt)[3] : 0;
        g_pm_obj = slot == A_PM_ONKEY ? 1 : -1;
        if (g_pm_obj < 0) { xrr_log("PM_ONKEY power manager's onKey slot is 0x%x, not stock -- not called", slot); return; }
    }
    CALL(fn_pmkey, A_PM_ONKEY)(pm, key);          /* its result (1 only while going to standby) is not used */
    g_pm_passed++;
}

#define XRR_MAXCLAIM 40                        /* some 20 modules have one: CDJ View, VJ View, the SHIFT sheet, the slider guard, the arcade, the demo and the lizard have one */
static xrr_onkey_fn g_claim[XRR_MAXCLAIM];
static int g_nclaim;
int xrr_onkey_claim(xrr_onkey_fn fn)
{
    pthread_mutex_lock(&g_key_mx);
    int n = __atomic_load_n(&g_nclaim, __ATOMIC_RELAXED);
    for (int i = 0; i < n; i++) if (g_claim[i] == fn) {
        pthread_mutex_unlock(&g_key_mx);
        return 0;
    }
    if (n >= XRR_MAXCLAIM) {
        pthread_mutex_unlock(&g_key_mx);
        return -1;
    }
    g_claim[n] = fn;
    __atomic_store_n(&g_nclaim, n + 1, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_key_mx);
    return 0;
}
static xrr_onkey_fn g_first;
void xrr_onkey_first(xrr_onkey_fn fn) { __atomic_store_n(&g_first, fn, __ATOMIC_RELEASE); }
static int claimed(const uint8_t *b)
{
    xrr_onkey_fn first = __atomic_load_n(&g_first, __ATOMIC_ACQUIRE);
    if (first && first(*(const uint16_t *)(b + 8), b[10], b[11] & 0x0f, b)) return 1;
    int n = __atomic_load_n(&g_nclaim, __ATOMIC_ACQUIRE), hold = 0;
    for (int i = 0; i < n; i++) hold |= g_claim[i](*(const uint16_t *)(b + 8), b[10], b[11] & 0x0f, b);
    return hold;
}

/* A key nobody claimed: the subscribers, then the player */
/* The player asks something and its own picture is in front (menu.c): push, turn and BACK are the answer, whoever of us had them just now.
 * Only their beginning: the end of a press that was ours before still goes to who had it */
static int (*g_asks)(void);
void xrr_onkey_answers(int (*asks)(void)) { __atomic_store_n(&g_asks, asks, __ATOMIC_RELEASE); }
static int answers(const uint8_t *b)
{
    unsigned id = *(const uint16_t *)(b + 8), op = b[11] & 0x0f;
    if (!((id == 0x4206u && (op == 0 || op == 4)) || (id == 0x4207u && op == 0))) return 0;
    int (*asks)(void) = __atomic_load_n(&g_asks, __ATOMIC_ACQUIRE);
    return asks && asks();
}

static int km_deliver(void *km, void *key)
{
    int hold = 0;
    long span = xrr_span_in();                    /* our own share only, not what the player does with the key */
    if (key) {
        const uint8_t *b = (const uint8_t *)key;
        unsigned id = *(const uint16_t *)(b + 8), ch = b[10], op = b[11] & 0x0f;
        int n = __atomic_load_n(&g_nonkeyfn, __ATOMIC_ACQUIRE);
        for (int i = 0; i < n; i++) hold |= g_onkeyfn[i](id, ch, op, b);
    }
    /* Held back: the player never sees the key. Stock onKey is void (r0 is
     * left as 'this' on its early exits), so hand back the same. */
    xrr_span_out(SP_KEY, span);
    if (hold & XRR_KEY_TAP) tap(km, key, (unsigned)hold >> 8);
    else if (hold) pm_pass(key);
    if (hold & 1) return (int)(uintptr_t)km;
    if (key && lk_counts((const uint8_t *)key)) lk_got(0);
    return CALL(fn_onkey, KM_ORIG_ONKEY)(km, key);
}
static int h_onkey(void *km, void *key)
{
    watch((const uint8_t *)key);
    static int tagged;
    if (!tagged) { tagged = 1; xrr_thread_tag("key", NULL); }   /* the player's key thread: tagged, not renamed */
    if (key && answers((const uint8_t *)key)) { lk_got(0); return CALL(fn_onkey, KM_ORIG_ONKEY)(km, key); }      /* a press or a step, always */
    long span = xrr_span_in();
    int claim = key ? claimed((const uint8_t *)key) : 0;
    xrr_span_out(SP_KEY, span);
    if (claim == XRR_KEY_TAP) {                   /* it was kept until it was clear that it is a short press: now everybody gets all of it */
        uint8_t *op = (uint8_t *)key + 11, was = *op;
        *op = was & 0xf0; km_deliver(km, key);
        *op = (was & 0xf0) | 2; km_deliver(km, key);
        *op = was;
        return (int)(uintptr_t)km;
    }
    if (claim) {                                  /* XRR_KEY_AS: what the player has under that view is closed with its own key */
        if (claim & XRR_KEY_TAP && claim >> 8) tap(km, key, (unsigned)claim >> 8); else pm_pass(key);
        return (int)(uintptr_t)km;
    }
    return km_deliver(km, key);
}

int xrr_onkey_install(void)
{
    if (g_onkey_on) return 0;
    xrr_patch p = { KM_SLOT_ONKEY, KM_ORIG_ONKEY, (void *)h_onkey, "KeyManager::onKey" };
    if (xrr_patch_all(&p, 1) != 0) return -1;
    g_onkey_on = 1;
    pm_check();
    return 0;
}

/* --------------------------------- life ---------------------------------- */
static int g_enabled[XRR_MAX_MODULES];
static int g_state[XRR_MAX_MODULES];              /* 1 on, 0 off, -1 refused */
static int g_nmod;

static volatile int g_core_ready;               /* v1.0.0: every module's init has run */

int xrr_module_count(void) { return g_nmod; }
int xrr_core_ready(void) { return g_core_ready; }
int xrr_module_loaded(int i) { return i >= 0 && i < g_nmod && g_enabled[i]; }
const char *xrr_module_state(int i, int *state)
{
    if (i < 0 || i >= g_nmod) return NULL;
    *state = g_state[i];
    return left_out(xrr_modules[i]->name) ? NULL : xrr_modules[i]->name;
}

/* A computer that works the player (rekordbox, MIDI) gets the stock one: all mods are off for as long, whatever each of them knows of it, and then as they
 * were set. The setting `mods` stays as it is. Two looks in a row have to agree, half a second apart: one wrong reading changes nothing. A player that
 * cannot say (-1) is no computer's. Where the byte is read: platform/computer.c */
#ifndef COMPUTER_MS
#define COMPUTER_MS 500
#endif
static int g_computer;
static void computer_look(void)                  /* the poll thread */
{
    static long looked; static int before;
    const long now = xrr_now_ms();
    if (!rrp_computer_mode || (looked && now - looked < COMPUTER_MS)) return;
    looked = now;
    const int is = rrp_computer_mode() == 1;
    if (is == before && is != g_computer) { __atomic_store_n(&g_computer, is, __ATOMIC_RELEASE); xrr_log("COMPUTER %s", is ? "works the player now" : "has let go of the player"); }
    before = is;
}
int xrr_mods_on(void) { return !__atomic_load_n(&g_computer, __ATOMIC_ACQUIRE) && xrr_cfg_on("mods", 1); }
static int in_stock(const xrr_module *m) { return m->stock && xrr_cfg_on(m->stock, 0); }      /* it goes on with all mods off */

int xrr_module_switch(const char *name, int *on)
{
    for (int i = 0; i < g_nmod; i++) {
        const xrr_module *m = xrr_modules[i];
        if (strcmp(m->name, name) || left_out(name)) continue;
        *on = g_enabled[i] && (xrr_mods_on() || in_stock(m)) && xrr_cfg_on(m->name, m->def_on);
        return g_enabled[i] ? m->live != NULL : g_state[i] < 0 ? -1 : 0;
    }
    *on = 0;
    return -2;
}

/* Memory report once a minute (d12: free RAM dropped during the d11 test).
 * Player RSS from /proc/self/status, free + cache from /proc/meminfo. */
static unsigned long kb_after(const char *buf, const char *key)
{
    const char *p = strstr(buf, key);
    if (!p) return 0;
    p += strlen(key);
    while (*p == ' ' || *p == '\t') p++;
    unsigned long v = 0;
    while (*p >= '0' && *p <= '9') v = v * 10 + (unsigned long)(*p++ - '0');
    return v;
}
static void mem_report(void)
{
    static long last;
    long now = xrr_now_ms();
    if (last && now - last < 60000) return;
    last = now;
    char a[2048], b[2048]; int fd; ssize_t n;
    a[0] = b[0] = 0;
    if ((fd = open("/proc/self/status", O_RDONLY)) >= 0) { n = read(fd, a, sizeof a - 1); close(fd); a[n > 0 ? n : 0] = 0; }
    if ((fd = open("/proc/meminfo", O_RDONLY)) >= 0) { n = read(fd, b, sizeof b - 1); close(fd); b[n > 0 ? n : 0] = 0; }
    unsigned long fr = kb_after(b, "MemFree:"), ca = kb_after(b, "\nCached:"), bu = kb_after(b, "Buffers:");
    xrr_log("MEM player rss %lu MB (peak %lu MB), free %lu MB, cache %lu MB, buffers %lu MB -> %lu MB left",
            kb_after(a, "VmRSS:") / 1024, kb_after(a, "VmHWM:") / 1024, fr / 1024, ca / 1024, bu / 1024, rrp_mem_left_mb(b, NULL));      /* the same sum as everywhere: without /dev/shm, which cannot go */
}

/* ---- the poll thread: round after round, step by step. xrr_watch.c looks whether it still goes. If it stands in one step for good, a spare thread
 * goes on in its place and leaves that step out for as long as it stands. So nothing here is kept on the thread's own stack from one round to the next, and
 * after each step step_go() is asked before anything is written: the thread that was given up may come back, and then it must not touch anything. ---- */
static void say_mt(void) { if (xrr_mt_tick) xrr_mt_tick(); }
static void say_storage(void) { if (xrr_storage_tick) xrr_storage_tick(); }
static void take_settings(void) { if (cfg_load()) xrr_log("SETTINGS_CHANGED"); }
static void take_debug(void)
{
    if (xrr_log_names_stay) xrr_log_names_stay(xrr_cfg_on("log_names", 0));        /* logname.c */
    int dbg = xrr_cfg_on("debug", 0);
    if (dbg == g_debug) return;
    if (dbg && !g_keys_on && xrr_keys_install() != 0) dbg = 0;
    g_debug = dbg;
    xrr_log("DEBUG_KEYLOG %s", dbg ? "ON" : "OFF");
}
static void main_switch(void)
{
    static int was = 1; computer_look(); const int all = xrr_mods_on();
    if (all != was) xrr_log("ALL_MODS %s", all ? "ON again, as they were set" : "OFF: everything is the player's own");
    was = all;
}
static const struct { const char *name; void (*fn)(void); } CORE[] = {
    { "core: settings", take_settings }, { "core: the main switch", main_switch }, { "core: MEM line", mem_report }, { "core: CPU line", xrr_cpu_tick },
    { "core: MASTER TEMPO line", say_mt }, { "core: STORAGE line", say_storage }, { "core: BFX_TAIL line", xrr_bfx_poll }, { "core: debug", take_debug },
};
/* The steps' numbers: 0 = between two rounds, 1.. the core's own, then two for each module: its switches, its poll */
enum { NCORE = (int)(sizeof CORE / sizeof *CORE), ST_SWITCH = 16, ST_POLL = 17 };
_Static_assert(NCORE < ST_SWITCH && ST_POLL + 2 * (XRR_MAX_MODULES - 1) < XRR_WATCH_STEPS, "the steps have to fit into a byte");
const char *xrr_step_name(int step, const char **part)
{
    const int i = (step - ST_SWITCH) / 2;
    *part = step < ST_SWITCH ? "" : step & 1 ? " (its poll)" : " (its switch)";
    return step >= ST_SWITCH ? i < g_nmod ? xrr_modules[i]->name : "?" : step > 0 && step <= NCORE ? CORE[step - 1].name : "core: between two rounds";
}
/* 1 = into this step; 0 = not into this one, it is given up; -1 = not any more at all: another thread is the poll thread now */
static int step_go(unsigned *my, int step) { return xrr_watch_go ? xrr_watch_go(my, step) : 1; }

/* A module with a live() hook follows its own setting while it runs: off = its hooks stay in
 * and do what the player would have done. One that did not start stays out until the next
 * power-on: no init ever runs late. The main switch (all) goes the same way. -1 = as step_go() */
static int follow(unsigned *my, int i, int all)
{
    static uint8_t told_off[XRR_MAX_MODULES];     /* what its all() was told last. Each its own: a thread that takes over in the middle goes on where the other one stood */
    const xrr_module *m = xrr_modules[i];
    const int want = (all || in_stock(m)) && xrr_cfg_on(m->name, m->def_on), tell = m->all && told_off[i] == all, live = !tell && m->live && want != g_state[i];
    if (!tell && !live) return 0;
    const int is = step_go(my, ST_SWITCH + 2 * i);
    if (is <= 0) return is;
    at_work(m->name);
    if (tell) m->all(all); else m->live(want);
    if (step_go(my, 0) < 0) return -1;
    if (tell) told_off[i] = !all;
    g_state[i] = want;
    if (live) xrr_log("MODULE %s %s", m->name, want ? "ON again" : "PAUSED (its hooks do what the player does)");
    return 0;
}
static int go_round(unsigned *my)                 /* -1 = as step_go() */
{
    int is;
    for (int k = 0; k < NCORE; k++) {
        if ((is = step_go(my, 1 + k)) < 0) return -1;
        if (is) CORE[k].fn();
    }
    const int all = xrr_mods_on(); const long span = xrr_span_in();
    for (int gone = 0; gone < 2; gone++)          /* a module whose poll was given up comes last: what switches it off may stand, too */
        for (int i = 0; i < g_nmod; i++) {        /* d30: bounded by the slots (17 modules overran 16) */
            if (!g_enabled[i] || gone != (xrr_watch_gone && xrr_watch_gone(ST_POLL + 2 * i))) continue;
            if (follow(my, i, all) < 0) return -1;
            if (!xrr_modules[i]->poll) continue;
            if ((is = step_go(my, ST_POLL + 2 * i)) < 0) return -1;
            if (is) { at_work(xrr_modules[i]->name); xrr_modules[i]->poll(); }
        }
    if (step_go(my, 0) < 0) return -1;
    at_work(NULL);
    xrr_span_out(SP_POLL, span);
    return 0;
}

static pthread_mutex_t g_start = PTHREAD_MUTEX_INITIALIZER;      /* held until every module's init has run */
static void *poll_thread(void *spare);
static int new_poll(void *spare)
{
    pthread_t th; pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    const int rc = pthread_create(&th, &at, poll_thread, spare);
    pthread_attr_destroy(&at);
    return rc;
}
static void *poll_thread(void *spare)
{
    unsigned my = 0, soon = spare != NULL;
    if (!spare) { pthread_mutex_lock(&g_start); pthread_mutex_unlock(&g_start); }
    xrr_thread_tag("mem", spare ? "xrr-spare" : "xrr-mem");      /* the poll thread: settings, MEM and CPU lines */
    if (xrr_watch_begin) xrr_watch_begin(&my, spare != NULL);   /* the spare one sleeps in here, until it is needed */
    if (!spare && rrp_ask_ready) rrp_ask_ready();
    for (;;) {
        usleep(soon ? 1000 : 250 * 1000);
        soon = 0;
        if (xrr_watch_wants && xrr_watch_wants()) xrr_watch_spare(new_poll(&g_start));      /* a thread inherits how much time it gets: so this one makes it */
        if (go_round(&my) < 0) break;
    }
    if (xrr_watch_late) xrr_watch_late(my);         /* never back */
    return NULL;
}

__attribute__((constructor)) static void xrr_init(void)
{
    static int done;
    if (done) return;
    done = 1;
    g_log = open(XRR_LOG, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (g_log >= 0) g_logged = lseek(g_log, 0, SEEK_END);
    cfg_load();
    xrr_log("extendrr v%s (%s) loaded pid=%d is_msg_thread=%d", XRR_VERSION, XRR_BUILD,
            (int)getpid(), xrr_is_msg_thread());
    pthread_mutex_lock(&g_start);
#ifndef XRR_JUMP_BENCH
    /* First of all the thread that everything needs: it takes the settings in and turns the modules' wheels. Without it nothing is started and nothing
     * of the player is changed, and the log does not say that we are ready (until December 2026 it did, with every hook in and nobody behind them). */
    const int rc_poll = new_poll(NULL);
    if (rc_poll) { xrr_log("CORE_REFUSED no thread (%d): nothing is started, the player is as it was", rc_poll); return; }
#endif
    if (xrr_features_read) xrr_features_read();
    if (rrp_stocktext_read) rrp_stocktext_read();               /* before any module, and any thread of ours */
    int any = 0;
    for (int i = 0; xrr_modules[i]; i++) {
        if (i >= XRR_MAX_MODULES) { xrr_log("MODULE %s and later NOT STARTED: more than %d modules", xrr_modules[i]->name, XRR_MAX_MODULES); break; }
        const xrr_module *m = xrr_modules[i];
        int want = xrr_cfg_on(m->name, m->def_on);
        g_nmod = i + 1;
        if (left_out(m->name)) { xrr_log("MODULE %s LEFT OUT", m->name); continue; }
        if (!want && !m->dynamic) { xrr_log("MODULE %s OFF", m->name); continue; }
        at_work(m->name);
        int rc = m->init ? m->init() : 0;
        at_work(NULL);
        g_enabled[i] = rc == 0;
        g_state[i] = rc ? -1 : want;
        xrr_log("MODULE %s %s", m->name, rc == 0 ? (want ? "ON" : "READY") : "REFUSED (player left stock for this module)");
        any |= g_enabled[i];
    }
    if (xrr_at_ready) xrr_at_ready();
    xrr_log("CORE_READY");
    g_core_ready = 1;
    pthread_mutex_unlock(&g_start);
    (void)any;
}
