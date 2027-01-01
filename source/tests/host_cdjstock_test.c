/* host_cdjstock_test.c -- ExtendRR: host test of the copy of the player's own waveform (src/mods/cdjview/cdjstock.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's memory is a table here: a song comes in in parts, changes its colours, goes away, and gives nonsense.
 *   cc -std=gnu17 -g -O1 -w -fsanitize=address,undefined -o /tmp/st tests/host_cdjstock_test.c -lpthread && /tmp/st
 */
#include "host.h"
#include <pthread.h>
#undef uint32_t                                         /* no pointer of this machine goes through a word of the player here */
static int t_reads;
#include "../src/mods/cdjview/cdjstock.c"
enum { N = 30000, OWNER = 0x5000000, BLOCK = 0x5100000, DATA = 0x6000000 };
static uint8_t t_e[2][N * 8]; static uint32_t t_count[2] = { N, N }, t_at[2] = { DATA, DATA + 0x800000 }; static uint32_t t_id[2] = { 7, 8 };
int rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = 18; *kind = 1; *id = t_id[d]; return 0; }
static int t_bad, t_word; static uint8_t t_w[2][300 * 6];      /* the memory is gone; one word of the code is another */
int rrp_peek(uint32_t a, void *out, size_t n)
{
    static const uint32_t W[][2] = WV_ENTRY_CODE; t_reads++;
    if (n > 4096 || t_bad) return -1;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (a == W[i][0]) { uint32_t v = W[i][1] ^ (uint32_t)(t_word && i == 5); memcpy(out, &v, 4); return 0; }
    static const uint32_t X[][2] = WV_WHOLE_CODE; for (unsigned i = 0; i < sizeof X / sizeof *X; i++) if (a == X[i][0]) { memcpy(out, &X[i][1], 4); return 0; }
    for (uint32_t d = 0; d < 2; d++) {
        uint32_t v = 0; int hit = 1;
        if (a == WV_WHOLE + d * WV_WHOLE_STRIDE && n == sizeof t_w[d]) { memcpy(out, t_w[d], n); return 0; }
        if (a == WV_ST + d * 32 + 4) v = OWNER + d * 16; else if (a == OWNER + d * 16) v = BLOCK + d * 0x80000; else if (a == BLOCK + d * 0x80000) v = t_count[d]; else if (a == BLOCK + d * 0x80000 + 0x2ee18) v = t_at[d]; else hit = 0;
        if (hit) { memcpy(out, &v, 4); return 0; }
        if (a >= t_at[d] && a + n <= t_at[d] + sizeof t_e[d]) { memcpy(out, t_e[d] + (a - t_at[d]), n); return 0; }
    }
    return -1;
}
static void fill(int d, int from, int to, int rgb) { const uint16_t *B = rrp_stock_blue[STX_BLUE_LANE]; for (int i = from; i < to; i++) { uint8_t *p = t_e[d] + i * 8; uint16_t c = rgb ? (uint16_t)(i * 77 + 5) : B[i % 8]; p[0] = (uint8_t)(1 + i % 60); p[4] = (uint8_t)c; p[5] = (uint8_t)(c >> 8); } }
static int right(int d) { uint32_t n, g; const uint8_t *e = cdjv_stock_hold(d, &n, &g); int ok = e && n == t_count[d]; for (uint32_t i = 0; ok && i < n; i++) { const uint8_t *p = t_e[d] + i * 8; ok = e[i * 3] == (p[0] > 52 ? 52 : p[0]) && e[i * 3 + 1] == p[5] && e[i * 3 + 2] == p[4]; } cdjv_stock_done(); return ok; }
static uint32_t gen(int d) { uint32_t n, g; cdjv_stock_hold(d, &n, &g); cdjv_stock_done(); return g; }
static int none(int d) { uint32_t n, g; int ok = !cdjv_stock_hold(d, &n, &g) && !n; cdjv_stock_done(); return ok; }
static int t_stop;
static void *poll(void *a) { long t = 5000000; (void)a; while (!__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE)) { t += 1100; cdjv_stock_tick(t, t / 1100 % 9 != 0); } return NULL; }
int main(void)
{
    long now = 1000; int ok = 1;
    cdjv_stock_tick(now, 0); int r0 = t_reads; cdjv_stock_tick(now, 0); CHECK(r0 <= 10 && t_reads == r0 && none(0), "ST1 not wanted: only what the whole song's buffer holds when a song comes, once");
    cdjv_stock_tick(now, 1); CHECK(none(0) && none(1), "ST2 all heights 0: not there yet");
    fill(0, 0, N, 1); fill(1, 0, N / 3, 0); now += 1100; cdjv_stock_tick(now, 1); CHECK(right(0) && right(1), "ST3 a song in RGB and one that is half read: heights and colours as in the player, more than 52 is 52");
    fill(1, N / 3, N, 0); now += 1100; cdjv_stock_tick(now, 1); CHECK(right(1), "ST4 the rest of it comes in");
    uint32_t g = gen(0); int r = t_reads; now += 300; cdjv_stock_tick(now, 1); CHECK(t_reads == r, "ST5 one look a second");
    for (int i = 0; i < 40; i++) { now += 1100; cdjv_stock_tick(now, 1); } CHECK(gen(0) == g && right(0), "ST6 nothing changes: nothing new for the picture");
    CHECK(log_has("deck=1 30000 entries, 30000 not 0, colours") == 1 && log_has("deck=2 30000 entries, 30000 not 0, blue") == 1, "ST7 one line in the log for each song: how many, and blue or colours");
    r = t_reads; now += 1100; cdjv_stock_tick(now, 1); r = t_reads - r; CHECK(r <= 40, "ST8 later a few places a second");
    fill(0, 0, N, 0); now += 1100; cdjv_stock_tick(now, 1); CHECK(right(0) && gen(0) != g, "ST9 the DJ takes BLUE in UTILITY: within a second");
    for (int i = 0; i < 40; i++) { now += 1100; cdjv_stock_tick(now, 1); } fill(0, N - 700, N, 1); for (int i = 0; i < 120 && !right(0); i++) { now += 1100; cdjv_stock_tick(now, 1); } CHECK(right(0), "ST10 one small part changes: found too");
    t_count[0] = 20000; now += 1100; cdjv_stock_tick(now, 1); CHECK(right(0), "ST11 another song, shorter");
    { uint32_t n, h; const uint8_t *e = cdjv_stock_hold(0, &n, &h); uint8_t was = e[9]; fill(0, 0, N, 1); t_e[0][24] = 40; now += 1100; pthread_t th; 
      cdjv_stock_tick(now, 1); ok = e[9] == was; cdjv_stock_done(); } now += 1100; cdjv_stock_tick(now, 1); CHECK(ok && right(0), "ST12 a picture is being drawn: its copy stays, nobody waits, and the next look brings the new one");
    { uint32_t n, h; const uint8_t *w; cdjv_stock_hold(0, &n, &h); ok = !cdjv_stock_whole(0); cdjv_stock_done(); static const uint8_t RGB[6] = { 0x34, 0x12, 0x78, 0x56, 0x05 | 0x80, 0x02 }, BLU[6] = { 0, 0, 0, 0, 63, 0x30 };      /* outer 5, inner 10; outer 63, white 3 */
      for (int i = 0; i < 300; i++) { memcpy(t_w[0] + i * 6, RGB, 6); memcpy(t_w[1] + i * 6, BLU, 6); } now += 1100; cdjv_stock_tick(now, 1);
      cdjv_stock_hold(0, &n, &h); w = cdjv_stock_whole(0); ok &= w && !memcmp(w, (uint8_t[]){ 4, 4, 0x12, 0x34, 0x56, 0x78 }, 6); w = cdjv_stock_whole(1); ok &= w && !memcmp(w + 1794, (uint8_t[]){ 34, 0, (uint8_t)(rrp_stock_blue[STX_BLUE_OUTER][3] >> 8), (uint8_t)rrp_stock_blue[STX_BLUE_OUTER][3], (uint8_t)(rrp_stock_blue[STX_BLUE_INNER][3] >> 8), (uint8_t)rrp_stock_blue[STX_BLUE_INNER][3] }, 6); cdjv_stock_done();
      CHECK(ok, "ST12b the whole song: two heights as the player draws them, its colours with RGB, its two tables with BLUE"); uint32_t g2 = gen(0); now += 1100; cdjv_stock_tick(now, 1); CHECK(gen(0) == g2, "ST12c the same again: nothing new");
      /* another song, loaded from our list: the player fills this buffer only when it draws its own PLAY screen */
      t_id[0] = 9; now += 250; cdjv_stock_tick(now, 1); now += 1100; cdjv_stock_tick(now, 1); cdjv_stock_hold(0, &n, &h); ok = !cdjv_stock_whole(0) && cdjv_stock_whole(1); cdjv_stock_done(); now += 5000; cdjv_stock_tick(now, 1); cdjv_stock_hold(0, &n, &h); ok &= !cdjv_stock_whole(0); cdjv_stock_done(); CHECK(ok, "ST12d another song and the same whole song in the player: that is the old one, not shown");
      for (int i = 0; i < 300; i++) t_w[0][i * 6 + 4] = (uint8_t)(20 | 0x80); now += 1100; cdjv_stock_tick(now, 1); cdjv_stock_hold(0, &n, &h); w = cdjv_stock_whole(0); CHECK(w && w[0] == 16, "ST12e the player has filled it: shown"); cdjv_stock_done();
      t_id[1] = 10; now += 250; cdjv_stock_tick(now, 0); memset(t_w[1], 0x21, sizeof t_w[1]); now += 250; cdjv_stock_tick(now, 0); now += 1100; cdjv_stock_tick(now, 1); now += 1100; cdjv_stock_tick(now, 1); cdjv_stock_hold(1, &n, &h); CHECK(cdjv_stock_whole(1), "ST12f a song that came and was drawn while the waveform was 3-BAND: shown as soon as it is STOCK"); cdjv_stock_done(); }
    static const uint32_t BAD[] = { 0, 200001, 0xffffffffu }; for (int i = 0; i < 3; i++) { t_count[0] = BAD[i]; now += 1100; cdjv_stock_tick(now, 1); ok &= none(0); } CHECK(ok, "ST13 a count that cannot be: none");
    t_count[0] = N + 500; now += 1100; cdjv_stock_tick(now, 1); CHECK(none(0), "ST14 more than can be read: none"); t_count[0] = N; now += 1100; cdjv_stock_tick(now, 1); CHECK(right(0), "ST15 and there again");
    t_bad = 1; now += 1100; cdjv_stock_tick(now, 1); CHECK(none(0) && none(1), "ST16 the player gave the memory back: none"); t_bad = 0;
    now += 1100; cdjv_stock_tick(now, 1); ok = right(0); cdjv_stock_tick(now + 10, 0); CHECK(ok && none(0) && none(1), "ST17 Waveform is 3-BAND again: the copies go");
    pthread_t th; pthread_create(&th, NULL, poll, NULL); unsigned sum = 0; for (int i = 0; i < 3000; i++) { for (int d = 0; d < 2; d++) { uint32_t n, h; const uint8_t *e = cdjv_stock_hold(d, &n, &h); for (uint32_t k = 0; e && k < n; k += 97) sum += e[k * 3 + 2]; } cdjv_stock_done(); if (i % 64 == 0) usleep(1000); }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(th, NULL); cdjv_stock_tick(9000000, 0); CHECK(sum > 0 && none(0), "ST18 both threads at once: nothing torn, nothing left");
    RESULT();
}
