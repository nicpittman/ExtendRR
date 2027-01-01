/* sound.c -- ExtendRR: the player's sound output never stays dead.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What can happen (25 December 2026, on the player): the player gives its sound to the chip in blocks of 64 frames, and the chip has
 * only a few of them ahead. If it finds none ready it stops asking, for good. The next snd_pcm_writei then waits 10 s and says -5
 * (EIO), and so do all after it: the decks run, nothing is heard, until the power is off. The player knows only underruns (-32,
 * snd_pcm_prepare), which this is not. READ in the player and its kernel: the buffer is two blocks. If the DMA's interrupt comes a block
 * late, on cpu1, both are used up and the channel stops; the kernel leaves it to the sound driver, and that is told of no error, for the
 * player asks for none (stop_threshold). So each read of the inputs and each write waits 10 s from then on.
 *
 * What is done: a write takes 2 ms at most. If one stands for STALL_MS, our thread stops the output in the kernel (the ioctl DROP; its two
 * outputs and two inputs are linked, so all four stop). The write comes back at once with -77, and the sound thread does what the player
 * does after an underrun: snd_pcm_prepare, and goes on. That is a hole of about 60 ms instead of silence. If it does not
 * help, the next try waits twice as long, up to WAIT_MS.
 * NO WRITE AFTER A PREPARE, that block is left out: the player's loop begins with a read, and that read starts all four. A block written
 * lies one block ahead of the chip then. Were the output started by a write, each block after it would go to where the chip already reads.
 *
 * It must not depend on anything else of ours: no lock, no file, nothing of the menu, and all mods OFF does not end it (that is when it
 * happened). While the sound runs it is three stores for each block, and a look at one number 50 times a second. The sound thread reads no
 * clock: a write stands when OUR thread has seen the very same one under way for STALL_MS (the player's clock in us is 32 bits wide here and
 * starts again every 71 minutes; a guard that trusts it would stop a sound that runs).
 * The other place where it can stand (test17, 30 December 2026: 1.5 s after USB STOP on the stick of both songs, for 22 s at least, and
 * nobody heard it as both decks stood): a read of the inputs, before the block is made. No write is under way then, and no new one begins.
 * The player's loop has one every 1.5 ms: of 36 hours in the logs the longest pause was 2.4 ms, but for the two times that the sound
 * ended. So after STALL_MS our thread stops the devices and prepares them itself, for the player would only read again, without that. After
 * SILENT_MS the log says where that thread stands, once each time: then it was not that.
 * It may have been neither: the block itself took so long. Its write would then be the first thing after our prepare. So that write prepares once
 * more: refused (EBUSY) = a read has started them, all is well; taken = no read since, and the block is left out as above.
 * Setting sound_guard = on (default) / off. Log: SOUND_GUARD, SOUND_STOOD, SOUND_BACK, SOUND_SILENT.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "../../ask/prof.h"
#include "sound.h"
#ifndef SOUND_TEST
extern int dev_ioctl(int fd, unsigned long req, ...) __asm__("ioctl");       /* the device's, as in display.c */
#define PCM_DROP(fd)          dev_ioctl(fd, 0x4143ul)                        /* SNDRV_PCM_IOCTL_DROP */
#define PCM_PREPARE(fd)       dev_ioctl(fd, 0x4140ul)                        /* SNDRV_PCM_IOCTL_PREPARE */
#define LINK_OF(path, to, n)  syscall(85, path, to, n)                       /* readlink */
#define WRITEI(p, b, n)       CALL(long (*)(void *, const void *, unsigned long), PROF_WR_PLT)(p, b, n)
#define PREPARE(p)            CALL(int (*)(void *), SND_PREPARE_PLT)(p)
#define SELF()                ((int)syscall(__NR_gettid))
#define NAP()                 usleep(LOOK_MS * 1000)
#define STATIC static
#endif
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)

