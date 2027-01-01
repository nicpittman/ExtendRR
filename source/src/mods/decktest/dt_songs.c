/* dt_songs.c -- ExtendRR: songs for the extra decks. See dt_songs.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../browse/library.h"
#include "../../platform/decks.h"
#include "dt_songs.h"

static int ends(const char *p, const char *what)
{
    size_t n = strlen(p), k = strlen(what);
    if (n < k) return 0;
    for (size_t i = 0; i < k; i++) if ((p[n - k + i] | 32) != what[i]) return 0;
    return 1;
}
int dt_is_flac(const char *path) { return ends(path, ".flac") || ends(path, ".fla"); }
static int sort_of(const char *path, int kind)           /* 0 MP3 USB1, 1 FLAC USB1, 2 MP3 USB2, 3 FLAC USB2; -1 = not for this */
{
    int f = dt_is_flac(path) ? 1 : ends(path, ".mp3") ? 0 : -1;
    return f < 0 || (kind != 2 && kind != 3) ? -1 : f + 2 * (kind - 2);
}
static void text(char *o, size_t cap, const char *t)      /* cut at a letter */
{
    size_t n = strlen(t);
    if (n >= cap) { n = cap - 1; while (n && ((uint8_t)t[n] & 0xc0) == 0x80) n--; }
    memcpy(o, t, n); o[n] = 0;
}
static void whole(char *o, size_t cap, const char *a, const char *b) { size_t x = strlen(a), y = strlen(b); o[0] = 0; if (y && x + y < cap) { memcpy(o, a, x); memcpy(o + x, b, y + 1); } }
/* how far apart in tempo, half and double count as the same */
static uint32_t apart(uint32_t a, uint32_t b)
{
    if (!b) return 0;
    if (!a) return 100000;
    uint32_t best = UINT32_MAX;
    for (int k = 0; k < 3; k++) { uint32_t x = k == 0 ? a : k == 1 ? a * 2 : a / 2, d = x > b ? x - b : b - x; if (d < best) best = d; }
    return best;
}
struct found { int kind, i; uint32_t far; };
#define EACH 4
int dt_songs(struct dt_pick *o, int most, uint32_t bpm)
{
    struct found f[4][EACH]; int n[4] = { 0 }, out = 0;
    uint32_t state, on[2] = { 0, 0 }; int kind[2] = { 0, 0 };
    for (int d = 0; d < 2; d++) if (rrp_deck_rec(d, &state, &kind[d], &on[d])) kind[d] = 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int k = 2; k <= 3; k++) {
        const struct lib *l = brw_lib_of(k);
        for (uint32_t i = 0; l && i < l->n; i++) {
            const struct trk *t = &l->t[i]; const char *p = l->pool + t->path; int s = sort_of(p, k);
            if (s < 0 || t->secs < 120 || t->secs > 720 || (kind[0] == k && on[0] == t->id) || (kind[1] == k && on[1] == t->id)) continue;
            uint32_t far = apart(t->bpm_x100, bpm); int at = n[s];
            while (at && f[s][at - 1].far > far) at--;
            if (at >= EACH) continue;
            if (n[s] < EACH) n[s]++;
            memmove(&f[s][at + 1], &f[s][at], (size_t)(n[s] - 1 - at) * sizeof f[s][0]);
            f[s][at] = (struct found){ k, (int)i, far };
        }
    }
    for (int r = 0; r < EACH; r++) for (int s = 0; s < 4 && out < most; s++) {
        if (r >= n[s]) continue;
        const struct lib *l = brw_lib_of(f[s][r].kind); const struct trk *t = &l->t[f[s][r].i]; struct dt_pick *p = &o[out];
        *p = (struct dt_pick){ .kind = f[s][r].kind, .id = t->id, .bpm_x100 = t->bpm_x100, .secs = t->secs };
        text(p->title, sizeof p->title, l->pool + t->title); text(p->artist, sizeof p->artist, l->pool + t->artist); text(p->key, sizeof p->key, l->pool + t->key);
        whole(p->path, sizeof p->path, l->dir, l->pool + t->path); whole(p->anlz, sizeof p->anlz, l->dir, l->pool + t->anlz);
        if (p->path[0]) out++;
    }
    pthread_mutex_unlock(&g_lib_mx);
    return out;
}
const struct dt_pick *dt_song_turn(const struct dt_pick *p, int n, int turn) { return &p[(turn < 0 ? 0 : turn) % (n > 0 ? n : 1)]; }
