/* host_aac.h -- ExtendRR: .m4a songs for host tests, and a stand-in for the player's AAC decoder. Include it after host.h and before what reads songs.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A frame of these songs holds its own number. The stand-in gives back AAC_SOUND(sound frame of the song), so the sound says its place. As with the real
 * one the first frame after a beginning is not right, but for frame 0; a frame that begins with 0xff is damaged.
 */
#ifndef HOST_AAC_H
#define HOST_AAC_H
#include "../src/abi/rr108.h"
#include "../src/platform/peek.h"
#ifndef AAC_SOUND
#define AAC_SOUND(i) ((int)((i) % 30011))
#endif
static int t_aac_inits, t_aac_frames, t_aac_ch = 2;
struct t_aac { uint32_t rate, last; char rest[AAC_ROOM - 2 * sizeof(uint32_t)]; };
static void *t_aac_init(struct aac_init *p) { struct t_aac *a = p->room; memset(a, 0x5a, sizeof *a); a->rate = p->rate ? 44100 : 48000; a->last = UINT32_MAX; p->error = 0; t_aac_inits++; return p->kind || p->rate < 0 || p->rate > 1 ? NULL : a; }
static int t_aac_decode(void *h, const uint8_t *f, int n, int16_t *out, int32_t *info)
{
    struct t_aac *a = h; t_aac_frames++;
    if (n < 4 || f[0] == 0xff) return 2;
    const uint32_t k = (uint32_t)f[0] << 24 | (uint32_t)f[1] << 16 | (uint32_t)f[2] << 8 | f[3]; const int right = !k || a->last == k - 1;
    a->last = k; memset(out, 0, 4096);          /* the real one writes 2048 numbers at most: tests/aac_player_test.sh */
    for (int i = 0; i < 1024; i++) { const int v = right ? AAC_SOUND((uint64_t)k * 1024 + (unsigned)i) : 31111; if (t_aac_ch == 1) out[i] = (int16_t)v; else out[2 * i] = out[2 * i + 1] = (int16_t)v; }
    info[0] = a->rate == 48000 ? 0 : 1; info[1] = t_aac_ch; info[2] = n * 8; info[3] = 0;
    return 0;
}
static int t_aac_word(uint32_t a, uint32_t *v) { static const uint32_t C[][2] = { AAC_CODE }; for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (C[i][0] == a) { *v = C[i][1]; return 0; } return -1; }
#undef A_AAC_INIT
#undef A_AAC_DECODE
#define A_AAC_INIT t_aac_init
#define A_AAC_DECODE t_aac_decode
#define rrp_peek_word t_aac_word
/* mp4.c in the same program, as host.h has its own uint32_t: its short names get a front part here */
#define be32 mp4_be32_
#define bytes mp4_bytes_
#define find mp4_find_
#define path mp4_path_
#define tag mp4_tag_
#define config mp4_config_
#define is_aac mp4_is_aac_
#define lengths mp4_lengths_
#define pieces mp4_pieces_
#define places mp4_places_
#define in mp4_in_
#define box mp4_box_
#include "../src/platform/mp4.c"
#undef be32
#undef bytes
#undef find
#undef path
#undef tag
#undef config
#undef is_aac
#undef lengths
#undef pieces
#undef places
#undef in
#undef box
#include "../src/platform/aac.c"
#undef rrp_peek_word

