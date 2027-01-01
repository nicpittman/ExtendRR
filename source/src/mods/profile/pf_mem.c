/* pf_mem.c -- ExtendRR: the performance profile, what runs in the player and who holds its memory. Once, before the steps (see pf.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   AREA      the player's own program, its fixed storage, what it asked for while running, the stacks of its threads, libraries, ExtendRR ...
 *   BLOCK     the twelve largest blocks it asked for
 *   LIB       every library in the player, and where its program lies (the graphics chip's among them, if it is used)
 *   DEVICE    every device the player looks into directly
 *   TASK      every thread of the player: core, place, its time since power on, what it waits for, and where in the program it is
 *   PROCESS   everything else that runs on the player
 *
 * Not /proc/self/smaps: that walks through all of a block at one go and holds up whoever asks for memory meanwhile, the sound too. Here
 * /proc/self/maps says where the blocks are, and mincore() is asked for one MB at a time, with a pause after each: "in use" is what has
 * a page of memory now. Nothing is changed, no block is read. Names of mapped files stay out of it: they can be names of songs.
 */
#include "../../core/xrr.h"
#include "pf.h"
#include <dirent.h>

#define PF_MAPS  (256 * 1024)
#define PF_LARGE 12
enum { A_PROGRAM, A_FIXED, A_HEAP, A_ASKED, A_STACK, A_LIBS, A_OURS, A_DEVICE, A_FILES, A_ASIDE, A_N };
static const char *const AREA[A_N] = { "the player's program", "the player's fixed storage", "heap", "asked for while running", "stacks of threads", "libraries", "ExtendRR", "screen and devices", "other files", "set aside, no memory" };
struct block { uint32_t from, kb, used; };
static uint32_t g_kb[A_N], g_used[A_N], g_count[A_N];
static struct block g_large[PF_LARGE];

static const char *hex(const char *p, uint32_t *v)
{
    for (*v = 0; ; p++) {
        int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : -1;
        if (d < 0) return p;
        *v = *v << 4 | (uint32_t)d;
    }
}
static int in_use(uint32_t from, uint32_t to, uint32_t *kb)      /* not 0 = give up */
{
    unsigned char in[256];
    for (*kb = 0; from < to; ) {
        uint32_t n = (to - from) / 4096; if (n > sizeof in) n = sizeof in;
        if (!n) break;
        if (!mincore((void *)(uintptr_t)from, n * 4096, (void *)in)) for (uint32_t i = 0; i < n; i++) *kb += (in[i] & 1) * 4u;
        from += n * 4096;
        usleep(300);
        if (pf_go_on()) return -1;
    }
    return 0;
}
static int has(const char *line, const char *end, const char *word) { const char *p = strstr(line, word); return p && p < end; }
/* one line of /proc/self/maps: "004b5000-004d5000 rw-p 004a5000 00:0c 123   /root/pdj/rbp". was: what the block right before it was */
static int area_of(const char *perms, const char *line, const char *end, int was, uint32_t kb)
{
    const char *path = strchr(line, '/');
    if (path && path >= end) path = NULL;
    if (has(line, end, "extendrr_")) return A_OURS;
    if (path && end - path >= 4 && !strncmp(end - 4, "/rbp", 4)) return perms[1] == 'w' ? A_FIXED : A_PROGRAM;
    if (has(line, end, "[heap]")) return A_HEAP;
    if (has(line, end, "[stack")) return A_STACK;
    if (path && !strncmp(path, "/dev/", 5)) return A_DEVICE;
    if (path && has(path, end, ".so")) return A_LIBS;
    if (path) return A_FILES;
    if (perms[0] == '-' && perms[1] == '-') return A_ASIDE;
    if (was == A_FIXED || was == A_OURS || was == A_LIBS) return was;      /* the zeros behind its data */
    return was == A_ASIDE && kb >= 64 ? A_STACK : A_ASKED;                  /* a thread's stack lies behind a small page nobody may touch */
}
static void large(uint32_t from, uint32_t kb, uint32_t used)
{
    int low = 0;
    for (int i = 1; i < PF_LARGE; i++) if (g_large[i].kb < g_large[low].kb) low = i;
    if (kb > g_large[low].kb) g_large[low] = (struct block){ from, kb, used };
}
static void library(const char *perms, const char *line, const char *end, uint32_t from, uint32_t kb, int a)     /* names of libraries and devices, never of other files */
{
    const char *path = strchr(line, '/'), *name = path;
    if (!path || path >= end || !strncmp(path, "/dev/shm/", 9) || (a != A_DEVICE && (a != A_LIBS || perms[2] != 'x'))) return;
    if (a == A_LIBS) for (const char *p = path; p < end; p++) if (*p == '/') name = p + 1;
    pf_say("PROFILE_%s name=\"%.*s\" from=0x%08x kb=%u", a == A_LIBS ? "LIB" : "DEVICE", (int)(end - name > 60 ? 60 : end - name), name, (unsigned)from, (unsigned)kb);
}
static void areas(void)
{
    char *t = malloc(PF_MAPS), root[8]; uint32_t before = 0; int was = -1, n = t ? pf_read("/proc/self/maps", t, PF_MAPS) : -1;
    const int real = sizeof(void *) == 4 && !xrr_cfg("profile_root", root, sizeof root);          /* on the bench the list can be a made-up one: nothing is asked about it */
    memset(g_kb, 0, sizeof g_kb); memset(g_used, 0, sizeof g_used); memset(g_count, 0, sizeof g_count); memset(g_large, 0, sizeof g_large);
    for (const char *p = t; n > 0 && *p; ) {
        const char *end = strchr(p, '\n'); uint32_t from, to, used = 0;
        if (!end) break;
        const char *q = hex(p, &from);
        if (*q++ != '-') { p = end + 1; continue; }
        q = hex(q, &to);
        if (*q++ != ' ' || to <= from || end - q < 4) { p = end + 1; continue; }
        const uint32_t kb = (to - from) / 1024;
        const int a = area_of(q, q, end, before == from ? was : -1, kb);
        if (a != A_ASIDE && a != A_DEVICE && real && in_use(from, to, &used)) { free(t); return; }
        g_kb[a] += kb; g_used[a] += used; g_count[a]++;
        if (a == A_ASKED) large(from, kb, used);
        library(q, q, end, from, kb, a);
        was = a == A_ASIDE && kb > 64 ? -1 : a; before = to; p = end + 1;
    }
    free(t);
    if (n <= 0) { pf_say("PROFILE_AREA name=\"cannot be read\" kb=0 in_use_kb=0 blocks=0"); return; }
    for (int a = 0; a < A_N; a++) if (g_count[a]) pf_say("PROFILE_AREA name=\"%s\" kb=%u in_use_kb=%u blocks=%u", AREA[a], (unsigned)g_kb[a], (unsigned)g_used[a], (unsigned)g_count[a]);
    for (int k = 0; k < PF_LARGE; k++) {
        int top = 0;
        for (int i = 1; i < PF_LARGE; i++) if (g_large[i].kb > g_large[top].kb) top = i;
        if (!g_large[top].kb) break;
        pf_say("PROFILE_BLOCK from=0x%08x kb=%u in_use_kb=%u", (unsigned)g_large[top].from, (unsigned)g_large[top].kb, (unsigned)g_large[top].used);
        g_large[top].kb = 0;
    }
}

