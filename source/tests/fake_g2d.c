/* fake_g2d.c -- ExtendRR tests: see fake_g2d.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include "fake_g2d.h"
#define FG_API __attribute__((visibility("hidden")))
struct fg_surface { int32_t format, planes[3], left, top, right, bottom, stride, width, height, blend, alpha, colour, turn; };
struct fg_buf { void *handle, *at; int32_t chip, size; };
__attribute__((visibility("default"))) struct fake_g2d fake_g2d;
enum { SLOTS = 8, SLOT = 0x110000, BASE = 0x10000000 };
static uint8_t mem[SLOTS][SLOT] __attribute__((aligned(4096)));
static struct fg_buf buf[SLOTS]; static int used[SLOTS];
static struct { int in, owes; pthread_t of; } H[2]; static int owed_us;
/* The real chip asks nobody before it reads and writes, and no race checker sees it: neither does it here */
#ifdef __SANITIZE_THREAD__
__attribute__((no_sanitize("thread"))) static void chip_row(void *to, const void *from, size_t dots) { volatile uint16_t *o = to; const volatile uint16_t *i = from; while (dots--) *o++ = *i++; }
#else
static void chip_row(void *to, const void *from, size_t dots) { memcpy(to, from, dots * 2); }
#endif
static uint32_t plane_at, plane_bytes; static uint8_t *plane;
__attribute__((visibility("default"))) void fake_g2d_plane(unsigned at, unsigned bytes, void *m) { plane_at = at; plane_bytes = bytes; plane = m; }
#define ADD(f, v) (fake_g2d.f += (v))            /* they are atomic */

