/* xrr_guard.c -- ExtendRR core: guarded sections, and which faults in them can be caught (see xrr_guard.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One table, a place for each thread that has ever guarded something, found by pthread_self(): no thread-local memory, which a
 * handler must not touch. A place has its own signal stack, so that a full stack can still be handled.
 * Caught, and only once until power off: a fault of our own code, or of memcpy and its like called by it, inside a section, with no
 * lock of ours held. One is enough: after the first, memory may be damaged in ways that nobody sees, and a second fault is taken as
 * a sign of that. Cost of a section: about 100 instructions, no system call.
 */
#undef _FORTIFY_SOURCE                            /* its longjmp does not know signal stacks */
#include "xrr.h"
#include "xrr_guard.h"
#include <setjmp.h>
#include <time.h>

#define SLOTS 6
#define STACK (12 * 1024)
#define HANG_MS 1500                              /* of its OWN processor time in one section. The longest picture ever seen took 114 ms; one that gets no time is late, not hung */
#define LATE_MS 5000
static struct slot {
    pthread_t self; volatile int used;            /* 1 taken, 2 ready, 3 no signal stack: never guarded */
    int tid;
    const char *volatile name; volatile unsigned seq, kick;
    sigjmp_buf back;
    unsigned seen; long cpu, at; int said, kicks; /* the poll thread's */
    uint64_t stack[STACK / 8];
} g_slot[SLOTS];
static volatile int g_net, g_over, g_hung;
static const char *volatile g_which;              /* one is enough, see above */
static const void *volatile g_outer;
const char *volatile xrr_fell_title;
int xrr_guard_data = 1;
extern char _end[] __attribute__((visibility("hidden")));        /* the linker's: where our .bss ends. Hidden, or it would be the player's own */

static struct slot *here(void)
{
    pthread_t me = pthread_self();
    for (int i = 0; i < SLOTS; i++) if (g_slot[i].used >= 2 && pthread_equal(g_slot[i].self, me)) return &g_slot[i];
    return NULL;
}
static struct slot *mine(void)                    /* a thread's first time: its place and its signal stack */
{
    struct slot *s = here();
    for (int i = 0; !s && i < SLOTS; i++) {
        if (__sync_val_compare_and_swap(&g_slot[i].used, 0, 1)) continue;
        s = &g_slot[i]; s->self = pthread_self(); s->tid = (int)syscall(SYS_gettid);
        stack_t st; memset(&st, 0, sizeof st); st.ss_sp = s->stack; st.ss_size = sizeof s->stack;
        int bad = sigaltstack(&st, NULL);
        if (bad) xrr_log("SAFETY_NET thread %d gets no signal stack (%d): not guarded", s->tid, errno);
        __atomic_store_n(&s->used, bad ? 3 : 2, __ATOMIC_RELEASE);
    }
    return s && s->used == 2 ? s : NULL;
}

/* ---- faults to order, only in the library of the tests (-DXRR_FAULTS) ---- */
#ifdef XRR_FAULTS
static const char *volatile g_fault_at; static volatile int g_fault, g_zero;
static pthread_mutex_t g_fault_mx = PTHREAD_MUTEX_INITIALIZER; static char g_fault_to[256];
__attribute__((noinline)) static int deep(volatile int *p) { volatile int room[64]; room[0] = *p + 1; return g_zero ? 0 : deep(room) + room[1]; }
__attribute__((used, noinline)) static int xrr_fault_set(const char *name, int kind) { g_fault_at = name; __atomic_store_n(&g_fault, kind, __ATOMIC_RELEASE); return 0; }
__attribute__((used, noinline)) static int xrr_fault_again(void) { g_over = 0; g_which = NULL; g_hung = 0; return 0; }      /* as after power off */
__attribute__((noinline)) static void ordered_fault(const char *name)
{
    int k = __atomic_load_n(&g_fault, __ATOMIC_ACQUIRE); volatile int one = 1;
    if (!k || strcmp(name, g_fault_at)) return;
    g_fault = 0;
    switch (k) {
    case 1: one = one % g_zero; break;
    case 2: one = *(volatile int *)(uintptr_t)(0xfffff010u + (unsigned)g_zero); break;
    case 3: *(volatile int *)(uintptr_t)(16 + g_zero) = 1; break;
    case 4: one = deep(&one); break;
    case 5: for (;;) one++;
    case 6: ((void (*)(void))(uintptr_t)(64 + g_zero))(); break;
    case 7: memcpy(g_fault_to, (const void *)(uintptr_t)(32 + g_zero), 200); break;
    case 8: pthread_mutex_lock(&g_fault_mx); one = one % g_zero; break;
    case 9: abort();
    default: break;
    }
}
#else
#define ordered_fault(name) (void)0
#endif

