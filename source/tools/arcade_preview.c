/* arcade_preview.c -- runs one game of RR Arcade on a computer with scripted keys and writes pictures of it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Built and run by tools/arcade_preview.sh. Arguments: <folder> <players> <level 0..2> <script>
 * The script is lines, or parts between ';', in order of time. Times in ms of game:
 *   0 song 0 60000        music: made-up song 0 .. 3 from that ms on (without it: no music, 120 BPM)
 *   500 1 PLAY down       deck 1 or 2: PLAY CUE PAD1 PAD2 PAD3 PAD4 TOUCH, down / up / tap (tap: 60 ms)
 *   500 2 JOG 300         the wheel turns at so many steps a second until the next JOG
 *   2000 shot name        a picture, <folder>/name.png
 *   2000 film name 6 100  a sheet of 6 pictures 100 ms apart, half as large
 *   9000 end              (or after the last line)
 * It says the time per picture here, and how much of the sprites' room was used. With ARC_SEED: another seed.
 *   <folder> save|count ... : for tools/arcade_cost.sh only.
 */
#include <time.h>
#include "arcade_png.h"
#include "arcade_song.h"
#include "../src/mods/arcade/arc_int.h"

extern const struct arc_game GAME;
static struct { struct arc_canvas c; uint64_t state[ARC_STATE_MAX / 8]; struct arc_song song; struct made_song made; struct arc_music m; int which; } g;
static uint16_t g_sheet[ARC_PX_W * ARC_PX_H * 2];