enum { LOOK_MS = 20, STALL_MS = 40, WAIT_MS = 2000, WELL_MS = 5000, SILENT_MS = 1000, FDS = 256 };
static uint32_t g_nr;                            /* counts up as a write begins and as it ends: odd = one is under way */
static uint32_t g_since;                         /* our thread: when it first saw that write */
static uint32_t g_dropped;                       /* our thread has stopped the output for that write */
static int g_on, g_tid;                         /* g_tid: the sound thread */
static uint32_t g_stood, g_back, g_back_at, g_hole;       /* so many writes stood; so many times it went on, when last, after how long */
static int g_rc;                                 /* what the last try said */
static int g_skip;                               /* the sound thread's: prepared, and no read since */
static uint32_t g_ready;                         /* our thread has made them ready between two writes: the next write asks whether a read came first */

static int each_device(int prepare)              /* every sound device the player has open: those that stand already do not mind being stopped, those that run refuse to be prepared */
{
    char p[32], to[32]; int n = 0;
    for (int fd = 3; fd < FDS; fd++) {
        snprintf(p, sizeof p, "/proc/self/fd/%d", fd);
        long l = LINK_OF(p, to, sizeof to - 1);
        if (l < 13 || memcmp(to, "/dev/snd/pcmC", 13)) continue;
        if (!(prepare ? PCM_PREPARE(fd) : PCM_DROP(fd))) n++;
    }
    return n;
}
static int stop_outputs(void) { return each_device(0); }
static long again(void *pcm, unsigned long frames, long r)      /* the sound thread */
{
    if (!GET(g_dropped)) stop_outputs();         /* it came back by itself, after its 10 s: it still counts as running */
    int rc = PREPARE(pcm);
    SET(g_rc, rc < 0 ? rc : 0); g_skip = rc >= 0;
    if (rc >= 0) { uint32_t now = (uint32_t)xrr_now_ms(); SET(g_hole, now - GET(g_since)); SET(g_back_at, now); __atomic_fetch_add(&g_back, 1, __ATOMIC_SEQ_CST); }
    return rc >= 0 ? (long)frames : r;
}
int xrr_sound_skip(void) { const int s = g_skip; g_skip = 0; return s; }
long xrr_sound_write(void *pcm, const void *buf, unsigned long frames)
{
    if (!GET(g_on)) return WRITEI(pcm, buf, frames);
    if (!g_tid) SET(g_tid, SELF());
    if (GET(g_ready) && __atomic_exchange_n(&g_ready, 0, __ATOMIC_SEQ_CST) && PREPARE(pcm) >= 0) { g_skip = 1; return (long)frames; }
    SET(g_dropped, 0); SET(g_nr, g_nr + 1);
    long r = WRITEI(pcm, buf, frames);
    SET(g_nr, g_nr + 1);
    if (r >= 0 || (r != -5 && !(r == -77 && GET(g_stood)))) return r;      /* -77: stopped, and only we do that. Perhaps just as an older write came back */
    return again(pcm, frames, r);
}
STATIC void look(uint32_t now)                   /* our thread */
{
    static uint32_t wait = STALL_MS, told, seen, last, was;
    uint32_t nr = GET(g_nr), back = GET(g_back), age = now - GET(g_since);
    if (!GET(g_on)) { was = nr; age = 0; SET(g_since, now); }      /* off: writes are not counted, and it must not look like a pause when it is on again */
    int moves = nr != was; static int silent, silences; static uint32_t quiet_at;
    if (silent && moves) { silent = 0; if (silences <= 20) xrr_log("SOUND_SILENT over: the sound thread writes again after %u ms", (unsigned)(now - quiet_at)); }
    if (!moves && !silent && nr && !(nr & 1) && GET(g_on) && age >= SILENT_MS && age < 0x7fffffffu) {
        silent = 1; quiet_at = GET(g_since);
        if (++silences <= 20 && xrr_stands_at) xrr_stands_at("SOUND_SILENT", GET(g_tid), "has given the output no sound for a second");
    }
    static int read_stood;
    if (moves && read_stood) { read_stood = 0; SET(g_hole, now - GET(g_since)); SET(g_back_at, now); if (told++ < 20) xrr_log("SOUND_BACK after %u ms", (unsigned)GET(g_hole)); }
    if (moves) { was = nr; SET(g_since, now); }
    else if (nr && !(nr & 1) && GET(g_on) && age >= wait && age < 0x7fffffffu && (!read_stood || now - last >= wait)) {      /* it stands between two writes */
        read_stood = 1; last = now; __atomic_fetch_add(&g_stood, 1, __ATOMIC_SEQ_CST);
        SET(g_ready, 1);
        int n = each_device(0); each_device(1);
        SET(g_ready, 1);                         /* before and after: that thread may have woken up in the middle of it */
        if (g_stood <= 20) xrr_log("SOUND_STOOD the output took no sound for %u ms: %d of its devices stopped, to start again (no. %u)", (unsigned)age, n, (unsigned)g_stood);
        wait = wait * 2 > WAIT_MS ? WAIT_MS : wait * 2;
    }
    else if ((nr & 1) && !GET(g_dropped) && age >= wait && age < 0x7fffffffu) {
        SET(g_dropped, 1); __atomic_fetch_add(&g_stood, 1, __ATOMIC_SEQ_CST);
        int n = stop_outputs(); last = now;
        if (g_stood <= 20) xrr_log("SOUND_STOOD the output took no sound for %u ms: %d of its devices stopped, to start again (no. %u)", (unsigned)age, n, (unsigned)g_stood);
        wait = wait * 2 > WAIT_MS ? WAIT_MS : wait * 2;
    }
    if (moves && now - last > WELL_MS) wait = STALL_MS;
    if (back != seen) { seen = back; if (told++ < 20) xrr_log("SOUND_BACK after %u ms", (unsigned)GET(g_hole)); }
    if (g_stood > 20 && g_stood % 100 == 0 && last == now) xrr_log("SOUND_STOOD %u times so far, last answer %d", (unsigned)g_stood, GET(g_rc));
}
unsigned xrr_sound_stops(uint32_t *last_ms, uint32_t *hole_ms)
{
    if (last_ms) *last_ms = GET(g_back_at);
    if (hole_ms) *hole_ms = GET(g_hole);
    return GET(g_stood);
}

