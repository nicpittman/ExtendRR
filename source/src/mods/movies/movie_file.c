/* movie_file.c -- ExtendRR: is this a film, and is all of it there. The form of the file is told in movie_file.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "movie_file.h"
#include <string.h>

const char *movie_head(struct movie_file *m, const uint8_t *h, uint64_t size)
{
    memset(m, 0, sizeof *m);
    if (size < MOVIE_HEAD || memcmp(h, "RRMOVIE", 7)) return "it is no movie for the player: make one with tools/clip or in ExtendRR Studio";
    if (h[7] != '1') return "it was made for another version";
    m->size = clip_u32(h + 8); m->pictures = clip_u32(h + 16); m->rate_x100 = clip_u16(h + 20); m->ch = (int)clip_u16(h + 22);
    m->pieces = clip_u32(h + 24); m->per = clip_u32(h + 28); m->list = clip_u32(h + 32); m->most = clip_u32(h + 36);
    if (m->size != size) return m->size > size ? "it is incomplete: copy it again" : "it is larger than it should be";
    if (!m->pictures || m->rate_x100 < 500 || m->rate_x100 > 2500 || m->ch > 2) return "it has no pictures, or too many per second";
    if (!m->per || m->per > MOVIE_PER || !m->pieces || m->pieces > MOVIE_PIECES || m->pieces != (m->pictures - 1) / m->per + 1) return "its parts and pictures do not match";
    uint64_t frames = (uint64_t)m->pictures * 100 * CLIP_RATE / m->rate_x100;
    if (frames > MOVIE_FRAMES) return "it is longer than 12 hours";
    m->frames = (uint32_t)frames;
    if (m->most < CLIP_HEAD || m->most > MOVIE_LARGE) return "one part is too large";
    if (m->list < MOVIE_HEAD || m->list > size || size - m->list != movie_list_bytes(m)) return "its list of parts is incomplete";
    memcpy(m->name, h + 40, sizeof m->name - 1);
    return NULL;
}
const char *movie_clip(struct movie_file *m, const uint8_t *h, uint64_t size)      /* the first questions of clip_open, in its words */
{
    memset(m, 0, sizeof *m);
    if (size < CLIP_HEAD || memcmp(h, "RRCLIP", 6)) return "it is no clip for the player: make one with tools/clip or in ExtendRR Studio";
    if (h[6] != '1' || h[7] != '\n') return "it was made for another version";
    if (size > CLIP_MOST) return "it has more than 24 MB";
    m->size = m->most = clip_u32(h + 8); m->pictures = m->per = clip_u32(h + 20); m->rate_x100 = clip_u16(h + 24); m->ch = (int)clip_u16(h + 26);
    if (m->size != size) return m->size > size ? "it is incomplete: copy it again" : "it is larger than it should be";
    if (clip_u16(h + 16) != CLIP_W || clip_u16(h + 18) != CLIP_H) return "its pictures are not 400 x 240";
    if (!m->pictures || m->pictures > CLIP_PICTURES || m->rate_x100 < 500 || m->rate_x100 > 2500 || m->ch > 2) return "it has no pictures, too many, or too many per second";
    m->frames = (uint32_t)((uint64_t)m->pictures * 100 * CLIP_RATE / m->rate_x100);
    m->pieces = 1; m->clip = 1;
    memcpy(m->name, h + 40, sizeof m->name - 1);
    return NULL;
}
const char *movie_list(struct movie_file *m, const uint8_t *h, const uint8_t *list)
{
    uint32_t n = movie_list_bytes(m);
    if (clip_crc(clip_crc(0, h + 16, MOVIE_HEAD - 16), list, n) != clip_u32(h + 12)) return "it is damaged: copy it again";
    if (clip_u32(list) != MOVIE_HEAD || clip_u32(list + 4 * m->pieces) != m->list) return "its list of parts is damaged";
    for (uint32_t i = 0; i < m->pieces; i++) {
        uint32_t a = clip_u32(list + 4 * i), b = clip_u32(list + 4 * i + 4);
        if (b <= a || b - a > m->most) return "its list of parts is damaged";
    }
    m->at = list;
    return NULL;
}
const char *movie_piece(const struct movie_file *m, uint32_t i, const uint8_t *p, uint32_t n, struct clip_file *c)
{
    const char *bad = clip_open(c, p, n);
    if (bad) return bad;
    if (c->pictures != movie_piece_pictures(m, i) || c->rate_x100 != m->rate_x100 || c->ch != m->ch) return "one part belongs to another film";
    if (!m->clip && c->ch && c->frames != movie_piece_frame(m, i + 1) - movie_piece_frame(m, i)) return "its sound and pictures do not match";
    return NULL;
}
int movie_piece_first(const struct movie_file *m, uint32_t i, const uint8_t *p, uint32_t got, struct clip_file *c)
{
    uint32_t n = movie_piece_pictures(m, i), first = CLIP_HEAD + 4 * (n + 1), next;
    if (m->clip || got < first || memcmp(p, "RRCLIP1\n", 8) || clip_u32(p + 20) != n || clip_u32(p + CLIP_HEAD) != (first | 1u << 31)) return 0;
    next = clip_u32(p + CLIP_HEAD + 4) & 0x7fffffffu;
    if (next <= first || next > got) return 0;
    memset(c, 0, sizeof *c); c->p = p; c->size = got; c->pictures = 1; c->rate_x100 = m->rate_x100; c->at = p + CLIP_HEAD;
    return 1;
}