static unsigned long long field(const char *t, int want)         /* of a stat line, as proc(5) counts them; 0 = not there */
{
    const char *p = strrchr(t, ')'); unsigned long long v = 0;
    if (!p) return 0;
    for (int f = 2; *p && f < want; p++) if (*p == ' ') f++;
    for (; *p >= '0' && *p <= '9'; p++) v = v * 10 + (unsigned)(*p - '0');
    return v;
}
static void tasks(void)
{
    struct pf_task *o = calloc(PF_TASKS, sizeof *o); char path[64], b[1024], w[40];
    int n = o ? pf_tasks(o, PF_TASKS) : 0;
    for (int i = 0; i < n && !pf_go_on(); i++) {
        snprintf(path, sizeof path, "/proc/self/task/%d/wchan", (int)o[i].tid);
        if (pf_read(path, w, sizeof w) <= 0) snprintf(w, sizeof w, "?");
        for (char *c = w; *c; c++) if (*c <= 32 || *c == '"') { *c = 0; break; }
        snprintf(path, sizeof path, "/proc/self/task/%d/stat", (int)o[i].tid);
        const unsigned at = pf_read(path, b, sizeof b) > 0 ? (unsigned)field(b, 30) : 0;
        pf_say("PROFILE_TASK name=\"%s\" id=%d core=%d place=%d state=\"%c\" user_ms=%u system_ms=%u slept=%u forced=%u waits_in=\"%s\" at=0x%08x", o[i].name, (int)o[i].tid, (int)o[i].core, (int)o[i].prio, o[i].state,
               (unsigned)o[i].user * 10, (unsigned)o[i].sys * 10, (unsigned)o[i].free_, (unsigned)o[i].forced, w, at);
        usleep(2000);
    }
    free(o);
}
static void processes(void)
{
    char root[128], path[192], b[1024]; struct pf_task k; int kernel = 0; unsigned kernel_ms = 0;
    if (!xrr_cfg("profile_root", root, sizeof root) || root[0] != '/') root[0] = 0;
    snprintf(path, sizeof path, "%s/proc", root);
    DIR *d = opendir(path);
    for (struct dirent *e; d && !pf_go_on() && (e = readdir(d)); ) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        snprintf(path, sizeof path, "/proc/%.12s/stat", e->d_name);
        if (pf_read(path, b, sizeof b) <= 0 || !pf_task_stat(b, &k)) continue;
        const unsigned mb10 = (unsigned)(field(b, 24) * 40 / 1024), ms = (unsigned)(k.user + k.sys) * 10;      /* pages of 4 KB */
        if (!field(b, 23)) { kernel++; kernel_ms += ms; if (ms < 500) continue; }       /* the kernel's own threads have no memory; the busy ones are named */
        pf_say("PROFILE_PROCESS name=\"%s\" id=%d mb=%u.%u user_ms=%u system_ms=%u core=%d place=%d state=\"%c\"", k.name, (int)k.tid, mb10 / 10, mb10 % 10, (unsigned)k.user * 10, (unsigned)k.sys * 10, (int)k.core, (int)k.prio, k.state);
        usleep(2000);
    }
    if (d) closedir(d);
    pf_say("PROFILE_KERNEL threads=%d ms=%u uptime_s=%ld", kernel, kernel_ms, pf_number("/proc/uptime", -1));
}
void pf_inventory(void)
{
    static const char *const W[] = { "MemTotal", "MemFree", "Buffers", "Cached", "AnonPages", "Mapped", "Shmem", "Slab", "KernelStack", "PageTables" };
    char *t = malloc(4096), v[24];
    if (t && pf_read("/proc/meminfo", t, 4096) > 0) for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { pf_word(t, W[i], v, sizeof v); if (v[0]) pf_say("PROFILE_MEMINFO name=\"%s\" is=\"%s\"", W[i], v); }
    free(t);
    if (!pf_go_on()) areas();
    if (!pf_go_on()) tasks();
    if (!pf_go_on()) processes();
}
