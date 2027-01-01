/* xrr.h -- ExtendRR core interface for modules.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One library is injected into the running player (rbp, firmware 1.08). The
 * core owns logging, the settings from ExtendRR.txt, a 250 ms poll thread, the
 * stock-checked vtable patch helper and the shared mixer key hook. Each
 * feature is a module (src/mods/<name>/) registered in src/core/modules.c.
 *
 * Rules for every module (RAM-only safety model):
 *   - check stock values before changing anything; all-or-nothing per module;
 *   - a module that refuses must leave the player exactly stock and must not
 *     stop the other modules;
 *   - never write flash, never restart rbp; power-off returns to stock;
 *   - audio-thread code never allocates, locks or logs.
 */
#ifndef XRR_H
#define XRR_H

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#define XRR_NAME_1   "Extend"                    /* the product's name, here and nowhere else: the logo draws the RR in a colour of its own */
#define XRR_NAME_2   "RR"
#define XRR_PRODUCT  XRR_NAME_1 XRR_NAME_2
#define XRR_VERSION  "0.9.2"
#define XRR_BUILD    "v0.9.2"                   /* library extendrr_<this>.so    */
#define XRR_DIR      "/dev/shm/extendrr"           /* RAM dir made by autoexec   */
#define XRR_LOG      XRR_DIR "/extendrr.log"
#define XRR_CONFIG   XRR_DIR "/config"           /* sanitised ExtendRR.txt       */

/* Every fixed rbp 1.08 address lives in one header (binary is not PIE; SHA1 5501b312...). */
#include "../abi/rr108.h"

#define CALL(t, a) ((t)(uintptr_t)(a))
#define I32(p, o) (*(volatile int32_t *)((char *)(p) + (o)))
#define U8(p, o)  (*(volatile uint8_t *)((char *)(p) + (o)))
#define U32(p, o) (*(volatile uint32_t *)((char *)(p) + (o)))

/* Another module's function that may be missing, in a host test or in Studio, which link only a part: include its header, then XRR_MAY_LACK(its name), and ask
 * "if (name)" before the call. The type comes from the header, so the compiler checks it. Never copy the declaration by hand (tools/check_tangles.py). */
#define XRR_MAY_LACK(f) extern __typeof__(f) f __attribute__((weak))

typedef void *(*fn_getinst)(void);
typedef int   (*fn_aec)(void *, const void *, int *);
typedef void *(*fn_msgcb)(void *);
typedef void *(*fn_callonmsg)(void *, fn_msgcb, void *);
typedef int   (*fn_ismsg)(void *);

/* ---- core services ---- */
long  xrr_now_ms(void);
void  xrr_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int   xrr_is_msg_thread(void);
void *xrr_dj(void);                              /* DjEngineIF instance or NULL */

/* Settings (ExtendRR.txt as "key = value" lines). xrr_cfg copies the value of
 * key into out (lower-case, trimmed) and returns 1. A setting without a line has the value of config/defaults.txt
 * (shipped.h); 0 = no line, and not in that list either. */
int   xrr_cfg(const char *key, char *out, size_t n);
int   xrr_cfg_on(const char *key, int def);      /* on/yes/1 vs off/no/0       */
#define XRR_CFG_LINES 250                        /* so many settings of ExtendRR.txt the loader takes (`head -n` in autoexec.in.sh: the same number) */
#define XRR_CFG_BYTES 6144                       /* and so much of them the core keeps, with the 0 at the end */
uint32_t xrr_cfg_turn(void);                     /* another number after every change of a setting. For the sound path: read a setting again only then */
/* Change a setting until power off (the MODS menu): xrr_cfg gives val from now on, whoever asks.
 * ExtendRR.txt is never written; when the file itself changes this key, the file counts again.
 * Lower-case val, at most 23 characters. 0 = taken. */
uint32_t xrr_cfg_hash(void);                     /* of the settings as they were read: the same number, the same settings */
int   xrr_cfg_set(const char *key, const char *val);