#ifndef SOUND_TEST
static void *watcher(void *none)
{
    (void)none;
    xrr_thread_tag("sound", "xrr-sound");
    for (;;) { NAP(); look((uint32_t)xrr_now_ms()); }
    return NULL;
}
static int stock(uint32_t at, uint32_t to)       /* a bl to that place. Asked with care: not every bench has these pages */
{
    uint32_t w = 0;
    return !rrp_peek(at, &w, 4) && w == (0xeb000000u | (((to - (at + 8)) >> 2) & 0xffffffu));
}
static int sound_init(void)
{
    static int began; pthread_t t; uint32_t w = 0;
    if (began) return 0;
    if (!stock(PROF_WR_SITE1, PROF_WR_PLT) && xrr_prof_audio(0)) { xrr_log("SOUND_GUARD not there: the player's sound output is not the known one"); return -1; }
    if (!stock(SND_PREPARE_SITE, SND_PREPARE_PLT) || rrp_peek(SND_PREPARE_PLT, &w, 4)) { xrr_log("SOUND_GUARD not there: snd_pcm_prepare is not where it was"); return -1; }
    if (xrr_prof_audio(1)) return -1;
    if (pthread_create(&t, NULL, watcher, NULL)) return -1;
    pthread_detach(t); began = 1; SET(g_on, 1);
    xrr_log("SOUND_GUARD on: an output that stands for %d ms is started again", STALL_MS);
    return 0;
}
static void sound_live(int on) { SET(g_on, on); }
static void sound_all(int on) { if (on) SET(g_on, xrr_cfg_on("sound_guard", 1)); }      /* all mods OFF: this one stays */
const xrr_module xrr_mod_sound = { "sound_guard", 1, sound_init, NULL, 1, sound_live, sound_all };
#endif
