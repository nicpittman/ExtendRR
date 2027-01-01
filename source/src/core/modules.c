/* modules.c -- generated from the per-folder module.json files. Do not edit by hand.
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR). GPL-3.0-or-later.
 * Explicit manifest order preserves init and key priority, not filesystem order.
 */
#include "xrr.h"

extern const xrr_module xrr_mod_rrfx;  /* all 8 Beat FX */
extern const xrr_module xrr_mod_colorfx;  /* new Sound Color FX */
extern const xrr_module xrr_mod_practice;  /* beatmatch practice */
extern const xrr_module xrr_mod_menu;  /* on-screen MODS menu */
extern const xrr_module xrr_mod_pagelights;  /* the lamps of BROWSE, TAG LIST, INFO, MENU and the sources for the page on top */
extern const xrr_module xrr_mod_tips;  /* a line when a screen opens, its keys on a held SHIFT */
extern const xrr_module xrr_mod_gate;  /* a hot cue plays while its pad is held */
extern const xrr_module xrr_mod_protect;  /* a hot cue is deleted only by a second press */
extern const xrr_module xrr_mod_songstart;  /* a song you load waits at its first beat or bar */
extern const xrr_module xrr_mod_launch;  /* SHIFT + PLAY starts on the bar */
extern const xrr_module xrr_mod_radio;  /* goes on by itself when a song ends */
extern const xrr_module xrr_mod_tempo_guard;  /* a bump against the TEMPO slider does nothing */
extern const xrr_module xrr_mod_trim_helper;  /* how far TRIM should go for the next song, or its own correction */
extern const xrr_module xrr_mod_keep;  /* a deck's song stays in memory, its stick may go */
extern const xrr_module xrr_mod_glide;  /* back to the own BPM, slowly */
extern const xrr_module xrr_mod_padlights;  /* the pads to the beat */
extern const xrr_module xrr_mod_fxtime;  /* free Beat FX time on SHIFT + LEVEL/DEPTH (d28) */
extern const xrr_module xrr_mod_mixer;  /* DJM-600 channel EQ, Beat FX on MIC / AUX, mic peaks (d40) */
extern const xrr_module xrr_mod_jump;  /* beat jump page 3 (d35) */
extern const xrr_module xrr_mod_tempo;  /* custom tempo ranges */
extern const xrr_module xrr_mod_setlist;  /* tracks of a recording, set clock */
extern const xrr_module xrr_mod_wave;  /* scrolling waveform (d09 watch) */
extern const xrr_module xrr_mod_bars;  /* bar numbers on the player's waveforms */
extern const xrr_module xrr_mod_screen;  /* playhead LEFT, screen refresh rate (d31) */
extern const xrr_module xrr_mod_stockrest;  /* src/platform/stockrest.c: the PLAY screen rests while it is covered */
extern const xrr_module xrr_mod_screen_rest;  /* src/platform/screenrest.c: the player's screen is not put together while it is covered */
extern const xrr_module xrr_mod_graphics_chip;  /* src/platform/chip.c: the graphics chip copies VJ View to the screen */
extern const xrr_module xrr_mod_reverb_rest;  /* the Beat FX REVERB rests once it has rung out */
extern const xrr_module xrr_mod_sleep;  /* Auto screen off, black when nobody touches the player and nothing plays */
extern const xrr_module xrr_mod_prof;  /* watch-only frame and audio probe (d34) */
extern const xrr_module xrr_mod_headroom;  /* how much processor and memory is left */
extern const xrr_module xrr_mod_fxeq;  /* mic EQ knobs on the effects */
extern const xrr_module xrr_mod_param;  /* AUX knob = Color FX PARAMETER (d23) */
extern const xrr_module xrr_mod_keys;  /* key notation */
extern const xrr_module xrr_mod_beatx;  /* Backspin, Rev Roll (d13) */
extern const xrr_module xrr_mod_fxpage;  /* the FX page and its effects */
extern const xrr_module xrr_mod_fxchains;  /* two effects one after the other, a row of that page */
extern const xrr_module xrr_mod_fxmore;  /* seven more effects, a row of that page */
extern const xrr_module xrr_mod_riser;  /* mic EQ knob = noise wash with its own hall, into the master */
extern const xrr_module xrr_mod_flac;  /* FLAC playback (d14) */
extern const xrr_module xrr_mod_browse;  /* browser probe (d16) */
extern const xrr_module xrr_mod_listen;  /* the song under the cursor in the headphones */
extern const xrr_module xrr_mod_samples;  /* hold HOT CUE, and that deck's pads play sounds from the stick */
extern const xrr_module xrr_mod_lizard;  /* src/mods/lizard, INSTANT SAMPLE: SHIFT + INFO plays a sound from the stick over the music */
extern const xrr_module xrr_mod_autoplay;  /* the player's AUTO PLAY MODE goes on in our song list */
extern const xrr_module xrr_mod_cdjview;  /* two small CDJ screens in place of the PLAY screen (experimental) */
extern const xrr_module xrr_mod_slipctl;  /* slip controls on SHIFT (d26) */
extern const xrr_module xrr_mod_slip;  /* slip reverse probe (d24 step 6) */
extern const xrr_module xrr_mod_stemprobe;  /* stems unit test, watch only (d29) */
extern const xrr_module xrr_mod_stems;  /* stems playback (d30, in steps) */
extern const xrr_module xrr_mod_groove;  /* drums and chords over the song, in its beat and key */
extern const xrr_module xrr_mod_deckc;  /* a third and a fourth song */
extern const xrr_module xrr_mod_decktest;  /* a silent test of decks 3 and 4 */
extern const xrr_module xrr_mod_fullcheck;  /* one button that tests the player */
extern const xrr_module xrr_mod_profile;  /* where the power goes */
extern const xrr_module xrr_mod_gfxtest;  /* what the screen costs, what the graphics chip can do */
extern const xrr_module xrr_mod_injaudit;  /* how well a library could be brought into this player; it only reads */
extern const xrr_module xrr_mod_tests;  /* the page with every test */
extern const xrr_module xrr_mod_ledtest;  /* LED test (d02) */
extern const xrr_module xrr_mod_pmwatch;  /* standby diagnostic, read only (d42) */
extern const xrr_module xrr_mod_joglog;  /* how a wheel slows down, watch only, with debug = on */
extern const xrr_module xrr_mod_jogadjust;  /* jog_adjust = low / medium / high / a number */
extern const xrr_module xrr_mod_observe;  /* watch only (d04) */
extern const xrr_module xrr_mod_clips;  /* films from the stick, a picture of VJ View; Rickroll */
extern const xrr_module xrr_mod_visualiser;  /* the whole screen moves to the music; runs on CDJ View's thread */
extern const xrr_module xrr_mod_arcade;  /* small games, opened from the menu only; on CDJ View's thread */
extern const xrr_module xrr_mod_demo;  /* everything there is, one picture after the other; on CDJ View's thread */
extern const xrr_module xrr_mod_movies;  /* long films from the stick over the whole screen, while no deck plays */
extern const xrr_module xrr_mod_automix;  /* mixes to the next song by itself */
extern const xrr_module xrr_mod_terminal;  /* only its name; the page is the menu's */
extern const xrr_module xrr_mod_monitor;  /* is the player busy, and is it us: a page and one line */
extern const xrr_module xrr_mod_trackmem;  /* your notes for a song, shown when it loads */
extern const xrr_module xrr_mod_preflight;  /* looks through a stick or a playlist before the set */
extern const xrr_module xrr_mod_sound;  /* an output of the player that stands is started again */
extern const xrr_module xrr_mod_safety_net;  /* src/core/xrr_last.c: a screen of ours that falls takes nothing with it; else the last line on the stick */
extern const xrr_module xrr_mod_warnings;  /* the player's messages and ours, on every screen */
extern const xrr_module xrr_mod_deckdemo;  /* how 3 and 4 decks look, unheard */
extern const xrr_module xrr_mod_mtlight;  /* Master Tempo with less work for the processor and the same sound */
extern const xrr_module xrr_mod_fast_load;  /* src/mods/fast_load: Decks 1 and 2 load songs with hot cues faster */
extern const xrr_module xrr_mod_open_library;  /* waveform, title and artist for songs on a stick without rekordbox */
extern const xrr_module xrr_mod_log_usb;  /* src/mods/menu/logusb.c: the log goes to the stick by itself */
extern const xrr_module xrr_mod_telemetry;  /* writes down what the DJ does, watch only */