static __attribute__((noinline)) int run(struct slot *s, const char *name, void (*fn)(void *), void *arg)
{
    if (sigsetjmp(s->back, 0)) return 1;          /* from xrr_guard_land, which did the rest */
    s->seq++;
    __asm__ volatile("" ::: "memory"); s->name = name;
    ordered_fault(name);
    fn(arg);
    s->name = NULL; __asm__ volatile("" ::: "memory");
    return 0;
}
int xrr_fell(const char *name) { return g_over && g_which && !strcmp(g_which, name); }
const char *xrr_fell_which(int *hung) { if (hung) *hung = g_hung; return g_over ? g_which : NULL; }
void xrr_guard_outer(const void *mutex) { g_outer = mutex; }
void xrr_guard_on(int on) { g_net = on; }
int xrr_guarded(const char *name, void (*fn)(void *), void *arg)
{
    struct slot *s;
    if (xrr_fell(name)) return 1;
    if (!g_net || !(s = mine()) || s->name) { fn(arg); return 0; }      /* inside another one already: that one falls */
    return run(s, name, fn, arg);
}

/* ---- in the handler ---- */
const char *xrr_guard_name(void) { struct slot *s = here(); return s ? s->name : NULL; }
static int in(const struct xrr_place *p, uintptr_t a) { return p->end && a >= p->start && a < p->end; }
/* A lock of ours that this thread holds: glibc writes the owner into it (lock 1 or 2, count, owner, then kind 0 and users 1 in one order
 * or the other, 2.13 as today). All of our own memory is looked through, .data to the end of .bss: a lock on the heap is not seen */
__attribute__((no_sanitize_address))              /* it reads a checker's gaps too */
static int holds(int tid, const struct xrr_place *m)
{
    if (!m->end || !(m->can & 1)) return 1;
    uintptr_t end = (uintptr_t)_end - 5 * sizeof(int);
    for (const int *w = (const int *)m->start; (uintptr_t)w < end; w++) if (w[2] == tid && (w[0] == 1 || w[0] == 2) && w[1] == 0 && (w[3] | w[4]) == 1 && (const void *)w != g_outer) return 1;
    return 0;
}
/* Is pc in memcpy or one of its like? They hold nothing. Their addresses in C are the player's own stubs, so: the stub that our calls
 * go through, and what the linker put there. A fault in it comes after that. The sizes are those of the unit's libc */