/* Stock-checked vtable patching. All entries are checked first; if any slot
 * does not hold its expected stock value, nothing is patched (returns -1). If a
 * slot cannot be written, the ones before it are put back (-1); -2 only when one
 * of those could not be put back either. Anything but 0: the module refuses. */
typedef struct { uint32_t slot, expect; void *fn; const char *what; } xrr_patch;
int   xrr_patch_all(const xrr_patch *p, int n);
/* One thread at a time writes into the player's code and tables. xrr_patch_all and the hooks below take this lock themselves; a module with an
 * mprotect() of its own holds it from there to the one that closes the page. Without it another thread closes the page between our opening
 * and our store, and that store takes the player down. Never in the sound thread; no hook and no patch while it is held. */
void  xrr_code_lock(void);
void  xrr_code_unlock(void);
/* Under that lock: this word of the player is one of ours from now on. The injector audit (mods/injaudit) compares the player with the file on its disk
 * and asks whose each changed word is; one that nobody has noted is a fault. xrr_patch_all and the hooks note theirs. what: a text that stays */
void  xrr_code_note(uint32_t at, const char *what);
/* 1 = somebody of ours has it: the module that was starting or being polled then, and its own word for it. Any thread, no lock */
int   xrr_code_owner(uint32_t at, const char **who, const char **what);

/* Mixer key events (ui::Mixer::asEventCode, rbp's key thread). A module
 * subscribes with a handler; handlers run after the stock code, in module
 * order. id = key id (key+8), act = key+11 (0x00 press, 0x02 release, ...).
 * Return the event code to hand back (r = stock result); set *handled to stop
 * later handlers and the debug key log. The hook is installed by
 * xrr_keys_install() (stock-checked) or as part of a module's patch group
 * using xrr_key_patch(). */
typedef int (*xrr_key_fn)(void *mixer, unsigned id, const uint8_t *key, int r, int *handled);
void  xrr_key_subscribe(xrr_key_fn fn);
xrr_patch xrr_key_patch(void);                   /* entry for a patch group    */
int   xrr_keys_install(void);                    /* stand-alone install        */

/* Mixer button LEDs (ui::Mixer::checkLedStat, called on every LED refresh
 * from MixerSkeleton::onLedStatAsked). The core can override single LEDs of
 * the mixer section after the stock code has set them; overrides time out on
 * their own and the LED returns to exactly what stock asked for. Mixer LEDs
 * are 1-bit on the panel (no brightness): off, on, or blinking.
 * LED ids (uif::LedDef::ID): */
#define LED_CFX_FILTER  38u
#define LED_CFX_DUBECHO 41u
#define LED_CFX_PITCH   42u
#define LED_CFX_NOISE   43u
#define LED_REC         53u       /* REC / WAKE UP (keyLedMatrix: key 0x401); Mixer::checkLedStat writes it */
#define LED_PHONES_CUE  47u       /* headphones CUE of channel 1 (Mixer::checkLedStat 0x248700, from bit 0 of the channel's state) */
/* deck LEDs (per channel 1 / 2; uif::LedDef::ID, names from PcControlLedData::LedDefID2Text) */
#define LED_HOTCUE      13u
#define LED_BEATLOOP    14u       /* "AutoBeatLoop" */
#define LED_SLIPLOOP    15u
#define LED_BEATJUMP    16u
#define LED_PAD1        17u       /* Pad1-Pad4 = 17-20 */
#define LED_PLAY        1u        /* the deck's own, filled by ui::Player::checkLedStat; the numbers from ui::KeyTestMode's keyLedMatrix (READ, 0x472084) */
#define LED_CUE         2u
#define LED_VINYL       3u
#define LED_SYNC        4u
#define LED_MASTER      5u
#define LED_MASTERTEMPO 6u
#define LED_LOOPIN      7u
#define LED_LOOPOUT     8u
#define LED_RELOOP      9u
#define XRR_LED_RIGHT   64u       /* xrr_led_set: + this = the same button of channel 2 */
enum { XRR_LED_STOCK = 0, XRR_LED_DARK = 1, XRR_LED_BLINK = 2, XRR_LED_ON = 3 };
/* mode for id for for_ms (<= 0: until changed); period_ms for BLINK (one
 * on or off phase, like stock's 250). Safe from any thread. */