struct line { long ms; int deck, bit, how, a, b; char word[40], name[40]; };      /* deck 0: word says what */
static struct line g_line[4000]; static int g_lines;
static const char *const KEY[] = { "PLAY", "CUE", "PAD1", "PAD2", "PAD3", "PAD4", "TOUCH" };
static int put_line(struct line l)
{
    if (g_lines == 4000) return 1;
    int i = g_lines++;
    while (i > 0 && g_line[i - 1].ms > l.ms) { g_line[i] = g_line[i - 1]; i--; }
    g_line[i] = l;
    return 0;
}
static int parse(char *t)
{
    for (char *s = strtok(t, ";\n"); s; s = strtok(NULL, ";\n")) {
        struct line l = { 0 }; char w[4][40] = { "", "", "", "" };
        while (*s == ' ' || *s == '\t') s++;
        if (!*s || *s == '#') continue;
        int n = sscanf(s, "%ld %39s %39s %39s %39s", &l.ms, w[0], w[1], w[2], w[3]);
        if (n < 2) { fprintf(stderr, "script: %s\n", s); return 1; }
        if (!strcmp(w[0], "1") || !strcmp(w[0], "2")) {
            l.deck = w[0][0] - '0'; l.bit = -1;
            if (!strcmp(w[1], "JOG")) { l.a = atoi(w[2]); put_line(l); continue; }
            for (int i = 0; i < 7; i++) if (!strcmp(w[1], KEY[i])) l.bit = i;
            if (l.bit < 0) { fprintf(stderr, "script: %s\n", s); return 1; }
            l.how = strcmp(w[2], "up") != 0; put_line(l);
            if (!strcmp(w[2], "tap")) { l.ms += 60; l.how = 0; put_line(l); }
        } else { snprintf(l.word, sizeof l.word, "%s", w[0]); snprintf(l.name, sizeof l.name, "%s", w[1]); l.a = atoi(w[2]); l.b = atoi(w[3]); put_line(l); }
    }
    return 0;
}
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
static double g_sum, g_most; static int g_pics;
static void draw(void)
{
    double a = now_ms();
    arc_canvas_begin(&g.c, GAME.full); GAME.draw(g.state, &g.c, &g.m); arc_canvas_end(&g.c);
    a = now_ms() - a; g_sum += a; g_pics++; if (a > g_most) g_most = a;
}
int main(int argc, char **argv)
{
    static char text[200000]; char path[600];
    if (argc == 5 && !strcmp(argv[2], "count")) {              /* n more pictures of what "save" left */
        snprintf(path, sizeof path, "%s/%s.state", argv[1], argv[3]); FILE *f = fopen(path, "rb");
        if (!f || fread(&g, 1, sizeof g, f) != sizeof g) { perror(path); return 1; }
        fclose(f);
        for (int i = 0; i < atoi(argv[4]); i++) draw();
        if (g_pics) printf("%.3f\n", g_sum / g_pics);
        return 0;
    }
    int save = argc == 6 && !strcmp(argv[5], "save");
    if (argc != 5 && !save) { fprintf(stderr, "see the head of tools/arcade_preview.c\n"); return 2; }
    FILE *f = fopen(argv[4], "r"); size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
    if (f) fclose(f); else snprintf(text, sizeof text, "%s", argv[4]);
    (void)n;
    if (parse(text) || !g_lines) return 2;
    int players = atoi(argv[2]), level = atoi(argv[3]), next = 0, over = 0, jog[2] = { 0 }, part[2] = { 0 }; uint32_t from = 0, start = 0; struct arc_input in[2] = { { 0 } };
    if (GAME.state_bytes > ARC_STATE_MAX) { fprintf(stderr, "%s wants %zu bytes of %u\n", GAME.id, GAME.state_bytes, ARC_STATE_MAX); return 1; }
    arc_canvas_clear(&g.c); g.which = -1;
    int film = 0, gap = 0, shot = 0; long film_at = 0; char film_name[40] = "";
    for (long ms = 0;; ms += ARC_STEP_MS) {
        int stop = 0, pics = 0; char name[4][40];
        for (int p = 0; p < 2; p++) { in[p].down = in[p].up = 0; memset(in[p].at_smp, 0, sizeof in[p].at_smp); }
        for (; next < g_lines && g_line[next].ms <= ms; next++) {
            struct line *l = &g_line[next];
            if (l->deck && l->bit < 0) jog[l->deck - 1] = l->a;
            else if (l->deck) {
                struct arc_input *k = &in[l->deck - 1]; uint8_t b = (uint8_t)(1 << l->bit);
                if (l->how) { k->held |= b; k->down |= b; if (l->bit < 6) k->at_smp[l->bit] = (int32_t)(((uint64_t)(l->ms - start) + from) * 441 / 10); } else { k->held &= (uint8_t)~b; k->up |= b; }
            } else if (!strcmp(l->word, "song")) { g.which = atoi(l->name); if (g.which >= SONGS) return 2; song_make(&g.made, g.which); from = (uint32_t)l->a; start = (uint32_t)l->ms; arc_song_read(&g.song, g.made.bands, g.made.nbands, g.made.beats, g.made.nbeats); }
            else if (!strcmp(l->word, "shot") && pics < 4) snprintf(name[pics++], sizeof name[0], "%s", l->name);
            else if (!strcmp(l->word, "film")) { film = l->a > 16 ? 16 : l->a; gap = l->b < 10 ? 10 : l->b; film_at = ms; shot = 0; snprintf(film_name, sizeof film_name, "%s", l->name); memset(g_sheet, 0, sizeof g_sheet); }
            else if (!strcmp(l->word, "end")) stop = 1;
        }
        if (g.which >= 0) {
            uint32_t at = from + (uint32_t)ms - start, end = (uint32_t)((uint64_t)g.made.nbands * 20 / 3);
            memset(&g.m, 0, sizeof g.m); g.m.real = at < end; g.m.bpm_x100 = g.made.bpm_x100; g.m.left_ms = at < end ? end - at : 0; g.m.title = g.made.title; g.m.key = 15;
            arc_music_at(&g.m, &g.song, g.made.bands, g.made.nbands, (uint32_t)((uint64_t)at * 441 / 10));
        } else arc_music_none(&g.m, (uint32_t)ms);
        if (!ms) GAME.start(g.state, players, level, getenv("ARC_SEED") ? (uint32_t)atoi(getenv("ARC_SEED")) : 1);      /* after the music is known */
        for (int p = 0; p < 2; p++) { part[p] += jog[p] * ARC_STEP_MS; in[p].jog = part[p] / 1000; part[p] -= in[p].jog * 1000; }
        if (over == ARC_RUNS) { over = GAME.step(g.state, in, &g.m); if (over) { struct arc_result r = { .winner = -1 }; GAME.result(g.state, &r); printf("over at %ld ms: %d : %d, winner %d, %d stars, \"%s\"\n", ms, r.score[0], r.score[1], r.winner, r.stars, r.line ? r.line : ""); } }
        if ((!save && ms % 50 == 0) || pics || (film && ms == film_at)) draw();
        for (int i = 0; i < pics; i++) {
            if (save) { snprintf(path, sizeof path, "%s/%s.state", argv[1], name[i]); f = fopen(path, "wb"); if (!f || fwrite(&g, 1, sizeof g, f) != sizeof g) { perror(path); return 1; } fclose(f); continue; }
            snprintf(path, sizeof path, "%s/%s.png", argv[1], name[i]);
            if (png(path, g.c.px, ARC_PX_W, ARC_PX_H)) return 1;
            printf("%s\n", path);
        }
        if (film && ms == film_at) {                           /* two next to each other */
            for (int y = 0; y < 240 && (shot / 2 * 240 + y) < 960; y++) for (int x = 0; x < 400; x++) g_sheet[((shot / 2) * 240 + y) * 800 + (shot & 1) * 400 + x] = g.c.px[y * 2 * 800 + x * 2];
            film_at += gap;
            if (++shot >= film) { snprintf(path, sizeof path, "%s/%s.png", argv[1], film_name); if (png(path, g_sheet, 800, imin((film + 1) / 2, 4) * 240)) return 1; printf("%s\n", path); film = 0; }
        }
        if (stop || (next == g_lines && !film)) break;
    }
    if (!save) printf("%s: %d pictures, %.2f ms each here, most %.2f; sprites %d, %u of %d pixels; state %zu bytes\n", GAME.id, g_pics, g_sum / (g_pics ? g_pics : 1), g_most, g.c.nsprites, g.c.used, ARC_SPRITE_ROOM, GAME.state_bytes);
    return 0;
}