/* ---- a song ---- */
struct m4a { int frames, rate, ch, table_last, wide, each, cover, same, kind, drm; };       /* each: frames in a piece; kind: 2 = AAC-LC */
static uint8_t *m4_w;
static void m4_n(uint32_t v, int n) { while (n--) *m4_w++ = n < 4 ? (uint8_t)(v >> 8 * n) : 0; }
static uint8_t *m4_box(const char *name) { uint8_t *b = m4_w; m4_n(0, 4); memcpy(m4_w, name, 4); m4_w += 4; return b; }
static void m4_end(uint8_t *b) { uint8_t *w = m4_w; m4_w = b; m4_n((uint32_t)(w - b), 4); m4_w = w; }
static uint32_t m4_len(const struct m4a *m, int k) { return m->same ? 200 : 180 + (uint32_t)(k * 37 % 90); }
static void m4_moov(const struct m4a *m, uint32_t data)
{
    const int pieces = (m->frames + m->each - 1) / m->each, last = m->frames - (pieces - 1) * m->each;
    uint8_t *moov = m4_box("moov"), *b = m4_box("mvhd"), *trak, *mdia, *minf, *stbl, *stsd, *e, *w; m4_n(0, 4); m4_w += 96; m4_end(b);
    trak = m4_box("trak"); mdia = m4_box("mdia"); minf = m4_box("minf"); stbl = m4_box("stbl"); stsd = m4_box("stsd"); m4_n(0, 4); m4_n(1, 4);
    e = m4_box(m->drm ? "drms" : "mp4a"); m4_w += 8; m4_n(0, 8); m4_n((uint32_t)m->ch, 2); m4_n(16, 2); m4_n(0, 4); m4_n((uint32_t)m->rate << 16, 4);
    w = m4_box("esds"); m4_n(0, 4); m4_n(0x03808080, 4); m4_n(31, 1); m4_n(1, 2); m4_n(0, 1); m4_n(0x04808080, 4); m4_n(20, 1); m4_n(0x4015, 2); m4_n(0, 11); m4_n(0x05808080, 4); m4_n(2, 1);
    m4_n((uint32_t)(m->kind << 11 | (m->rate == 48000 ? 3 : m->rate == 44100 ? 4 : 7) << 7 | m->ch << 3), 2); m4_n(0x060102, 3); m4_end(w); m4_end(e); m4_end(stsd);
    b = m4_box("stsz"); m4_n(0, 4); m4_n(m->same ? 200 : 0, 4); m4_n((uint32_t)m->frames, 4); if (!m->same) for (int k = 0; k < m->frames; k++) m4_n(m4_len(m, k), 4); m4_end(b);
    b = m4_box("stsc"); m4_n(0, 4); m4_n(last == m->each || pieces == 1 ? 1 : 2, 4); if (pieces > 1 || last == m->each) { m4_n(1, 4); m4_n((uint32_t)m->each, 4); m4_n(1, 4); }
    if (last != m->each) { m4_n((uint32_t)pieces, 4); m4_n((uint32_t)last, 4); m4_n(1, 4); } m4_end(b);
    b = m4_box(m->wide ? "co64" : "stco"); m4_n(0, 4); m4_n((uint32_t)pieces, 4);
    for (int p = 0, k = 0; p < pieces; p++) { if (m->wide) m4_n(0, 4); m4_n(data, 4); for (int j = 0; j < m->each && k < m->frames; j++, k++) data += m4_len(m, k); data += 16; }      /* 16 bytes of something else behind each piece */
    m4_end(b); m4_end(stbl); m4_end(minf); m4_end(mdia); m4_end(trak);
    b = m4_box("udta"); m4_w += m->cover; m4_end(b); m4_end(moov);
}
static uint8_t *m4a_make(const struct m4a *m, uint32_t *size)      /* free() it */
{
    uint8_t *file = calloc(1, (size_t)m->frames * 320 + (size_t)m->cover + 4096), *b, *mdat; m4_w = file;
    b = m4_box("ftyp"); memcpy(m4_w, "M4A ", 4); m4_w += 16; m4_end(b);
    if (!m->table_last) { uint8_t *at = m4_w; m4_moov(m, 0); const uint32_t moov = (uint32_t)(m4_w - at); m4_w = at; m4_moov(m, (uint32_t)(at - file) + moov + 8); }
    mdat = m4_box("mdat"); const uint32_t data = (uint32_t)(m4_w - file);
    for (int k = 0; k < m->frames; k++) { uint8_t *f = m4_w; m4_n((uint32_t)k, 4); m4_w = f + m4_len(m, k); if ((k + 1) % m->each == 0) { memset(m4_w, 0xee, 16); m4_w += 16; } }
    m4_end(mdat);
    if (m->table_last) m4_moov(m, data);
    *size = (uint32_t)(m4_w - file);
    return file;
}
#endif