const xrr_module *const xrr_modules[] = {
    &xrr_mod_rrfx,
    &xrr_mod_colorfx,
    &xrr_mod_practice,
    &xrr_mod_menu,
    &xrr_mod_pagelights, /* after menu: asks which of its pages is on top */
    &xrr_mod_tips, /* after menu: its lines and sheets are shown by it */
    &xrr_mod_gate,
    &xrr_mod_protect,
    &xrr_mod_songstart,
    &xrr_mod_launch, /* after menu: uses its readout */
    &xrr_mod_radio,
    &xrr_mod_tempo_guard,
    &xrr_mod_trim_helper,
    &xrr_mod_keep,
    &xrr_mod_glide, /* after menu: uses its readout */
    &xrr_mod_padlights,
    &xrr_mod_fxtime, /* after menu: uses its readout */
    &xrr_mod_mixer, /* after menu: uses its readout */
    &xrr_mod_jump, /* after menu: uses its readout */
    &xrr_mod_tempo, /* after menu: uses its readout */
    &xrr_mod_setlist, /* after menu: uses its readout */
    &xrr_mod_wave,
    &xrr_mod_bars,
    &xrr_mod_screen,
    &xrr_mod_stockrest,
    &xrr_mod_screen_rest, /* before prof, which stands at the same call through it */
    &xrr_mod_graphics_chip,
    &xrr_mod_reverb_rest,
    &xrr_mod_sleep, /* follows its setting itself (screen_off) */
    &xrr_mod_prof,
    &xrr_mod_headroom, /* uses prof's counters */
    &xrr_mod_fxeq,
    &xrr_mod_param,
    &xrr_mod_keys,
    &xrr_mod_beatx,
    &xrr_mod_fxpage, /* after rrfx, menu, fxtime and beatx: it works through all four */
    &xrr_mod_fxchains, /* after fxpage: the same file */
    &xrr_mod_fxmore,
    &xrr_mod_riser, /* after fxeq (it has the knobs) and beatx: shares the core's Beat FX hook */
    &xrr_mod_flac,
    &xrr_mod_browse,
    &xrr_mod_listen, /* after browse: a song of its list */
    &xrr_mod_samples, /* after browse, as the next one */
    &xrr_mod_lizard, /* after browse: browse_media says where the sticks are */
    &xrr_mod_autoplay,
    &xrr_mod_cdjview, /* after wave: needs its hook and data */
    &xrr_mod_slipctl,
    &xrr_mod_slip,
    &xrr_mod_stemprobe,
    &xrr_mod_stems,
    &xrr_mod_groove, /* after menu: its box and its lowest plane. Before deckc and decktest: gives the headphones' way back for them */
    &xrr_mod_deckc, /* after menu: its lowest plane. Before decktest: lets go of the engine for it */
    &xrr_mod_decktest, /* after menu: uses its line */
    &xrr_mod_fullcheck, /* after headroom and decktest: it starts them and takes their results */
    &xrr_mod_profile,
    &xrr_mod_gfxtest,
    &xrr_mod_injaudit,
    &xrr_mod_tests, /* last of them: "all" starts the others */
    &xrr_mod_ledtest,
    &xrr_mod_pmwatch,
    &xrr_mod_joglog,
    &xrr_mod_jogadjust, /* after joglog, which has to see the wheel's own speed */
    &xrr_mod_observe,
    &xrr_mod_clips, /* before visualiser, which asks for the films */
    &xrr_mod_visualiser, /* after wave and cdjview: it shows their data */
    &xrr_mod_arcade, /* after cdjview, whose screen it borrows */
    &xrr_mod_demo, /* the same */
    &xrr_mod_movies, /* the same */
    &xrr_mod_automix, /* after browse, radio, glide and menu: works through them */
    &xrr_mod_terminal,
    &xrr_mod_monitor, /* only reads; its line is a note of the menu's */
    &xrr_mod_trackmem, /* after browse: titles */
    &xrr_mod_preflight, /* after browse: it asks for its library */
    &xrr_mod_sound,
    &xrr_mod_safety_net,
    &xrr_mod_warnings, /* only reads; menu, cdjview and radio ask it */
    &xrr_mod_deckdemo, /* the same; after deck C and the deck test, which have the engine first */
    &xrr_mod_mtlight, /* compares itself with the player first; no address of another module */
    &xrr_mod_fast_load,
    &xrr_mod_open_library, /* asleep until a stick without a rekordbox library is in; asked by wave and cdjview */
    &xrr_mod_log_usb,
    &xrr_mod_telemetry, /* sees every key before the others (xrr_onkey_watch), wherever it stands */
    NULL
};
