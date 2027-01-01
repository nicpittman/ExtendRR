/* keep_find.c -- ExtendRR: which file a deck of the player reads its song from, and from which stick. See keep_find.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Until test14 there was one way, and one of its numbers was wrong: it said no for every song, and nobody heard of it. So now
 *   - the way through the deck's reader says at which step it ends and what was there;
 *   - where it ends, the reads themselves are asked: every one of the player's comes through our hook, and the stream has the path of its file. The
 *     one with the path of the deck's song is its stream. That way needs none of the numbers of the first one behind the deck's reader;
 *   - the stick is known from three places: the track info in the page stream, the deck's load record, the path. One that has no stick to say
 *     is passed over. Two that name different sticks: then nobody knows, and the song is not kept.
 * A wrong address is not read for certain either way: each object has to have the class we expect (its first word), and every look goes through
 * rrp_peek, which cannot fault.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "../../platform/peek.h"
#include "keep_beat.h"
#include "keep_core.h"
#include "keep_find.h"
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

/* ---- the streams the player reads ---- */
#define NOTED 8                                  /* two decks have two, and two more while they load */
static uint32_t g_noted[NOTED];
void kf_reads(uint32_t s)
{
    if (!s) return;
    for (int i = 0; i < NOTED; i++) if (GET(g_noted[i]) == s) return;
    for (int i = 0; i < NOTED; i++) { uint32_t none = 0; if (__atomic_compare_exchange_n(&g_noted[i], &none, s, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return; }
}
void kf_closed(uint32_t s) { for (int i = 0; i < NOTED; i++) { uint32_t is = s; if (s) __atomic_compare_exchange_n(&g_noted[i], &is, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); } }

/* ---- the two ways to the stream ---- */
static int no(struct kf_song *f, const char *what, uint32_t at, uint32_t is, uint32_t want)
{
    if (want) snprintf(f->how, sizeof f->how, "%s: 0x%x holds %08x, not %08x", what, (unsigned)at, (unsigned)is, (unsigned)want);
    else snprintf(f->how, sizeof f->how, "%s: 0x%x holds %08x", what, (unsigned)at, (unsigned)is);
    return 0;
}
static int step(uint32_t at, uint32_t *v) { *v = 0; return !rrp_peek_word(at, v) && *v; }
static int is_a(uint32_t object, uint32_t class, uint32_t *v) { *v = 0; return !rrp_peek_word(object, v) && *v == class; }
static int by_reader(int d, struct kf_song *f)
{
    uint32_t pe, v, player, r, file, rd, ps, s; uint32_t at = PE_CELL;
    if (!step(at, &pe)) return no(f, "no engine", at, pe, 0);
    if (!step(at = pe + PE_PLAYERS, &v)) return no(f, "no list of decks", at, v, 0);
    if (!step(at = v + sizeof(uint32_t) * (unsigned)d, &player)) return no(f, "no deck", at, player, 0);
    if (!step(at = player + PLAYER_PCMREADER, &r)) return no(f, "the deck has no reader", at, r, 0);
    if (!is_a(r, PCMR_VPTR, &v)) return no(f, "the deck's reader is another one", r, v, PCMR_VPTR);
    if (!step(at = r + PCMR_FILE, &file)) return no(f, "the reader has no song", at, file, 0);
    if (!step(at = file + READER_FILE, &rd)) return no(f, "the song has no file reader", at, rd, 0);
    if (!step(at = rd + WAV_STREAM_OFF, &ps)) return no(f, "the file reader has no stream", at, ps, 0);
    if (!is_a(ps, PAGE_STREAM_VPTR, &v)) return no(f, "the stream is another one", ps, v, PAGE_STREAM_VPTR);
    if (!step(at = ps + PBS_SOURCE, &s)) return no(f, "the stream has no file", at, s, 0);
    if (!is_a(s, LIS_VPTR, &v)) return no(f, "the file is another one, over LINK perhaps", s, v, LIS_VPTR);
    f->stream = s; f->page = ps; f->reader = rd; return f->way = 1;
}
static int by_reads(int d, struct kf_song *f)
{
    static char path[KP_PATH], its[KP_PATH]; size_t n = strlen(f->how); struct kp_song *k = kp_of(!d, 0); uint32_t v, other = k ? GET(k->stream) : 0; int found = 0, seen = 0;
    if (rrp_deck_path(d, path, sizeof path)) { snprintf(f->how + n, sizeof f->how - n, "; its path is not known"); return 0; }
    for (int i = 0; i < NOTED; i++) {
        uint32_t s = GET(g_noted[i]);
        if (!s || !is_a(s, LIS_VPTR, &v) || rrp_peek(s + LIS_PATH, its, sizeof its - 1)) continue;
        seen++; its[sizeof its - 1] = 0;
        if (s != other && !strcmp(path, its)) { f->stream = s; found++; }      /* the other deck may play the same file */
    }
    if (found != 1) { snprintf(f->how + n, sizeof f->how - n, "; %d of %d files that are read have its path", found, seen); f->stream = 0; return 0; }
    f->page = 0; return f->way = 2;
}

/* ---- its stick ---- */
static int stick(int d, struct kf_song *f)       /* 1 = it is known, and nobody says another one */
{
    uint8_t page = 0; uint32_t state, id; int record = 0, path, *kind = &f->kind; char its[24] = "";
    if (f->page && rrp_peek(f->page + PBS_KIND, &page, 1)) page = 0;
    if (rrp_deck_rec(d, &state, &record, &id)) record = 0;
    if (rrp_peek(f->stream + LIS_PATH, its, sizeof its - 1)) its[0] = 0;
    path = rrp_media_kind(its);
    const int say[3] = { page, record, path }; int differ = 0; *kind = 0;
    for (int i = 0; i < 3; i++) if (say[i] == 2 || say[i] == 3) { if (*kind && *kind != say[i]) differ = 1; *kind = say[i]; }
    size_t n = strlen(f->how);
    snprintf(f->how + n, sizeof f->how - n, "%s (stream %d, load record %d, path %d)", !*kind ? "its stick is not known" : differ ? "its stick is not certain" : *kind == 2 ? "USB1" : "USB2", page, record, path);
    return *kind && !differ;
}
int kf_from(int d, int kind)
{
    char path[KP_PATH]; uint32_t state, id; int record = 0;
    if (rrp_deck_path(d, path, sizeof path) || rrp_media_kind(path) != kind) return 0;
    return rrp_deck_rec(d, &state, &record, &id) || record == kind || (record != 2 && record != 3);
}
int kf_hears(int d, uint32_t page)
{
    struct kf_song f; int32_t told = PCMR_NOREAD; f.how[0] = 0;
    if (!kp_sleeps(d)) return 0;                 /* awake it may write that mark at this moment */
    if (by_reader(d, &f) && f.page == page) __atomic_compare_exchange_n((int32_t *)(uintptr_t)(f.reader + READER_TOLD), &told, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);
    return 1;
}
uint32_t kf_stream(int d) { struct kf_song f; f.how[0] = 0; return by_reader(d, &f) ? f.stream : 0; }
int kf_own_end(int d)
{
    struct kf_song f; uint32_t last, page, at; uint64_t size; f.how[0] = 0;
    if (!by_reader(d, &f) || rrp_peek(f.stream + LIS_LEN, &size, 8) || !size || size >= 0x7fffffffu) return 0;
    if (rrp_peek_word(f.page + PBS_LAST, &last) || rrp_peek_word(f.page + PBS_PAGE, &page) || rrp_peek_word(f.page + PBS_AT, &at) || !page || page > 65536u) return 0;
    uint64_t to = (int32_t)last < 0 ? at : ((uint64_t)last + 1) * page; if (to < at) to = at;
    int end = kp_frame_of(d, f.page, to < size ? (uint32_t)to : (uint32_t)size, (uint32_t)size), sure = kp_sure(d);
    return end > sure ? end : sure;
}
int kf_deck(int d, struct kf_song *f)
{
    memset(f, 0, sizeof *f);
    if (!by_reader(d, f) && !by_reads(d, f)) return 0;
    if (f->way == 1) f->how[0] = 0; else { size_t n = strlen(f->how); snprintf(f->how + n, sizeof f->how - n, "; found by its reads: "); }
    if (!stick(d, f)) return 0;
    if (rrp_peek(f->stream + LIS_LEN, &f->size, 8)) f->size = 0;
    if (f->size > 0 && f->size < 0x7fffffffu) return 1;
    snprintf(f->how, sizeof f->how, "its file has a length of 0x%x%08x bytes", (unsigned)(f->size >> 32), (unsigned)f->size);
    return 0;
}
