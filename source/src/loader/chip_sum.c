/* chip_sum.c -- ExtendRR: how fast does the player's 3D chip multiply small matrices? For live stems. A program of its own, started by hand only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The question: a small model that takes a song apart multiplies 54 x 64 by 64 x 64 numbers about 3,700 times a second, all else left out.
 * Can the GC2000, through the OpenCL library that is on the player anyway, do that? First every result is compared with the processor's own. Then
 * two ways are timed: one number at a time, and four at a time as the chip is built, each with a wait after every sum and after every sixteenth.
 * --info is discovery only: no program, buffer, kernel or enqueue. With an argument it measures repeatedly beside ordinary two-deck playback.
 *
 * It never runs inside the player's program. kernel_look.c, which waits in RAM on a private test stick, starts it when the Tests page asks for it, and
 * ends it from outside after 40 s (72 s for a repeated run beside two songs). Behind everything else (SCHED_IDLE), on the core that does not make the sound. It opens no file of the player but the library, writes
 * only its lines, each before the step it names: if the chip does not answer, the last line says where. That can happen: the maker never used
 * the chip for this, and song pictures and screen may then stand still until power off. So: at home, first with both decks stopped.
 *
 * Built against nothing (tools/asleep_build.sh): the player's C library is from 2011, and a program made with a new one does not start there.
 * Only the known RR 1.08 OpenCL exports in abi/rr108.h are used: an unexpected runtime is refused before the first OpenCL call.
 * Evidence: an ARM mock in the injector VM and static inspection of the extracted 1.08 library. No OpenCL call has run on an RR. */
#include <stddef.h>
#include <stdint.h>
#include "../abi/rr108.h"

/* the player's own C library, by hand: Dl_info is GNU libdl 2.13's usual pair plus symbol name and address */
void *dlopen(const char *, int); void *dlsym(void *, const char *); char *dlerror(void); int dladdr(const void *, void *);
typedef struct { const char *file; void *base; const char *name; void *address; } Dl_info;
int snprintf(char *, size_t, const char *, ...); long syscall(long, ...); int open(const char *, int, ...); long write(int, const void *, size_t); void _exit(int);
void *memcpy(void *, const void *, size_t); void *memset(void *, int, size_t); size_t strlen(const char *); unsigned alarm(unsigned); int nice(int); int main(int, char **);

#ifndef LOOK_FOLDER
#define LOOK_FOLDER "/dev/shm/extendrr/"
#endif
#define OUT LOOK_FOLDER "chip.txt"
enum { M = 54, K = 64, N = 64, NEED = 3702, PART_MS = 1500, MAPS = 100 };      /* NEED: such sums a second, of the model with four parts */
static unsigned g_times = 1, g_run;
#define MILLION_NEEDED 819                                                      /* the same in million single sums */

static int g_out, g_info;
static void say(const char *s) { write(g_out, s, strlen(s)); }
#define SAY(...) do { char t_[300]; snprintf(t_, sizeof t_, __VA_ARGS__); say(t_); } while (0)
static uint32_t us(int clock) { int32_t t[2] = { 0, 0 }; syscall(263, clock, t); return (uint32_t)t[0] * 1000000u + (uint32_t)t[1] / 1000u; }      /* differences only: starts anew after 71 minutes */

