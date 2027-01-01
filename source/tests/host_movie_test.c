/* host_movie_test.c -- ExtendRR: a long film as a file, the reading ahead and its sound (src/mods/movies: movie_file.c, movie_ring.c,
 * movie_voice.h) and what the hands on a deck do to it (movie_hand.h). tools/test_host.sh runs it with the memory checker and once more with the race checker. The films are made here
 * (movie_plain.h). host_movieplay_test.c has the film on the screen, the keys and the decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define HOST_U32
#include "host.h"
#include "movie_plain.h"
#include "../src/mods/movies/movie_ring.c"
#include "../src/mods/movies/movie_voice.h"
#include "../src/mods/movies/movie_hand.h"
static char g_path[200];

static uint8_t *load(const char *p, uint32_t *n) { FILE *f = fopen(p, "rb"); fseek(f, 0, SEEK_END); *n = (uint32_t)ftell(f); rewind(f); uint8_t *b = malloc(*n); if (fread(b, 1, *n, f) != *n) abort(); fclose(f); return b; }
static const char *all_of(const uint8_t *b, uint32_t n, struct movie_file *m)      /* as a reader would, every piece */
{
    const char *why = n < MOVIE_HEAD ? "short" : movie_head(m, b, n); struct clip_file c;
    if (why) return why;
    uint8_t *list = malloc(movie_list_bytes(m)); memcpy(list, b + m->list, movie_list_bytes(m));      /* exactly so long: the memory checker sees a byte too far */
    if (!(why = movie_list(m, b, list))) for (uint32_t i = 0; i < m->pieces && !why; i++) {
        uint32_t from = movie_piece_from(m, i), k = movie_piece_from(m, i + 1) - from; uint8_t *p = malloc(k); memcpy(p, b + from, k);
        why = movie_piece(m, i, p, k, &c); free(p);
    }
    free(list); m->at = NULL;
    return why;
}
static void file(void)
{
    struct movie_file m; uint32_t n; mp_film(g_path, "PLAIN", 190, 2, 0); uint8_t *b = load(g_path, &n);
    CHECK(!all_of(b, n, &m) && m.pieces == 5 && m.pictures == 190 && m.frames == 190 * 2205 && m.ch == 2 && !strcmp(m.name, "PLAIN"), "F1 a film of 9.5 s: 5 pieces, all of them whole");
    int said = 0; static const struct { int at, bytes; uint32_t v; } W[] = { { 0, 1, 'X' }, { 7, 1, '2' }, { 8, 4, 77 }, { 16, 4, 0 }, { 16, 4, 191 }, { 16, 4, 0xffffffffu }, { 20, 2, 499 }, { 20, 2, 2501 }, { 22, 2, 3 },
        { 24, 4, 0 }, { 24, 4, 4 }, { 24, 4, 20001 }, { 28, 4, 0 }, { 28, 4, 101 }, { 32, 4, 95 }, { 32, 4, 0xfffffff0u }, { 36, 4, 10 }, { 36, 4, 0xffffffffu }, { 41, 1, 'x' }, { 90, 1, 1 } };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { uint8_t h[96]; memcpy(h, b, 96); for (int k = 0; k < W[i].bytes; k++) b[W[i].at + k] = (uint8_t)(W[i].v >> 8 * k); if (all_of(b, n, &m)) said++; else printf("  not refused: %u\n", i); memcpy(b, h, 96); }
    CHECK(said == (int)(sizeof W / sizeof *W), "F2 every wrong number in the head is refused");
    CHECK(all_of(b, n - 1, &m) && all_of(b, 96, &m) && all_of(b, 50, &m), "F3 half a copy is refused");
    srand(7); int caught = 0; for (int i = 0; i < 3000; i++) { uint32_t at = (uint32_t)rand() % n; uint8_t was = b[at]; b[at] ^= (uint8_t)(1 + rand() % 255); caught += all_of(b, n, &m) != NULL; b[at] = was; if (i % 10) i += 9; }
    CHECK(caught >= 299, "F4 one wrong byte anywhere is found");
    for (int i = 0; i < 4000; i++) { uint8_t h[96], l[24]; memcpy(h, b, 96); memcpy(l, b + n - 24, 24); for (int k = 0; k < 5; k++) { h[16 + rand() % 80] = (uint8_t)rand(); l[rand() % 24] = (uint8_t)rand(); }
        if (movie_head(&m, h, n) || movie_list_bytes(&m) > 24) continue;
        plain_u32(h + 12, clip_crc(clip_crc(0, h + 16, 80), l, movie_list_bytes(&m)));
        if (!movie_list(&m, h, l)) for (uint32_t k = 0; k < m.pieces; k++) if (movie_piece_from(&m, k + 1) > n || movie_piece_from(&m, k + 1) <= movie_piece_from(&m, k)) { CHECK(0, "F5 a piece outside the file"); i = 9999; break; } }
    CHECK(1, "F5 a list that was made wrong on purpose never leads outside");
    free(b);
    int wrong = 0;
    for (uint32_t rate = 500; rate <= 2500; rate += 1 + rate % 7) for (uint32_t per = 1; per <= 100; per += 13) {
        struct movie_file f = { .rate_x100 = rate, .per = per, .pieces = 9000, .pictures = 9000 * per - per / 2 }; uint64_t all = (uint64_t)f.pictures * 100 * CLIP_RATE / rate; if (all > MOVIE_FRAMES) continue; f.frames = (uint32_t)all;
        for (uint32_t i = 0; i < f.pieces; i += 1 + i / 3) { uint32_t a = movie_piece_frame(&f, i); wrong += movie_piece_at(&f, a) != i || (i && movie_piece_at(&f, a - 1) != i - 1) || movie_piece_frame(&f, i + 1) <= a; }
        wrong += movie_piece_at(&f, f.frames - 1) != f.pieces - 1 || movie_piece_at(&f, f.frames) != f.pieces - 1;
    }
    CHECK(!wrong, "F6 at every speed each frame belongs to one piece, up to 12 hours");
}
/* a clip as a film of one piece */
static const char *clip_of(const uint8_t *b, uint32_t n, struct movie_file *m)
{
    struct clip_file c; uint8_t h[CLIP_HEAD]; memcpy(h, b, n < CLIP_HEAD ? n : CLIP_HEAD); const char *why = movie_clip(m, h, n);
    if (why) return why;
    uint8_t *p = malloc(n); memcpy(p, b, n); why = movie_piece(m, 0, p, n, &c); free(p); return why;
}
static void clip_file(void)
{
    struct movie_file m; uint32_t n; mp_clip(g_path, 500, 2, 0); uint8_t *b = load(g_path, &n);
    CHECK(!clip_of(b, n, &m) && m.clip && m.pieces == 1 && m.frames == 500 * 2205 && m.most == n && movie_piece_from(&m, 0) == 0 && movie_piece_from(&m, 1) == n && movie_piece_pictures(&m, 0) == 500 && !strcmp(m.name, "PLAIN"), "K1 a clip of 25 s, 500 pictures: a film of one piece, more than a film may have in one");
    CHECK(movie_piece_at(&m, 0) == 0 && movie_piece_at(&m, m.frames - 1) == 0 && movie_piece_at(&m, m.frames) == 0 && movie_piece_frame(&m, 0) == 0 && movie_piece_frame(&m, 1) == m.frames, "K2 each frame of it is in that piece");
    int said = 0; static const struct { int at, bytes; uint32_t v; } W[] = { { 0, 1, 'X' }, { 6, 1, '2' }, { 8, 4, 77 }, { 16, 2, 401 }, { 18, 2, 0 }, { 20, 4, 0 }, { 20, 4, 501 }, { 20, 4, 20001 }, { 20, 4, 0xffffffffu }, { 24, 2, 499 }, { 24, 2, 2501 }, { 26, 2, 3 }, { 26, 2, 1 }, { 28, 4, 0 },
        { 28, 4, 0xffffffffu }, { 32, 4, 0 }, { 32, 4, 0xfffffff0u }, { 41, 1, 'x' }, { 64, 4, 0 }, { 68, 4, 0xffffffffu } };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) for (int seal = 0; seal < 2; seal++) {      /* and once more with a check sum that fits: only what is behind it can refuse it then */
        uint8_t h[72]; memcpy(h, b, 72); for (int k = 0; k < W[i].bytes; k++) b[W[i].at + k] = (uint8_t)(W[i].v >> 8 * k);
        if (seal) plain_u32(b + 12, plain_crc(b + 16, n - 16));
        if (clip_of(b, n, &m) || (seal && W[i].at == 41)) said++; else printf("  not refused: %u\n", i);
        memcpy(b, h, 72);
    }
    CHECK(said == 2 * (int)(sizeof W / sizeof *W), "K3 every wrong number in it is refused, by its head or by its whole");
    CHECK(clip_of(b, n - 1, &m) && clip_of(b, 64, &m) && clip_of(b, 20, &m) && movie_head(&m, b, n), "K4 half a copy is refused, and a clip is no film"); free(b);
    mp_clip(g_path, 100, 1, 4); b = load(g_path, &n); CHECK(n > CLIP_MOST && strstr(movie_clip(&m, b, n), "24 MB"), "K5 over 24 MB: refused by its head"); free(b);
}
static int fill(struct movie_ring *r, uint32_t now) { int rc, n = 0; while ((rc = ring_step(r, now, 0)) == RING_READS) n++; return rc == RING_REST ? n : -1; }
static void ring(void)
{
    static struct movie_ring r; struct ring_place *p; mp_film(g_path, "PLAIN", 1000, 1, 0);
    CHECK(!strcmp(ring_open(&r, "/nowhere/at.all", -1, 80), "it is not there any more") && r.fd == -1, "R1 no such file");
    CHECK(ring_open(&r, g_path, 81, 80) && !r.mem, "R2 the player needs its memory itself: nothing is taken");
    CHECK(!ring_open(&r, g_path, 1000, 80) && r.places == 8 && r.bytes <= RING_BYTES, "R3 open: 8 places");
    CHECK(fill(&r, 0) > 8 && ring_has(&r, 0) && ring_has(&r, 7) && !ring_has(&r, 8) && r.pieces == 8, "R4 the first 8 pieces, then it rests");
    p = ring_take(&r, 0); fill(&r, 1); CHECK(p && ring_has(&r, 7) && !ring_has(&r, 8) && p->f.pictures == 40, "R5 the first one is in use: it is not written over");
    if (p) ring_give(p); fill(&r, 1); CHECK(ring_has(&r, 8) && !ring_has(&r, 0) && !ring_take(&r, 0), "R6 given back: the next one takes its place");
    fill(&r, 20); CHECK(ring_has(&r, 20) && ring_has(&r, 24) && !ring_has(&r, 8), "R7 a jump: from there on, to the end of the film"); ring_step(&r, 3, 0); ring_step(&r, 11, 0); fill(&r, 11); CHECK(ring_has(&r, 11) && !ring_has(&r, 3), "R8 two jumps: what is not wanted any more is not read to its end");
    if (truncate(g_path, 300000)) abort(); int rc = 0; for (int i = 0; i < 9 && rc != RING_GONE; i++) rc = ring_step(&r, 20, 0); CHECK(rc == RING_GONE && ring_has(&r, 12) + ring_has(&r, 13) + ring_has(&r, 14) + ring_has(&r, 15) >= 3, "R9 the stick is gone: it says so, and what was read is still there"); ring_close(&r);
    mp_film(g_path, "PLAIN", 200, 1, 1); ring_open(&r, g_path, -1, 80); fill(&r, 0); p = ring_take(&r, 2); CHECK(p && p->bad && r.broken == 1, "R10 a broken piece is there, and known as broken"); if (p) ring_give(p); ring_close(&r);
    mp_film(g_path, "PLAIN", 200, 1, 3); CHECK(ring_open(&r, g_path, -1, 80) && !r.mem && !r.list, "R11 a damaged list: refused, nothing is kept");
    /* over 2 GB: 1500 pieces of 2 MB that nobody reads (a hole in the file), and three real ones behind them */
    enum { HOLES = 1500 }; int pictures = (HOLES + 3) * 40; uint32_t at = 96, bytes = 4 * (HOLES + 4); uint8_t h[96], *l = malloc(bytes), *f = malloc(MP_PIECE_MOST); int fd = open64(g_path, O_RDWR | O_CREAT | O_TRUNC, 0600);
    for (int i = 0; i < HOLES + 3; i++) { uint32_t n = i < HOLES ? MOVIE_LARGE : mp_piece(f, i * 40, 40, 2); plain_u32(l + 4 * i, at); if (i >= HOLES && pwrite64(fd, f, n, at) != (ssize_t)n) abort(); at += n; }
    plain_u32(l + 4 * (HOLES + 3), at); mp_head(h, at + bytes, pictures, 2, at, MOVIE_LARGE, "LARGE", l, bytes); if (pwrite64(fd, l, bytes, at) != (ssize_t)bytes || pwrite64(fd, h, 96, 0) != 96) abort(); close(fd); free(l);
    const char *why = ring_open(&r, g_path, -1, 80); if (!why) fill(&r, HOLES); p = why ? NULL : ring_take(&r, HOLES + 2);
    CHECK(!why && r.places == 3 && at > 0x80000000u && p && !p->bad && !r.broken && p->f.pictures == 40, "R12 a film of 3 GB: the pieces behind 2 GB are read"); if (p) ring_give(p); if (!why) ring_close(&r); free(f); unlink(g_path);
}
static void clip_ring(void)
{
    static struct movie_ring r; struct ring_place *p; static struct movie_voice v; float b[128]; uint32_t n = mp_clip(g_path, 2400, 2, 0); int mb = (int)(n >> 20), steps;
    CHECK(mb >= 5 && strstr(ring_open(&r, g_path, 80 + mb + 1, 80), "memory") && !r.mem && r.fd == -1, "L1 a clip of 2 minutes that the memory has no room for: refused, nothing is taken");
    CHECK(!ring_open(&r, g_path, 80 + mb + 2, 80) && r.places == 1 && !r.list && r.bytes >= n && r.bytes < n + 4096, "L2 one more MB: open, one place of its size");
    CHECK(ring_step(&r, 0, 0) == RING_READS && r.sum == RING_READ && !ring_has(&r, 0), "L3 it comes in steps of 64 KB, and is there only when it is whole"); steps = 1 + fill(&r, 0);
    CHECK(steps == (int)((n + RING_READ - 1) / RING_READ) && r.sum == n && ring_has(&r, 0) && !r.broken && r.pieces == 1, "L4 all of it"); unlink(g_path); CHECK(ring_step(&r, 0, 0) == RING_REST, "L5 after that the stick is not asked any more");
    p = ring_take(&r, 0); CHECK(p && !p->bad && p->f.pictures == 2400, "L6 a clip as VJ View has it"); if (p) ring_give(p);
    CV_SET(v.ring, &r); mv_jump(&v, 100 * CLIP_RATE + 77); mv_go(&v, 1); int loud = 0; for (int i = 0; i < 700; i++) { memset(b, 0, sizeof b); mv_alive(&v); mv_run(&v, b, 64); for (int k = 0; k < 128; k++) loud += fabsf(b[k]) > 0.01f; }
    CHECK(loud > 1000 && mv_place(&v) == 100 * CLIP_RATE + 77 + 700 * 64, "L7 a jump into its middle, to the very frame: it sounds from there"); mv_let_go(&v); ring_close(&r); CHECK(!r.mem && r.fd == -1, "L8 closed: its memory is back");
    mp_clip(g_path, 100, 2, 3); CHECK(!ring_open(&r, g_path, -1, 80) && fill(&r, 0) > 0 && !r.broken && r.f.frames == 100 * 2205, "L9 its sound is a second shorter than its pictures: they say how long it is"); memset(&v, 0, sizeof v); CV_SET(v.ring, &r); mv_jump(&v, 0); mv_go(&v, 1);
    loud = 0; for (uint32_t i = 0; i < r.f.frames / 64 + 9; i++) { memset(b, 0, sizeof b); mv_alive(&v); mv_run(&v, b, 64); if (i * 64 > r.f.frames - 40000) for (int k = 0; k < 128; k++) loud += b[k] != 0; } CHECK(!loud && mv_place(&v) == r.f.frames, "L10 it runs to the end of them, silent at last"); mv_let_go(&v); ring_close(&r);
    mp_clip(g_path, 300, 1, 1); CHECK(!ring_open(&r, g_path, -1, 80) && fill(&r, 0) > 0 && r.broken == 1 && (p = ring_take(&r, 0)) && p->bad, "L11 a damaged one is known as broken once it is read"); if (p) ring_give(p); ring_close(&r);
    mp_clip(g_path, 300, 1, 2); CHECK(strstr(ring_open(&r, g_path, -1, 80), "incomplete") && !r.mem, "L12 half a copy: refused before anything is read");
    mp_clip(g_path, 900, 1, 0); ring_open(&r, g_path, -1, 80); ring_step(&r, 0, 0); if (truncate(g_path, 90000)) abort(); int rc = 0; for (int i = 0; i < 9 && rc != RING_GONE; i++) rc = ring_step(&r, 0, 0); CHECK(rc == RING_GONE && !ring_has(&r, 0), "L13 the stick goes while it is read: it says so, and half a clip never plays"); ring_close(&r);
    n = mp_clip(g_path, 12900, 0, 0); CHECK(n > (23u << 20) && n <= CLIP_MOST && !ring_open(&r, g_path, 200, 80) && fill(&r, 0) > 370 && !r.broken && ring_has(&r, 0), "L14 one of nearly 24 MB"); ring_close(&r); unlink(g_path);
}
static void voice(void)
{
    static struct movie_ring r; static struct movie_voice v; float b[128], want[128]; int far = 0, loud = 0;
    mp_film(g_path, "PLAIN", 190, 2, 0); ring_open(&r, g_path, -1, 80); fill(&r, 0);
    memset(b, 0, sizeof b); CHECK(!mv_run(&v, b, 64) && !b[9], "V1 nothing asked for: silence");
    CV_SET(v.ring, &r); mv_jump(&v, 0); mv_go(&v, 1); struct clip_snd s = { .next = UINT32_MAX }; uint32_t at = 0, was = 99;
    for (; at + 64 <= r.f.frames; at += 64) {
        int16_t q[256]; memset(b, 0, sizeof b); mv_alive(&v); mv_run(&v, b, 64);
        for (int i = 0; i < 64; i++) { uint32_t k = movie_piece_at(&r.f, at + (uint32_t)i); struct ring_place *p = ring_take(&r, k); if (k != was) { s.next = UINT32_MAX; was = k; } clip_sound(&s, &p->f, at + (uint32_t)i - movie_piece_frame(&r.f, k), q + 2 * i, 1); ring_give(p); }
        for (int i = 0; i < 128; i++) { want[i] = liz_fit(0, CV_LEVEL / 32768 * q[i]); if (at > 200 && at + 300 < r.f.frames && fabsf(want[i] - b[i]) > 1e-6f) far++; if (fabsf(b[i]) > 0.01f) loud++; }
    }
    CHECK(!far && loud > 1000 && mv_place(&v) == at, "V2 every sample of the film, over all the seams between its pieces");
    for (int i = 0; i < 20; i++) { mv_alive(&v); mv_run(&v, b, 64); } memset(b, 0, sizeof b); mv_run(&v, b, 64); CHECK(mv_place(&v) == r.f.frames && !b[5], "V3 at the end it stays there, silent");
    mv_jump(&v, 100000); CHECK(mv_place(&v) == 100000, "V4 a jump: the place is the new one at once"); mv_alive(&v); mv_run(&v, b, 64); CHECK(mv_place(&v) == 100064, "V5 and it goes on from there");
    for (int i = 0; i < 9; i++) mv_run(&v, b, 64); mv_go(&v, 0); int n = 0; while (mv_run(&v, b, 64) && n < 50) n++; at = mv_place(&v); mv_run(&v, b, 64); CHECK(n <= 3 && mv_place(&v) == at, "V6 pause: silent after 3 ms, and the place stands");
    mv_jump(&v, 5000); CHECK(mv_place(&v) == 5000, "V7 a jump while it stands"); mv_run(&v, b, 64); CHECK(mv_place(&v) == 5000 && !v.gain, "V8 does not start it");
    mv_go(&v, 1); for (n = 0; n < 2000 && mv_run(&v, b, 64) && v.gain >= 0 && (n < 5 || v.gain); n++) { } CHECK(n > 300 && n < 400 && !v.gain, "V9 nobody says that he is there: it falls silent by itself after half a second");
    /* the ring runs dry: 10 pieces of film, and only the first one is there */
    ring_close(&r); mp_film(g_path, "PLAIN", 400, 1, 0); ring_open(&r, g_path, -1, 80); while (!ring_has(&r, 0)) ring_step(&r, 0, 0);
    mv_go(&v, 1); mv_jump(&v, 0); CV_SET(v.dry, 0); float last = 1; for (int i = 0; i < 1500; i++) { mv_alive(&v); memset(b, 0, sizeof b); mv_run(&v, b, 64); if (mv_place(&v) == 88200 && last == 1) last = fabsf(b[2 * (88200 % 64) - 2]); }
    CHECK(mv_place(&v) == 88200 && v.dry > 50 && last < 0.003f, "V10 the next piece is not there: it ends softly, and the film stands"); fill(&r, 1); for (int i = 0; i < 10; i++) { mv_alive(&v); mv_run(&v, b, 64); } CHECK(mv_place(&v) == 88200 + 640, "V11 it is there: on, without a hole");
    ring_close(&r); mp_film(g_path, "PLAIN", 200, 0, 1); ring_open(&r, g_path, -1, 80); fill(&r, 0); mv_jump(&v, 0); n = 0; for (uint32_t i = 0; i < r.f.frames / 64 + 9; i++) { memset(b, 0, sizeof b); mv_alive(&v); mv_run(&v, b, 64); for (int k = 0; k < 128; k++) n += b[k] != 0; }
    CHECK(!n && mv_place(&v) == r.f.frames, "V12 a silent film with a broken piece: the clock runs to its end"); mv_let_go(&v); CHECK(mv_free(&v) && !mv_run(&v, b, 64), "V13 let go"); ring_close(&r); unlink(g_path);
}
/* three threads at once: reading, sound, picture, with jumps */
static struct movie_ring T; static struct movie_voice U; static int t_stop, t_wrong, t_seen, t_hand, t_firsts;
static void *t_read(void *a) { (void)a; while (!GET(t_stop)) if (ring_step(&T, movie_piece_at(&T.f, mv_place(&U)), GET(t_hand)) != RING_READS) usleep(300); return NULL; }
static void *t_sound(void *a) { float b[128]; (void)a; while (!GET(t_stop)) { memset(b, 0, sizeof b); mv_run(&U, b, 64); for (int i = 0; i < 128; i++) if (!(fabsf(b[i]) < 0.5f)) SET(t_wrong, 1); usleep(20); } return NULL; }
static void *t_draw(void *a)
{
    static struct clip_dec d; int was = -1; clip_dec_reset(&d); (void)a;
    while (!GET(t_stop)) {
        uint32_t at = mv_place(&U); if (at >= T.f.frames) at = T.f.frames - 1;
        uint32_t k = movie_piece_at(&T.f, at), pic = at / 2205; struct ring_place *p = ring_take(&T, k);
        if (!p && (p = ring_take_first(&T, k))) {
            was = -1; d.shown = -1; if (clip_decode(&d, &p->one, 0)) SET(t_wrong, 4);
            ring_give(p); if (abs((int)(d.pic[d.cur][200 * 400 + 200] & 255) - plain_grey((int)k * 40)) > 3) SET(t_wrong, 5);
            SET(t_firsts, t_firsts + 1); usleep(500); continue;
        }
        if (!p) { usleep(200); continue; }
        if ((int)k != was) { was = (int)k; d.shown = -1; }
        for (int i; (i = clip_next(&d, &p->f, pic - k * 40)) >= 0;) if (clip_decode(&d, &p->f, (uint32_t)i)) SET(t_wrong, 2);
        ring_give(p); __atomic_fetch_add(&t_seen, 1, __ATOMIC_SEQ_CST);
        int g = (int)(d.pic[d.cur][200 * 400 + 200] & 255), w = plain_grey((int)pic); if (abs(g - w) > 3) SET(t_wrong, 3);
        usleep(500);
    }
    return NULL;
}
static void hand_ring(void)                     /* the reader with a hand on the film */
{
    static struct movie_ring r; struct ring_place *p; static struct clip_dec d; int g, n;
    mp_film(g_path, "PLAIN", 1000, 1, 0); if (ring_open(&r, g_path, 1000, 80)) abort();
    clip_dec_reset(&d);
    fill(&r, 10); ring_step(&r, 4, 1); p = ring_take_first(&r, 4); CHECK(!ring_has(&r, 4) && p && p->one.pictures == 1 && r.firsts == 1, "R20 a hand: after one read of 64 KB the first picture of its piece is here");
    d.shown = -1; g = p && !clip_decode(&d, &p->one, 0) ? (int)(d.pic[d.cur][200 * 400 + 200] & 255) : -1; CHECK(abs(g - plain_grey(160)) <= 3, "R21 and it is that picture"); if (p) ring_give(p);
    CHECK(!ring_take_first(&r, 5) && !ring_take(&r, 4), "R22 no other one, and the piece itself is not");
    ring_step(&r, 7, 1); CHECK((p = ring_take_first(&r, 7)) && !ring_take_first(&r, 4), "R23 the hand is further on: that piece at once, the other one is left"); if (p) ring_give(p);
    for (n = 0; !ring_has(&r, 7) && n < 99; n++) ring_step(&r, 7, 1); for (g = 0; !ring_has(&r, 6) && g < 99; g++) ring_step(&r, 7, 1); CHECK(n < 40 && g < 40 && !ring_has(&r, 8), "R24 then all of it, then the one before it"); while (ring_step(&r, 7, 1) == RING_READS) { }
    for (n = 0, g = 5; g <= 12; g++) n += ring_has(&r, (uint32_t)g); CHECK(n == 8, "R25 and in the end two behind it and five after it");
    n = (int)r.pieces; while (ring_step(&r, 8, 1) == RING_READS) { } CHECK((int)r.pieces == n + 1 && ring_has(&r, 6) && ring_has(&r, 13), "R26 one piece on: one is read"); while (ring_step(&r, 0, 1) == RING_READS) { } CHECK(ring_has(&r, 0) && ring_has(&r, 1), "R27 at the start"); while (ring_step(&r, 24, 1) == RING_READS) { } CHECK(ring_has(&r, 24) && ring_has(&r, 22), "R28 at the end");
    fill(&r, 24); p = ring_take_first(&r, 24); ring_step(&r, 2, 1); ring_step(&r, 2, 1); CHECK(p && !memcmp(p->one.p, "RRCLIP1", 7) && ring_take_first(&r, 2), "R29 one that is looked at is not written over: another place is taken"); if (p) ring_give(p); ring_close(&r);
    mp_clip(g_path, 300, 1, 0); ring_open(&r, g_path, -1, 80); ring_step(&r, 0, 1); CHECK(!ring_take_first(&r, 0) && !r.firsts, "R30 a clip has none: it is shown when all of it is here"); ring_close(&r);
    /* the first picture of a piece that was made wrong on purpose never leads outside */
    static struct movie_file m; uint32_t size, k; mp_film(g_path, "PLAIN", 190, 1, 0); uint8_t *b = load(g_path, &size); struct clip_file c; const char *why = movie_head(&m, b, size), *w2 = why ? why : movie_list(&m, b, b + m.list); uint32_t from = movie_piece_from(&m, 1), len = movie_piece_from(&m, 2) - from;
    CHECK(!w2 && movie_piece_first(&m, 1, b + from, len, &c) && !movie_piece_first(&m, 1, b + from, 100, &c) && !movie_piece_first(&m, 4, b + from, len, &c), "F7 the first picture: with enough of the piece, not with 100 bytes, not as another piece with fewer pictures");
    srand(7); for (int i = 0; i < 4000; i++) { k = 200 + (uint32_t)rand() % (len - 200); uint8_t *q = malloc(k); memcpy(q, b + from, k); q[CLIP_HEAD + rand() % 12] ^= (uint8_t)(1 + rand() % 255); if (i % 3 == 0) q[300 % k] ^= 0x55; if (movie_piece_first(&m, 1, q, k, &c)) { d.shown = -1; clip_decode(&d, &c, 0); } free(q); }
    CHECK(1, "F8 4000 damaged ones, each in memory of just its size: never a byte outside"); free(b); unlink(g_path);
}
static struct movie_file h_of(int seconds) { return (struct movie_file){ .frames = (uint32_t)seconds * CLIP_RATE, .rate_x100 = 2000 }; }
static void hand(void)
{
    struct movie_hand h; struct movie_file f = h_of(5400); long t = 1000; uint32_t at = 100 * CLIP_RATE; int k;
    mh_begin(&h, &f, 0); CHECK(mh_runs(&h) && h.last == 5395u * CLIP_RATE && h.round == 30 * CLIP_RATE, "H1 90 minutes: it plays, once round is 30 s, the end is 5 s before the end");
    mh_play(&h); CHECK(!mh_runs(&h), "H2 PLAY: it stands"); CHECK(mh_cue(&h, 1, at) == 2 && h.cue == at && !mh_cue(&h, 0, at) && !mh_runs(&h), "H3 CUE there: the cue point"); CHECK(!mh_cue(&h, 1, at) && mh_runs(&h), "H4 CUE on it: plays while held"); CHECK(mh_cue(&h, 0, at + 9999) == 1 && !mh_runs(&h), "H5 let go: back");
    mh_cue(&h, 1, at); mh_play(&h); CHECK(mh_runs(&h) && !mh_cue(&h, 0, at + 9999) && mh_runs(&h), "H6 PLAY while CUE is held: it plays on"); CHECK(mh_cue(&h, 1, at * 2) == 1 && !mh_runs(&h) && !mh_cue(&h, 0, at) && h.cue == at, "H7 CUE while it plays: back to the cue point, which stays");
    mh_play(&h); k = 0; for (int i = 0; i < 5; i++) k += mh_wheel(&h, i & 1 ? -1 : 1, at, t += 10); CHECK(!k && mh_runs(&h), "H8 a wheel that shakes: nothing"); t += 1000; for (int i = 0; i < 5; i++) k += mh_wheel(&h, 1, at, t += 300); CHECK(!k, "H9 nor single steps now and then");
    t += 1000; for (int i = 0; i < 72; i++) mh_wheel(&h, 5, at, t += 20); CHECK(h.scrubs && !mh_runs(&h) && !h.back && abs((int)(h.at - at) - h.round / 2) < h.round / 50, "H10 half round in 1.4 s: 15 s on, silent"); CHECK(!mh_rests(&h, t + 200) && mh_rests(&h, t + 260) && !mh_rests(&h, t + 270) && mh_runs(&h), "H11 a quarter of a second without a step: it rests, once, and plays on");
    t += 1000; at = h.at; for (int i = 0; i < 72; i++) mh_wheel(&h, -5, at, t += 20); CHECK(h.back && abs((int)(at - h.at) - h.round / 2) < h.round / 50, "H12 back the same way"); mh_rests(&h, t += 300);
    at = 0; for (k = 0; k < 3000 && h.at < h.last; k++) mh_wheel(&h, 14, at, t += 10); printf("  90 minutes with two turns a second: %.1f s\n", k / 100.); CHECK(k > 500 && k < 2500 && h.at == h.last, "H13 fast: through 90 minutes in 5 to 25 s, and it stops at the end"); for (k = 0; k < 9000 && h.at; k++) mh_wheel(&h, -14, at, t += 10); CHECK(!h.at, "H14 and at the start"); mh_rests(&h, t += 300);
    mh_touch(&h, 1, 1); CHECK(!mh_runs(&h), "H15 a hand on the top: it stands"); CHECK(mh_wheel(&h, 1, 50000, t += 10) && h.at > 50000 && !mh_rests(&h, t + 5000), "H16 under it one step counts, and it does not rest"); mh_touch(&h, 0, 1); mh_touch(&h, 1, 0); CHECK(!mh_runs(&h), "H17 the other hand is still there"); mh_touch(&h, 0, 0); CHECK(mh_rests(&h, t + 5000) && mh_runs(&h), "H18 both away: it plays on");
    mh_play(&h); t += 9000; mh_wheel(&h, 40, 80000, t); mh_rests(&h, t += 300); CHECK(!mh_runs(&h), "H19 in a pause the wheel leaves it in a pause"); h.scrubs = 1; CHECK(mh_cue(&h, 1, 90000) == 2 && !h.scrubs && h.cue == 90000, "H20 CUE while the wheel still turns, in a pause: the cue point is where it is seen");
    f = h_of(20); mh_begin(&h, &f, 19 * CLIP_RATE); CHECK(h.cue == 0 && h.round == 5 * CLIP_RATE && h.last == 20 * CLIP_RATE - 20 * CLIP_RATE / 8, "H21 a clip of 20 s: once round is 5 s, a cue point behind the end is none");
}
static void threads(void)
{
    pthread_t th[3]; mp_film(g_path, "PLAIN", 4000, 2, 0); ring_open(&T, g_path, -1, 80); mv_jump(&U, 0); CV_SET(U.ring, &T); mv_go(&U, 1);
    pthread_create(&th[0], NULL, t_read, NULL); pthread_create(&th[1], NULL, t_sound, NULL); pthread_create(&th[2], NULL, t_draw, NULL); srand(3);
    for (int i = 0; i < 400; i++) { mv_alive(&U); if (i % 9 == 0) mv_jump(&U, movie_piece_frame(&T.f, (uint32_t)rand() % T.f.pieces)); SET(t_hand, i / 25 & 1); if (i % 50 == 30) mv_go(&U, 0); if (i % 50 == 40) mv_go(&U, 1); usleep(5000); }
    SET(t_stop, 1); for (int i = 0; i < 3; i++) pthread_join(th[i], NULL);
    printf("  %d pictures, %d first ones, %u pieces read, wrong %d\n", t_seen, t_firsts, (unsigned)T.pieces, t_wrong); CHECK(!t_wrong && t_firsts > 5 && t_seen > 100 && T.pieces > 40, "T1 reading, sound and picture at once, with jumps: each picture is the one of its frame"); ring_close(&T); unlink(g_path);
}
int main(void)
{
    char t[] = "/tmp/rrmovieXXXXXX"; if (mkstemp(t) < 0) return 2; snprintf(g_path, sizeof g_path, "%s", t);
    file(); clip_file(); ring(); clip_ring(); hand_ring(); hand(); voice(); threads();
    RESULT();
}
