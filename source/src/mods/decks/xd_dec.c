/* xd_dec.c -- ExtendRR, extra decks: a song file in memory to sound. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MP3 with the player's own decoder (libmpg123 1.13.3, which it links itself), set up as the player does it, so the
 * samples are the same as the real deck's. It is fed exactly one frame after the other from a table of all frames, made
 * while the file comes in; so a jump is a look into the table and 20 frames of run-up, as the player's own jump.
 * FLAC with dr_flac, which ExtendRR has already. OpenDeck's Growing source is
 * the model: the decoder worker waits for bytes that have not arrived, so a
 * short read can never masquerade as EOF. The reader publishes its byte count
 * and cancellation separately. No audio
 * thread comes here, and decks 1 and 2 keep their I/O priority. Evidence: host
 * tests L1 to L7 with files grown in pieces; XDJ-RR timing is unconfirmed.
 * WAV and AIFF: 16, 24, 32 bit and 32 bit float.
 * AAC in .m4a and .mp4 with the player's own decoder (../../platform/aac.h). Its table may stand at the end of the file: then the song begins when all of it is here.
 * A file at 48 kHz comes out of here as it is; the extra decks read it through xd_rate.c, which brings it to 44100.
 */
#include "xd_int.h"
#include "../../platform/peek.h"
#include <arm_neon.h>
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
#include "../../../third_party/dr_libs/dr_flac.h"          /* implementation: dr_flac_impl.c */

#define RUN_UP 20u

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t le32(const uint8_t *p) { return be32((const uint8_t[4]){ p[3], p[2], p[1], p[0] }); }
static uint32_t got(const struct xd_dec *d) { return __atomic_load_n(d->got, __ATOMIC_ACQUIRE); }

/* ---------------------------------- MP3 ---------------------------------- */
typedef int   (*fn_init)(void);
typedef void *(*fn_new)(const char *, int *);
typedef int   (*fn_param)(void *, int, long, double);
typedef int   (*fn_h)(void *);
typedef int   (*fn_format)(void *, long, int, int);
typedef int   (*fn_feed)(void *, const uint8_t *, size_t);
typedef int   (*fn_decode)(void *, int64_t *, uint8_t **, size_t *);
#define MPG_NEW_FORMAT (-11)
#define MPG_NEED_MORE  (-10)