/* OpenCL 1.1 on a 32-bit player: things are pointers, bit fields have 64 bits, names of facts 32 */
typedef void *P; typedef uint64_t B; typedef int32_t I; typedef uint32_t U;
static struct {
    I (*GetPlatformIDs)(U, P *, U *); I (*GetDeviceIDs)(P, B, U, P *, U *); I (*GetDeviceInfo)(P, U, size_t, void *, size_t *);
    P (*CreateContext)(const void *, U, const P *, P, P, I *); P (*CreateCommandQueue)(P, P, B, I *); P (*CreateBuffer)(P, B, size_t, void *, I *);
    P (*CreateProgramWithSource)(P, U, const char **, const size_t *, I *); I (*BuildProgram)(P, U, const P *, const char *, P, P); I (*GetProgramBuildInfo)(P, P, U, size_t, void *, size_t *);
    P (*CreateKernel)(P, const char *, I *); I (*SetKernelArg)(P, U, size_t, const void *);
    I (*EnqueueNDRangeKernel)(P, P, U, const size_t *, const size_t *, const size_t *, U, const P *, P *);
    P (*EnqueueMapBuffer)(P, P, U, B, size_t, size_t, U, const P *, P *, I *); I (*EnqueueUnmapMemObject)(P, P, void *, U, const P *, P *); I (*Finish)(P);
    I (*ReleaseMemObject)(P); I (*ReleaseKernel)(P); I (*ReleaseProgram)(P); I (*ReleaseCommandQueue)(P); I (*ReleaseContext)(P);
} cl;
#define CL108(X) X(GetPlatformIDs, clGetPlatformIDs, CL108_PLATFORM) X(GetDeviceIDs, clGetDeviceIDs, CL108_DEVICES) X(GetDeviceInfo, clGetDeviceInfo, CL108_DEVINFO) \
    X(CreateContext, clCreateContext, CL108_CONTEXT) X(CreateCommandQueue, clCreateCommandQueue, CL108_QUEUE) X(CreateBuffer, clCreateBuffer, CL108_BUFFER) \
    X(CreateProgramWithSource, clCreateProgramWithSource, CL108_PROGRAM) X(BuildProgram, clBuildProgram, CL108_BUILD) X(GetProgramBuildInfo, clGetProgramBuildInfo, CL108_BUILDINFO) \
    X(CreateKernel, clCreateKernel, CL108_KERNEL) X(SetKernelArg, clSetKernelArg, CL108_ARG) X(EnqueueNDRangeKernel, clEnqueueNDRangeKernel, CL108_NDRANGE) \
    X(EnqueueMapBuffer, clEnqueueMapBuffer, CL108_MAP) X(EnqueueUnmapMemObject, clEnqueueUnmapMemObject, CL108_UNMAP) X(Finish, clFinish, CL108_FINISH) \
    X(ReleaseMemObject, clReleaseMemObject, CL108_FREEMEM) X(ReleaseKernel, clReleaseKernel, CL108_FREEKERNEL) X(ReleaseProgram, clReleaseProgram, CL108_FREEPROG) \
    X(ReleaseCommandQueue, clReleaseCommandQueue, CL108_FREEQUEUE) X(ReleaseContext, clReleaseContext, CL108_FREECTX)
#define CL_NAME(field, name, off) #name "\0"
#define CL_OFF(field, name, off) off,
static const char NAMES[] = CL108(CL_NAME);
static const U OFFSET[] = { CL108(CL_OFF) };
_Static_assert(sizeof cl == sizeof OFFSET, "one name, offset and pointer for each OpenCL function");
enum { READ = 1, WRITE = 2 };                    /* CL_MAP_ */

static const char SOURCE[] =
"__kernel void one(__global const float *a, __global const float *b, __global float *c) {\n"
"  int x = get_global_id(0), y = get_global_id(1); float s = 0.0f;\n"
"  for (int i = 0; i < 64; i++) s += a[y * 64 + i] * b[i * 64 + x];\n"
"  c[y * 64 + x] = s;\n}\n"
"__kernel void four(__global const float4 *a, __global const float4 *b, __global float4 *c) {\n"
"  int x = get_global_id(0), y = get_global_id(1); float4 s = (float4)(0.0f, 0.0f, 0.0f, 0.0f);\n"
"  for (int i = 0; i < 16; i++) { float4 v = a[y * 16 + i]; int r = i * 64 + x;\n"
"    s += v.x * b[r] + v.y * b[r + 16] + v.z * b[r + 32] + v.w * b[r + 48]; }\n"
"  c[y * 16 + x] = s;\n}\n";