void  xrr_led_set(unsigned id, int mode, int period_ms, long for_ms);
/* Called on every LED refresh (LED thread) before the overrides are applied. */
typedef void (*xrr_led_tick_fn)(long now_ms);
void  xrr_led_tick_subscribe(xrr_led_tick_fn fn);
void  xrr_led_around(void (*fn)(void *mixer, int after));   /* the LED thread, with every refresh: before the player looks what its lights are (0), and after it (1). At most 4 */
int   xrr_leds_install(void);                    /* stock-checked, idempotent  */
void  xrr_leds_report(void);                     /* poll: one-off LED diagnostics */

/* Central key stream: uif::IKeyManager::onKey (ui::KeyManager vtable slot
 * 0x4771d4), every button and knob of the unit (d04/d05 key map). Subscribers
 * run BEFORE the stock code, in subscribe order, and every one sees every key.
 * key: +8 u16 id, +10 channel, +11 op (0 press, 1 long, 2 release, 3 release
 * after long, 4 rotate with +12 delta, 5 analog). Return 1 to hold the key
 * back from the player (stock never sees it), 0 to let it through. Holding a
 * key back is a change of stock behaviour: only the MODS menu does it, only
 * while it is open. With XRR_KEY_TAP in it the player gets one whole press of this key now, press and
 * release: for a press that was kept until it was clear what it is. */
#define XRR_KEY_TAP 2
/* As XRR_KEY_TAP, but the player gets this other one of its screen keys (0x02xx, 0x42xx) in place of the one that was pressed: the
 * screens it opened are closed with its own keys that way (menu/home.c). One module only, the ids would mix. */
#define XRR_KEY_AS(id) (1 | XRR_KEY_TAP | (int)(id) << 8)
typedef int (*xrr_onkey_fn)(unsigned id, unsigned ch, unsigned op, const uint8_t *key);
void  xrr_onkey_subscribe(xrr_onkey_fn fn);
void  xrr_onkey_answers(int (*asks)(void));   /* asks() = 1: the player asks something: push, turn and BACK go to it, past everybody */
/* A view over the whole screen may take a key before anyone else: return 1 and neither the other modules nor the
 * player see it, so one press never does two things. 0 = done, -1 = no place left. XRR_KEY_TAP and nothing else: the
 * press was kept until this release; the other modules and the player get both now, one after the other. XRR_KEY_AS as below. */
int   xrr_onkey_claim(xrr_onkey_fn fn);
int   xrr_onkey_install(void);                   /* stock-checked, idempotent  */
/* For one module that only watches (telemetry): every key as the player's key thread brings it, before anyone may
 * hold it back. fn cannot stop it and must not wait: it runs for every step of a jog wheel. NULL = nobody. */
typedef void (*xrr_onkey_watch_fn)(unsigned id, unsigned ch, unsigned op, const uint8_t *key);
void  xrr_onkey_watch(xrr_onkey_watch_fn fn);
void  xrr_onkey_touch(xrr_onkey_watch_fn fn);    /* the same place once more, for Auto screen off (mods/sleep) */
/* The last press (back = 0) or one of the three before it, a step of the big knob counts too: its id, when, and who had it. -1 = there was
 * none, 0 = one of us kept it, 1 = the player got it, else the player got this key in its place (XRR_KEY_AS). Any thread, for the log */
int   xrr_key_last(unsigned back, unsigned *id, long *at);
/* The number of the press that is being handed out (key thread). Every module that listens gets the same press, one after the other: two that
 * would do the same thing with it can tell by this that it is one press */
