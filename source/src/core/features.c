/* features.c -- ExtendRR core: what can be left out, `leave_out = arcade, demo, radio` in ExtendRR.txt.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Left out is more than OFF. OFF stays in the menu, to be switched on. Left out is not started at all: no patch, no thread, no
 * memory, no key, and nothing on the screen names it: rows, pages, choices, the SHIFT help, the demo. The core asks
 * xrr_left_out() for each module before it starts it (xrr_core.c); from then on that module is "not in this build" for everybody.
 *
 * ONE LINE FOR EACH FEATURE, six strings in quotes, no macros: ExtendRR Studio reads this table from this file.
 *   name     the word for leave_out. Capitals, spaces, - and _ do not count: "vj view" = "VJ_View"
 *   label    what the menu calls it
 *   modules  names from modules.c, a | between them. Every row of settings.c with one of them as its module belongs to it
 *   keys     settings that belong to it and have no such row
 *   needs    features without which it can not run: with one of those left out it is left out too
 *   what     one line about it
 * A line without a name is the core. That stays, whatever leave_out says: the menu with All mods, Save log and the SHIFT help.
 * A new module needs its name here, else tests/host_features_test.c fails.
 */
#include "xrr.h"
#include "features.h"

const xrr_feature xrr_features[] = {
    { "", "Menu", "menu|stock_rest|screen_rest|reverb_rest|sleep|sound_guard|safety_net|warnings|log_usb", "start|leave_out|test_profile|menu_size|menu_alpha|menu_style|deck_colors|deck_color_1|deck_color_2|deck_color_3|deck_color_4|menu_opens|instant_settings|screen_keys|menu_screen|info_screen|call_keys|shift_help|club_lock|screen_off|saver_time|saver_picture|saver_light|custom_sleep|stock_power_off|splash|splash_length|splash_playing|splash_shift|cpu_log|debug|log_names|song_art|mods", "", "The menu, its SHIFT keys, All mods, warnings and Save log" },
    { "cdj view", "CDJ View", "cdjview", "cdjview_fps|smooth_wave", "waveform", "The screen of a CDJ: the decks with their waveforms, time and BPM" },
    { "vj view", "VJ View", "visualiser|graphics_chip", "vj_decks", "cdj view", "Full-screen pictures that move to the music" },
    { "clips", "Clips", "clips", "vj_clip", "vj view", "Your own films from the stick, shown in VJ View" },
    { "tips", "Tips", "tips", "tips", "", "One line with the main keys when a screen opens" },
    { "song list", "Song list", "browse|autoplay", "browser|browse_media|list_foot|foot_wave|foot_phones|list_inside|list_middle|list_last|tag_list|galaxy|galaxy_knob", "", "The ExtendRR song list: search, sorting, songs that fit, Up Next" },
    { "preview", "Preview", "preview", "", "song list", "Hear a song from the list in the headphones before you load it" },
    { "radio", "Radio", "radio", "radio_play|radio_order|radio_key|radio_songs", "song list", "Continues automatically with songs that fit when a song ends" },
    { "automix", "Automix", "automix", "auto_change", "song list", "Mixes in the next song automatically" },
    { "arcade", "RR Arcade", "arcade", "", "cdj view", "Games for one or two" },
    { "movies", "Movies", "movies", "", "cdj view", "Long films from the stick over the whole screen, while no deck plays" },
    { "demo", "Demo", "demo", "", "cdj view", "Shows each feature in turn" },
    { "beatmatching", "Beatmatching", "practice", "", "", "Practise by ear, without the numbers" },
    { "instant sample", "Instant Sample", "instant_sample", "", "", "SHIFT + INFO plays a sound over the music" },
    { "sample pad", "Sample pad", "sample_pad", "sample_key|sample_volume|sample_load_ends|catch|catch_lows", "", "Eight of your own sounds on the pads" },
    { "waveform", "Waveform", "wave", "phrases|wave_media|wave_overview|wave_colors", "", "The waveform in three colours. CDJ View draws its own from it" },
    { "bar numbers", "Bar numbers", "bar_numbers", "", "", "The number of each bar on the stock waveforms" },
    { "playhead", "Playhead", "screen", "playhead|playhead_column", "", "The stock waveform with more of the song ahead" },
    { "keys", "Key names", "keys", "keys_live", "", "How a song's key is written" },
    { "beat fx", "Beat FX", "rrfx", "rrfx_select|beatfx_echo|beatfx_reverb|beatfx_flanger", "", "All eight stock Beat FX, on the three positions of the switch" },
    { "beat fx extra", "Replace Beat FX", "beatx", "", "", "Backspin and Rev Roll" },
    { "fx page", "FX page", "fx_page", "fx_page_size|fx_pads|fx_tap|fx_out|spin_beats", "beat fx extra", "SHIFT + a COLOR FX button: all effects on one page, one or two at a time" },
    { "fx chains", "FX page: pairs", "fx_chains", "", "fx page", "Ready-made pairs of effects that move with the beat" },
    { "fx more", "FX page: 7 more", "fx_more", "", "fx page", "Seven more effects" },
    { "beat fx time", "Beat FX time", "fxtime", "", "", "SHIFT + LEVEL/DEPTH sets the Beat FX time freely" },
    { "color fx", "Color FX", "colorfx", "colorfx_bank2|colorfx_bank3|colorfx_bank4|colorfx_my_echo|colorfx_my_pitch|colorfx_my_noise|colorfx_my_filter", "", "More Color FX, in banks" },
    { "aux knob", "AUX knob", "parameter", "", "", "The AUX knob shapes the Color FX" },
    { "mic eq knobs", "Mic EQ knobs", "fxeq|riser", "riser_db|riser_hz|riser_knob|riser_sel", "", "The mic EQ knobs shape the effects, or bring in rising noise" },
    { "eq style", "Mixer extras", "mixer", "eqcurve|eqcurve2|eq_from|eq_low|eq_mid|eq_high|mic_peaks", "", "Other EQ curves, and Beat FX on MIC and AUX" },
    { "slip", "SLIP and REV", "slip", "rev_key|slipkeep|needlelock", "", "Slip, reverse and brakes" },
    { "beat jump", "Beat jump 3 + 4", "jump", "jump_phase|jump_remember", "", "Jumps of 16 to 128 beats" },
    { "jog adjust", "Jog adjust", "jogadjust", "jog_adjust", "", "How long the song keeps spinning after you let go of the jog wheel" },
    { "gate cue", "Gate cue", "gate_cue", "", "", "A hot cue plays while its pad is held" },
    { "hot cue protect", "Hot cue protect", "hotcue_protect", "", "", "A hot cue is deleted only by a second press" },
    { "song start", "Songs start at", "song_start", "", "", "A loaded song waits at its first beat or bar" },
    { "pad lights", "Pad lights", "pad_lights", "", "", "The pads flash to the beat" },
    { "page-lights", "Page lights", "pagelights", "", "", "BROWSE, TAG LIST, INFO and MENU follow the page on top, as in stock" },
    { "stems", "Stems", "stems", "stems_page|stems4|stems_media|stems_mix|stems_mute", "", "The pads switch voice, melody and drums" },
    { "flac", "FLAC", "flac", "", "", "Plays FLAC files" },
    { "keep songs", "Song rescue", "keep_songs", "rescue_says|rescue_stock|rescue_jump|rescue_share|rescue_screen|rescue_list", "", "Keeps a loaded song in memory: it plays on without its stick" },
    { "tempo ranges", "Tempo ranges", "tempo_ranges", "tempo_own", "", "Other ranges for the TEMPO RANGE button" },
    { "tempo glide", "Tempo glide", "tempo_glide", "", "", "SHIFT + MASTER TEMPO: returns slowly to the song's original BPM" },
    { "trim helper", "Trim helper", "trim_helper", "", "", "Matches the loudness of the next song to the playing one" },
    { "slider guard", "TEMPO slider lock", "tempo_guard", "", "", "A small bump does not move the TEMPO of a playing deck" },
    { "launch on bar", "Launch on bar", "launch_bar", "", "", "SHIFT + PLAY starts on the other deck's next bar" },
    { "set list", "Set list and clock", "set_list", "set_timer", "", "The songs of a recording as text, and a clock for the set" },
    { "telemetry", "DJ Telemetry", "telemetry", "", "", "Records buttons, faders and decks while you play" },
    { "track memory", "Track Memory", "track_memory", "", "song list", "Your own notes for a song, shown when it loads" },
    { "set preflight", "Set Preflight", "preflight", "", "song list", "Checks a stick or playlist before the set. Read-only" },
    { "terminal", "Terminal", "terminal", "", "", "Shows the files and the activity of the player. Read-only" },
    { "performance", "Performance", "monitor", "", "", "How busy the player is, how much of it is ExtendRR, and what to switch off" },
    { "headroom test", "Headroom test", "headroom|prof", "headroom_step_ms|prof_stat_ms", "", "Measures how much of the player is still free" },
    { "tests", "Tests", "tests|profile|fullcheck", "", "", "The page with all tests, the performance profile and the live log" },
    { "groovebox", "Groovebox", "groove", "groove_synth", "", "Drums and chords over the song, in time and in key" },
    { "deck 3", "Extra decks", "deckc", "", "", "One or two more decks beside 1 and 2, in the mix or only in your headphones" },
    { "deck test", "Deck test", "decktest|deckdemo", "decktest_scale", "", "Tests whether this player can play 3 decks, or 4" },
    { "light master tempo", "Light Master Tempo", "mtlight", "", "", "Master Tempo with less work for the processor and the same sound" },
    { "fast load", "Fast load", "fast_load", "", "", "Decks 1 and 2 load songs with hot cues faster" },
    { "open library", "Open Library", "open_library", "grid_bpm_range", "waveform", "Waveform, beat grid, title and artist for songs on a stick without rekordbox" },
    { "probes", "Probes", "slipprobe|stemprobe|ledtest|observe|pmwatch|joglog|gfxtest|inject_audit", "stemprobe_fast|stemprobe_media|ledtest_speed|pmwatch_ms|gfxtest_scale|inject_audit_scale|storage_look", "", "For finding faults in ExtendRR itself" },
    { 0 }
};