#ifdef __arm__
__attribute__((naked, used)) static void stubs(void) { __asm__("b memcpy(PLT)\n b memmove(PLT)\n b memset(PLT)\n b memcmp(PLT)\n b strlen(PLT)"); }
static uint32_t rot(uint32_t i) { unsigned by = i >> 7 & 30; i &= 255; return by ? i >> by | i << (32 - by) : i; }
static int copies(uintptr_t pc)
{
    static const uint16_t SIZE[] = { 260, 832, 188, 1016, 96 };
    for (int i = 0; i < 5; i++) {
        const uint32_t *b = (const uint32_t *)(uintptr_t)stubs + i, *p = b + 2 + ((int32_t)(*b << 8) >> 8);
        if ((*b & 0xff000000u) != 0xea000000u || (p[0] & 0xfffff000u) != 0xe28fc000u || (p[1] & 0xfffff000u) != 0xe28cc000u || (p[2] & 0xfffff000u) != 0xe5bcf000u) return 0;
        uintptr_t f = *(const uintptr_t *)((uintptr_t)p + 8 + rot(p[0]) + rot(p[1]) + (p[2] & 0xfff));
        if (pc >= f && pc < f + SIZE[i]) return 1;
    }
    return 0;
}
#else
static int copies(uintptr_t pc) { (void)pc; return 0; }
#endif
int xrr_guard_kicked(int sig, const siginfo_t *si)
{
    struct slot *s = here();
    if (!s || !s->kick || sig != SIGSEGV || si->si_code > 0 || si->si_pid != getpid()) return 0;
    int still = s->name && s->kick == s->seq; s->kick = 0;
    return still ? 1 : -1;
}
const char *xrr_guard_no(int sig, const siginfo_t *si, const struct xrr_place *pc, const struct xrr_place *caller, const struct xrr_place *lib, const struct xrr_place *data)
{
    struct slot *s = here();
    if (!g_net || !s || !s->name) return "not in a guarded screen of ours";
    if (g_over) return "the second one";
    if (sig == SIGABRT) return "the program gave up by itself";
    int sent = si->si_code <= 0;
    if (sent && si->si_pid != getpid()) return "sent by another program";
    int ours = in(lib, pc->at) || (in(lib, caller->at) && copies(pc->at));
    if (sent ? sig != SIGFPE && sig != SIGSEGV : !ours && !(si->si_addr == (void *)pc->at && in(lib, caller->at))) return "not in our own code";      /* the last: a jump to nowhere */
    if (sent && sig == SIGSEGV && !ours) return "it hangs in code that is not ours";
    if (holds(s->tid, data)) return "it holds a lock";
    return NULL;
}
void xrr_guard_land(const sigset_t *mask, int hung)
{
    struct slot *s = here();
    g_which = s->name; g_hung = hung; s->name = NULL; __atomic_store_n(&g_over, 1, __ATOMIC_RELEASE);
    sigprocmask(SIG_SETMASK, mask, NULL);
    siglongjmp(s->back, 1);
}

/* ---- who hangs ---- */
static long cpu_ms(int tid)                       /* processor time of another thread of ours; -1 not known */
{
    struct { long s, ns; } t = { 0, 0 };
    return syscall(SYS_clock_gettime, (int)(~(unsigned)tid << 3 | 6), &t) ? -1 : t.s * 1000 + t.ns / 1000000;
}
void xrr_guard_watch(long now)
{
    for (int i = 0; i < SLOTS; i++) {
        struct slot *s = &g_slot[i]; const char *name;
        if (__atomic_load_n(&s->used, __ATOMIC_ACQUIRE) != 2) continue;
        unsigned q = s->seq; name = s->name;
        if (!name || q != s->seen) { s->seen = q; s->cpu = cpu_ms(s->tid); s->at = now; s->said = s->kicks = 0; continue; }
        long used = cpu_ms(s->tid) - s->cpu;
        if (s->cpu >= 0 && used >= HANG_MS && s->kicks < 40) {
            if (!s->kicks++) xrr_log("SAFETY_NET %s hangs: one picture has had %ld ms of the processor, %ld ms ago it began", name, used, now - s->at);
            s->kick = q; syscall(SYS_tgkill, (int)getpid(), s->tid, SIGSEGV);
        } else if (now - s->at >= LATE_MS && !s->said) { s->said = 1; xrr_log("SAFETY_NET %s: one picture takes %ld ms already, it got %ld ms of the processor: late, not hung", name, now - s->at, used); }
    }
}