static P g_queue, g_mem[3], g_kernel[2], g_ctx, g_prog; static I g_err; static const size_t BYTES[3] = { M * K * 4, K * N * 4, M * N * 4 };
static float g_a[M * K], g_b[K * N], g_c[M * N], g_got[M * N];
static void gives_back(void)
{
    for (int i = 0; i < 3; i++) if (g_mem[i]) cl.ReleaseMemObject(g_mem[i]);
    for (int i = 0; i < 2; i++) if (g_kernel[i]) cl.ReleaseKernel(g_kernel[i]);
    if (g_prog) cl.ReleaseProgram(g_prog);
    if (g_queue) cl.ReleaseCommandQueue(g_queue);
    if (g_ctx) cl.ReleaseContext(g_ctx);
    g_queue = g_ctx = g_prog = 0; for (int i = 0; i < 3; i++) g_mem[i] = 0; for (int i = 0; i < 2; i++) g_kernel[i] = 0;
}
static int bad(const char *where, I e) { if (e) SAY("CHIP_SUM failed at=\"%s\" error=%d\n", where, (int)e); return e != 0; }
static int moves(int which, float *own, int flags)          /* WRITE: ours into the chip's memory; READ: back */
{
    void *p = cl.EnqueueMapBuffer(g_queue, g_mem[which], 1, flags, 0, BYTES[which], 0, 0, 0, &g_err);
    if (!p || g_err) return bad("map", g_err ? g_err : -12);
    if (flags & WRITE) memcpy(p, own, BYTES[which]); else memcpy(own, p, BYTES[which]);
    return bad("unmap", cl.EnqueueUnmapMemObject(g_queue, g_mem[which], p, 0, 0, 0)) || bad("finish", cl.Finish(g_queue));
}
static int asks(int kernel) { const size_t size[2] = { kernel ? N / 4 : N, M }; return cl.EnqueueNDRangeKernel(g_queue, g_kernel[kernel], 2, 0, size, 0, 0, 0, 0); }
static int right(int kernel)
{
    float most = 0;
    memset(g_got, 0, sizeof g_got);
    if (moves(2, g_got, WRITE) || bad("start", asks(kernel)) || bad("finish", cl.Finish(g_queue)) || moves(2, g_got, READ)) return 0;
    for (int i = 0; i < M * N; i++) { float d = g_got[i] - g_c[i]; if (d < 0) d = -d; if (!(d <= most)) most = d; }
    const int ok = most <= 0.001f;               /* 64 products of numbers up to 1 */
    SAY("CHIP_SUM check kernel=%s right=%s off_by_millionths=%d\n", kernel ? "four" : "one", ok ? "yes" : "NO", most < 1000 ? (int)(most * 1e6f) : -1);
    return ok;
}
static int speed(int kernel, int each)
{
    const uint32_t from = us(1), cpu = us(2); uint32_t went = 0, longest = 0; int n = 0;
    while (went < PART_MS * 1000u) {
        const uint32_t t = us(1);
        for (int i = 0; i < each; i++) if (bad("start", asks(kernel))) return 1;
        if (bad("finish", cl.Finish(g_queue))) return 1;
        const uint32_t now = us(1); n += each; went = now - from; if (now - t > longest) longest = now - t;
    }
    const int sec = (int)((uint64_t)(uint32_t)n * 1000000u / went), million = (int)((uint64_t)(uint32_t)n * (M * K * N) / went);
    SAY("CHIP_SUM speed run=%d kernel=%s wait_after=%d sums_s=%d million_s=%d of_need=%d%% processor=%d%% longest_us=%u\n", g_run, kernel ? "four" : "one", each, sec, million, sec * 100 / NEED, (int)((uint64_t)(us(2) - cpu) * 100 / went), (unsigned)longest);
    return 0;
}
static void fact(P dev, U what, const char *name, int words)
{
    union { char s[160]; uint64_t n; } v; memset(&v, 0, sizeof v);
    if (cl.GetDeviceInfo(dev, what, sizeof v - 1, &v, 0)) return;
    if (words) SAY("CHIP_SUM fact %s=\"%s\"\n", name, v.s); else SAY("CHIP_SUM fact %s=%u\n", name, (unsigned)v.n);
}
static int library(void)
{
    say("CHIP_SUM step library\n");
    P lib = dlopen("libOpenCL.so", 2 /* NOW */);
    if (!lib) { SAY("CHIP_SUM failed at=\"library\" why=\"%.200s\"\n", dlerror()); return 1; }
    P first = dlsym(lib, "clGetPlatformIDs"); Dl_info at; memset(&at, 0, sizeof at);
    if (!first || !dladdr(first, &at) || !at.base) { say("CHIP_SUM failed at=\"the library's place is not known\"\n"); return 1; }
    const char *name = NAMES;
    for (unsigned i = 0; i < sizeof OFFSET / sizeof *OFFSET; i++, name += strlen(name) + 1) {
        P f = dlsym(lib, name);
        if (!f) { SAY("CHIP_SUM refused runtime=\"%s is not in the library\"\n", name); return 1; }
        if (f != (char *)at.base + OFFSET[i]) { SAY("CHIP_SUM refused runtime=\"%s is at offset %u, not %u\"\n", name, (unsigned)((char *)f - (char *)at.base), OFFSET[i]); return 1; }
        memcpy((char *)&cl + i * sizeof f, &f, sizeof f);
    }
    say("CHIP_SUM runtime=RR_1.08_known\n");
    return 0;
}
static int all_of_it(void)
{
    P platform = 0, dev = 0; U n = 0; const char *src = SOURCE; const size_t len = sizeof SOURCE - 1;
    if (library()) return 1;
    say("CHIP_SUM step chip\n");
    if (bad("platform", cl.GetPlatformIDs(1, &platform, &n)) || bad("no platform", n ? 0 : -1) || bad("device", cl.GetDeviceIDs(platform, 4 /* GPU */, 1, &dev, &n)) || bad("no chip", n ? 0 : -1)) return 1;
    fact(dev, 0x102b, "name", 1); fact(dev, 0x102f, "version", 1); fact(dev, 0x102d, "driver", 1); fact(dev, 0x1002, "units", 0); fact(dev, 0x100c, "mhz", 0); fact(dev, 0x1004, "most_in_a_group", 0);
    fact(dev, 0x101f, "memory", 0); fact(dev, 0x1010, "largest_piece", 0); fact(dev, 0x1023, "own_memory", 0); fact(dev, 0x101e, "cache", 0);
    say("CHIP_SUM step context\n");
    g_ctx = cl.CreateContext(0, 1, &dev, 0, 0, &g_err); if (!g_ctx || g_err) return bad("context", g_err ? g_err : -1);
    g_queue = cl.CreateCommandQueue(g_ctx, dev, 0, &g_err); if (!g_queue || g_err) return bad("queue", g_err ? g_err : -1);
    if (g_info) { gives_back(); say("CHIP_SUM info_only=yes no_kernel=yes\n"); return 0; }
    say("CHIP_SUM step build\n"); const uint32_t t0 = us(1);
    g_prog = cl.CreateProgramWithSource(g_ctx, 1, &src, &len, &g_err); if (!g_prog || g_err) return bad("program", g_err ? g_err : -1);
    if ((g_err = cl.BuildProgram(g_prog, 1, &dev, "", 0, 0))) {
        static char why[2000] = ""; const I e = g_err; cl.GetProgramBuildInfo(g_prog, dev, 0x1183, sizeof why - 1, why, 0);
        for (char *c = why; *c; c++) if (*c == '\n' || *c == '"') *c = ' ';
        SAY("CHIP_SUM failed at=\"build\" error=%d why=\"%.200s\"\n", (int)e, why); return 1;
    }
    SAY("CHIP_SUM built run=%d ms=%u\n", g_run, (unsigned)((us(1) - t0) / 1000));
    for (int i = 0; i < 2; i++) {
        g_kernel[i] = cl.CreateKernel(g_prog, i ? "four" : "one", &g_err); if (!g_kernel[i] || g_err) return bad("kernel", g_err ? g_err : -1);
        for (U k = 0; k < 3; k++) {
            if (!i) { g_mem[k] = cl.CreateBuffer(g_ctx, 1 | 1 << 4 /* read and write, memory that both reach */, BYTES[k], 0, &g_err); if (!g_mem[k] || g_err) return bad("memory", g_err ? g_err : -1); }
            if (bad("argument", cl.SetKernelArg(g_kernel[i], k, sizeof(P), &g_mem[k]))) return 1;
        }
    }
    uint32_t r = 11;
    for (int i = 0; i < M * K; i++) { r = r * 1664525u + 1013904223u; g_a[i] = (float)((int)(r >> 8 & 65535) - 32768) / 32768.0f; }
    for (int i = 0; i < K * N; i++) { r = r * 1664525u + 1013904223u; g_b[i] = (float)((int)(r >> 8 & 65535) - 32768) / 32768.0f; }
    for (int y = 0; y < M; y++) for (int x = 0; x < N; x++) { float s = 0; for (int i = 0; i < K; i++) s += g_a[y * K + i] * g_b[i * N + x]; g_c[y * N + x] = s; }
    say("CHIP_SUM step check\n");
    if (moves(0, g_a, WRITE) || moves(1, g_b, WRITE)) return 1;
    int good = 0;
    for (int i = 0; i < 2; i++) if (right(i)) good |= 1 << i;
    if (good != 3) { say("CHIP_SUM failed at=\"the results are wrong\"\n"); return 1; }       /* no speed number while either kernel is wrong */
    say("CHIP_SUM step speed\n");
    for (int i = 0; i < 2; i++) if (speed(i, 1) || speed(i, 16)) return 1;
    const uint32_t t1 = us(1);
    for (int i = 0; i < MAPS; i++) if (moves(2, g_got, READ)) return 1;
    SAY("CHIP_SUM reading_back run=%d bytes=%u us=%u\n", g_run, (unsigned)BYTES[2], (unsigned)((us(1) - t1) / MAPS));
    const int last = right(1);                   /* still right after all that */
    gives_back();
    return !last;
}
int main(int argc, char **argv)
{
    const int zero = 0;
    g_out = open(OUT, 01 | 02000 | 02000000 /* write, at the end, not for a child */);
    if (g_out < 0) return 2;
    if (argc == 2 && argv[1][0] == '-' && argv[1][1] == '-' && argv[1][2] == 'i' && argv[1][3] == 'n' && argv[1][4] == 'f' && argv[1][5] == 'o' && !argv[1][6]) g_info = 1;
    else if (argc == 2 && argv[1][0] >= '1' && argv[1][0] <= '4' && !argv[1][1]) g_times = (unsigned)(argv[1][0] - '0');
    else if (argc != 1) { say("CHIP_SUM failed at=\"usage: chip_sum [--info | number of runs 1..4]\"\n"); return 2; }
    if (g_info && g_times != 1) return 2;
    const long affinity = 1;                    /* CPU0, the core without the sound: the A9 has cores 0 and 1 */
    alarm(g_times == 1 ? 38 : 68); nice(19);
    if (syscall(156, 0, 5 /* SCHED_IDLE */, &zero) || syscall(241, 0, sizeof affinity, &affinity)) { say("CHIP_SUM failed at=\"it cannot be put behind the player\"\n"); return 3; }
    if (g_info) return all_of_it();
    for (unsigned i = 0; i < g_times; i++) { g_run = i + 1; if (all_of_it()) return 1; }
    return 0;
}