unsigned xrr_key_count(void);
/* For one module, before all who claim: return 1 and nobody else sees the key at all. Full check, which has every key asked for
 * and none of them may do anything. fn stays until another one is set; NULL = nobody. */
void  xrr_onkey_first(xrr_onkey_fn fn);
/* A key held back still reaches the player's power manager (its screen-saver and
 * auto-standby timers). Count of keys passed so far: */
unsigned xrr_pm_passed(void);

/* CPU log (xrr_cpu.c): every 10 s a CPU line (player total, per core)
 * and CPU_T lines per busy thread. Our threads tag themselves (name: prctl name,
 * NULL keeps the thread's own name). A span measures CPU per thread between
 * begin and end (the shell's open time). The state text comes from one provider. */
void  xrr_thread_tag(const char *tag, const char *name);
int   xrr_thread_io_low(void);                  /* d30 step 12: the calling thread's disk reads at the lowest best-effort level; 0 = done */
void  xrr_thread_background(const char *who);   /* d33: the calling worker to cpu1 at SCHED_IDLE (logged) */
long  xrr_thread_background_nth(int i);         /* the i-th thread that did, 0 = no more: its time is there for others too (decks/xd_power.c) */
unsigned long xrr_thread_affinity(void);          /* the calling thread's core mask (raw syscall), 0 unknown */
int   xrr_thread_set_affinity(unsigned long mask); /* the calling thread only; 0 or -errno */
typedef void (*xrr_cpu_state_fn)(char *out, size_t n);
void  xrr_cpu_state_provider(xrr_cpu_state_fn fn);
void  xrr_cpu_tick(void);                        /* poll thread, every 250 ms */
/* The log's line for MASTER TEMPO (xrr_mt.c): poll thread, every 250 ms; key thread, a press on channel 1 or 2 */
void  xrr_mt_tick(void);
void  xrr_mt_press(unsigned ch);
void  xrr_storage_tick(void);                    /* xrr_storage.c: poll thread, every 250 ms */
/* What the core asks and a feature answers. The question stands here, so the core includes nothing of the feature's; without the feature it is not asked */
void  xrr_at_ready(void);                        /* mods/rest/savings.c. Once, after the last module's init and before CORE_READY in the log */
int   xrr_deckc_plays(void);                     /* mods/deckc. 1 = deck 3's song plays now, heard by the room or in the headphones only. Any thread */
/* xrr_watch.c: does the poll thread still go round? If it stands for 5 s in one step the log says where, a spare thread takes its place, and that
 * step (a module's poll, or its switch) is left out for as long as it stands. The first four lines are for the poll thread itself (xrr_core.c) */
#define XRR_WATCH_STEPS 256
void  xrr_watch_begin(unsigned *my, int spare) __attribute__((weak));      /* first of all. The spare one sleeps in it until it is needed */
int   xrr_watch_go(unsigned *my, int step) __attribute__((weak));          /* before each step, and after what may have taken long: 1 = go on, 0 = not this one, -1 = you were given up: touch nothing */
int   xrr_watch_gone(int step) __attribute__((weak));                      /* that step is given up */
int   xrr_watch_wants(void) __attribute__((weak)); void xrr_watch_spare(int rc) __attribute__((weak)); void xrr_watch_late(unsigned my) __attribute__((weak));      /* a spare thread is wanted; it was made (0) or not; the end of one that was given up */
const char *xrr_step_name(int step, const char **part) __attribute__((weak));      /* xrr_core.c */
void  xrr_watch_look(void) __attribute__((weak));                 /* any other thread of ours, as often as it likes: five times a second one of them looks */
void  xrr_stands_at(const char *tag, int tid, const char *story) __attribute__((weak));      /* two or three lines in the log: where that thread stands, and who called whom on its stack */
int   xrr_poll_stuck(void) __attribute__((weak));                 /* so many s it has stood and nobody can take its place, 0 = it goes round. Any thread */
/* 1 = this module's part on the poll thread is given up, or all of it stands. Its settings are not followed any more: whoever has its picture, its
 * keys or its sound on another thread lets go of them there when it should be off. NULL = any module's. Any thread, no lock, a few reads */
