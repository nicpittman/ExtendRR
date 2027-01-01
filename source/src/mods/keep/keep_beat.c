/* keep_beat.c -- ExtendRR: how long a beat is where a deck plays now, as the player's engine reckons it for a loop.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The emergency loop takes its length from Bpm::getBeatWidthSample 0x7af40. One that is longer than what is decoded is refused there
 * without a word: the deck then plays on into silence. So its length has to be known before, to the frame. We read what that function
 * reads, and do not call it: it leaves a mark in the grid, which belongs to the audio thread. Where the tempo changes, the slowest beat
 * near by counts.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#if __has_include("../wave/wave.h")
#include "../phrases/phrases.h"
#include "../wave/wave.h"
#else
struct xrr_phrase { uint16_t beat, kind; };
#define xrr_wave_phrases_copy(d, p, n) 0
#endif
#include "keep_beat.h"

static uint32_t at_word(uint32_t a) { uint32_t v; return a && !rrp_peek_word(a, &v) ? v : 0; }
static int grid_bpm(uint32_t info, uint32_t player)          /* bpm x 100; 0 = this song has no beats there */
{
    uint32_t from = at_word(info + BP_BEATS), to = at_word(info + BP_BEATS + 4u), n = to > from ? (to - from) / 8u : 0, now, off;
    if (!at_word(info) || !from || !n || n > 200000u || rrp_peek_word(player + PLAYER_AT, &now) || rrp_peek_word(info + BP_OFFSET, &off)) return 0;
    int32_t ms = (int32_t)((int64_t)(int32_t)now * 10 / 441) - (int32_t)off;
    uint32_t a = 0, b = n;                                   /* the first beat at ms or later */
    while (a < b) { uint32_t m = (a + b) / 2, t; if (rrp_peek_word(from + m * 8u + BEAT_MS, &t)) return 0; if ((int32_t)t < ms) a = m + 1; else b = m; }
    int slow = 0;
    for (uint32_t i = a > 2 ? a - 2 : 0; i < n && i <= a + 2; i++) {
        uint16_t bpm = 0;
        if (rrp_peek(from + i * 8u + BEAT_BPM, &bpm, 2) || !bpm) return 0;
        if (!slow || bpm < slow) slow = bpm;
    }
    return slow;
}
static int found_bpm(uint32_t player)                        /* a song without a grid: what the player has heard, or 120 */
{
    uint32_t m = at_word(player + PLAYER_HEARD + HEARD_BY), nr = at_word(player + PLAYER_HEARD + HEARD_NR), e; uint8_t b = 0; float bpm = 0;
    if (!m || nr >= at_word(m + HEARD_COUNT) || !(e = at_word(at_word(m + HEARD_LIST) + nr * 4u))) return 12000;
    if (rrp_peek(e + HEARD_NOT, &b, 1) || b || rrp_peek(m + HEARD_OFF, &b, 1) || b) return 12000;
    if (!(e = at_word(e)) || rrp_peek(e + HEARD_DONE, &b, 1) || !b) return 12000;
    return rrp_peek(e + HEARD_BPM, &bpm, 4) || !(bpm > 0 && bpm < 60000) ? 0 : (int)(bpm + 0.5f);
}
static uint32_t player_of(int deck)
{
    uint32_t pe = at_word(PE_CELL), list = pe ? at_word(pe + PE_PLAYERS) : 0;
    return list && (unsigned)deck < 2 ? at_word(list + 4u * (unsigned)deck) : 0;
}
int kp_plays(int deck) { uint32_t p = player_of(deck); uint8_t b = 0; return p && !rrp_peek(p + PLAYER_PLAYS, &b, 1) && b; }
/* The reader's own "ahead" is as old as its last piece: with nothing more to decode it stands still. Its end minus the place we play does not */
int kp_sure(int deck)
{
    uint32_t p = player_of(deck), r = p ? at_word(p + PLAYER_PCMREADER) : 0, w[(PCMR_AHEAD - PCMR_POSITION) / 4 + 1];
    return !r || rrp_peek(r + PCMR_POSITION, w, sizeof w) ? 0 : (int)(int32_t)(w[0] + w[(PCMR_AHEAD - PCMR_POSITION) / 4]);
}
int kp_ahead(int deck) { int end = kp_sure(deck), at = kp_place(deck); return end > at ? end - at : 0; }
int kp_sleeps(int deck)
{
    uint32_t p = player_of(deck), r = p ? at_word(p + PLAYER_PCMREADER) : 0, v;
    return r && at_word(r) == PCMR_VPTR && !rrp_peek_word(r + PCMR_ERROR, &v) && (int32_t)v == PCMR_NOREAD;
}
int kp_decode(int deck)
{
    uint32_t p = player_of(deck), r = p ? at_word(p + PLAYER_PCMREADER) : 0, v; int32_t no = PCMR_NOREAD;
    if (!r || at_word(r) != PCMR_VPTR || rrp_peek_word(r + PCMR_ERROR, &v) || (int32_t)v != no) return 0;
    return __atomic_compare_exchange_n((int32_t *)(uintptr_t)(r + PCMR_ERROR), &no, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);      /* it reads the same piece again */
}
int kp_beat_frames(int deck)
{
    uint32_t player = player_of(deck), r = player ? at_word(player + PLAYER_PCMREADER) : 0;
    if (!r) return 0;
    uint32_t file = at_word(r + PCMR_FILE), info = file ? at_word(file + PCMR_FILE_BEATS) : 0;
    int bpm = info ? grid_bpm(info, player) : found_bpm(player);
    return bpm < 3000 || bpm > 30000 ? 0 : (int)((int64_t)(6000000 / bpm) * 441 / 10);
}
int kp_place(int deck) { uint32_t p = player_of(deck), at; return p && !rrp_peek_word(p + PLAYER_AT, &at) ? (int)(int32_t)at : 0; }
uint32_t kp_which(int deck) { uint32_t p = player_of(deck), r = p ? at_word(p + PLAYER_PCMREADER) : 0; return r ? at_word(r + PCMR_FILE) : 0; }
int kp_frames(int deck)
{
    uint32_t p = player_of(deck), r = p ? at_word(p + PLAYER_PCMREADER) : 0, f = r ? at_word(r + PCMR_FILE) : 0, i = f ? at_word(f + PCMR_FILE_INFO) : 0;
    return i ? (int)at_word(i + PCMR_INFO_LENGTH) : f && (i = at_word(f + READER_FILE)) ? (int)at_word(i + READER_LENGTH) : 0;      /* as ReaderOwner::getLength */
}
int kp_frame_of(int deck, uint32_t page, uint32_t byte, uint32_t size)
{
    int32_t song = kp_frames(deck), to = kp_sure(deck), now = kp_place(deck); uint32_t at;
    if (to < now) to = now;
    if (song <= to || !size) return song;
    if (!page || rrp_peek_word(page + PBS_AT, &at) || at >= size) return (int)((int64_t)song * byte / size);
    return byte <= at ? to : to + (int)((int64_t)(byte - at) * (song - to) / (size - at));       /* pictures at the front of the file are no sound: only what is left counts */
}
int kp_start(int deck, int32_t from, int32_t to, int *kind)
{
    static struct xrr_phrase ph[256];
    uint32_t p = player_of(deck), r = p ? at_word(p + PLAYER_PCMREADER) : 0, file = r ? at_word(r + PCMR_FILE) : 0, info = file ? at_word(file + PCMR_FILE_BEATS) : 0, list = info ? at_word(info + BP_BEATS) : 0;
    uint32_t end = list ? at_word(info + BP_BEATS + 4u) : 0, n = end > list ? (end - list) / 8u : 0, off, t; int32_t found = -1;
    *kind = 0;
    if (!n || n > 200000u || to < from || !at_word(info) || rrp_peek_word(info + BP_OFFSET, &off)) return -1;
    #define BEAT_FRAME(t) ((int32_t)(((int64_t)(t) + (int32_t)off) * 441 / 10))
    uint32_t a = 0, b = n;                                   /* the first beat after to */
    while (a < b) { uint32_t m = (a + b) / 2; if (rrp_peek_word(list + m * 8u + BEAT_MS, &t)) return -1; if (BEAT_FRAME(t) <= to) a = m + 1; else b = m; }
    int nph = xrr_wave_phrases_copy(deck, ph, 256); uint16_t bar[2] = { 0, 0 }; uint32_t first = 0;
    while (first < 4 && first < n && !rrp_peek(list + first * 8u + BEAT_BAR, bar, 2) && bar[0] != 1) first++;
    for (uint32_t i = a, seen = 0; i-- && seen < 36; seen++) {
        if (rrp_peek_word(list + i * 8u + BEAT_MS, &t) || BEAT_FRAME(t) < from) break;
        if (*kind < 1) { *kind = 1; found = BEAT_FRAME(t); }
        if (rrp_peek(list + i * 8u + BEAT_BAR, &bar[0], 2) || bar[0] != 1 || (i + 1 < n && (rrp_peek(list + (i + 1) * 8u + BEAT_BAR, &bar[1], 2) || bar[1] != 2))) continue;
        if (*kind < 2) { *kind = 2; found = BEAT_FRAME(t); }
        uint32_t since = first; for (int j = 0; j < nph && ph[j].beat <= i; j++) since = ph[j].beat;
        if (i >= since && (i - since) % 32 == 0) { *kind = 3; found = BEAT_FRAME(t); break; }
    }
    #undef BEAT_FRAME
    return found;
}
#define LEAD_MS 8                                /* there the way back is not heard: as LOOP_LEAD in keep_rescue.c */
int kp_long(int deck, int32_t from, int32_t to, int beats, uint32_t ms[2])
{
    int kind; const int32_t end = kp_start(deck, from, to, &kind); if (end < 0 || kind < 2) return 0;
    uint32_t p = player_of(deck), r = p ? at_word(p + PLAYER_PCMREADER) : 0, file = r ? at_word(r + PCMR_FILE) : 0, info = file ? at_word(file + PCMR_FILE_BEATS) : 0, list = info ? at_word(info + BP_BEATS) : 0;
    uint32_t last = list ? at_word(info + BP_BEATS + 4u) : 0, n = last > list ? (last - list) / 8u : 0, off, a = 0, b = n, t[2]; uint16_t bar[2];
    if (!n || n > 200000u || rrp_peek_word(info + BP_OFFSET, &off)) return 0;
    #define FRAME(t) (((int64_t)(t) + (int32_t)off) * 441 / 10)
    while (a < b) { uint32_t m = (a + b) / 2; if (rrp_peek_word(list + m * 8u + BEAT_MS, &t[1])) return 0; if (FRAME(t[1]) < end) a = m + 1; else b = m; }
    if (a >= n || a < (uint32_t)beats || rrp_peek_word(list + a * 8u + BEAT_MS, &t[1]) || FRAME(t[1]) != end) return 0;
    b = a - (uint32_t)beats;
    if (rrp_peek_word(list + b * 8u + BEAT_MS, &t[0]) || rrp_peek(list + a * 8u + BEAT_BAR, &bar[1], 2) || rrp_peek(list + b * 8u + BEAT_BAR, &bar[0], 2) || bar[0] != bar[1]) return 0;      /* a bar of another length in between */
    if ((int32_t)(t[0] + off) < LEAD_MS || FRAME(t[0] - LEAD_MS) < from) return 0;
    #undef FRAME
    ms[0] = t[0] + off - LEAD_MS; ms[1] = t[1] + off - LEAD_MS; return 1;
}
int kp_saved(int deck, int32_t *in, int32_t *out)
{
    uint32_t p = player_of(deck), a = p ? at_word(p + PLAYER_SAVED) : 0, v[2]; uint8_t on = 0;
    if (!a || rrp_peek(a + SAVED_SET, &on, 1) || rrp_peek(a + SAVED_FROM, v, 8)) return -1;
    *in = (int32_t)v[0]; *out = (int32_t)v[1]; return on != 0;
}
uint32_t kp_byte_of(int deck, uint32_t page, int32_t frame, uint32_t size)
{
    int32_t song = kp_frames(deck), to = kp_sure(deck), now = kp_place(deck); uint32_t at;
    if (to < now) to = now;
    if (song <= 0 || frame <= 0) return 0;
    if (frame >= song) return size;
    if (!page || rrp_peek_word(page + PBS_AT, &at) || at >= size || to <= 0 || to >= song) return (uint32_t)((int64_t)size * frame / song);
    return frame >= to ? at + (uint32_t)((int64_t)(size - at) * (frame - to) / (song - to)) : (uint32_t)((int64_t)at * frame / to);
}
int kp_loop(int deck, int32_t *in, int32_t *out)
{
    uint32_t p = player_of(deck), m = p ? at_word(p + PLAYER_LOOPS) : 0, list = m ? at_word(m) : 0, nr, one, v[2]; uint8_t on = 0;
    if (!list || rrp_peek(m + 8u, &on, 1) || !on || rrp_peek_word(m + 12u, &nr) || nr >= at_word(m + 4u) || !(one = at_word(list + nr * 28u)) || rrp_peek(one, v, 8)) return 0;
    *in = (int32_t)v[0]; *out = (int32_t)v[1];
    return *out != 0x7fffffff && *out > *in;
}