int xd_mp3_known(void)
{
    static const uint32_t C[][2] = { XD_MP3_CODE };
    static volatile int known;                   /* 1 yes, -1 no */
    if (!known) {
        int ok = 1;
        for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { uint32_t w = 0; if (rrp_peek_word(C[i][0], &w) || w != C[i][1]) ok = 0; }
        known = ok ? 1 : -1;
    }
    return known > 0;
}
/* A layer III header -> the frame's bytes, 0 = it is none. "Free format" has no length in it: none. */
static uint32_t mp3_head(uint32_t h, uint32_t *rate, int *spf)
{
    static const uint16_t BR1[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 }, BR2[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
    static const uint16_t RATE[4] = { 44100, 48000, 32000, 0 };
    int ver = h >> 19 & 3, r = h >> 10 & 3, b = h >> 12 & 15;              /* ver 3 = MPEG 1, 2 = MPEG 2, 0 = MPEG 2.5 */
    if (h >> 21 != 0x7ff || ver == 1 || (h >> 17 & 3) != 1 || r == 3 || !b || b == 15) return 0;
    *rate = RATE[r] >> (ver == 3 ? 0 : ver == 2 ? 1 : 2); *spf = ver == 3 ? 1152 : 576;
    return (uint32_t)(*spf / 8) * (ver == 3 ? BR1[b] : BR2[b]) * 1000 / *rate + (h >> 9 & 1);
}
#define SAME 0xfffe0c00u                         /* what all frames of a song have in common: version, layer, rate */
static uint32_t tag_size(const uint8_t *p) { return !memcmp(p, "ID3", 3) ? 10u + ((uint32_t)(p[6] & 127) << 21 | (uint32_t)(p[7] & 127) << 14 | (uint32_t)(p[8] & 127) << 7 | (p[9] & 127)) + (p[5] & 16 ? 10 : 0) : 0; }
/* The first frame of most files holds no sound but the encoder's table; libmpg123 leaves it out, by this rule */
static int mp3_info(const uint8_t *f, uint32_t len, uint32_t h)
{
    int lsf = (h >> 19 & 3) != 3, side = (h >> 6 & 3) == 3 ? (lsf ? 9 : 17) : lsf ? 17 : 32;
    if (len < 120u + (unsigned)side) return 0;
    for (int i = 2; i < side; i++) if (f[4 + i]) return 0;
    return !memcmp(f + 4 + side, "Info", 4) || !memcmp(f + 4 + side, "Xing", 4);
}
/* Goes on through the file from d->scan as far as it is here */
static void mp3_scan(struct xd_dec *d)
{
    uint32_t end = got(d), all = end == d->size, n = d->nat, rate; int spf;
    while (d->scan + 4 <= end && n < d->room) {
        uint32_t h = be32(d->p + d->scan), len = d->head && ((h ^ d->head) & SAME) ? 0 : mp3_head(h, &rate, &spf), next = d->scan + len;
        if (len && next > end) break;                        /* the rest of it is not here; at the file's end it was cut off */
        if (len && !d->head) {                               /* the first one: another has to follow it */
            if (next + 4 > end && !all) break;
            if (next + 4 > end || ((be32(d->p + next) ^ h) & SAME)) len = 0;
        }
        if (!len) { d->scan++; continue; }
        if (!d->head) { d->head = h; d->rate = rate; d->spf = spf; if (mp3_info(d->p + d->scan, len, h)) { d->scan = next; continue; } }
        d->at[n++] = d->scan; d->scan = next;
    }
    __atomic_store_n(&d->nat, n, __ATOMIC_RELEASE);
    __atomic_store_n(&d->frames, n * (uint32_t)d->spf, __ATOMIC_RELEASE);
    if (all) __atomic_store_n(&d->whole, 1, __ATOMIC_RELEASE);
}
static int mp3_open(struct xd_dec *d)
{
    int err = 0;
    if (!xd_mp3_known()) return XD_W_FORMAT;
    d->room = d->size / 96 + 16;                             /* the shortest frame there is: 32 kbit/s at 48 kHz; only pages in use take memory */
    d->at = mmap(NULL, d->room * sizeof *d->at, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (d->at == MAP_FAILED) { d->at = NULL; return XD_W_MEMORY; }
    d->scan = tag_size(d->p);
    mp3_scan(d);
    if (!d->nat) return d->whole || d->scan > tag_size(d->p) + 262144 ? XD_W_FORMAT : XD_W_BUSY;
    if (d->rate != 44100 && d->rate != 48000) return XD_W_FORMAT;
    CALL(fn_init, PLT_MPG_INIT)();
    void *h = CALL(fn_new, PLT_MPG_NEW)(NULL, &err);
    if (!h) return XD_W_MEMORY;
    d->lib = h;
    if (CALL(fn_param, PLT_MPG_PARAM)(h, 1, 768 | 32, 0) || CALL(fn_param, PLT_MPG_PARAM)(h, 15, -1, 0) ||      /* the player's flags, and quiet; look on without end */
        CALL(fn_h, PLT_MPG_FORMAT0)(h) || CALL(fn_format, PLT_MPG_FORMAT)(h, (long)d->rate, 2, 0xd0)) return XD_W_FORMAT;       /* stereo, also for mono; signed 16 bit */
    d->next = d->held = UINT32_MAX;
    return XD_OK;
}
static int mp3_frame(struct xd_dec *d, uint32_t k)           /* frame k into pcm: 1 = it is there */
{
    if (d->held == k) return 1;
    if (d->next > k || k - d->next > RUN_UP) {
        if (CALL(fn_h, PLT_MPG_OPEN_FEED)(d->lib)) return XD_BROKEN;
        d->fed = d->next = k > RUN_UP ? k - RUN_UP : 0;
    }
    uint32_t n = __atomic_load_n(&d->nat, __ATOMIC_ACQUIRE);
    size_t want = (size_t)d->spf * 4;
    for (int turns = 0; turns < 200; turns++) {
        int64_t num = 0; uint8_t *au = NULL; size_t by = 0;
        int rc = CALL(fn_decode, PLT_MPG_DECODE)(d->lib, &num, &au, &by);
        if (rc == MPG_NEW_FORMAT) continue;
        if (rc == MPG_NEED_MORE) {
            uint32_t rate; int spf;
            if (d->fed >= n) {
                if (!d->whole) return XD_NOT_YET;
                memset(d->pcm, 0, want); d->held = k; return 1;          /* the last frame stays inside the decoder */
            }
            const uint8_t *f = d->p + d->at[d->fed];
            if (CALL(fn_feed, PLT_MPG_FEED)(d->lib, f, mp3_head(be32(f), &rate, &spf))) return XD_BROKEN;
            d->fed++;
            continue;
        }
        if (rc != 0) { d->next = UINT32_MAX; memset(d->pcm, 0, want); d->held = k; return 1; }          /* a damaged frame: silence, and a new start after it */
        uint32_t f = d->next++;
        if (f != k) continue;
        if (by < want || !au) { memset(d->pcm, 0, want); if (au) memcpy(d->pcm, au, by); } else memcpy(d->pcm, au, want);
        d->held = k;
        return 1;
    }
    return XD_BROKEN;
}
static void s16_f2(xd_f2 *o, const int16_t *s, int n)
{
    int i = 0;
    for (; i + 4 <= n; i += 4) {
        int16x8_t v = vld1q_s16(s + 2 * i);
        vst1q_f32(&o[i].l, vcvtq_n_f32_s32(vmovl_s16(vget_low_s16(v)), 15)); vst1q_f32(&o[i + 2].l, vcvtq_n_f32_s32(vmovl_s16(vget_high_s16(v)), 15));
    }
    for (; i < n; i++) o[i] = (xd_f2){ s[2 * i] / 32768.f, s[2 * i + 1] / 32768.f };
}
static int mp3_read(struct xd_dec *d, uint32_t from, xd_f2 *out, int n)
{
    uint32_t k = from / (uint32_t)d->spf, in = from % (uint32_t)d->spf;
    if (k >= __atomic_load_n(&d->nat, __ATOMIC_ACQUIRE)) return d->whole ? 0 : XD_NOT_YET;
    int rc = mp3_frame(d, k);
    if (rc < 0) return rc;
    if (n > d->spf - (int)in) n = d->spf - (int)in;
    s16_f2(out, d->pcm + 2 * in, n);
    return n;
}

/* ---------------------------------- FLAC --------------------------------- */
/* Only the decoder thread calls dr_flac. The reader owns file I/O. */
void xd_dec_end(struct xd_deck *k)
{
    __atomic_store_n(&k->feed.stop, 1, __ATOMIC_RELEASE);
}

/* The two decks share a decoder worker. A slow stick must give the other
 * deck a turn, even if no further progress notification ever arrives. */
static int fl_wait(struct xd_dec *d, uint32_t at)
{
    if (at <= got(d)) return 1;
    if (!d->feed || __atomic_load_n(&d->feed->stop, __ATOMIC_ACQUIRE)) return 0;
    usleep(2000);
    if (at <= got(d)) return 1;
    d->fl_need = at;
    return 0;
}
static size_t fl_read(void *u, void *b, size_t n)
{
    struct xd_dec *d = u;
    if (d->pos >= d->size) return 0;                    /* real EOF: never wait here */
    if (n > d->size - d->pos) n = d->size - d->pos;
    if (!fl_wait(d, d->pos + (uint32_t)n)) return 0;
    memcpy(b, d->p + d->pos, n); d->pos += (uint32_t)n;
    return n;
}
static drflac_bool32 fl_seek(void *u, int off, drflac_seek_origin o)
{
    struct xd_dec *d = u; int64_t to = (int64_t)off + (o == DRFLAC_SEEK_CUR ? (int64_t)d->pos : o == DRFLAC_SEEK_END ? (int64_t)d->size : 0);
    if (to < 0 || to > d->size) return 0;
    d->pos = (uint32_t)to;
    return 1;
}
static drflac_bool32 fl_tell(void *u, drflac_int64 *at) { *at = ((struct xd_dec *)u)->pos; return 1; }
static int flac_open(struct xd_dec *d)
{
    if (!d->feed && got(d) < d->size) return XD_W_BUSY;
    d->fl_need = 0;
    d->pos = 0;
    /* Metadata is read by dr_flac itself through fl_read; a picture or comment
     * may follow STREAMINFO, so no local first-block scan is needed. */
    drflac *f = drflac_open(fl_read, fl_seek, fl_tell, d, NULL);
    if (d->fl_need) {
        if (f) drflac_close(f);
        return XD_W_BUSY;
    }
    if (!f) return got(d) < d->size && !(d->feed && __atomic_load_n(&d->feed->stop, __ATOMIC_ACQUIRE)) ? XD_W_BUSY : XD_W_FORMAT;
    d->lib = f; d->rate = f->sampleRate; d->ch = f->channels; d->frames = (uint32_t)f->totalPCMFrameCount;
    d->whole = got(d) >= d->size;
    return (d->rate != 44100 && d->rate != 48000) || d->ch > 2 || !d->frames ? XD_W_FORMAT : XD_OK;
}
static int flac_read(struct xd_dec *d, uint32_t from, xd_f2 *out, int n)
{
    if (from >= d->frames) return 0;
    /* Only opt-in streaming reopens after a short callback. A cancelled or
     * failed source cannot supply its suffix, so it ends here instead of
     * reopening on every later read. */
    if (d->fl_need && !d->feed) return XD_BROKEN;
    if (d->fl_need) {
        if (__atomic_load_n(&d->feed->stop, __ATOMIC_ACQUIRE)) return XD_BROKEN;
        if (got(d) < d->fl_need) return XD_NOT_YET;
        if (d->lib) drflac_close(d->lib);
        d->lib = NULL;
        int rc = flac_open(d);
        if (rc != XD_OK) return rc == XD_W_BUSY ? XD_NOT_YET : XD_BROKEN;
        d->flac_at = UINT32_MAX;
    }
    if (from != d->flac_at) {
        if (!drflac_seek_to_pcm_frame(d->lib, from)) return d->fl_need ? XD_NOT_YET : XD_BROKEN;
        if (d->fl_need) return XD_NOT_YET;
        d->flac_at = from;
    }
    int k = (int)drflac_read_pcm_frames_f32(d->lib, (drflac_uint64)n, &out[0].l);
    if (k <= 0) return d->fl_need ? XD_NOT_YET : 0;
    d->flac_at += (uint32_t)k;
    if (d->ch == 1) for (int i = k - 1; i >= 0; i--) { float v = (&out[0].l)[i]; out[i] = (xd_f2){ v, v }; }
    return k;
}

/* -------------------------------- WAV, AIFF ------------------------------ */
static int pcm_open(struct xd_dec *d)            /* the chunks before the sound: in the first piece, or in the whole file */
{
    uint32_t g = got(d), at = 12, frames = 0, bytes = 0; int aiff = d->p[0] == 'F', kind = 0;
    d->big = aiff;
    while (at + 8 <= g) {
        const uint8_t *c = d->p + at; uint32_t len = aiff ? be32(c + 4) : le32(c + 4);
        if (!aiff && !memcmp(c, "fmt ", 4) && at + 24 <= g) {
            kind = c[8] | c[9] << 8; d->ch = c[10]; d->rate = le32(c + 12); d->bits = c[22];
            if (kind == 0xfffe && len >= 26 && at + 34 <= g) kind = c[32] | c[33] << 8;
        } else if (aiff && !memcmp(c, "COMM", 4) && at + 26 <= g) {
            uint32_t e = (uint32_t)(c[16] & 127) << 8 | c[17], m = be32(c + 18);         /* 80 bit float */
            kind = 1; d->ch = c[9]; frames = be32(c + 10); d->bits = c[15]; d->rate = e >= 16383 && e < 16383 + 32 ? m >> (31 - (e - 16383)) : 0;
            if (!memcmp(d->p + 8, "AIFC", 4) && len >= 22 && at + 30 <= g) { if (!memcmp(c + 26, "sowt", 4)) d->big = 0; else if (memcmp(c + 26, "NONE", 4)) return XD_W_FORMAT; }
        } else if (!memcmp(c, aiff ? "SSND" : "data", 4)) {
            d->data = at + 8 + (aiff ? 8 + (at + 12 <= g ? be32(c + 8) : 0) : 0);
            bytes = d->size - (d->data < d->size ? d->data : d->size); if (len < bytes) bytes = len;
            break;
        }
        if (len > d->size) return XD_W_FORMAT;
        at += 8 + len + (len & 1);
    }
    if (!bytes) return g < d->size ? XD_W_BUSY : XD_W_FORMAT;
    d->flt = kind == 3;
    if ((kind != 1 && kind != 3) || d->ch < 1 || d->ch > 2 || (d->rate != 44100 && d->rate != 48000) || (d->bits != 16 && d->bits != 24 && d->bits != 32) || (d->flt && d->bits != 32)) return XD_W_FORMAT;
    bytes /= (uint32_t)(d->ch * d->bits / 8);
    d->frames = frames && frames < bytes ? frames : bytes; d->whole = 1;
    return XD_OK;
}
static float pcm_one(const struct xd_dec *d, const uint8_t *s)
{
    uint32_t v = 0; int by = d->bits / 8;
    for (int i = 0; i < by; i++) v = v << 8 | s[d->big ? i : by - 1 - i];
    if (d->flt) { float f; memcpy(&f, &v, 4); return f >= -4.f && f <= 4.f ? f : f > 4.f ? 4.f : f < -4.f ? -4.f : 0.f; }     /* one number that is none would stay in every filter after it */
    return (float)(int32_t)(v << (32 - d->bits)) * (1.f / 2147483648.f);
}
static int pcm_read(struct xd_dec *d, uint32_t from, xd_f2 *out, int n)
{
    int by = d->bits / 8, one = by * d->ch;
    if (from >= d->frames) return 0;
    if ((uint32_t)n > d->frames - from) n = (int)(d->frames - from);
    const uint8_t *s = d->p + d->data + from * (uint32_t)one;
    if (s + n * one > d->p + got(d)) return XD_NOT_YET;
    for (int i = 0; i < n; i++, s += one) { out[i].l = pcm_one(d, s); out[i].r = d->ch == 2 ? pcm_one(d, s + by) : out[i].l; }
    return n;
}

/* ----------------------------------- AAC --------------------------------- */
static const uint8_t *aac_bytes(void *who, uint32_t at, uint32_t want) { const struct xd_dec *d = who; return at + want <= got(d) ? d->p + at : NULL; }
static int m4a_open(struct xd_dec *d)
{
    const int rc = mp4_open(&d->mp4, d->size, aac_bytes, d);
    if (rc != MP4_OK) return rc == MP4_WAIT ? XD_W_BUSY : rc == MP4_NO_MEMORY ? XD_W_MEMORY : XD_W_FORMAT;
    if (aac_open(&d->aac, d->mp4.rate, d->mp4.ch)) return XD_W_FORMAT;
    d->rate = d->mp4.rate; d->ch = d->mp4.ch; d->frames = d->mp4.n * AAC_FRAME; d->whole = 1;
    return XD_OK;
}
static int m4a_read(struct xd_dec *d, uint32_t from, xd_f2 *out, int n)
{
    const uint32_t k = from / AAC_FRAME, in = from % AAC_FRAME;
    if (k >= d->mp4.n) return 0;
    if (d->held != k) {
        d->held = UINT32_MAX;
        if (aac_read(&d->aac, &d->mp4, k, aac_bytes, d, d->pcm)) return got(d) < d->size ? XD_NOT_YET : XD_BROKEN;
        d->held = k;
    }
    if (n > AAC_FRAME - (int)in) n = AAC_FRAME - (int)in;
    s16_f2(out, d->pcm + 2 * in, n);
    return n;
}

/* ----------------------------------- all --------------------------------- */
int xd_dec_open(struct xd_dec *d, const uint8_t *p, uint32_t size, const volatile uint32_t *g)
{
    struct xd_feed *feed = d->feed;                  /* the deck's fixed channel survives its decoder */
    memset(d, 0, sizeof *d);
    d->feed = feed; d->p = p; d->size = size; d->got = g; d->flac_at = UINT32_MAX; d->held = d->next = UINT32_MAX;
    uint32_t have = got(d), tag;
    int why;
    if (have < 64 || ((tag = tag_size(p)) + 64 > have && tag + 64 < size)) why = XD_W_BUSY;
    else if (tag + 64 >= size) why = XD_W_FORMAT;
    else if (!memcmp(p + tag, "fLaC", 4)) { d->kind = XD_FMT_FLAC; d->pos = 0; why = flac_open(d); }
    else if ((!memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WAVE", 4)) || (!memcmp(p, "FORM", 4) && !memcmp(p + 8, "AIF", 3))) { d->kind = XD_FMT_PCM; why = pcm_open(d); }
    else if (!memcmp(p + 4, "ftyp", 4)) { d->kind = XD_FMT_AAC; why = m4a_open(d); }
    else { d->kind = XD_FMT_MP3; why = mp3_open(d); }
    if (why != XD_OK) xd_dec_close(d);
    return why;
}
const char *xd_dec_format(const struct xd_dec *d) { static const char *const NAME[] = { "no song", "MP3", "FLAC", "WAV or AIFF", "AAC" }; return NAME[d->kind]; }
void xd_dec_scan(struct xd_dec *d)
{
    if (d->kind == XD_FMT_MP3 && !d->whole) mp3_scan(d);
    else if (d->kind == XD_FMT_FLAC && got(d) >= d->size) __atomic_store_n(&d->whole, 1, __ATOMIC_RELEASE);
}
int xd_dec_read(struct xd_dec *d, uint32_t from, xd_f2 *out, int n)
{
    return d->kind == XD_FMT_MP3 ? mp3_read(d, from, out, n) : d->kind == XD_FMT_FLAC ? flac_read(d, from, out, n) : d->kind == XD_FMT_PCM ? pcm_read(d, from, out, n) : d->kind == XD_FMT_AAC ? m4a_read(d, from, out, n) : XD_BROKEN;
}
void xd_dec_close(struct xd_dec *d)
{
    if (d->kind == XD_FMT_MP3 && d->lib) CALL(void (*)(void *), PLT_MPG_DELETE)(d->lib);
    if (d->kind == XD_FMT_FLAC && d->lib) drflac_close(d->lib);
    if (d->kind == XD_FMT_AAC) { aac_close(&d->aac); mp4_close(&d->mp4); }
    if (d->at) munmap(d->at, d->room * sizeof *d->at);
    struct xd_feed *feed = d->feed;
    memset(d, 0, sizeof *d);
    d->feed = feed;
}
