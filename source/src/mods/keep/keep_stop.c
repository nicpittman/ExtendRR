/* keep_stop.c -- ExtendRR: USB STOP and the songs in memory: what is said before, and whether the stick is let go of. The answers to the player: keep.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * USB STOP is there so that a stick may be taken out. That comes before every song: nothing of ours holds a file open on it afterwards, and nothing here
 * makes the player wait. A deck whose song is all in memory keeps it. One whose song is not says so while the button is down: let go of it in time and
 * nothing has happened. The small disk beside the song (keep_sign.c) has said it all along.
 *
 * Only the player can show that a stick is really free. So the log says when it was unmounted, or, 1.5 s later, that it is still there. The player
 * itself forces it after 10 s.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "../decks/xd_look.h"
#include "../../ask/warn.h"
#include "keep_core.h"
#include "keep_find.h"
#include "keep_sign.h"
#include "keep_stop.h"
#pragma weak rrp_media_root
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#ifndef KU_MOUNTS
#define KU_MOUNTS "/proc/mounts"
#endif
#define KU_SHOWN_MS  8000
#define KU_LATE_MS  1500                           /* the player needs a few hundred ms */
#define KU_FORCED_MS 11000

/* ---- before ---- */
static const char *const KU_ID[4] = { "stop 1", "stop 2", "stop 3", "stop 4" };
static int ku_said, ku_stay, ku_went;               /* a bit for each deck: a sign of ours stands; it does not unload; the stick has gone since */
static void ku_say(int d, int part, const char *then)
{
    char w[29]; if (part > 0) snprintf(w, sizeof w, "ONLY %d%% IS IN MEMORY", part > 99 ? 99 : part); else snprintf(w, sizeof w, "IT IS NOT IN MEMORY");
    if (xrr_keep_talks() != KEEP_SAYS_CLEAR) return;            /* "sign only": the disk has to do */
    const struct xrr_warn w_ = { KU_ID[d], XRR_WARN_ATTENTION, d + 1, w, then, KU_SHOWN_MS };
    __atomic_or_fetch(&ku_said, 1 << d, __ATOMIC_SEQ_CST); xrr_warn_say(&w_);
}
void ku_pressed(int d, int kind, int how)
{
    if (d == 0) {
        struct xd_info o; SET(ku_went, 0); SET(ku_stay, 12);
        for (int x = 0; x < 2 && x < xd_count(); x++)
            if (!xd_get(x, &o) && o.kind == kind && o.state != XD_EMPTY && o.state != XD_FAILED && o.loaded < 1000) ku_say(2 + x, (int)(o.loaded / 10), "USB STOP: it plays that part, then it stops.");
    }
    struct kp_song *k = kp_of(d, kind); uint32_t state, id; int its;
    if (k ? kp_whole(k) || GET(k->gone) : rrp_deck_rec(d, &state, &its, &id) || state != RRP_DECK_LOADED || !kf_from(d, kind)) return;
    if (how) __atomic_or_fetch(&ku_stay, 1 << d, __ATOMIC_SEQ_CST);
    uint32_t all = k ? GET(k->pieces) : 0;
    ku_say(d, all ? (int)((uint64_t)GET(k->held) * 100 / all) : 0, how ? "USB STOP: it plays that part, then it loops." : "USB STOP unloads it. Once the disk sign is full, it stays.");
}
static void ku_unsay(int which)
{
    int was = __atomic_fetch_and(&ku_said, ~which, __ATOMIC_SEQ_CST) & which;
    for (int d = 0; d < 4; d++) if (was >> d & 1) xrr_warn_done(KU_ID[d]);
}
void ku_released(void) { if (!GET(ku_went)) ku_unsay(15); }          /* held long enough: why a deck unloaded stays there to be read */

/* ---- after ---- */
static struct { long at; int pulled, told; } ku_out[2];
static const char *ku_root(char *o, size_t n, int kind) { snprintf(o, n, "%s/usb%d/", rrp_media_root ? rrp_media_root() : "/media", kind - 1); return o; }
static int ku_mounted(int kind)                     /* -1 = cannot tell */
{
    static char b[8192]; char at[64]; int fd = open(KU_MOUNTS, O_RDONLY | O_CLOEXEC); size_t got = 0; ssize_t k = 0;
    if (fd < 0) return -1;
    while (got < sizeof b - 1 && (k = read(fd, b + got, sizeof b - 1 - got)) > 0) got += (size_t)k;
    close(fd); b[got] = 0;
    return k < 0 ? -1 : strstr(b, ku_root(at, sizeof at, kind)) != NULL;
}
void ku_goes(int kind, int pulled)
{
    if (kind != 2 && kind != 3) return;
    SET(ku_went, 1); ku_unsay(GET(ku_stay));          /* what plays on says itself from here how much is left */
    SET(ku_out[kind - 2].pulled, pulled); SET(ku_out[kind - 2].told, 0); SET(ku_out[kind - 2].at, xrr_now_ms() | 1);
}
void ku_look(long now)
{
    for (int u = 0; u < 2; u++) {
        long at = GET(ku_out[u].at), ms = now - at; int is; const char *how = GET(ku_out[u].pulled) ? "it was pulled" : "USB STOP";
        if (!at || ms < 0) continue;
        if ((is = ku_mounted(u + 2)) <= 0) { if (!is) xrr_log("KEEP USB%d is let go of, %ld ms after %s", u + 1, ms, how); __atomic_compare_exchange_n(&ku_out[u].at, &at, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); continue; }
        if (ms < (GET(ku_out[u].told) ? KU_FORCED_MS : KU_LATE_MS)) continue;
        /* Which files are open on it is not looked up: in test17 the sound stopped as we did that, on the processor that it shares with this thread */
        xrr_log("KEEP USB%d is still there %ld ms after %s", u + 1, ms, how);
        if (GET(ku_out[u].told)) __atomic_compare_exchange_n(&ku_out[u].at, &at, 0, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); else SET(ku_out[u].told, 1);
    }
}