/* `test_profile = standard, support or developer`: which tests there are. Read once at power-on, beside leave_out, and neither of the two
 * changes the other. What a profile does not bring is left out in the same way: never started, and nothing names it.
 *   from     1 = support and developer have it, 2 = developer alone
 *   modules  a | between them; each one also stands in the table above, where leave_out finds it
 *   keys     settings without a module of theirs in it. `fullcheck` is one: the module stays in every profile, for the test Controls is in it
 *   what     one line about it
 *   on       settings that are ON with it while ExtendRR.txt has no line about them: the logs, and the graphics chip test is offered. A line counts
 * ExtendRR Studio reads this table too. */
const xrr_profile_row xrr_profile_rows[] = {
    { 1, "headroom|prof|profile", "headroom_step_ms|prof_stat_ms|find_savings|fullcheck", "Full check, Headroom test, Performance profile and Find savings", "" },
    { 2, "decktest|deckdemo|gfxtest|inject_audit|slipprobe|stemprobe|ledtest|observe|pmwatch|joglog", "decktest_scale|gfxtest_scale|inject_audit_scale|stemprobe_fast|stemprobe_media|ledtest_speed|pmwatch_ms", "Deck test, Screen work, Graphics chip and the probes", "log_usb|cpu_log|debug|gfxtest" },
    { 0 }
};
static const char *const PROFILE[] = { "standard", "support", "developer" };
static int g_profile;                            /* standard, until it is read and for whatever is not understood */
static char g_head[48];
XRR_MAY_LACK(xrr_cfg_hash);       /* xrr_core.c */
int xrr_test_profile(void) { return g_profile; }
const char *xrr_test_profile_name(void) { return PROFILE[g_profile]; }
const char *xrr_test_head(void) { return g_head; }
static void profile_read(void)
{
    char v[24] = ""; int there = xrr_cfg("test_profile", v, sizeof v), known = 0;
    g_profile = 0;
    for (int i = 0; i < 3 && there; i++) if (!strcmp(v, PROFILE[i])) { g_profile = i; known = 1; }
    snprintf(g_head, sizeof g_head, "%s, settings %08x", PROFILE[g_profile], xrr_cfg_hash ? (unsigned)xrr_cfg_hash() : 0u);
    xrr_log("TEST_PROFILE %s", g_head);
    if (there && !known) xrr_log("TEST_PROFILE there is no \"%s\": it is standard, support or developer", v);
}