int   xrr_poll_lost(const char *module) __attribute__((weak));
/* ../platform/msgask.c: starts the thread that asks the player's message thread. The first question does it, too, but a thread inherits how much
 * time it gets from whoever starts it: so the poll thread does */
void  rrp_ask_ready(void) __attribute__((weak));

/* Inline hook (xrr_hook.c) for a function not reached through a vtable.
 * w0/w1 = the exact stock first two instruction words (else nothing changes).
 * The first instruction becomes a branch to fn; *orig = a trampoline that runs
 * the original. 0 = hooked. */
int   xrr_inline_hook(uint32_t target, uint32_t w0, uint32_t w1, void *fn, void **orig);
/* d27: call-site hook (xrr_hook.c). The BL at `site` must be exactly a BL to `callee`
 * (else nothing changes); it becomes a BL to a stub that puts the caller's sp in r1 and
 * jumps to fn: fn(r0, caller_sp) runs in place of the callee, with the caller's lr, and
 * calls the callee itself. One aligned store. 0 = hooked. */
int   xrr_call_hook(uint32_t site, uint32_t callee, void *fn);
/* d34: the same, but fn(r0, r1, r2, r3, stack...) gets the callee's own arguments unchanged
 * (the stub only jumps); fn calls the callee itself. */
int   xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn);

/* Beat FX execute (xrr_bfx.c): the 8 Beat FX vtable entries, patched once for
 * every module that needs them (fxeq, beatx). An extra Beat FX (beatx) may
 * take a block over: active(self) -> which one (3 = it lets the song through: no EQ), exec writes the whole sound. The
 * EQ (fxeq) wraps whatever runs: eq(self, in, out, n, run, mode). */
typedef void (*xrr_fx_exec)(void *self, const float *in, float *out, int n);
enum { XRR_BFX_DIFF = 0, XRR_BFX_FULL = 1, XRR_BFX_EXTRA = 2 };      /* EQ the difference / the whole sound / the same of an extra, which has filters of its own */
typedef void (*xrr_bfx_eq_fn)(void *self, const float *in, float *out, int n, xrr_fx_exec run, int mode);
const char *xrr_beatfx_name(void);               /* the one that was started last, for the log */
int   xrr_bfx_install(void);                     /* stock-checked, idempotent  */
void  xrr_bfx_set_eq(xrr_bfx_eq_fn fn);
typedef struct { int (*active)(void *self); xrr_fx_exec exec; } xrr_bfx_extra;
/* The pair is immutable and stays valid for the lifetime of the player. */
void  xrr_bfx_set_extra(const xrr_bfx_extra *extra);
void  xrr_bfx_set_reverb(xrr_fx_exec fn);        /* called where the player's Reverb would be, and calls it itself (mods/rest). NULL = the player's */
/* After the player's own function: music is the finished block of the Beat FX channel, to be changed in place. ch = the channel
 * (BFXSEL), next = where the switch stands: another number = one of the last blocks here. Sound thread. */
void xrr_bfx_set_play(void (*fn)(void *mgr, float *music, int n, int ch, int next));
void xrr_bfx_set_song(void (*fn)(const float *music, int n));          /* the same block before the player's effect, only to look at */
int  xrr_bfx_on(void);                           /* Beat FX is ON, as the sound thread has it now */
/* d13: the manager mixes music * G + out (see xrr_bfx.c). xrr_bfx_dry fills
 * G per frame of the coming block (-1: unknown, guess G = 1 for an object
 * called while OFF with a tail (+76), else 0). xrr_bfx_block counts Beat FX
 * blocks (0: not known). feed gets the music of every block. */
