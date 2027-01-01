/* doom_system.c -- ExtendRR: what the Doom sources want from a computer: a screen, keys, memory, a way out. Sound: none.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * In place of Doom's own i_video.c, i_input.c, i_system.c, i_sound.c, i_joystick.c and i_endoom.c.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doom_int.h"
#include "d_event.h"
#include "doomkeys.h"
#include "i_endoom.h"
#include "i_joystick.h"
#include "i_sound.h"
#include "i_system.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_controls.h"
#include "tables.h"
#include "v_video.h"

boolean net_client_connected, drone;      /* no network */
int vanilla_keyboard_mapping = 1;

/* ---- the screen ---- */
static byte g_px[SCREENWIDTH * SCREENHEIGHT];      /* Doom draws only what changes and expects the last picture to be there: so into its own, and copied */
static uint16_t g_pal[256];
static unsigned g_mine;                   /* which of the three is ours */
byte *I_VideoBuffer = g_px;
boolean screensaver_mode, screenvisible = true;
float mouse_acceleration = 1; int mouse_threshold = 0, usegamma = 0, usemouse = 1;
_Static_assert(SCREENWIDTH == DOOM_W && SCREENHEIGHT == DOOM_H, "Doom's own size");

void doom_screen_wanted(void) { screenvisible = !(__atomic_load_n(&g_share->middle, __ATOMIC_ACQUIRE) & DOOM_NEW); }
void I_InitGraphics(void) { g_mine = 1; }           /* doom_port.c begins with 0 in the middle and has 2 */
void I_ShutdownGraphics(void) { }
void I_StartFrame(void) { }
void I_UpdateNoBlit(void) { }
void I_FinishUpdate(void)
{
    struct doom_share *s = g_share;
    memcpy(s->px[g_mine], g_px, sizeof g_px); memcpy(s->pal[g_mine], g_pal, sizeof g_pal);
    g_mine = __atomic_exchange_n(&s->middle, g_mine | DOOM_NEW, __ATOMIC_ACQ_REL) & 3;
    if (g_mine > 2) doom_fail("the picture's place was lost");
    s->pictures++;
    doom_look_after();                    /* the melting screen between levels stays in Doom's own loop */
}
void I_ReadScreen(byte *scr) { memcpy(scr, g_px, sizeof g_px); }
void I_SetPalette(byte *p)
{
    for (int i = 0; i < 256; i++, p += 3) g_pal[i] = (uint16_t)((gammatable[usegamma][p[0]] & 0xf8) << 8 | (gammatable[usegamma][p[1]] & 0xfc) << 3 | gammatable[usegamma][p[2]] >> 3);
}
int  I_GetPaletteIndex(int r, int g, int b) { (void)r; (void)g; (void)b; return 0; }      /* only for pictures this build does not have */
void I_BeginRead(void) { }
void I_EndRead(void) { }
void I_SetWindowTitle(char *title) { (void)title; }
void I_GraphicsCheckCommandLine(void) { }
void I_SetGrabMouseCallback(grabmouse_callback_t f) { (void)f; }
void I_EnableLoadingDisk(void) { }
void I_BindVideoVariables(void) { }
void I_DisplayFPSDots(boolean on) { (void)on; }
void I_CheckIsScreensaver(void) { }
void I_Endoom(byte *data) { (void)data; }

