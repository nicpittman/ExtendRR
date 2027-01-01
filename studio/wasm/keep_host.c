/* keep_host.c -- ExtendRR Studio: what stands under "Songs play on without the stick" (source/src/mods/keep). A song file here is so
 * many zeros: Studio holds no songs and plays none. The way from a deck to its open file, the hand that pulls the stick and what the
 * player does then are the player's side and are modelled; the copy, who may still read it and what is said are ExtendRR' own code.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#ifdef LIS_VPTR
#define AT(object, offset) (*(uint32_t *)(void *)((char *)(object) + (offset)))
#define ADDR(p) ((uint32_t)(uintptr_t)(p))
enum { SONG_BYTES = 2 * 1024 * 1024, FIRST_FILE = 40, STOCK_BEATS = 4, AHEAD = 770000,
       KIND_AT = 0x68 + 0x319 };                 /* where the player's own load leaves the stick, as in source/tests/keep_layout.h: on purpose not PBS_KIND, which is what is tried here */
/* One song a deck has open: its file reader, the stream with pages, the stream on the stick. A new load takes the other place */
static struct song { uint32_t reader[READER_LENGTH / 4 + 2]; uint32_t pages[(PBS_FROM + 8) / 4]; uint64_t stream[LIS_SEEK / 8 + 1]; int open; } g_song[2][2];
static uint8_t g_out[4];                         /* the sticks that a hand has pulled, by kind */
static uint32_t g_manager[(USM_PLAYER + 16) / 4], g_ui[2][64];

static void *f_stream_gone(void *s) { return s; }
static int f_stream_read(void *s, void *buf, int n) { (void)s; (void)buf; (void)n; return 0; }
static int f_unload(uint32_t manager, int deck) { (void)manager; (void)deck; return 0; }      /* engine.js: the loop, or the deck is empty */
static void f_mute(uint32_t player, int on, int kind) { (void)player; (void)on; (void)kind; }
static int f_loops(int deck) { return sim_decks[deck & 1].playing; }
static void f_answer(uint32_t player, int loops, int done) { (void)player; (void)loops; (void)done; }
const sim_entry SIM_KEEP_CODE[] = {
    SIM_FN(LIS_D0, f_stream_gone), SIM_FN(LIS_READ, f_stream_read), SIM_FN(USM_UNLOAD, f_unload), SIM_FN(PLSK_MUTE, f_mute), SIM_FN(UI_EMLOOP, f_loops), SIM_FN(UIP_EMRESULT, f_answer),
    { 0, NULL, NULL },
};
void sim_keep_begin(void)                        /* the player is on: the words the module looks at before it touches anything */
{
    static const uint32_t W[][2] = { KEEP_CODE, KEEP_GONE_CODE, { LIS_SLOT_D0, LIS_D0 }, { LIS_SLOT_READ, LIS_READ }, { USM_UNLOAD, USM_UNLOAD_W0 }, { USM_UNLOAD + 4, USM_UNLOAD_W1 },
        { PLSK_MUTE, PLSK_MUTE_W0 }, { PLSK_MUTE + 4, PLSK_MUTE_W1 }, { UI_EMLOOP, UI_EMLOOP_W0 }, { UI_EMLOOP + 4, UI_EMLOOP_W1 },
#ifdef KEEP_BEAT_CODE
        KEEP_BEAT_CODE, KEEP_LOOP_CODE, KEEP_JUMP_CODE, { DJ_BEATLOOP, DJ_BEATLOOP_W0 }, { DJ_BEATLOOP + 4, DJ_BEATLOOP_W1 }, { DJ_LOOPCUT, DJ_LOOPCUT_W0 }, { DJ_LOOPCUT + 4, DJ_LOOPCUT_W1 }, { DJ_EMLOOP, DJ_EMLOOP_W0 }, { DJ_EMLOOP + 4, DJ_EMLOOP_W1 }, { EMLOOP_BEATS, 1u << 16 | STOCK_BEATS },
#endif
    };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) *(volatile uint32_t *)(uintptr_t)W[i][0] = W[i][1];
}
/* The deck has another song, or none (path NULL). path: the first bytes of the reader's object, READER_FILE in it is ours */
void sim_keep_song(int d, int turn, char *path, int kind)
{
    struct song *s = &g_song[d][turn];
    for (int i = 0; i < 2; i++) if (g_song[d][i].open) { g_song[d][i].open = 0; SLOT(void *(*)(void *), LIS_SLOT_D0)(g_song[d][i].stream); }
    if (!path) return;
    memset(s, 0, sizeof *s);
    AT(s->stream, 0) = LIS_VPTR; AT(s->stream, LIS_FILE) = ADDR(s); *(int64_t *)(void *)((char *)s->stream + LIS_LEN) = SONG_BYTES;
    AT(s->pages, 0) = PAGE_STREAM_VPTR; U8(s->pages, KIND_AT) = (uint8_t)kind; AT(s->pages, PBS_SOURCE) = ADDR(s->stream);
    AT(s->reader, WAV_STREAM_OFF) = ADDR(s->pages);
    snprintf((char *)s->stream + LIS_PATH, 32, "/song%d/%u", kind, (unsigned)sim_decks[d].id);      /* its name on the stick: so it is found again when that is back */
    AT(path, READER_FILE) = ADDR(s->reader);
    s->open = 1;
}
/* How long the song is, in frames: only while all of it is in memory. What a deck does with a part of its song (keep_rescue.c) needs a decoder, and there is none here */
void sim_keep_length(int d, int frames) { for (int i = 0; i < 2; i++) if (g_song[d][i].open) AT(g_song[d][i].reader, READER_LENGTH) = (uint32_t)frames; }
/* host.c: the file behind the player's FILE, opened a second time by its number */
int sim_song_file(const FILE *f)
{
    for (int i = 0; i < 4; i++) if ((const void *)f == (const void *)&g_song[i / 2][i % 2]) return FIRST_FILE + i;
    return -1;
}
size_t sim_song_size(const char *path)           /* 0 = no such file */
{
    if (!strncmp(path, "/song", 5)) return g_out[(path[5] - '0') & 3] ? 0 : SONG_BYTES;
    int n = !strncmp(path, "/proc/self/fd/", 14) ? atoi(path + 14) - FIRST_FILE : -1;
    return n >= 0 && n < 4 && g_song[n / 2][n % 2].open ? SONG_BYTES : 0;
}
/* A hand pulls a stick (there = 0) or puts it back. The answer: the decks that play on with their song, bit 0 = deck 1; what the others do is
 * the stock player's (engine.js) */