static void call(void *h)                        /* every call comes by here */
{
    ADD(calls, 1);
    if (fake_g2d.hung) ADD(later, 1);
    if (h && !pthread_equal(H[(int)(intptr_t)h - 1].of, pthread_self())) ADD(foreign, 1);
}
static uint8_t *lies(const struct fg_surface *s, int bytes)         /* where the picture begins; it must lie in the memory of one slot */
{
    if (plane && (uint32_t)s->planes[0] >= plane_at && (uint32_t)s->planes[0] - plane_at < plane_bytes) {
        const uint32_t in = (uint32_t)s->planes[0] - plane_at;
        if (s->left < 0 || s->top < 0 || s->right > s->stride || in + (uint32_t)(s->stride * s->bottom * bytes) > plane_bytes) { ADD(outside, 1); return NULL; }
        return plane + in;
    }
    const int32_t from = s->planes[0] - BASE; const int k = from / SLOT;
    if (from < 0 || k >= SLOTS || !used[k] || s->left < 0 || s->top < 0 || s->right > s->width || s->bottom > s->height || s->right > s->stride || from - k * SLOT + s->stride * s->bottom * bytes > buf[k].size) { ADD(outside, 1); return NULL; }
    return mem[k] + (from - k * SLOT);
}
FG_API int fake_open(void **h)
{
    call(NULL); if (fake_g2d.how == FG_NOT_OPEN) return -1;
    for (int i = 0; i < 2; i++) if (!__atomic_exchange_n(&H[i].in, 1, __ATOMIC_SEQ_CST)) { H[i].of = pthread_self(); H[i].owes = 0; *h = (void *)(intptr_t)(i + 1); ADD(opens, 1); return 0; }
    return -1;
}
FG_API int fake_close(void *h) { call(h); __atomic_store_n(&H[(int)(intptr_t)h - 1].in, 0, __ATOMIC_SEQ_CST); ADD(closes, 1); return 0; }
FG_API int fake_make_current(void *h, int part) { call(h); return part ? -1 : 0; }
FG_API struct fg_buf *fake_alloc(int bytes, int cached)
{
    (void)cached; call(NULL);
    if (fake_g2d.how == FG_NO_MEMORY && fake_g2d.allocs - fake_g2d.frees >= fake_g2d.after) return NULL;
    for (int i = 0; bytes <= SLOT && i < SLOTS; i++) if (!__atomic_exchange_n(&used[i], 1, __ATOMIC_SEQ_CST)) {
        buf[i] = (struct fg_buf){ NULL, mem[i], BASE + i * SLOT, bytes }; ADD(allocs, 1);
        const int held = ADD(held, bytes); if (held > fake_g2d.most) fake_g2d.most = held;
        return &buf[i];
    }
    return NULL;
}
FG_API int fake_free(struct fg_buf *b) { call(NULL); ADD(held, -b->size); ADD(frees, 1); __atomic_store_n(&used[b - buf], 0, __ATOMIC_SEQ_CST); return 0; }
FG_API int fake_cache_op(struct fg_buf *b, int what) { (void)b; call(NULL); __sync_synchronize(); return what == 1 ? 0 : -1; }
static uint32_t all_dots(const struct fg_surface *s) { return (uint32_t)((s->right - s->left) * (s->bottom - s->top)); }
static struct { struct fg_surface f, t; int from, to; } owed[2];      /* rows that are still to be copied, one picture for each handle */
static void land(int me)
{
    const int from = owed[me].from, to = owed[me].to, w = owed[me].t.right; owed[me].from = owed[me].to = 0;
    if (to <= from) return;
    const uint8_t *f = lies(&owed[me].f, 2); uint8_t *t = lies(&owed[me].t, 2);
    for (int y = from; f && t && y < to; y++) chip_row(t + y * owed[me].t.stride * 2, f + y * owed[me].f.stride * 2, (size_t)w);
}
FG_API int fake_blit(void *h, struct fg_surface *f, struct fg_surface *t)
{
    const int fb = f->format ? 4 : 2, w = t->right - t->left, tall = t->bottom - t->top, fw = f->right - f->left, fh = f->bottom - f->top;
    call(h); const uint8_t *from = lies(f, fb); uint8_t *to = lies(t, 2);
    if (!from || !to || w <= 0 || tall <= 0 || t->format || fake_g2d.how == FG_REFUSES) return -1;
    int whole = tall;
    if ((fake_g2d.how == FG_LATE || fake_g2d.how == FG_HALF || fake_g2d.how == FG_NO_END) && fake_g2d.after <= 0 && fb == 2 && fw == w && f->top == t->top && !f->left && !t->left) {
        const int me = (int)(intptr_t)h - 1; whole = fake_g2d.how == FG_HALF ? tall / 2 : 0; owed[me].f = *f; owed[me].t = *t; owed[me].from = t->top + whole; owed[me].to = t->bottom;
    }
    for (int y = 0; y < whole; y++) {
        const uint8_t *r = from + ((f->top + y * fh / tall) * f->stride + f->left) * fb; uint16_t *o = (uint16_t *)(void *)to + (t->top + y) * t->stride + t->left;
        if (fb == 2 && fw == w) { chip_row(o, r, (size_t)w); continue; }
        for (int x = 0; x < w; x++) { const uint8_t *p = r + x * fw / w * fb; o[x] = fb == 2 ? *(const uint16_t *)(const void *)p : (uint16_t)((p[0] >> 3) << 11 | (p[1] >> 2) << 5 | p[2] >> 3); }
    }
    if (fake_g2d.how == FG_WRONG && t->right == 800) ((uint16_t *)(void *)to)[(t->bottom - 1) * t->stride + t->right - 30] ^= 0x0841;      /* one dot, a little: 30 from the edge, inside a square */
    if (fake_g2d.how == FG_SPILLS && (t->bottom == 480 || t->height == 480)) ((uint16_t *)(void *)to)[480 * t->stride + 5] = 1;
    H[(int)(intptr_t)h - 1].owes = 1; __atomic_add_fetch(&owed_us, (int)((uint64_t)all_dots(t) * 120000 / (800 * 480)), __ATOMIC_SEQ_CST);
    return 0;
}
FG_API int fake_clear(void *h, struct fg_surface *t)
{
    call(h); uint8_t *to = lies(t, 2); const uint32_t c = (uint32_t)t->colour; const uint16_t v = (uint16_t)((c & 0xf8) << 8 | (c >> 5 & 0x7e0) | (c >> 19 & 31));
    if (!to || fake_g2d.how == FG_REFUSES) return -1;
    for (int y = t->top; y < t->bottom; y++) for (int x = t->left; x < t->right; x++) ((uint16_t *)(void *)to)[y * t->stride + x] = v;
    return 0;
}
FG_API int fake_finish(void *h)
{
    call(h); const int me = (int)(intptr_t)h - 1, owed = __atomic_exchange_n(&owed_us, 0, __ATOMIC_SEQ_CST), how = fake_g2d.how;
    if (how == FG_SLOW) usleep((unsigned)owed);
    if ((how == FG_HANGS || (how == FG_HANGS_COVERS && me == 1)) && ADD(after, -1) < 0) { ADD(hung, 1); while (!fake_g2d.let_go) usleep(5000); }
    if ((how == FG_LATE || how == FG_HALF) && ADD(after, -1) < 0) { ADD(hung, 1); while (!fake_g2d.let_go) usleep(1000); land(me); ADD(landed, 1); }
    if (how == FG_NO_END && ADD(after, -1) < 0) { ADD(hung, 1); return -1; }
    return 0;
}