static unsigned char g_out[128];                 /* by line of the table; written once, before there is a second thread of ours */
_Static_assert(sizeof xrr_features / sizeof *xrr_features <= sizeof g_out, "a place for each feature");
static int g_any;

int xrr_features_count(void) { return (int)(sizeof xrr_features / sizeof *xrr_features) - 1; }

/* the same name, whatever stands between its letters; b is n long */
static int same(const char *a, const char *b, size_t n)
{
    for (const char *e = b + n; ; a++, b++) {
        while (*a == ' ' || *a == '_' || *a == '-') a++;
        while (b < e && (*b == ' ' || *b == '_' || *b == '-')) b++;
        char c = b < e ? *b : 0, d = *a;
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c != d) return 0;
        if (!c) return 1;
    }
}
static int in_list(const char *list, const char *word)           /* "a|b|c" */
{
    for (size_t l = strlen(word); *list; ) {
        size_t n = strcspn(list, "|");
        if (n == l && !memcmp(list, word, l)) return 1;
        list += n + (list[n] == '|');
    }
    return 0;
}

/* features that are gone: an old ExtendRR.txt that leaves them out has what it wants */
static const char *const WENT[] = { "lizard assistant", "morph" };
void xrr_features_read(void)
{
    char v[1024], names[256];                         /* all of test12 together: 514 */
    int n = xrr_features_count();
    memset(g_out, 0, sizeof g_out); g_any = 0;
    profile_read();
    if (!xrr_cfg("leave_out", v, sizeof v)) return;
    for (const char *p = v; *p; ) {
        size_t l = strcspn(p, ",;"); int hit = 0;
        const char *w = p; size_t k = l;
        while (k && *w == ' ') { w++; k--; }
        for (int i = 0; i < n; i++) if (xrr_features[i].name[0] && same(xrr_features[i].name, w, k)) hit = g_out[i] = 1;
        for (int i = 0; i < n; i++) if (same("lizard", w, k) && !strcmp(xrr_features[i].name, "instant sample")) hit = g_out[i] = 1;      /* its old name */
        for (int i = 0; i < n; i++) if (same("listen", w, k) && !strcmp(xrr_features[i].name, "preview")) hit = g_out[i] = 1;      /* and this one's */
        for (unsigned i = 0; i < sizeof WENT / sizeof *WENT; i++) hit |= same(WENT[i], w, k);
        if (!hit && k && !same("none", w, k) && !same("off", w, k)) xrr_log("LEAVE_OUT there is no feature \"%.*s\": this word does nothing", (int)k, w);
        p += l + (p[l] != 0);
    }
    for (int again = 1; again; ) {                       /* and what can not run without it */
        again = 0;
        for (int i = 0; i < n; i++) for (int j = 0; j < n && !g_out[i]; j++) if (g_out[j] && in_list(xrr_features[i].needs, xrr_features[j].name)) {
            again = g_out[i] = 1;
            xrr_log("LEAVE_OUT %s too: it needs %s", xrr_features[i].label, xrr_features[j].label);
        }
    }
    g_any = xrr_left_out_names(names, sizeof names);
    if (g_any) xrr_log("LEAVE_OUT %d features: %s", g_any, names);
}