EXPORT(studio_stick) int studio_stick(int kind, int there)
{
    int keep = 0; void *hook;
    if (kind != 2 && kind != 3) return 0;
    g_out[kind] = !there;
    for (int d = 0; d < 2 && !there; d++) {
        if (sim_decks[d].load_state != 18 || sim_decks[d].kind != kind) continue;
#ifdef EMLOOP_BEATS                              /* so much of the song is decoded already (keep_beat.c) */
        sim_decoded(d, AHEAD);
#endif
        U8(g_ui[d], UIP_CHANNEL) = (uint8_t)(d + 1);
        U8(g_manager, USM_STEP + d) = 1; U8(g_manager, USM_FLAGS) = 0; AT(g_manager, USM_KIND) = (uint32_t)kind; AT(g_manager, USM_PLAYER + 4 * d) = ADDR(g_ui[d]);
        if (!sim_hook_at(USM_UNLOAD, &hook)) continue;
        ((int (*)(uint32_t, int))hook)(ADDR(g_manager), d);
        if (U8(g_manager, USM_STEP + d) == 2 && sim_hook_at(UI_EMLOOP, &hook) && ((int (*)(int))hook)(d)) keep |= 1 << d;      /* the library asks before it clears the deck */
    }
    studio_lib_present(kind, there);
    return keep;
}
EXPORT(studio_stick_loop) int studio_stick_loop(void)       /* how many beats the player's own emergency loop has now */
{
#ifdef EMLOOP_BEATS
    return *(volatile uint16_t *)(uintptr_t)EMLOOP_BEATS;
#else
    return STOCK_BEATS;
#endif
}
#endif
