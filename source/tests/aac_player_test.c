/* aac_player_test.c -- ExtendRR: src/platform/mp4.c and aac.c with the AAC decoder of a real player program. Built and run by aac_player_test.sh.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   aac_player_test PROGRAM SONG.m4a OUT.s16     the song's sound, 16 bit left and right; then jumps, and 3000 damaged frames
 * Only the pages with the decoder and its tables are there: a call to anything else of the player ends in a fault.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <malloc.h>
#include <sys/mman.h>
#include "../src/platform/aac.h"
#include "../src/abi/rr108.h"
static uint8_t *g_f; static uint32_t g_n;
static const uint8_t *get(void *who, uint32_t at, uint32_t want) { (void)who; return at <= g_n && want <= g_n - at ? g_f + at : NULL; }
int rrp_peek(uint32_t a, void *o, size_t n) { if (a == 0x334a4u) { static const uint32_t C[][2] = { AAC_CODE }; memcpy(o, &C[sizeof C / sizeof *C - 1][1], n); return 0; } memcpy(o, (const void *)(uintptr_t)a, n); return 0; }
int main(int c, char **v)
{
    if (c < 4) return 2;
    int fd = open(v[1], O_RDONLY), bad = 0;
    if (mmap((void *)0x39f000, 0x7000, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_FIXED, fd, 0x397000) == MAP_FAILED || mmap((void *)0x489000, 0x6000, PROT_READ, MAP_PRIVATE | MAP_FIXED, fd, 0x481000) == MAP_FAILED) { perror("the program"); return 1; }
    FILE *f = fopen(v[2], "rb"); g_f = malloc(32 << 20); g_n = (uint32_t)fread(g_f, 1, 32 << 20, f); fclose(f);
    struct mp4_song s; struct aac a, b; int rc = mp4_open(&s, g_n, get, NULL);
    if (rc || aac_open(&a, s.rate, s.ch) || aac_open(&b, s.rate, s.ch)) { printf("FAIL not opened: %d\n", rc); return 1; }
    int16_t *all = malloc(s.n * 4096u), one[2048]; f = fopen(v[3], "wb");
    for (uint32_t k = 0; k < s.n; k++) bad += aac_read(&a, &s, k, get, NULL, all + 2048u * k) != 0;
    fwrite(all, 4096, s.n, f); fclose(f);
    /* jumps with the second decoder, and between them the first one goes on: neither knows of the other */
    int worst = 0; srand(3);
    for (int i = 0; i < 300; i++) {
        const uint32_t k = (uint32_t)rand() % s.n;
        bad += aac_read(&b, &s, k, get, NULL, one) != 0; for (int j = 0; j < 2048; j++) { const int d = abs(one[j] - all[2048u * k + (unsigned)j]); if (d > worst) worst = d; }
        const uint32_t m = (uint32_t)i % s.n; bad += aac_read(&a, &s, m, get, NULL, one) != 0; if (i > 2) bad += memcmp(one, all + 2048u * m, 4096) != 0;
    }
    printf("%s %u frames, %u Hz, %d channels; after 300 jumps the worst sample is %d off, wrong %d\n", bad || worst > 1 ? "FAIL" : "PASS", s.n, s.rate, s.ch, worst, bad);
    /* damaged frames: the decoder may say no, or give noise, but it has to stay in its room */
    enum { EDGE = 65536 }; uint8_t *room = malloc(EDGE * 2 + AAC_ROOM); memset(room, 0xa5, EDGE * 2 + AAC_ROOM); free(a.room); a.room = room + EDGE; memset(a.room, 0, AAC_ROOM); a.next = UINT32_MAX;
    int over = 0, fine = 0;
    for (int i = 0; i < 3000; i++) {
        const uint32_t k = (uint32_t)rand() % s.n; const struct mp4_frame *q = &s.f[k]; uint8_t was[8]; uint32_t at[8];
        for (int j = 0; j < 8; j++) { at[j] = q->at + (uint32_t)rand() % (j < 5 && q->len > 40 ? 40 : q->len); was[j] = g_f[at[j]]; g_f[at[j]] = (uint8_t)rand(); }
        fine += !aac_read(&a, &s, k, get, NULL, one);
        for (int j = 7; j >= 0; j--) g_f[at[j]] = was[j];
        for (int j = 0; j < EDGE; j++) over += room[j] != 0xa5 || room[EDGE + AAC_ROOM + j] != 0xa5;
        if (over) { printf("FAIL damaged frame %d: %d bytes outside its room\n", i, over); return 1; }
    }
    printf("%s 3000 damaged frames, all answered: %d, nothing outside the room\n", fine == 3000 ? "PASS" : "FAIL", fine);
    return bad || worst > 1 || fine != 3000;
}