int xrr_profile_on(const char *key)
{
    int is = -1;
    for (const xrr_profile_row *p = xrr_profile_rows; p->from; p++) if (in_list(p->on, key)) is = p->from <= g_profile;
    return is;
}
int xrr_profile_lacks(const char *name)
{
    for (const xrr_profile_row *p = xrr_profile_rows; name && name[0] && p->from; p++) if (p->from > g_profile && (in_list(p->modules, name) || in_list(p->keys, name))) return 1;
    return 0;
}
int xrr_left_out(const char *module)
{
    for (const xrr_profile_row *p = xrr_profile_rows; p->from; p++) if (p->from > g_profile && in_list(p->modules, module)) return 1;
    for (int i = 0; g_any && xrr_features[i].name; i++) if (g_out[i] && in_list(xrr_features[i].modules, module)) return 1;
    return 0;
}
int xrr_left_out_key(const char *key)
{
    for (const xrr_profile_row *p = xrr_profile_rows; p->from && key[0]; p++) if (p->from > g_profile && in_list(p->keys, key)) return 1;
    for (int i = 0; g_any && key[0] && xrr_features[i].name; i++) if (g_out[i] && in_list(xrr_features[i].keys, key)) return 1;
    return 0;
}
int xrr_left_out_names(char *out, size_t n)
{
    int c = 0; size_t at = 0;
    if (n) out[0] = 0;
    for (int i = 0; xrr_features[i].name; i++) if (g_out[i]) {
        if (at < n) at += (size_t)snprintf(out + at, n - at, "%s%s", c ? ", " : "", xrr_features[i].label);
        c++;
    }
    return c;
}