/* ---- the keys ---- */
#define PER_JOG 14                        /* Doom's mouse steps for one of the wheel's: once round is a turn and a quarter */
static void key(int which, int down)
{
    const int k[DOOM_KEYS] = { key_up, key_down, key_strafeleft, key_straferight, key_fire, key_use, key_nextweapon, key_prevweapon, key_map_toggle };
    event_t e = { .type = down ? ev_keydown : ev_keyup, .data1 = k[which], .data2 = down ? k[which] : 0 };
    D_PostEvent(&e);
}
void I_StartTic(void)                     /* once before every step of the game */
{
    static uint32_t downs[DOOM_KEYS]; static uint8_t is[DOOM_KEYS]; static int32_t jog; static int first = 1;
    const struct doom_share *s = g_share; const uint32_t held = s->held; const int32_t j = s->jog;
    if (first) { first = 0; jog = j; for (int i = 0; i < DOOM_KEYS; i++) downs[i] = s->downs[i]; }
    for (int i = 0; i < DOOM_KEYS; i++) {
        const uint32_t n = s->downs[i]; const int tapped = n != downs[i], now = tapped || (held >> i & 1);
        if (is[i] && (tapped || !now)) { key(i, 0); is[i] = 0; if (tapped) continue; }      /* pressed anew since: let go for one step first, the press comes with the next */
        if (now && !is[i]) { key(i, 1); is[i] = 1; }
        downs[i] = n;
    }
    if (j != jog) {
        int32_t by = (int32_t)((uint32_t)j - (uint32_t)jog); by = by > 400 ? 400 : by < -400 ? -400 : by;
        event_t e = { .type = ev_mouse, .data2 = by * PER_JOG }; D_PostEvent(&e); jog = j;
    }
}
void I_InitJoystick(void) { }
void I_ShutdownJoystick(void) { }
void I_UpdateJoystick(void) { }
void I_BindJoystickVariables(void) { }

/* ---- memory and the way out ---- */
#define ZONE (8 << 20)
byte *I_ZoneBase(int *size) { byte *z = malloc(ZONE); if (!z) doom_fail("not enough memory"); *size = ZONE; return z; }
void I_AtExit(atexit_func_t f, boolean on_error) { (void)f; (void)on_error; }      /* they would save settings */
void I_Tactile(int on, int off, int total) { (void)on; (void)off; (void)total; }
void I_PrintBanner(char *t) { (void)t; }
void I_PrintDivider(void) { }
void I_PrintStartupBanner(char *t) { (void)t; }
boolean I_ConsoleStdout(void) { return false; }
void I_Quit(void) { doom_fail("Doom was left"); }
void I_Error(char *t, ...) { char b[200]; va_list a; va_start(a, t); vsnprintf(b, sizeof b, t, a); va_end(a); doom_fail(b); }
boolean I_GetMemoryValue(unsigned int offset, void *value, int size) { (void)offset; memset(value, 0, (size_t)(size > 0 && size <= 4 ? size : 0)); return true; }

/* ---- sound: none ---- */
int snd_sfxdevice, snd_musicdevice, snd_samplerate = 44100, snd_cachesize, snd_maxslicetime_ms; char *snd_musiccmd = "";
void I_InitSound(boolean prefix) { (void)prefix; }
void I_ShutdownSound(void) { }
int  I_GetSfxLumpNum(sfxinfo_t *s) { (void)s; return 0; }
void I_UpdateSound(void) { }
void I_UpdateSoundParams(int channel, int vol, int sep) { (void)channel; (void)vol; (void)sep; }
int  I_StartSound(sfxinfo_t *s, int channel, int vol, int sep) { (void)s; (void)channel; (void)vol; (void)sep; return 0; }
void I_StopSound(int channel) { (void)channel; }
boolean I_SoundIsPlaying(int channel) { (void)channel; return false; }
void I_PrecacheSounds(sfxinfo_t *s, int n) { (void)s; (void)n; }
void I_InitMusic(void) { }
void I_ShutdownMusic(void) { }
void I_SetMusicVolume(int v) { (void)v; }
void I_PauseSong(void) { }
void I_ResumeSong(void) { }
void *I_RegisterSong(void *data, int n) { (void)data; (void)n; return NULL; }
void I_UnRegisterSong(void *h) { (void)h; }
void I_PlaySong(void *h, boolean loop) { (void)h; (void)loop; }
void I_StopSong(void) { }
boolean I_MusicIsPlaying(void) { return false; }
void I_BindSoundVariables(void) { }