int   xrr_bfx_dry(float *g, int n);
uint32_t xrr_bfx_block(void);
int   xrr_bfx_channel(void);                    /* the channel the block at hand belongs to (the manager's number), -1: not known */
void  xrr_bfx_set_feed(void (*fn)(const float *music, int n));
/* riser: inject adds to the Beat FX channel's block in place, after feed and before the stock
 * operateBeatEffect (so with Beat FX OFF it is heard as it is; with Beat FX ON it goes through
 * the effect too). xrr_bfx_op_hooked: 1 if operateBeatEffect is hooked (else inject never runs). */
void  xrr_bfx_set_inject(void (*fn)(float *music, int n));
int   xrr_bfx_op_hooked(void);
void  xrr_bfx_poll(void);                       /* d22: BFX_TAIL lines (poll thread) */

/* The finished mix (xrr_master.c): decks, AUX and Beat FX together, after the player has turned them down for the talkover, before
 * the mic and the MASTER knob. fn(lr, n) may add to n frames, left and right in turn, on the sound thread. It is called only while
 * xrr_master_run(who, 1) counts; with nobody at 1 the player's function runs as if nothing was there. install: stock-checked, idempotent,
 * 0 = in; without it nothing is patched. Each user has a place of its own (who); set_mix: a second function for the same place gets -1,
 * NULL lets go. All of it at any time, also while sound runs. */
enum { XRR_MASTER_LIZARD, XRR_MASTER_SAMPLES, XRR_MASTER_CLIP, XRR_MASTER_GROOVE, XRR_MASTER_MOVIE, XRR_MASTER_TEST, XRR_MASTER_N };      /* TEST: work of a known size on a copy, nothing is added (profile/pf_load.c) */
int   xrr_master_install(void);
int   xrr_master_set_mix(int who, void (*fn)(float *lr, int n));
void  xrr_master_run(int who, int on);
int   xrr_master_runs(int who);
uint32_t xrr_master_used(int who) __attribute__((weak));       /* us it took so far, while a test measures */

/* Each module's own interface is in src/mods/<module>/<module>.h (d19). */
/* Module states for the info page: name and 1 on / 0 off / -1 refused. */
int   xrr_module_count(void);
const char *xrr_module_state(int i, int *state);      /* NULL: left out (features.h) */
int   xrr_core_ready(void);                       /* v1.0.0: 1 once every module's init has run */
int   xrr_module_loaded(int i);                   /* v1.0.0: 1 = init ran and succeeded (ON or READY) */
/* Which features are left out altogether (leave_out in ExtendRR.txt): features.h. Such a module is "no such module" for all of these.
 * A module by its setting's name: 1 = runs and can be switched while it runs (*on: its setting now),
 * 0 = did not start, or only counts at power-on, -1 = refused, -2 = no such module. */
int   xrr_module_switch(const char *name, int *on);
/* The main switch, setting `mods` (MODS menu > All mods): 0 = every module does what the player does, and
 * keeps its own setting for later. The menu stays, to switch back. Also 0 while a computer works the player. */
int   xrr_mods_on(void);

/* ---- modules ---- */
#define XRR_MAX_MODULES 112      /* slots in the core's module tables; up to test17 80, and 79 of them were taken. More: XRR_WATCH_STEPS too */
typedef struct {
    const char *name;        /* settings key, e.g. "rrfx"                    */
    int  def_on;             /* enabled when ExtendRR.txt doesn't mention it    */
    int  (*init)(void);      /* at load, if enabled: 0 = installed            */
    void (*poll)(void);      /* every 250 ms on the poll thread (optional)    */
    int  dynamic;            /* 1: may be switched on/off while running       */
    void (*live)(int on);    /* optional, poll thread: the module's own setting changed while it runs.
                                0: let go of what is held and do what the player does; 1: work again */
    void (*all)(int on);     /* optional, poll thread: the main switch, for a module without live(). 0: remember
                                what is set and do what the player does; 1: back to that */
    const char *stock;       /* optional: a setting. While that one is on the main switch does not touch this module: it is
                                a part of the stock player then, and its own setting alone counts */
} xrr_module;

#include "xrr_span.h"               /* how long our own hooks take, while a test asks */

#endif /* XRR_H */
