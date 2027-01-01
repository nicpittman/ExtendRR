/* chipsum.c -- ExtendRR: "Chip arithmetic". How fast the player's 3D chip multiplies small matrices, for live stems.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing of it runs in the player's program: here are only a file that asks (chip.run), one that says stop (chip.stop), and the reading of what came
 * back (chip.txt). The helper that a private test stick starts beside the player (src/loader/kernel_look.c) does the rest in a process of its own
 * (src/loader/chip_sum.c) and ends it if the chip does not answer. Without that helper the Tests page has no such line.
 * Every line of it goes into the log as it comes, so the log says how far it got even if the screen stands still afterwards. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "tests.h"
#include "chipsum.h"

#ifndef CHIP_FOLDER
#define CHIP_FOLDER "/dev/shm/extendrr/"
#endif
#define HERE CHIP_FOLDER "chip.here"
#define RUN  CHIP_FOLDER "chip.run"
#define INFO CHIP_FOLDER "chip.info"
#define PLAYS CHIP_FOLDER "chip.plays"
#define STOP CHIP_FOLDER "chip.stop"
#define TEXT CHIP_FOLDER "chip.txt"
#define MOST_MS 50000                            /* discovery/GEMM: the helper gives it 40 s; playback: 72 s */
#define PLAY_MS 80000
static struct { long from; int at, best, need, wrong, refused, ended, info, playing, checks; char failed[60]; } C;

static int touch(const char *name) { const int f = open(name, O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600); if (f < 0) return -1; close(f); return 0; }
int cs_offered(void) { return !access(HERE, F_OK); }
int cs_start(long now, int playing, char *t, unsigned n)
{
    memset(&C, 0, sizeof C); C.from = now; C.info = playing < 0; C.playing = playing > 0;
    const int a = rrp_deck_plays(0), b = rrp_deck_plays(1);
    if (!C.playing && (a == 1 || b == 1)) { snprintf(t, n, "stop both decks first"); return -1; }
    if (C.playing && (a != 1 || b != 1)) { snprintf(t, n, "start both decks first"); return -1; }
    unlink(STOP); unlink(TEXT);
    const char *ask = C.info ? INFO : C.playing ? PLAYS : RUN;
    if (!cs_offered() || touch(ask)) { snprintf(t, n, "its helper is not there"); return -1; }
    xrr_log("CHIP_SUM asked for %s", C.info ? "device information only, no kernel" : C.playing ? "four checks beside two playing decks" : "device information, then a checked GEMM");
    return 0;
}
void cs_stop(void) { unlink(RUN); unlink(INFO); unlink(PLAYS); touch(STOP); }
static int number(const char *line, const char *key) { const char *p = strstr(line, key); return p ? atoi(p + strlen(key)) : 0; }
static void one(const char *line)
{
    xrr_log("%s", line);
    if (!strncmp(line, "CHIP_SUM speed ", 15)) { const int m = number(line, "million_s="); if (m > C.best) { C.best = m; C.need = number(line, "of_need="); } }
    else if (!strncmp(line, "CHIP_SUM check ", 15) && strstr(line, "right=yes")) C.checks++;
    else if (!strncmp(line, "CHIP_SUM info_only=yes no_kernel=yes", 36)) C.checks++;
    else if (strstr(line, "right=NO")) C.wrong = 1;
    else if (!strncmp(line, "CHIP_SUM refused ", 17) && !C.refused) { C.refused = 1; snprintf(C.failed, sizeof C.failed, "%.58s", line + 17); }
    else if (!strncmp(line, "CHIP_SUM failed at=\"", 20) && !C.failed[0]) { snprintf(C.failed, sizeof C.failed, "%.58s", line + 20); C.failed[strcspn(C.failed, "\"")] = 0; }
    else if (!strncmp(line, "CHIP_SUM end ", 13)) C.ended = 1;
}
int cs_done(long now, unsigned drops, char *t, unsigned n)
{
    char b[4096]; const int f = open(TEXT, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (f >= 0) {
        const long got = lseek(f, C.at, SEEK_SET) == C.at ? (long)read(f, b, sizeof b - 1) : 0; char *p = b, *e;
        close(f); b[got > 0 ? got : 0] = 0;
        while ((e = strchr(p, '\n'))) { *e = 0; if (*p) one(p); C.at += (int)(e + 1 - p); p = e + 1; }
    }
    if (!C.ended && now - C.from < (C.playing ? PLAY_MS : MOST_MS)) return 0;
    if (!C.ended) { cs_stop(); xrr_log("CHIP_SUM no answer from its helper"); snprintf(t, n, "its helper does not answer"); return 1 + TG_LOOK; }
    unlink(TEXT);
    if (C.wrong) { snprintf(t, n, "the chip gives wrong results"); return 1 + TG_LOOK; }
    if (C.refused) { snprintf(t, n, "not the known RR 1.08 OpenCL library"); return 1 + TG_LOOK; }
    if (C.info) {
        if (C.failed[0] || !C.checks) { snprintf(t, n, "discovery stopped at: %s", C.failed[0] ? C.failed : "no device"); return 1 + TG_LOOK; }
        snprintf(t, n, "device found. No kernel was built or run"); return 1 + TG_OK;
    }
    if (C.failed[0] || !C.best) { snprintf(t, n, "it stopped at: %s", C.failed[0] ? C.failed : "the chip did not answer"); return 1 + TG_LOOK; }
    if (drops) { snprintf(t, n, "%d million sums/s, but %u sound dropout%s", C.best, drops, drops == 1 ? "" : "s"); return 1 + TG_LOOK; }
    snprintf(t, n, "%d million sums/s, %d %% of what live stems need", C.best, C.need);
    return 1 + TG_OK;
}
