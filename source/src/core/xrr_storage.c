/* xrr_storage.c -- the library's side of the look at the flash (src/loader/storage_look.c), and one line about the first ten seconds.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   storage_look = off (default)   nothing. on: only on a stick that has the program in its autoexec.bin, which no public package has
 *   HANDS nobody pressed a button in the first 10 s          the player started the stick by itself
 *
 * The look is a program of its own beside the player. Four times a second it is told here that no deck plays: the time goes into a file in RAM, and
 * once one plays, or this thread hangs, the time grows old and the program waits. When it is through, its lines are taken into the log.
 * Poll thread, all of it. */
#include "xrr.h"
#include "../platform/decks.h"
#pragma weak rrp_deck_transport
XRR_MAY_LACK(xrr_deckc_plays);      /* mods/deckc */

#ifndef STORAGE_FOLDER
#define STORAGE_FOLDER "/dev/shm/extendrr/"
#endif
#define QUIET STORAGE_FOLDER "storage.quiet"
#define FOUND STORAGE_FOLDER "storage.txt"
#define HANDS_MS 10000
#define GIVE_UP_MS 720000                        /* the program itself ends after 10 minutes */

static int a_deck_plays(void)
{
    struct rrp_transport t; uint32_t seen;
    if (!rrp_deck_transport) return 1;
    for (int d = 0; d < 2; d++) {
        const int no = rrp_deck_transport(d, &t, &seen);
        if (no == RRP_TR_RANGE ? seen == 2 || seen == 5 || seen == 6 : no || t.playing) return 1;      /* RANGE: no song with a length, seen is the mode (decks.c). Cannot be read: as good as playing */
    }
    return xrr_deckc_plays && xrr_deckc_plays();
}
static void quiet_at(long now)
{
    char b[16]; const int fd = open(QUIET, O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) return;
    snprintf(b, sizeof b, "%011ld\n", now > 0 ? now : 0);
    if (write(fd, b, 12) != 12) xrr_log("STORAGE_LOOK its file cannot be written");
    close(fd);
}
static int found(void)
{
    char line[400]; FILE *f = fopen(FOUND, "re");
    if (!f) return 0;
    for (int n = 0; n < 40 && fgets(line, sizeof line, f); n++) { line[strcspn(line, "\n")] = 0; xrr_log("STORAGE_%s", line); }
    fclose(f);
    return 1;
}
static long g_first; static int g_hands, g_look; /* g_look: 0 not asked yet, 1 it may be at work, 2 over */
void xrr_storage_tick(void)
{
    const long now = xrr_now_ms();
    if (!g_first) g_first = now ? now : 1;
    if (!g_hands && now - g_first >= HANDS_MS) {
        const unsigned n = xrr_key_count(); g_hands = 1;
        if (n) xrr_log("HANDS %u button%s pressed in the first %d s", n, n == 1 ? " was" : "s were", HANDS_MS / 1000);
        else xrr_log("HANDS nobody pressed a button in the first %d s", HANDS_MS / 1000);
    }
    if (!g_look) g_look = xrr_cfg_on("storage_look", 0) ? 1 : 2;
    if (g_look == 2) return;
    if (!found() && now - g_first < GIVE_UP_MS) { quiet_at(a_deck_plays() ? 0 : now); return; }
    g_look = 2; unlink(QUIET); unlink(FOUND);
}
