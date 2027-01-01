/* settings.c -- ExtendRR: every row of the MODS menu, as one table (see settings.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What a row is stands here; where it stands in the menu, and under which name, in tree_order.h (tree.h). Group and
 * label here are for the code: the log, tests, the guide. They are not what the DJ sees.
 *
 * A new feature adds one line to SET, in the group it belongs to, and both looks show it, at the end of that group's page
 * until it has a line in tree_order.h. The line may
 * be here before its module is: it is left out until the module is in the build. What it takes to work:
 *   - a module that is on or off (module = key): a live() hook in its xrr_module (core/xrr.h). Without
 *     one, or when the module did not start, the row shows its state and "set in ExtendRR.txt";
 *   - a module with more choices than off and on (module = key): it is always started (dynamic) and
 *     follows xrr_cfg() itself;
 *   - any other setting: read it with xrr_cfg() whenever it counts, not once at start;
 *   - what is no setting by name (the Beat FX type, brake times, an action): live.c.
 * A new page: a name in PAGE, a PG_ in look.h, and its door in the group "More...", with a place in tree_order.h.
 * Not here on purpose: menu (the menu must not switch itself off), and modules for finding faults.
 */
#include "../../core/xrr.h"
#include "../../core/features.h"
#include "../automix/auto_way.h"
#include "../colorfx/colorfx.h"
#include "../rrfx/rrfx.h"
#include "../../ask/look.h"
#include "../../platform/stockkey.h"
#include "../../ui/deckcolor.h"
#include "filled.h"
#include "../../ask/dc_line.h"
#include "../../ask/dc_sign.h"
#include "../../ask/live.h"
#include "../../ask/menu.h"
#include "../../ask/saveline.h"
#include "../../ask/settings.h"
#include "../sound/sound.h"
#include "../splash/splash.h"
#include "../../ask/rows.h"
XRR_MAY_LACK(splash_which);      /* ../splash/splash.h */
#include "../../ask/tree.h"

/* Few words why that view cannot be on, NULL = it can. Which one: as `view` counts them. CDJ View's own, if it is in the build */
XRR_MAY_LACK(xrr_cdjview_why);
XRR_MAY_LACK(xrr_arcade_why);
XRR_MAY_LACK(xrr_automix_brings);
XRR_MAY_LACK(xrr_deckc_show);                 /* ../deckc: explicitly reveal 3 or 4 empty decks */
XRR_MAY_LACK(xrr_keep_says);      /* ../keep/keep.h */
XRR_MAY_LACK(xrr_movie_count);                     /* films and clips in the folders MOVIES and CLIPS */

static int cfx_banks(void) { int b, banks = 0, on; return xrr_cfx_info(&b, &banks, &on) == 0 && banks; }

static const char *const PAGE[] = { "MODS", "Info", "More...", "CDJ View", "VJ View", "Tempo and practice", "Decks", "Effects", "Display", "Logs and tests", "Auto", "EQ and knobs", "Jog adjust", "Player settings", "Sample pad", "Look inside", "Terminal", "Tests", "Live log", "Warnings", "Credits", "Guide", "Performance", "Movie list", "Set Preflight", "Track Memory", "Profiles", "Buttons", "EQ style", "File browser" };      /* look.h PG_ */
#define N_PAGE ((int)(sizeof PAGE / sizeof *PAGE))
_Static_assert(N_PAGE == PG_N, "a name for each page");

#define LIVE(l) NULL, l                      /* no setting by name: live.c */
static const setting SET[] = {
    /* group      label               key              choices                          def         module       help */
    { "MODS",     "Screen",           "view",          "player|cdj view|vj view",       "cdj view", "cdjview",   "CDJ View or VJ View fills the screen. SHIFT + BACK: out", NULL },
    { "MODS",     "Style",            "", "", "", "cdjview", "For CDJ View and VJ View only. Choose one under View", LIVE(LV_STYLE) },
    { "MODS",     "CDJ View",         "", "", "", "cdjview", "For the screen you are on: what CDJ View shows", NULL },      /* these two: the one that is on (set_on_page) */
    { "MODS",     "VJ View",          "", "", "", "visualiser", "For the screen you are on: the picture, the waveforms below it, the pads", NULL },
    { "MODS",     "All screens",      "start",         "extendrr|stock",                  "extendrr",   NULL,        "STOCK: stock decks, song list and MENU. SHIFT + MENU opens this menu", NULL },
    { "MODS",     "Number of decks",  "", "", "", "deckc", "3 or 4: PUSH on a song can load Deck 3 or 4 too. An extra deck shows once it has a song", LIVE(LV_DECKS) },
    { "MODS",     "Waveform",         "", "", "", "wave", "REKORDBOX: as set there for this stick. 3-BAND: three colours. BASS: shows the kicks", LIVE(LV_WAVE) },
    { "MODS",     "Beat FX",          "", "", "", "rrfx", "Three effects for the Beat FX switch. MY BANK: your own three", LIVE(LV_FXBANK) },
    { "MODS",     "Color FX",         "", "", "", "colorfx", "Four effects for the COLOR FX buttons. MY BANK: your own four. HOLD one: another bank", LIVE(LV_CFX) },
    { "MODS",     "Song list",        "", "", "", "browse", "What BROWSE opens. In the " XRR_PRODUCT " list: hold BROWSE to search, MENU to sort", LIVE(LV_LIST) },
    { "MODS",     "More...",          "", "", "", NULL, "All other settings, logs and tests, and Info", NULL },
    { "MODS",     "All mods",         "", "", "", NULL, "OFF: the stock player. Decks 1 and 2 play on, 3 and 4 stop. HOLD both SHIFT: off and on", LIVE(LV_ALL) },
    { "MODS",     "Save log",         "", "", "", NULL, "Saves a log on your ExtendRR stick, to send with a bug report", LIVE(LV_SAVE) },      /* these two: while All mods is off */
    { "MODS",     "Info",             "", "", "", NULL, "Version, mods, CPU and memory", NULL },

    { "More...",  "Guide",            "", "", "", NULL, "How to do things, and what each setting does. INFO on a row opens it", NULL },
    { "More...",  "Buttons",          "", "", "", NULL, "Every ExtendRR button, what it does and on which screen. PUSH opens its setting", NULL },
    { "More...",  "Auto",             "", "", "", NULL, "The player chooses the next song and can mix it in. Any fader you move is yours", NULL },
    { "More...",  "Player settings",   "", "", "", NULL, "The stock UTILITY settings, in one list. Or hold MENU. These stay after power off", NULL },
    { "More...",  "CDJ View",         "", "", "", "cdjview", "What CDJ View shows: layout, zoom, phase meter, sections, bar numbers", NULL },
    { "More...",  "VJ View",          "", "", "", "visualiser", "The picture, the waveforms below it, the pads", NULL },
    { "More...",  "Tempo and practice", "", "", "", NULL, "Tempo ranges, tempo glide, launch on bar, beatmatching", NULL },
    { "More...",  "Decks",            "", "", "", NULL, "Extra decks, tempo, reverse, backspin and brakes, jog wheel and beat grid", NULL },
    { "More...",  "Effects",          "", "", "", NULL, "Beat FX, Color FX, the FX page, EQ and mixer", NULL },
    { "More...",  "Display",          "", "", "", NULL, "Menu style, colours, screen saver, key names, DJ set timer", NULL },
    { "More...",  "Set Preflight",    "", "", "", "preflight", "Checks a stick or playlist for missing, damaged or unanalysed songs. Changes nothing", NULL },
    { "More...",  "Track Memory",     "", "", "", "track_memory", "Your notes on a song, shown when it loads: rating, trim, where to mix out, GREAT WITH", NULL },
    { "More...", "Open Library", "open_library", "off|on", "off", "open_library", "Experimental. For a stick without rekordbox: makes the waveform, reads title and artist", NULL },
    { "More...", "Beat grid range", "grid_bpm_range", "60-120|70-140|80-160|100-200", "100-200", "open_library", "Our own beat grid: 90 BPM shows as 180. For slower music take a lower range", NULL },
    { "More...",  "Lock settings",    "club_lock",     "open|locked",                   "open",     NULL,        "ON: nobody can change a setting by accident. Everything you play with still works", NULL },
    { "More...",  "Profiles",         "", "", "", NULL, "See what changes. PUSH twice if a deck plays or safety settings change", NULL },
    { "More...",  "Tests",            "", "", "", NULL, "How much this player can handle. Not during a set", NULL },
    { "More...",  "Warnings",         "", "", "", "warnings", "The player's messages on every " XRR_PRODUCT " screen, and six more warnings. Each has a switch", NULL },
    { "More...",  "Logs and tests",   "", "", "", NULL, "Save log, screenshot, set list, DJ Telemetry, CPU log", NULL },
    { "More...",  "RR Arcade",        "", "", "", "arcade", "Games for one or two. Locks jog, PLAY, CUE and pads. SHIFT + BACK ends it", LIVE(LV_ARCADE) },
    { "More...",  "Movies",           "movies",        "off|on",                        "off",      "movies",    "Plays films from your stick while no deck plays. Folders: MOVIES and CLIPS", NULL },
    { "More...",  "Movie list",       "", "", "", "movies", "The films in the folders MOVIES and CLIPS. PUSH starts one. PLAY, CUE or BACK ends it", NULL },
    { "More...",  "Demo",             "demo",          "off|start|when idle",           "off",      "demo",      "START: shows each feature in turn. Any button ends it. WHEN IDLE: starts after 2 minutes", NULL },
    { "More...",  "Instant Sample",   "", "", "", "instant_sample", "SHIFT + INFO plays sample1.mp3 from your stick once, over the music. The room hears it", LIVE(LV_LIZARD) },
    { "More...",  "Sample pad",       "", "", "", "sample_pad", "Hold HOT CUE: that deck's pads play sounds from the folder SAMPLES on your stick", LIVE(LV_SAMPLES) },
    { "More...",  "Rickroll",         "", "", "", "clips", "ARM, then PLAY: the music is silent while the clip plays to its end, then your song starts", LIVE(LV_ROLL) },
    { "More...",  "Lizard",           "vj_lizard",     "off|on",                        "off",      "visualiser", "One more picture in VJ View, after AURORA: a lizard that hits a big button on every beat", NULL },
    { "More...",  "Rickroll key",     "rickroll_key",  "off|on",                        "off",      "clips",     "SHIFT + MASTER arms Rickroll. Press again to cancel", NULL },
    { "More...",  "Info",             "", "", "", NULL, "Version, mods, CPU and memory. Menu changes last until power off", NULL },
    { "More...",  "Credits",          "", "", "", NULL, "Who made ExtendRR, and the work it is built on", NULL },

    { "CDJ View", "Layout",           "cdjview_layout", "stacked|double|single|vertical", "stacked", "cdjview",  "STACKED: one above the other. DOUBLE, VERTICAL: side by side. SINGLE: one large deck", NULL },
    { "CDJ View", "Deck look",        "cdjview_look",  "waveforms|classic",             "waveforms", "cdjview",   "CLASSIC: no waveforms, but large digits, the beats and a turning ring", NULL },
    { "CDJ View", "Other deck",       "cdjview_other", "off|on",                        "off",      "cdjview",   "DOUBLE and SINGLE: adds the other deck's waveform. The other layouts always show both", NULL },
    { "CDJ View", "Phase meter",      "cdjview_meter", "off|step|slide",                "slide",    "cdjview",   "Shows if the beats match. STEP: beat by beat, like a CDJ. SLIDE: also how far apart they are", NULL },
    { "CDJ View", "Cue marks",        "cdjview_cues",  "large|small|off",               "large",    "cdjview",   "Cues on the small waveform. LARGE: hot cues with their letter. SMALL: small marks. OFF: none", NULL },
    { "CDJ View", "Sections",         "cdjview_phrase", "off|on",                       "off",      "cdjview",   "Marks where each part of the song starts: intro, break, build, outro", NULL },
    { "CDJ View", "Section names",    "sections",      "key|rekordbox|off",             "key",      "cdjview",   "KEY: ExtendRR finds the parts by the bass. REKORDBOX: the phrases from rekordbox", NULL },
    { "CDJ View", "Bar numbers",      "cdjview_bars",  "off|on|beats",                  "off",      "cdjview",   "ON: the number of each bar on the waveform. BEATS: marks 4, 8, 16 and 32 beats ahead", NULL },
    { "CDJ View", "Key match",        "cdjview_key",   "off|on",                        "off",      "cdjview",   "The key turns green when it fits the key of the other deck", NULL },
    { "CDJ View", "Hide",             "cdjview_hide",  "nothing|bpm|key|bpm and key",   "nothing",  "cdjview",   "Hides the numbers, so that you mix by ear. Everything else works as usual", NULL },
    { "CDJ View", "On air",           "cdjview_air",   "off|on",                        "off",      "cdjview",   "Shows the channel fader, and ON AIR in red when it is up. Always shown with 3 and 4 decks", NULL, 0, 1 },
    { "CDJ View", "Zoom",             "cdjview_zoom",  "normal|1 bar|2 bars|4 bars|8 bars|16 bars|32 bars|64 bars|whole song", "normal", "cdjview", "How much of the song the waveforms show. TURN zooms too: right is closer", NULL },
    { "CDJ View", "Smooth waveform",  "smooth_wave",   "off|on",                        "on",       "cdjview",
      "ON: CDJ View's waveforms scroll in finer steps. OFF: a little sharper, and less work", NULL },
    { "CDJ View", "Frame rate",       "cdjview_fps",   "20|30|40",                      "20",       "cdjview",
      "Frames per second. Higher moves smoother but is more work for the player", NULL },

    { "VJ View",  "Picture",          "vj_picture",    "auto|aurora|lasers|party|pulsar|kaleido|tunnel|terrain|swarm|ring|wormhole|vortex|prism|nebula|ripple|hyper|hive|julia|crystal|clip", "aurora", "visualiser", "AUTO follows the music. In VJ View, TURN changes the picture and SHIFT + pad picks one", NULL },
    { "VJ View",  "Sensitivity",      "vj_sense",      "low|normal|high|max",           "normal",   "visualiser", "How strongly the music moves the picture. Also: INFO in VJ View", NULL },
    { "VJ View",  "Clip",             "", "", "", "clips", "The film that CLIP plays, from the folder CLIPS on your stick", LIVE(LV_CLIP) },
    { "VJ View",  "Clip sound",       "vj_clip_sound", "off|on",                        "off",      "clips",     "Plays the sound of the clip over the music. The room hears it", NULL, 0, 1 },
    { "VJ View",  "Clip to the beat", "vj_clip_beat",  "off|on",                        "off",      "clips",     "The clip follows the tempo and starts on the first beat of a bar. It has no sound then", NULL, 0, 1 },
    { "VJ View",  "Tracks",           "vj_tracks",     "off|on|full",                   "on",       "visualiser", "FULL: both decks below the picture, to mix by. MINI: only their waveforms. Also: TRACK MARK", NULL },
    { "VJ View",  "Pads",             "vj_pads",       "playing|deck1|deck2|off",       "playing",  "visualiser", "Whose pads change the picture. SHIFT + pad: a picture, HOLD: save it there. OFF: stock pads", NULL },

    { "Auto",     "Next song", "", "", "", "radio", "MANUAL: Up Next, then your list. RADIO: songs that fit. Off when Transition is MANUAL too", LIVE(LV_RADIO) },
    { "Auto",     "After Up Next", "automix_next", "list|matches",           "list",     "automix",   "LIST: continues with the list you loaded from. MATCHES: the songs that fit best", NULL },
    { "Auto",     "Play",    "", "", "", "radio", "The songs to choose from. The genres are those on your stick", LIVE(LV_RADIO + 1) },
    { "Auto",     "Order",   "", "", "", "radio", "FASTER, SLOWER: a small step with every song. SHUFFLE: any tempo and key", LIVE(LV_RADIO + 2) },
    { "Auto",     "Key",     "", "", "", "radio", "STAY: the same key. MOVE: also the neighbouring keys", LIVE(LV_RADIO + 3) },
    { "Auto",     "Songs",   "", "", "", "radio", "STARRED: songs with stars. NEVER PLAYED: not played on any player yet", LIVE(LV_RADIO + 4) },
    { "Auto",     "Change",  "", "", "", "automix", "MANUAL: you press PLAY. JUST START: starts when the song ends. MIX: mixes it in for you", LIVE(LV_RADIO + 5) },
    { "Auto",     "Mix",     "automix_style", "smooth|quick|cut",             "smooth",   "automix",   "SMOOTH: up to 32 bars, with the EQ. QUICK: 8 bars. CUT: a hard cut on the first beat of a bar", NULL },
    { "Auto",     "SHIFT + SYNC", "automix_key", "off|on",                    "on",       "automix",   "Starts Radio or Automix, whichever you used last. Again: opens its window. Hold: off", NULL },

    { "Tempo and practice", "Tempo ranges", "tempo_ranges", "off|4,8,16,50|3,6,10,16|8,16,32,100", "off", "tempo_ranges", "The ranges on the TEMPO RANGE button. A change waits until both decks are stopped", NULL },
    { "Tempo and practice", "Own tempo range", "tempo_own", "off|1-100",                "off",      "tempo_ranges", "Your own range, in percent. It replaces the closest range on the button", NULL },
    { "Tempo and practice", "Tempo glide", "tempo_glide", "off|8|16|32|64",             "off",      "tempo_glide", "SHIFT + MASTER TEMPO: returns to the song's original BPM over this many beats", NULL },
    { "Tempo and practice", "Slider guard", "tempo_guard", "off|10|30|60",             "off",      "tempo_guard", "Locks the TEMPO slider this many seconds after you last moved it. A clear move unlocks it", NULL },
    { "Tempo and practice", "Launch on bar", "launch_bar", "off|on",                    "off",      "launch_bar", "SHIFT + PLAY waits for the other deck's next bar, then starts. CUE cancels", NULL },
    { "Tempo and practice", "Beatmatching", "practice", "off|1|2|3|4|5",                "off",      "practice",  "Practise by ear: 1 easy, 5 hard. SHIFT + BACK ends it", NULL },
    { "Tempo and practice", "Light Master Tempo", "mtlight", "off|on", "off", "mtlight", "Master Tempo with less work for the processor and the same sound", NULL },

    { "Decks",    "Autoplay",         "", "", "", NULL, "Starts the next song in the list. ON also turns AUTO CUE off. Stays after power off", LIVE(LV_AUTOPLAY) },
    { "Decks",    "Stream 3/4",       "deckc_stream_flac", "off|on",                 "off",      "deckc",     "FLAC starts while the file arrives. OFF waits for the whole file. Experimental: USB, seek and unplug not tested", NULL, 0, 1 },
    { "Decks",    "Extra decks: how to", "deckc_teach", "off|on",              "off",      "deckc",     "Learn Deck 3 step by step, with your own songs, only in the headphones. BACK ends it", NULL },
    { "Decks",    "Volume of 3/4", "deckc_fader", "fader 1|mic knobs|left|right|empty", "fader 1", "deckc", "CHANNEL: VINYL, then the fader and EQ of that side. HOLD DECK 1/2 shows the mixer", NULL },
    { "Decks",    "VINYL changes",    "deckc_vinyl",   "this side|both sides",          "this side", "deckc",    "THIS SIDE: 1 and 3, or 2 and 4. BOTH SIDES: one press changes 1 and 2 to 3 and 4, and back", NULL },
    { "Decks",    "DECK 1/2 selects 3/4", "deckc_hand", "off|on",                "on",       "deckc",     "ON: steps through all decks. OFF: only 1 and 2, use VINYL for 3 and 4. HOLD it: the mixer", NULL },
    { "Decks",    "Stock shows 3/4", "deckc_stock", "swap|waveform|strip", "swap", "deckc",   "SWAP: VINYL shows 3 in place of 1, 4 in place of 2. WAVEFORM: only above. STRIP: in between", NULL },
    { "Decks",    "SYNC of 3/4", "deckc_sync",    "on and off|to the beat",        "on and off", "deckc",   "ON AND OFF: a switch, as on decks 1 and 2. TO THE BEAT: each press puts it back on the beat", NULL },
    { "Decks",    "CUE of 3/4 off at full", "deckc_cueoff", "off|on",           "off",      "deckc",     "ON: its fader near the top switches its headphones CUE off. Press CUE: on again", NULL },
    { "Decks",    "Groovebox",        "groove",        "off|on|demo",                   "off",      "groove",    "Your own drums and chords over the song. Hold SLIP LOOP to open it. DEMO: an example", NULL },
    { "Decks",    "Groovebox synth",  "groove_synth",  "auto|stab|keys|organ|dub|pad|pluck|sub|acid", "auto", "groove", "The sound of pads 5 to 8. AUTO: matches the kit. For a bass, turn the song's LOW down first", NULL },
    { "Decks",    "SLIP and REV",     "slip",          "off|on",                        NULL,       "slip",      "SHIFT + MEMORY: slip. SHIFT + DELETE: reverse. SHIFT + AUX: brake time", NULL },
    { "Decks",    "Reverse button",   "rev_key",       "slip hold|hold|press",          "slip hold", "slip",     "SHIFT + DELETE. HOLD: while held. PRESS: on and off. SLIP HOLD: HOLD with SLIP on, else PRESS", NULL },
    { "Decks",    "Backspin length",  "spin_beats",    "1 beat|2 beats|4 beats",        "2 beats",        "fx_page",   "How long the song spins back. It then continues where it would have been. Also on the FX page", NULL },
    { "Decks",    "An effect ends by", "fx_out",       "cut|echo out|backspin",         "echo out", "fx_page",   "SHIFT + FX ON/OFF. CUT: at once. ECHO OUT: the song fades as an echo. BACKSPIN: it spins back", NULL },
    { "Decks",    "SLIP after load",  "", "", "", "slip", "SLIP stays on when the next song loads", LIVE(LV_KEEP) },
    { "Decks",    "Trim helper",      "trim_helper",   "off|show|auto",                 "off",      "trim_helper", "Makes the next song equally loud. SHOW: only says when it is far off. AUTO: does it for you", NULL },
    { "Decks",    "Brake mode",       "", "", "", "slip", "What the brake time slows down. TOUCH: the stop. RELEASE: the start. Or both", LIVE(LV_MODE) },
    { "Decks",    "Brake deck 1",     "", "", "", "slip", "How long deck 1 takes to stop and to start. 0 MS: at once. Also SHIFT + AUX", LIVE(LV_VSA1) },
    { "Decks",    "Brake deck 2",     "", "", "", "slip", "How long deck 2 takes to stop and to start. 0 MS: at once. Also SHIFT + AUX", LIVE(LV_VSA2) },
    { "Decks",    "Grid adjust",      "", "", "", NULL, "The stock page: TURN moves the beat grid, MENU has more. BACK or HOLD PUSH: back", LIVE(LV_VISIT + RRP_OPEN_GRID) },
    { "Decks",    "Jog adjust",       "", "", "", "jogadjust", "How long the song spins on after you let go of the jog wheel, with VINYL on", LIVE(LV_JOG) },
    { "Decks",    "Beat jump 3 + 4",  "jump",          "off|on",                        NULL,       "jump",      "Press BEAT JUMP again on page 2: jumps of 16 to 128 beats", NULL },
    { "Decks",    "Remember jump page", "jump_remember", "off|on",                    "on",       "jump",      "BEAT JUMP opens page 3 or 4 again if you left it there. OFF: always page 1", NULL },
    { "Decks",    "Gate cue",         "gate_cue",      "off|on",                        "off",      "gate_cue", "Hold a pad: a stopped deck plays from that hot cue. Let go: it returns. PLAY: it plays on", NULL },
    { "Decks",    "Hot cue protect",  "hotcue_protect", "off|on",                       "off",      "hotcue_protect", "Press SHIFT + pad twice to delete a hot cue. Once only shows a reminder", NULL },
    { "Decks",    "Songs start at",   "song_start",    "stock|first beat|first bar",    "stock",    "song_start", "Where a song starts. STOCK: at 0:00, or where AUTO CUE sets it. From the next load", NULL },
    { "Decks",    "Pad lights",       "pad_lights",    "off|beat|chase|show|colour",    "off",      "pad_lights", "A playing deck's pads flash to the beat. Press a pad: hot cue colours for 2.5 s", NULL },
    { "Decks",    "Stems",            "stems",         "off|on|on + 3/4",                NULL,       "stems",     "BEAT LOOP: the pads switch voice, melody and drums. ON + 3/4: on all four decks. Experimental", NULL },
    { "Decks",    "Stems page",       "stems_page",    "off|on",                        "on",       "stems",     "The page that opens with the stems. OFF: only the pads change", NULL },
    { "Decks",    "FLAC",             "flac",          "off|on",                        NULL,       "flac",      "Plays FLAC files. OFF: the player refuses them. A loaded FLAC song continues", NULL },
    { "Decks",    "Show file type",   "cdjview_file",  "off|on",                        "off",      "cdjview",   "[FLAC] beside a loaded song's title, in every view and for every deck. The title itself does not change", NULL, 0, 1 },
    { "Decks",    "Keep songs",       "keep_songs",    "off|on",                        "off",      "keep_songs", "A loaded song plays on when its stick is out. OFF frees the memory", NULL },
    { "Decks",    "Rescue messages",  "rescue_says",   "clear|sign only|silent",        "clear",    "keep_songs", "CLEAR: a message when the stick goes, and when it is back. SILENT: only when the song will loop", NULL },
    { "Decks",    "Rescue in stock",  "rescue_stock",  "off|on",                        "off",      "keep_songs", "ON: Song rescue also works while all mods are off, with one small sign on the stock screen", NULL },
    { "Decks",    "Quick restart",    "rescue_jump",   "off|on",                        "off",      "keep_songs", "TRACK SEARCH < jumps to the start of a song in memory, without loading it again", NULL },
    { "Decks",    "Rescue folder",    "rescue_list",   "off|on",                        "off",      "keep_songs", "Adds the folder IN MEMORY to the song list: the songs in memory now", NULL },
    { "Decks", "Fast load", "fast_load", "off|on", "off", "fast_load", "Decks 1 and 2 load songs with hot cues faster. Not yet tested on a player", NULL },

    { "Effects",  "EQ and knobs",     "", "", "", NULL, "What the EQ, AUX and mic EQ knobs do, with a picture of the curve", NULL },
    { "Effects",  "Beat FX now",      "", "", "", "rrfx", "One of the eight stock effects, now. It stays until you move the Beat FX switch", LIVE(LV_FX) },
    { "Effects",  "ECHO plays",      "beatfx_echo", "stock|delay|echo|spiral|reverb|trans|flanger|pitch|roll|trans gate|rev roll|filter|crush", "stock", "rrfx", "What the ECHO position of the Beat FX switch plays in MY BANK. STOCK: ECHO", NULL },
    { "Effects",  "REVERB plays",    "beatfx_reverb", "stock|delay|echo|spiral|reverb|trans|flanger|pitch|roll|trans gate|rev roll|filter|crush", "stock", "rrfx", "What the REVERB position of the Beat FX switch plays in MY BANK. STOCK: REVERB", NULL },
    { "Effects",  "FLANGER plays",   "beatfx_flanger", "stock|delay|echo|spiral|reverb|trans|flanger|pitch|roll|trans gate|rev roll|filter|crush", "stock", "rrfx", "What the FLANGER position of the Beat FX switch plays in MY BANK. STOCK: FLANGER", NULL },
    { "Effects",  "FX page",          "fx_page",       "off|on",                        NULL,       "fx_page",   "SHIFT + a COLOR FX button opens it, the same again closes it. Or hold both BEAT buttons", NULL },
    { "Effects",  "FX page size",     "fx_page_size",  "all effects|with decks|small|full screen", XRR_FXPAGE_SIZE, "fx_page", "ALL EFFECTS: every effect in rows, with both decks in view. WITH DECKS: larger, 8 at a time", NULL },
    { "Effects",  "Effects on the pads", "fx_pads",      "off|on",                        "on",       "fx_page",   "The pads play the effects of the lit row. HOT CUE: back to your hot cues", NULL },
    { "Effects",  "A pad tap plays",  "fx_tap",        "one effect|stack",              "one effect", "fx_page", "ONE EFFECT: a tap replaces the effect. Hold one pad, tap another: both. STACK: a tap adds one", NULL },
    { "Effects",  "FX page: pairs",   "fx_chains",     "off|on",                        "off",      "fx_chains", "Adds a row of ready-made pairs to the FX page, like ECHO into GATE", NULL },
    { "Effects",  "FX page: 7 more",  "fx_more",       "off|on",                        "on",       "fx_more",   "Adds a row to the FX page: SPACE, NOISE UP, TREMOLO, JET, VOWEL, PHONE, NOISE RISER", NULL },
    { "Effects",  "Replace Beat FX", "", "", "", "beatx", "FX ON/OFF plays BACKSPIN or REV ROLL instead of the Beat FX. OFF: the Beat FX", LIVE(LV_EXTRA) },
    { "Effects",  "Beat FX time",     "fxtime",        "off|on",                        NULL,       "fxtime",    "Hold SHIFT and turn LEVEL/DEPTH: the Beat FX time moves freely, not in beats", NULL },
    { "Effects",  "Color FX banks",   "colorfx_bank2", "off|on",                        "off",      NULL,        "Hold DUB ECHO, PITCH, NOISE or FILTER for a second: bank 1, 2, 3 or 4 of effects", cfx_banks },
    { "Effects",  "DUB ECHO plays",   "", "", "", "colorfx", "What this button plays in MY BANK. Pick an effect of another button and the two swap", LIVE(LV_MINE) },
    { "Effects",  "PITCH plays",      "", "", "", "colorfx", "What this button plays in MY BANK. Pick an effect of another button and the two swap", LIVE(LV_MINE + 1) },
    { "Effects",  "NOISE plays",      "", "", "", "colorfx", "What this button plays in MY BANK. Pick an effect of another button and the two swap", LIVE(LV_MINE + 2) },
    { "Effects",  "FILTER plays",     "", "", "", "colorfx", "What this button plays in MY BANK. Pick an effect of another button and the two swap", LIVE(LV_MINE + 3) },
    { "Effects",  "Mixer",            "mixer",         "off|on",                        NULL,       "mixer",     "ON: adds the EQ styles, and Beat FX on MIC and AUX with SHIFT + CH SELECT", NULL },
    { "Effects",  "Beat FX channel",  "", "", "", "mixer", "The channel Beat FX works on, MIC and AUX too. Also: SHIFT + CH SELECT", LIVE(LV_FXCH) },

    /* below these rows: what the EQ knobs do right now, as a curve (mixer/eq_page.c) */
    { "EQ and knobs", "EQ curve",     "", "", "", NULL, "EQUALIZER: a knob lowers its band. ISOLATOR: a knob cuts its band to silence. Stays after power off", LIVE(LV_PLAYER + PS_EQCURVE) },
    { "EQ and knobs", "EQ style",     "", "", "", "mixer", "How LOW, MID and HI cut the sound. Four other styles, and one of your own", LIVE(LV_EQ) },
    { "EQ and knobs", "AUX knob",     "", "", "", "parameter", "COLOR FX: with the AUX switch at OFF, the knob shapes the Color FX", LIVE(LV_AUXKNOB) },
    { "EQ and knobs", "Mic EQ knobs", "", "", "", "fxeq", "FX EQ: shapes the effects, not the music. RISER: HI raises a noise, LOW is its volume", LIVE(LV_MICKNOB) },

    { "Display",  "Menu",             "menu_size",     "full screen|small",             "full screen", NULL,      "FULL SCREEN: large, with both decks below. SMALL: a box over the decks' screen", NULL },
    { "Display",  "See-through",      "menu_alpha",    "255|235|215|195|175|155|135",   "235",      NULL,        "How much of the screen shows through the small menu", NULL },
    { "Display",  "Menu style",       "menu_style",    "original|professional",         "professional", NULL,     "The look of the menu, the " XRR_PRODUCT " song list and the small readouts", NULL },
    { "Display",  "Menu opens",       "menu_opens",    "last place|first page",         "first page", NULL,       "FIRST PAGE: the menu always opens at the top. LAST PLACE: where you left it, until power off", NULL },
    { "Display",  "Instant settings", "instant_settings", "off|on",                    "off",      NULL,        "ON: choose a view or a layout and the menu closes to show it. OFF: it stays open", NULL },
    { "Display",  "Tips",             "tips",          "off|first time only|on",        "on",       "tips",      "One line with the main buttons when a screen opens, twice after power on", NULL },
    { "Display",  "SHIFT help",       "shift_help",    "off|on",                        "on",       NULL,        "Hold SHIFT: a list of what it does with each button", NULL },
    { "CDJ View", "3-BAND colours",   "wave_colors",   "standard|red|fire|ice|neon", "standard", "wave", "Bass, mids, highs. STANDARD: blue, amber, white. RED: red, green, light blue", NULL },
    { "Display",  "Deck colours",     "deck_colors",   "neutral|mint-magenta|lemon-violet|cyan-pink|custom", "neutral", NULL, "NEUTRAL: like stock, the playing deck is light. CUSTOM: your colours, set in the rows below", NULL },
    { "Display",  "Deck 1 colour",    "deck_color_1",  "mint|lemon|cyan|blue|pink|magenta|violet|white", "mint",     NULL, "The colour of its number, side bar and marks", NULL },
    { "Display",  "Deck 2 colour",    "deck_color_2",  "mint|lemon|cyan|blue|pink|magenta|violet|white", "magenta",  NULL, "The colour of its number, side bar and marks", NULL },
    { "Display",  "Deck 3 colour",    "deck_color_3",  "mint|lemon|cyan|blue|pink|magenta|violet|white", "blue",     NULL, "The colour of its number, side bar and marks", NULL },
    { "Display",  "Deck 4 colour",    "deck_color_4",  "mint|lemon|cyan|blue|pink|magenta|violet|white", "lemon",    NULL, "The colour of its number, side bar and marks", NULL },
    { "Display",  "Keys for screens", "screen_keys",   "extendrr|stock",                  "extendrr",   NULL,        "MENU, BROWSE, TAG LIST, INFO open ExtendRR. With SHIFT: stock. STOCK: the other way round", NULL },
    { "Display",  "CUE/LOOP CALL",    "call_keys",     "extendrr|stock",                  "extendrr",   NULL,        "SHIFT + < opens the FX page, SHIFT + > the Groovebox. Without SHIFT both are stock", NULL },
    { "Display",  "Song list foot",   "list_foot",     "extendrr|stock",                  "extendrr",   "browse",    "Shows both loaded songs below the " XRR_PRODUCT " song list. STOCK: the stock strip", NULL },
    { "Display",  "Song list waveforms", "foot_wave",  "colour|stock|white",              "colour",     "browse",    "The waveforms below the song list. COLOUR: as in rekordbox. STOCK: blue", NULL },
    { "Display",  "Headphones sign",  "foot_phones",   "off|on",                          "on",         "browse",    "Below the song list: a green sign on each deck whose headphones CUE is on", NULL },
    { "Display",  "Show contents",    "list_inside",   "off|on",                          "off",        "browse",    "Playlists on the left, the songs inside the selected one on the right, before you open it", NULL },
    { "Display",  "Song list middle", "list_middle",   "artist|album|label|genre|comment", "artist",     "browse",    "The column after the title. BEST MATCHES and THIS SESSION keep their own columns", NULL },
    { "Display",  "Song list last",   "list_last",     "time|rating|year|plays|date added|color", "time", "browse",   "The column after the key. Empty if a song has no such value", NULL },
    { "Display",  "Tag list",         "tag_list",      "extendrr|up next|stock",          "extendrr",   "browse",    "TAG TRACK tags a song, TAG LIST shows them. UP NEXT: both buttons work on Up Next instead", NULL },
    { "Display",  "Song map",         "galaxy",        "off|on|stars|islands|names",      "on",         "browse",    "All your songs on one page: TRACK MARK in the list. STARS, ISLANDS, NAMES: older looks", NULL },
    { "Display",  "Map knob",         "galaxy_knob",   "left and right|up and down",     "left and right", "browse", "Which way TURN goes on the song map. SHIFT + TURN goes the other way", NULL },
    { "Display",  "Song info",        "info_screen",   "extendrr|stock",                  "extendrr",   NULL,        "What INFO opens on the decks. SHIFT + INFO opens the other one", NULL },
    { "Display",  "Song art",         "song_art",      "off|small|large",                "large",      "browse",    "Cover art, wherever ExtendRR shows it. OFF: more room for the text", NULL },
    { "Display",  "Menu screen",      "menu_screen",   "extendrr|stock",                  "extendrr",   NULL,        "What MENU opens on the decks. STOCK: SHIFT + MENU opens this menu", NULL },
    { "Display",  "Preview",          "preview",       "off|on",                        "on",       "preview",    "A song of the list, in the headphones only. PUSH on it, then Preview. Or hold CUE/LOOP CALL >", NULL },
    { "Display",  "Playhead",         "playhead",      "centre|left",                   "centre",   "screen",    "The position of the playhead on the stock waveforms. LEFT: shows more of the song ahead", NULL },
    { "Display",  "Keys",             "", "", "", "keys", "How a song's key is written, on every screen", LIVE(LV_KEYS) },
    { "Display",  "Bar numbers",      "bar_numbers",   "off|on",                        "off",      "bar_numbers", "On the stock waveforms: each bar's number and a thin line", NULL },
    { "Display",  "Set clock",        "set_timer",     "off|on|30|45|60|90|120",        "off",      "set_list",  "Time since your first song, or a countdown in minutes. Shown in CDJ View", NULL },
    { "Display",  "Stock screen", "stock_covered", "off|on",                      "on",           "stock_rest", "The stock screen draws no waveforms while an ExtendRR screen covers it", NULL },
    { "Display",  "Screen saver",     "screen_off",    "stock|never|1 min|2 min|5 min|10 min|20 min|30 min|1 hour|2 hours|5 hours|12 hours", "stock", "sleep",  "When nothing plays and nobody touches it: a picture, then black. STOCK: only dims", NULL },
    { "Display",  "Saver time",       "saver_time",    "off|1 min|2 min|5 min|10 min|20 min|30 min|1 hour|2 hours|5 hours|12 hours|always", "1 hour", "sleep", "How long you see the picture before the screen goes black. OFF: black at once", NULL },
    { "Display",  "Saver picture",    "saver_picture", "none|auto|aurora|lasers|party|pulsar|kaleido|tunnel|terrain|swarm|ring|wormhole|vortex|prism|nebula|ripple|hyper|hive|julia|crystal", "aurora", "sleep", "AURORA is calm, the others move more. AUTO: changes automatically. NONE: only dims", NULL },
    { "Display",  "Saver brightness", "saver_light",   "1|2|3|4|5|same", "2", "sleep", "How bright the picture is. 1 is dark. SAME: as bright as the screen is now", NULL },
    { "Display",  "Splash",           "splash",        "instant|simple|load|transform|explode|page turn", "explode", NULL,      "The picture when ExtendRR starts. INSTANT: no picture. Any button ends it", NULL },
    { "Display",  "Splash length",    "splash_length", "short|normal|long",             "long",     NULL,        "SHORT: 3 seconds. NORMAL: 4. LONG: 5. Any button ends it at once", NULL },
    { "Display",  "Splash in a set",  "splash_playing", "none|simple|full",             "full",     NULL,        "The picture when a song is already playing. The music plays on", NULL },
    { "Display",  "Splash with SHIFT", "splash_shift", "off|on",                        "on",       NULL,        "The picture when both SHIFT buttons switch all mods on again. OFF: only a small box", NULL },
    { "Display",  "Read USB library", "browse",        "off|on",                        NULL,       "browse",    "OFF: no " XRR_PRODUCT " song list, song info, Radio or Screenshot. It never changes the library on the stick", NULL },

    { "Tests",    "Full check", "fullcheck",     "off|run",                       "off",      "fullcheck", "Tests the whole player. 12 minutes, not during a set. It asks before it starts", NULL },
    { "Tests",    "Find savings", "find_savings",   "off|all|switches|load|sound|facts|graphics", "off", "profile", "Measures which settings save work. 13 minutes with two songs, not during a set. It asks before it starts" },
    { "Tests",    "Performance profile", "profile",  "off|run",                       "off",      "profile",   "How much work each screen is. 6 minutes with two songs. It asks before it starts", NULL },
    { "Logs and tests", "Save log",   "", "", "", NULL, "Saves a log on your ExtendRR stick, to send with a bug report", LIVE(LV_SAVE) },
    { "Logs and tests", "Log to USB", "log_usb",       "off|on",                        "off",      "log_usb",   "Saves the log on your stick while you play. You do not need Save log then", NULL },
    { "Logs and tests", "Screenshot", "", "", "", "browse", "Closes the menu and saves a picture of the screen on your stick. SHIFT + REC does it on any screen", LIVE(LV_SHOT) },
    { "Tests",    "Headroom test", "headroom",   "off|run",                       "off",      "headroom",  "How much of the player is still free, on every screen. 5 minutes. It asks before it starts", NULL },
    { "Tests",    "Deck test",  "decktest",      "off|quick|long",                "off",      "decktest",  "Can it play 3 decks? And 4? You do not hear them. QUICK: 8 minutes. LONG: 20 minutes, after QUICK", NULL },
    { "Tests",    "Look inside", "", "", "", NULL, "Processor, temperature, memory, and the files on the sticks and in the player. Read-only", NULL },
    { "Logs and tests", "File browser", "", "", "", NULL, "The files on the sticks and in the player. PUSH opens, BACK goes one level up. Read-only", NULL },
    { "Logs and tests", "Terminal",   "", "", "", "terminal", "Live activity inside the player, the log and files, line by line. Read-only", NULL },
    { "Logs and tests", "Performance", "", "", "", "monitor", "How busy and how warm the player is, and how much of it is ExtendRR", NULL },
    { "Logs and tests", "Performance line", "monitor", "off|sign|on",           "off",      "monitor",   "SIGN: a small sign, green, amber or red. ON: one line, always on the screen", NULL },
    { "Logs and tests", "Deck demo",  "deckdemo",      "off|start",                     "off",      "deckdemo",  "Shows the screens for 3 and 4 decks. You do not hear decks 3 and 4. TURN: layouts. BACK ends it", NULL },
    { "Logs and tests", "Set list",   "set_list",      "off|on",                        "off",      "set_list",  "Record your set: songs and times are saved as text, next to the WAV", NULL },
    { "Logs and tests", "DJ Telemetry", "telemetry",    "off|on",                        "off",      "telemetry", "Records every button, fader and song you play, for Studio. The file has your song names", NULL },
    { "Logs and tests", "Sound guard", "sound_guard",  "off|on",                        "on",       "sound_guard", "Restarts the player's sound output if it stops. Also with all mods off", NULL },
    { "Logs and tests", "Safety net", "safety_net",    "off|on",                        "on",       "safety_net", "Closes an ExtendRR screen that crashes, so that the music continues. Saves the reason on the stick", NULL },
    { "Logs and tests", "Rest the REVERB", "reverb_rest", "off|on",                    "on",       "reverb_rest", "Stops working out the REVERB once its tail is silent. You hear no difference", NULL },
    { "Logs and tests", "Rest the screen", "screen_rest", "off|on",                    "on",       "screen_rest", "Pauses the stock screen while ExtendRR covers it. If it returns with old content or late, turn this off", NULL },
    { "Logs and tests", "VJ View by chip", "graphics_chip", "off|on",               "on",       "graphics_chip", "Another chip copies VJ View to the screen. If VJ View looks wrong: turn it off", NULL },
    { "Logs and tests", "Quick waveform", "wave_quick", "off|on",                       "on",       "wave", "Draws the stock waveform with less work. The picture is the same", NULL },
    { "Logs and tests", "Anonymise logs", "log_names",  "off|on",                       "off",      NULL,        "ON: codes, no song names. OFF: the names, for your own use", NULL },
    { "Logs and tests", "Test mode",  "test_profile",  "standard|support|developer",    "standard", NULL,        "Which tests there are. SUPPORT adds the long ones, DEVELOPER all. From the next power-on", NULL },
    { "Logs and tests", "CPU log",    "cpu_log",       "off|on",                        "off",      NULL,        "Writes how busy the player is into the log. For bug reports", NULL },
    { "Logs and tests", "Debug log",  "debug",         "off|on",                        "off",      NULL,        "Writes every button, knob and jog move into the log. For bug reports", NULL },
    { "Logs and tests", "Slip probe", "", "", "", "slipprobe", "For bug reports, only if you are asked to. Runs one test of SLIP and writes the result into the log", LIVE(LV_PROBE) },

    { "Warnings", "Player messages",  "warnings",      "off|on",                        "off",      "warnings",  "ON: messages like E-8306 NO FILE show as one line. OFF: the stock screen opens for them", NULL },
    { "Warnings", "Nothing loaded",   "warn_next",     "off|on",                        "off",      "warnings",  "Warns 30 seconds before the end when the other deck is empty", NULL },
    { "Warnings", "Recording room",   "warn_room",     "off|on",                        "off",      "warnings",  "Warns while you record: when 10 minutes are left on the stick, and again at 2", NULL },
    { "Warnings", "Master in the red", "warn_red",     "off|on",                        "off",      "warnings",  "Warns when the master is too loud for some seconds. At most every 5 minutes", NULL },
    { "Warnings", "Slow stick",       "warn_stick",    "off|on",                        "off",      "warnings",  "Warns when a song is still loading after 10 seconds", NULL },
    { "Warnings", "Plays, not heard", "warn_fader",    "off|on",                        "off",      "warnings",  "Says so when a deck plays and nothing is heard, because the fader is down", NULL },
    { "Warnings", "Grid check",       "warn_grid",     "off|on",                        "off",      "warnings",  "Warns when a beat grid is not on the kicks. HOLD PUSH: moves it there and saves it", NULL },
    { "Warnings", "Player busy",      "warn_busy",     "off|on",                        "off",      "warnings",  "Warns when the ExtendRR screens are slow because the player is busy", NULL },

    /* the player's own (playerset.c): each help line says that it stays after power off */
    { "Player settings", "Load lock",         "", "", "", NULL, "ON: LOAD cannot stop a playing deck. Stays after power off", LIVE(LV_PLAYER + PS_LOADLOCK) },
    { "Player settings", "Quantize",          "", "", "", NULL, "The step loops and cues snap to. QUANTIZE: on and off. Stays after power off", LIVE(LV_PLAYER + PS_QUANTIZE) },
    { "Player settings", "Hot cue load",      "", "", "", NULL, "Loads the hot cues with the song. REKORDBOX: only if set there. Stays after power off", LIVE(LV_PLAYER + PS_HOTCUE) },
    { "Player settings", "Hot cue colours",   "", "", "", NULL, "The pads use the hot cue colours from rekordbox. Stays after power off", LIVE(LV_PLAYER + PS_CUECOLOR) },
    { "Player settings", "Auto cue level",    "", "", "", NULL, "AUTO CUE waits at the first sound this loud. MEMORY: at the memory cue. Stays after power off", LIVE(LV_PLAYER + PS_CUELEVEL) },
    { "Player settings", "On air display",    "", "", "", NULL, "The stock screen shows ON AIR for the deck the room hears. Stays after power off", LIVE(LV_PLAYER + PS_ONAIR) },
    { "Player settings", "Autoplay",   "", "", "", NULL, "Starts the next song in the list. ON also turns AUTO CUE off. Stays after power off", LIVE(LV_AUTOPLAY) },
    { "Player settings", "EQ curve",          "", "", "", NULL, "ISOLATOR: the EQ knobs cut a band to silence. Stays after power off", LIVE(LV_PLAYER + PS_EQCURVE) },
    { "Player settings", "Fader curve",       "", "", "", NULL, "How a channel fader opens. 1: late. 2: evenly. 3: at once. Stays after power off", LIVE(LV_PLAYER + PS_CHFADER) },
    { "Player settings", "Master level",      "", "", "", NULL, "Lowers MASTER OUT by 6 or 12 DB, if it is too loud at a low LEVEL. Stays after power off", LIVE(LV_PLAYER + PS_MASTERATT) },
    { "Player settings", "Headphones",        "", "", "", NULL, "MONO SPLIT: cue in one ear, master in the other. Stays after power off", LIVE(LV_PLAYER + PS_PHONES) },
    { "Player settings", "Brightness",        "", "", "", NULL, "1 is dark, 5 is bright. Stays after power off", LIVE(LV_PLAYER + PS_BRIGHT) },
    { "Player settings", "Stock screen saver", "", "", "", NULL, "Only dims: after 5 minutes with empty decks, 100 with a song loaded. Stays after power off", LIVE(LV_PLAYER + PS_SAVER) },
    { "Player settings", "Power off by itself", "", "", "", NULL, "The player switches off after 20 minutes without music and USB stick. Stays after power off", LIVE(LV_PLAYER + PS_STANDBY) },
    { "Player settings", "UTILITY",           "", "", "", NULL, "The stock page: MIXER MODE for MIDI, LANGUAGE, VERSION. BACK or MENU returns here", LIVE(LV_VISIT + RRP_OPEN_UTILITY) },
    { "Player settings", "Stock song list", "", "", "", NULL, "For MY SETTINGS, stick colours and deleting. SHIFT + BROWSE opens it too. BROWSE: back", LIVE(LV_VISIT + RRP_OPEN_LIST) },
    /* pages that tree_order.h makes of rows of several groups: only their doors */
    { "MODS",     "Loading",          "", "", "", NULL, "Autoplay, Load lock and the extra-deck stream", NULL },
    { "MODS",     "Screens",          "", "", "", NULL, "Choose " XRR_PRODUCT " or STOCK for each screen. SHIFT + its button always opens the other one", NULL },
    { "MODS",     "Songs",            "", "", "", NULL, "The song list, tags, notes on songs, a stick check before the set", NULL },
    { "MODS",     "Pads and cues",    "", "", "", NULL, "Stems, samples, Groovebox, beat jumps and hot cues", NULL },
    { "MODS",     "Fun",              "", "", "", NULL, "Games, films, Rickroll and a demo of the features", NULL },
    { "MODS",     "Safety",           "", "", "", NULL, "Locks, warnings, songs kept in memory", NULL },
    { "MODS",     "Speed",            "", "", "", NULL, "Less work for the player, and how busy it is", NULL },
    { "MODS",     "Start picture",    "", "", "", NULL, "The picture when " XRR_PRODUCT " starts", NULL },
    { "MODS",     "Song rescue",      "", "", "", "keep_songs", "Songs play on when their stick is out. Shows what is safe now", NULL },
    { "MODS",     "Help",             "", "", "", NULL, "The guide, every button, tips and the version", NULL },
    { "MODS",     "Extra decks",      "", "", "", "deckc", "Decks 3 and 4: how many, and which controls they use", NULL },
    { "MODS",     "FX page settings", "", "", "", "fx_page", "The page with all effects: its size, the pads, and how an effect ends", NULL },
    { "MODS",     "This menu",        "", "", "", NULL, "How the menu looks and opens, and the help on the screen", NULL },
    { "MODS",     "Waveforms and colours", "", "", "", NULL, "The colours of the waveforms and the decks, and how smoothly waveforms move", NULL },
    { "MODS",     "Screen off and sleep", "", "", "", NULL, "When the screen dims or goes black", NULL },
    { "MODS",     "List columns",     "", "", "", "browse", "Choose two columns, and what shows below the list", NULL },
    { "Player settings", "Auto cue deck 1", "", "", "", NULL, "ON: a loaded song waits at its first sound or memory cue. Also: HOLD TIME MODE. Stays after power off", LIVE(LV_ACUE1) },
    { "Player settings", "Auto cue deck 2", "", "", "", NULL, "ON: a loaded song waits at its first sound or memory cue. Also: HOLD TIME MODE. Stays after power off", LIVE(LV_ACUE2) },
    { "Display",  "ExtendRR sleep",   "custom_sleep",  "off|at once|1 min|2 min|5 min|10 min|20 min|30 min", "at once", "sleep", "AT ONCE: all lights but REC go out with the screen saver. A time: so long after black", NULL },
    { "Display",  "Stock power off",  "stock_power_off", "block|allow", "block", "sleep", "BLOCK: stays on. ALLOW: off after 20 min with no song and no stick. Next start is stock", NULL },
};
#define N_SET ((int)(sizeof SET / sizeof *SET))

static const char *page_name(int p);               /* tree_impl.h, at the end */
static const char *set_says(int i);
static int row_runs(int i);
int set_count(void) { return N_SET; }
const setting *set_at(int i) { return &SET[i]; }
int set_page(const char *name) { for (int p = 1; p < N_PAGE; p++) if (!strcmp(PAGE[p], name)) return filled(p) ? p : 0; return 0; }
const char *set_title(int page) { return page == PG_MORE ? "More" : page_name(page); }
/* Lock settings (club_lock = locked): the menu and CDJ View's small line show everything and change nothing. Free is what somebody
 * who plays wants to reach, and the way out. The buttons, pads and knobs of the player and of the mods are not asked at all */
static int real(int i);
int set_club(void) { char v[12]; return xrr_cfg("club_lock", v, sizeof v) && !strcmp(v, "locked"); }
int set_locked(int i)
{
    static const char *const FREE[] = { "club_lock", "view", "cdjview_layout", "cdjview_zoom", "vj_picture", "radio", "automix", "auto_change", "deckc_volume", "groove", "groove_synth" };
    int live = SET[real(i)].live;
    if (live == LV_ALL || live == LV_SAVE || live == LV_SHOT || (live >= LV_RADIO && live <= LV_RADIO_END) || live == LV_ROLL || set_opens(i) || !set_club()) return 0;
    for (unsigned k = 0; k < sizeof FREE / sizeof *FREE; k++) if (!strcmp(SET[real(i)].key, FREE[k])) return 0;
    return 1;
}
const char *set_heading(int page)               /* the title as it is drawn: the menu's thread only */
{
    static char t[40];
    if (!set_club()) return tree_title(page);
    snprintf(t, sizeof t, "%s, locked", page ? tree_title(page) : "Settings");
    return t;
}
const char *set_module(const char *module)
{
    int page = -1, row = -1, same = -1;
    if (!strcmp(module, "wave")) return "Waveform";      /* its row speaks of the colour only */
    for (int i = 0; i < N_SET; i++) {
        if (!strcmp(SET[i].key, module)) return set_name(i);
        if (!strcasecmp(SET[i].label, module)) same = i;
        if (!SET[i].module || strcmp(SET[i].module, module)) continue;
        if (page < 0 && set_door(i)) page = i;
        if (row < 0) row = i;
    }
    row = page >= 0 ? page : row >= 0 ? row : same;
    return row >= 0 ? set_name(row) : !strcmp(module, "menu") ? "Menu" : !strcmp(module, "riser") ? "Riser" : module;
}
static int row_of(const char *id)
{
    const char *cut = strchr(id, '/');
    for (int i = 0; i < N_SET; i++) {
        if (!cut && !strcmp(SET[i].key, id)) return i;
        if (cut && strlen(SET[i].group) == (size_t)(cut - id) && !strncmp(SET[i].group, id, (size_t)(cut - id)) && !strcmp(SET[i].label, cut + 1)) return i;
    }
    return cut ? -1 : 0;
}
int set_door(int i)
{
    for (int p = 1; p < PG_ALL && !SET[i].key[0] && !SET[i].live; p++) if (!strcmp(page_name(p), SET[i].label)) return p;
    return 0;
}
int set_opens(int i) { return SET[i].live == LV_EQ && filled(PG_EQSTYLE) && set_usable(i) > 0 ? PG_EQSTYLE : SET[i].live == LV_SAMPLES && filled(PG_SAMPLES) && set_usable(i) > 0 ? PG_SAMPLES : set_door(i); }
int set_offer(int i, int k) { return SET[i].live == LV_EQ ? k : -1; }
static int original(void) { char v[24]; return xrr_cfg("menu_style", v, sizeof v) && !strcmp(v, "original"); }
static int small(void) { char v[24]; return original() || (xrr_cfg("menu_size", v, sizeof v) && !strcmp(v, "small")); }

/* Left out in ExtendRR.txt (core/features.c): the row is not there, and nothing here names what is not there. The functions are weak
 * so that a test can do without the table */
XRR_MAY_LACK(xrr_left_out);
XRR_MAY_LACK(xrr_left_out_key);
XRR_MAY_LACK(xrr_test_profile);
XRR_MAY_LACK(xrr_profile_on);
static int gone(const char *module) { return module && xrr_left_out && xrr_left_out(module); }
int set_page_state(int page) { return page != PG_RADIO || (gone("radio") && gone("automix")) ? 0 : 1 + (auto_on() && xrr_mods_on()); }
static int row_gone(int i)
{
    if (!strcmp(SET[i].key, "call_keys") && gone("fx_page") && gone("groove")) return 1;      /* nothing is left that it could open */
    return gone(SET[i].module) || (xrr_left_out_key && xrr_left_out_key(SET[i].key));
}
static int page_empty(int page)
{
    if (page == PG_INFO || filled(page)) return 0;
    for (int i = 0; i < N_SET; i++) if (set_on_page(i, page)) return 0;
    return 1;
}
XRR_MAY_LACK(xrr_profile_lacks);
static int lacks(int i) { return xrr_profile_lacks && (xrr_profile_lacks(SET[i].module) || xrr_profile_lacks(SET[i].key)); }
static int some_gone(int page) { for (int r = 0; r < N_SET; r++) if (tree_on(r, page) && row_gone(r) && !lacks(r)) return 1; return 0; }      /* left out by the DJ: the test mode's own rows are named in no help line of a door */
int set_lists(int i) { int p = set_door(i); return p && p != PG_MORE && p != PG_INFO && !filled(p) && some_gone(p); }
static const char *without(int i, char *buf, size_t n)      /* its help line while something it names is left out; NULL = as in the table */
{
    static const struct { const char *row, *module, *help; } W[] = {
        { "Screen", "visualiser", "CDJ View fills the screen. SHIFT + BACK: out" },
        { "Style", "visualiser", "For CDJ View only. Choose it under View" },
        { "All screens", "cdjview", "STOCK: stock song list and MENU. SHIFT + MENU opens this menu" },
        { "All screens", "browse", "STOCK: stock decks and MENU. SHIFT + MENU opens this menu" },
        { "All mods", "tempo_ranges", "OFF: the stock player. ON: your settings are back" },
        { "Menu style", "browse", "The look of the menu and the small readouts" },
        { "Waveform", "cdjview", "3-BAND: three colours. BASS: shows the kicks. LOUDNESS: louder is brighter" },
        { "Next song", "automix", "RADIO: songs that fit, mixed from deck to deck. MANUAL: off" },
        { "SHIFT + SYNC", "radio", "Starts Automix. Again: opens its window. Hold: off" },
        { "Read USB library", "radio", "OFF: no " XRR_PRODUCT " song list, song info or Screenshot. It never changes the library on the stick" },
        { "Speed", "monitor", "Less work for the player, each with its own switch" },
        { "Set clock", "cdjview", "Time since your first song, or a countdown in minutes" },
        { "Full check", "decktest", "Tests the whole player. 9 minutes, not during a set. It asks before it starts" },
        { "Debug log", "joglog", "Writes every button and knob into the log. For bug reports" },
    };
    for (unsigned k = 0; k < sizeof W / sizeof *W; k++) if (!strcmp(SET[i].label, W[k].row) && gone(W[k].module) && (SET[i].live == LV_STYLE || strcmp(W[k].row, "Style"))) return W[k].help;      /* Automix has a Style too */
    int page = set_door(i); size_t at = 0;
    if (!set_lists(i)) return NULL;
    buf[0] = 0;
    for (int r = 0; r < N_SET; r++) if (set_on_page(r, page)) {      /* the names of the rows that are there, as many as fit */
        size_t l = strlen(set_name(r));
        if (at + l + 3 >= n) break;
        at += (size_t)snprintf(buf + at, n - at, "%s%s", at ? ", " : "", set_name(r));
    }
    return buf;
}
/* Rows that do nothing until another row has a certain value (they are not there until then). The other row says how
 * many it brings: set_brings. A row that is grey for another reason stays, with its reason. */
static const struct only { const char *row, *of; int live, of_live, is; const char *with; } ONLY[] = {      /* is: that value; ANY: all but the first; FILM: all but the first two */
#define ANY (-1)
#define FILM (-2)
    { "splash_length", "splash", 0, 0, ANY, "a picture" }, { "splash_playing", "splash", 0, 0, ANY, "a picture" }, { "splash_shift", "splash", 0, 0, FILM, "a moving picture" },
    { "grid_bpm_range", "open_library", 0, 0, 1, NULL },
    { "foot_wave", "list_foot", 0, 0, 0, NULL }, { "foot_phones", "list_foot", 0, 0, 0, NULL },
    /* with 2 decks nobody has a use for them, also when ExtendRR.txt has the extra decks ready in the background */
    { "deckc_fader", "MODS/Number of decks", 0, 0, ANY, "3 or 4 decks" },
    { "deckc_hand", "MODS/Number of decks", 0, 0, ANY, "3 or 4 decks" },
    { "deckc_stock", "MODS/Number of decks", 0, 0, ANY, "3 or 4 decks" },
    { "deckc_sync", "MODS/Number of decks", 0, 0, ANY, "3 or 4 decks" },
    { "deckc_cueoff", "MODS/Number of decks", 0, 0, ANY, "3 or 4 decks" },
    { "deckc_vinyl", "MODS/Number of decks", 0, 0, 2, "4 decks" },
    { "stems_page", "stems", 0, 0, ANY, NULL }, { "groove_synth", "groove", 0, 0, ANY, "ON" }, { "jump_remember", "jump", 0, 0, 1, NULL },
    { "fx_pads", "fx_page", 0, 0, 1, NULL }, { "fx_tap", "fx_page", 0, 0, 1, NULL }, { "fx_chains", "fx_page", 0, 0, 1, NULL }, { "fx_more", "fx_page", 0, 0, 1, NULL },
    { "beatfx_echo", NULL, 0, LV_FXBANK, XRR_RRFX_MINE, NULL }, { "beatfx_reverb", NULL, 0, LV_FXBANK, XRR_RRFX_MINE, NULL }, { "beatfx_flanger", NULL, 0, LV_FXBANK, XRR_RRFX_MINE, NULL },
    { NULL, NULL, LV_MINE, LV_CFX, XRR_CFX_MINE + 1, NULL }, { NULL, NULL, LV_MINE + 1, LV_CFX, XRR_CFX_MINE + 1, NULL }, { NULL, NULL, LV_MINE + 2, LV_CFX, XRR_CFX_MINE + 1, NULL }, { NULL, NULL, LV_MINE + 3, LV_CFX, XRR_CFX_MINE + 1, NULL },
    { NULL, NULL, LV_RADIO + 1, LV_RADIO, 1, NULL }, { NULL, NULL, LV_RADIO + 2, LV_RADIO, 1, NULL }, { NULL, NULL, LV_RADIO + 3, LV_RADIO, 1, NULL }, { NULL, NULL, LV_RADIO + 4, LV_RADIO, 1, NULL },
    { "automix_style", NULL, 0, LV_RADIO + 5, 2, NULL },
};
static int only_is(const char *id, int live, int i) { return live ? SET[i].live == live : strchr(id, '/') ? row_of(id) == i : !strcmp(SET[i].key, id); }
static int only_rests(const struct only *o)
{
    int p = 0; while (p < N_SET && !only_is(o->of, o->of_live, p)) p++;
    int v = p < N_SET && set_usable(p) > 0 ? set_now(p) : -1;
    return v >= 0 && (o->is == ANY ? v == 0 : o->is == FILM ? v < 2 : v != o->is);
}
int set_brings(int i, int page, char *out, size_t n)      /* row i as it is now: the rows another value would bring on this page. "RADIO: 4 more rows" */
{
    const struct only *o = NULL; int more = 0; char v[32];
    out[0] = 0;
    for (unsigned k = 0; k < sizeof ONLY / sizeof *ONLY; k++) {
        const struct only *c = &ONLY[k];
        if (!only_is(c->of ? c->of : "?", c->of_live, i) || !only_rests(c) || (o && o->is != c->is)) continue;
        for (int r = 0; r < N_SET; r++) if (only_is(c->row ? c->row : "?", c->live, r) && tree_on(r, page) && !row_gone(r)) { o = c; more++; }
    }
    if (!more) return 0;
    if (o->with) snprintf(v, sizeof v, "%s", o->with); else set_text(i, o->is, v, sizeof v);
    v[0] = v[0] >= 'a' && v[0] <= 'z' ? (char)(v[0] - 32) : v[0];
    snprintf(out, n, "%s: %d more row%s", v, more, more > 1 ? "s" : "");
    return more;
}
int set_on_page(int i, int page)
{
    if (i < 0 || i >= N_SET) return 0;
    int on, off_row = SET[i].live == LV_SAVE || set_door(i) == PG_INFO;      /* on the first page: only while the mods are off */
    if (!tree_on(i, page)) return 0;
    if ((page == PG_PLAYER || set_door(i) == PG_PLAYER) && original()) return 0;      /* the Original look stays as it was released */
    if (set_door(i) == PG_TERM && !filled(PG_TERM)) return 0;         /* terminal = off */
    if (row_gone(i)) return 0;
    for (unsigned k = 0; k < sizeof ONLY / sizeof *ONLY; k++) if (only_is(ONLY[k].row ? ONLY[k].row : "?", ONLY[k].live, i) && only_rests(&ONLY[k])) return 0;
    if (!strncmp(SET[i].key, "deck_color_", 11) && xrr_deck_set != DECK_OWN) return 0;                      /* only with Deck colours = CUSTOM */
    if (!strncmp(SET[i].key, "saver_", 6) && (set_now(row_of("screen_off")) < 2 || (strcmp(SET[i].key, "saver_time") && !set_now(row_of("saver_time"))))) return 0;      /* only while there is such a picture */
    if (!strcmp(SET[i].key, "menu_alpha") && !small()) return 0;             /* nothing shines through the full screen */
    if (!strcmp(SET[i].key, "menu_size") && original()) return 0;             /* it has the one size */
    if (!strcmp(SET[i].group, "MODS") && (set_door(i) == PG_CDJ || set_door(i) == PG_VJ) && set_now(row_of("view")) != (set_door(i) == PG_CDJ ? 1 : 2)) return 0;      /* these two: of the view that is on. ALL SETTINGS has both, always */
    if (page == PG_MAIN && SET[i].live != LV_ALL && off_row == xrr_mods_on()) return 0;
    if (SET[i].live == LV_PROBE && live_now(LV_PROBE) < 0) return 0;          /* only for finding faults, while it runs */
    if (!strcmp(SET[i].key, "rickroll_key") && live_now(LV_ROLL) == -2) return 0;
    if (!strncmp(SET[i].key, "vj_clip", 7) && !live_clips()) return 0;      /* no film on the stick: no word about them, but for Rickroll, which says what is missing */
    if (!strcmp(SET[i].key, "automix_next") && xrr_cfg_on("radio", 0)) return 0;      /* Radio has rows of its own for that */
    if (SET[i].live && !live_choices(SET[i].live)) return 0;                  /* this stick has nothing to choose there */
    if ((!strcmp(SET[i].key, "movies") || set_door(i) == PG_MOVIES) && !(xrr_movie_count && xrr_movie_count())) return 0;      /* no film on the stick: no word about them */
    if (set_door(i) == PG_MOVIES && !xrr_cfg_on("movies", 0)) return 0;
    if (set_door(i) && page_empty(set_door(i))) return 0;
    return !SET[i].module || xrr_module_switch(SET[i].module, &on) != -2;
}

/* Style is the row of the view that is on: CDJ View's layout or VJ View's picture; itself while neither is */
static int real(int i)
{
    if (SET[i].live != LV_STYLE) return i;
    int view = set_now(row_of("view"));
    return view == 1 ? row_of("cdjview_layout") : view == 2 ? row_of("vj_picture") : i;
}

static int seen_in(int i)                        /* the view that shows what this row changes. i: a real() one */
{
    return set_on_page(i, PG_CDJ) || !strcmp(SET[i].group, "CDJ View") ? 1 : !strcmp(SET[i].key, "vj_picture") || !strcmp(SET[i].key, "vj_tracks") || !strcmp(SET[i].key, "vj_sense") ? 2 : 0;
}
int set_looks(int i)
{
    i = real(i);
    int view = SET[i].live == LV_WAVE ? 1 : SET[i].live ? 0 : seen_in(i);
    return view && set_now(row_of("view")) == view ? view : 0;
}
int set_see(int i)
{
    int screen = row_of("view");
    i = real(i);
    int view = seen_in(i);
    return view && (set_now(screen) == view || !set_apply(screen, view)) ? i : -1;
}

/* What a row says in place of its value: why a view could not be switched on */
static const char *g_why; static int g_why_at;      /* why the last PUSH did nothing, and on which row */
/* the question before a deck that the room hears goes: which row and choice, which decks, until when. See set_choose() */
#define ASK_MS 6000
static int g_ask_row, g_ask_k, g_ask_first; static long g_ask_until;
static int asked(int i, int k) { return i == g_ask_row && k == g_ask_k && xrr_now_ms() < g_ask_until; }
static int heard_deck(int d) { struct xdeck x; return d < DECKS_MOST && xdeck_now(d, &x) && x.playing && x.level > 0; }
static int heard_above(int n) { for (int d = n; d < DECKS_MOST; d++) if (heard_deck(d)) return 1; return 0; }          /* an extra deck after the first n plays for the room */
void set_forget(void) { g_why = NULL; g_ask_until = 0; }
int set_way(int i)                               /* the row that takes away what stood against the last choice of this one; -1 = none. A PUSH goes there */
{
    int k = g_why && !strcmp(SET[real(i)].key, "view") && !strcmp(g_why, "NOT WITH 4 DECKS") ? row_of("MODS/Number of decks") : -1;
    return k >= 0 && set_usable(k) > 0 && set_on_page(k, PG_XDECKS) ? k : -1;
}

static int set_is_switch(int i) { return !strcmp(SET[i].choices, "off|on"); }
static int is_module(int i) { return SET[i].module && !strcmp(SET[i].module, SET[i].key) && set_is_switch(i); }      /* its choice is the module's own on / off */

static int dial(const char *c)
{
    int n = 0;                                            /* by hand: atoi becomes a call the player's C library does not have */
    if (!strncmp(c, "off|1-", 6)) for (c += 6; *c >= '0' && *c <= '9'; c++) n = n * 10 + *c - '0';
    return n;
}
int set_max(int i) { return dial(SET[real(i)].choices); }

/* choice k of "a|b|c" */
static int choice(const char *c, int k, char *out, size_t n)
{
    if (k && dial(c)) { snprintf(out, n, "%d", k); return k > 0 && k <= dial(c); }
    for (; k > 0 && c; k--) { c = strchr(c, '|'); if (c) c++; }
    if (!c) return 0;
    size_t l = strcspn(c, "|");
    if (l >= n) l = n - 1;
    memcpy(out, c, l); out[l] = 0;
    return 1;
}
XRR_MAY_LACK(xrr_sound_stops);             /* sound/sound.h */
XRR_MAY_LACK(pf_graphics);                 /* profile/pf_save.h */
int set_choices(int i)
{
    int n = 1;
    i = real(i);
    if (SET[i].live) return live_choices(SET[i].live);
    if (set_max(i)) return set_max(i) + 1;
    for (const char *c = SET[i].choices; *c; c++) n += *c == '|';
    return n - (!strcmp(SET[i].key, "vj_picture") && !live_clips()) - (!strcmp(SET[i].key, "view") && gone("visualiser"))      /* its last one, CLIP, is there with a film only */
             - (!strcmp(SET[i].key, "find_savings") && !(pf_graphics && pf_graphics() == 2));       /* the graphics chip: only with its part switched on */      /* VJ View is the last of them */
}

#include "../../core/shipped.h"
int set_default(int i)
{
    i = real(i);
    const int l = SET[i].live, dials = set_max(i); const char *key = SET[i].key[0] ? SET[i].key : l == LV_WAVE ? "wave_look" : l == LV_KEYS ? "keys" : ""; char t[24];
    if (!key[0] || set_door(i)) return -1;
    if (!strcmp(key, "log_names")) return 1;
    if (xrr_profile_on && xrr_profile_on(key) >= 0) return xrr_profile_on(key);        /* the logs: on in the test mode DEVELOPER */
    for (unsigned s = 0; s < sizeof SHIPPED / sizeof *SHIPPED; s++) if (!strcmp(SHIPPED[s].key, key)) {
        if (dials) { int n = 0; for (const char *c = SHIPPED[s].is; *c >= '0' && *c <= '9'; c++) n = n * 10 + *c - '0'; return n; }
        for (int k = 0, n = set_choices(i); k < n; k++) {
            if (l) set_text(i, k, t, sizeof t); else if (!choice(SET[i].choices, k, t, sizeof t)) break;
            if (!strcasecmp(t, SHIPPED[s].is)) return k;
        }
    }
    return -1;
}

/* one thing to do, no value. The lesson of the extra decks is one too: its key stays off|on, as in every ExtendRR.txt and profile */
static int is_action(int i) { return SET[i].live ? live_choices(SET[i].live) == 1 : !strcmp(SET[i].choices, "off|run") || !strcmp(SET[i].key, "deckc_teach"); }
int set_kind(int i)
{
    char off[24], on[24];
    if (set_opens(i)) return ROW_OPEN;
    if (set_usable(i) <= 0) return ROW_SHOWN;
    i = real(i);
    if (is_action(i)) return ROW_DO;
    set_text(i, 0, off, sizeof off); set_text(i, 1, on, sizeof on);
    return set_choices(i) == 2 && !strcmp(off, "OFF") && !strcmp(on, "ON") ? ROW_SWITCH : ROW_CHOOSE;
}
const char *set_push(int i)
{
    static const char *const WORD[] = { [ROW_CHOOSE] = "choose", [ROW_OPEN] = "open" };
    int kind = set_kind(i);
    if (set_locked(i) && set_usable(i) > 0) return "locked";
    if (kind == ROW_SWITCH) return set_now(i) > 0 ? "switch off" : "switch on";
    if (kind == ROW_DO && SET[i].key[0] && set_now(i) > 0) return "end it";
    return kind == ROW_DO ? SET[i].live >= LV_VISIT && SET[i].live <= LV_VISIT_END ? "go there" : SET[i].live && SET[i].live != LV_ARCADE ? "save" : "start" : WORD[kind];
}
const char *set_takes(int i, int room)           /* PUSH while a value is chosen, and how long that lasts: the player saves its own settings, ours count until power off */
{
    const int l = SET[real(i)].live;
    if ((l >= LV_PLAYER && l < LV_PLAYER + PS_N) || l == LV_AUTOPLAY || l == LV_ACUE1 || l == LV_ACUE2) return "set and save";
    return room && l != LV_FX && l != LV_FXCH ? "set until power off" : "set";      /* these two: until their own switch is moved */
}

/* Stock power off = BLOCK: ExtendRR keeps the player on, so its own Auto power off never comes. That row is grey then and says so. The
 * player's saved value is only read, and counts again with ALLOW and while the mods are off */
static int held_off(int i)
{
    char v[12]; int on;
    if (SET[i].live != LV_PLAYER + PS_STANDBY || !xrr_mods_on() || live_now(SET[i].live) <= 0) return 0;
    xrr_module_switch("sleep", &on);
    return on && !(xrr_cfg("stock_power_off", v, sizeof v) && !strcmp(v, "allow"));
}
int set_usable(int i)
{
    i = real(i);
    if (set_door(i)) return 1;                            /* always: its rows say what is wrong */
    if (SET[i].live == LV_STYLE) return 0;
    if (SET[i].live) return live_now(SET[i].live) == -2 ? -1 : !held_off(i);
    int on, m = SET[i].module ? xrr_module_switch(SET[i].module, &on) : 1;
    if (m < 0) return m == -1 ? -1 : 0;
    if (SET[i].fixed) return 0;
    if (!SET[i].module || is_module(i)) return m;
    for (int k = 0; k < xrr_module_count(); k++) {        /* a setting of a module: it only has to run */
        int st; const char *nm = xrr_module_state(k, &st);
        if (nm && !strcmp(nm, SET[i].module)) return xrr_module_loaded(k);
    }
    return 0;
}

const set_pair SET_PAIR[SET_PAIRS] = { { "stems", "stems4", 0 }, { "vj_tracks", "vj_decks", 1 } };
const set_pair *set_pair_of(int i) { for (int k = 0; k < SET_PAIRS && i >= 0; k++) if (!strcmp(SET[real(i)].key, SET_PAIR[k].row)) return &SET_PAIR[k]; return NULL; }

int set_now(int i)
{
    i = real(i);
    const setting *s = &SET[i]; const set_pair *p;
    char v[24], c[24];
    if (set_door(i) || s->live == LV_STYLE) return 0;
    if (s->live) { int k = live_now(s->live); return k < -1 ? 0 : k; }
    if (s->fixed) return s->fixed();
    if ((p = set_pair_of(i))) {
        const int on = xrr_cfg_on(p->row, s->def && !strcmp(s->def, "on")), more = xrr_cfg_on(p->more, 0);
        return more && (on || p->alone) ? 2 : on;
    }
    if (is_module(i)) { int on; xrr_module_switch(s->key, &on); return on; }
    if (s->module && set_usable(i) <= 0) return 0;
    if (!strcmp(s->key, "log_names")) return !xrr_cfg_on(s->key, 0);
    if (set_is_switch(i)) return xrr_cfg_on(s->key, !strcmp(s->def, "on"));
    if (splash_which && !strcmp(s->key, "splash")) return splash_which();      /* knows `on` and `off` too */
    if (!xrr_cfg(s->key, v, sizeof v)) snprintf(v, sizeof v, "%s", s->def);
    for (int k = 0; choice(s->choices, k, c, sizeof c); k++) if (!strcmp(c, v)) return k;
    return strcmp(s->key, "test_profile") ? -1 : 0;           /* a word it does not know is STANDARD */
}
int set_begin(int i) { int k = set_now(i); return k < 0 ? 0 : k; }

void set_text(int i, int k, char *out, size_t n)
{
    i = real(i);
    out[0] = 0;
    if (set_door(i)) { snprintf(out, n, ">"); return; }
    if (SET[i].live == LV_STYLE) { snprintf(out, n, "-"); return; }
    if (k >= 0 && asked(i, k)) {
        const int three = g_ask_first < 3 && heard_deck(2), four = heard_deck(3);
        if (three || four) { snprintf(out, n, "%s", three && four ? "END 3 AND 4?" : three ? "END DECK 3?" : "END DECK 4?"); return; }
    }
    if (k < 0 && g_why && i == g_why_at) { snprintf(out, n, "%s", set_way(i) >= 0 ? "4 DECKS PLAYING" : g_why); return; }
    if (k < 0 && held_off(i)) snprintf(out, n, "held off");
    else if (SET[i].live) live_text(SET[i].live, k, out, n);
    else {
        if (k < 0) k = set_now(i);
        if (!k && !strcmp(SET[i].key, "view")) snprintf(out, n, "stock");      /* "player" in ExtendRR.txt */
        else if (k >= 0 && k != 1 && !strcmp(SET[i].key, "deckc_fader")) snprintf(out, n, "%s", !k ? "channel" : k > 3 ? "empty fader" : small() ? k == 2 ? "crossfader l" : "crossfader r" : k == 2 ? "crossfader left" : "crossfader right");      /* fader 1, left, right and empty there: nobody could know */
        else if (k == 1 && !strcmp(SET[i].key, "vj_tracks")) snprintf(out, n, "mini");      /* "on" there */
        else if (k >= 0 && !strcmp(SET[i].key, "club_lock")) snprintf(out, n, k ? "on" : "off");      /* "locked" and "open" there */
        else if (!strcmp(SET[i].key, "menu_alpha") && k >= 0) {      /* how much of the player's screen comes through */
            int solid = 0;
            choice(SET[i].choices, k, out, n);
            for (const char *p = out; *p >= '0' && *p <= '9'; p++) solid = solid * 10 + *p - '0';
            if (!k || k == set_choices(i) - 1) snprintf(out, n, k ? "clear" : "solid"); else snprintf(out, n, "%d%%", (255 - solid) * 100 / 255);
        } else if (is_action(i)) snprintf(out, n, k > 0 ? "runs" : "start");
        else if (k < 0) { if (!xrr_cfg(SET[i].key, out, n)) out[0] = 0; }
        else { choice(SET[i].choices, k, out, n); if (k && set_max(i)) snprintf(out, n, "%d%%", k); else if (!strcmp(out, "extendrr")) snprintf(out, n, "%s", XRR_PRODUCT); else if (!strcmp(out, "julia")) snprintf(out, n, "fractal"); else if (!strcmp(SET[i].key, "deckc") && !strcmp(out, "headphones")) snprintf(out, n, "phones"); }      /* the word in the file is older than the name */
    }
    for (; *out; out++) if (*out >= 'a' && *out <= 'z') *out -= 32;
}

int set_bank(int i, int k, struct menu_bank *o) { i = real(i); return SET[i].live && set_usable(i) > 0 ? live_bank(SET[i].live, k, o) : 0; }

int set_state(int i, int k)
{
    static const char *const OWN[] = { "STOCK", "SWITCH", "AS EXPORTED", "CENTRE", "0 MS" };      /* choice 0 is the player's own */
    char t[24];
    int can = set_usable(i), now = k < 0;
    i = real(i);
    if (can < 0) return SET_NA;
    if (SET[i].live == LV_SAMPLES) { set_text(i, -1, t, sizeof t); return !strcmp(t, "ON") ? now ? SET_RUN : SET_ON : !strcmp(t, "OFF") ? SET_OFF : SET_PLAIN; }
    if (set_door(i) || SET[i].live == LV_STYLE || SET[i].live >= LV_PROBE || (k < 0 && g_why && i == g_why_at)) return SET_PLAIN;
    if (k < 0) k = set_now(i);
    if (!strcmp(SET[i].key, "start") || !strcmp(SET[i].key, "screen_keys") || !strcmp(SET[i].key, "list_foot") || !strcmp(SET[i].key, "call_keys") || !strcmp(SET[i].key, "info_screen") || !strcmp(SET[i].key, "menu_screen")) return k == 1 ? SET_STOCK : SET_ON;      /* here the second choice is the player's */
    if (!strcmp(SET[i].key, "tag_list")) return k == 2 ? SET_STOCK : SET_ON;
    if (SET[i].live == LV_JOG) return k == 1 ? SET_STOCK : SET_ON;      /* MEDIUM is the player's own */
    if ((SET[i].live == LV_CFX || SET[i].live == LV_FXBANK) && k > 0) {      /* a bank of the player's own is the player's own */
        struct menu_bank b; int n = live_bank(SET[i].live, k, &b), ours = !n;
        while (n) ours |= b.at[--n].ours;
        return ours ? SET_ON : SET_STOCK;
    }
    set_text(i, 0, t, sizeof t);
    if (!strcmp(t, "OFF")) return !k ? SET_OFF : now && row_runs(i) ? SET_RUN : SET_ON;
    for (unsigned o = 0; o < sizeof OWN / sizeof *OWN; o++) if (!strcmp(t, OWN[o])) return !k ? SET_STOCK : now && row_runs(i) ? SET_RUN : SET_ON;
    return now && k > 0 && row_runs(i) ? SET_RUN : SET_PLAIN;      /* RADIO, MIX */
}
int set_shown(int i)
{
    char t[24]; int st = set_state(i, -1);
    if (st != SET_ON && st != SET_PLAIN) return st;
    set_text(i, -1, t, sizeof t);
    return !strcmp(t, "ON") ? SET_RUN : st;
}

/* why a row cannot be changed here, now */
static const char *why_not(int at, char *buf, size_t n)
{
    if (held_off(at)) return "Held off by Stock power off: BLOCK. Set that to ALLOW to use this";
    const char *module = SET[at].module;
    int on = 1, can = module ? xrr_module_switch(module, &on) : 0;
    if (can > 0) snprintf(buf, n, "Off with %s: switch that on first", set_module(module));
    else if (!on && !can) snprintf(buf, n, "Off since power-on. It needs this line in ExtendRR.txt: %s = on", module);
    else if (can < 0 || SET[at].live) snprintf(buf, n, "Not available on this player. The log says why");
    else snprintf(buf, n, "Set in ExtendRR.txt, for the next power-on: %s", SET[at].key);
    return buf;
}
static int test_mode_says(int i, char *buf, size_t n)     /* what becomes of the change; 0 = there was none */
{
    char next[24], is[24]; int st = savelog_line_said ? savelog_line_said(buf, n) : SL_NOTHING, k = set_now(i);
    if (st != SL_SAVED && st != SL_NOTHING) return 1;
    if (!xrr_test_profile || k < 0 || (k == xrr_test_profile() && st == SL_NOTHING)) return 0;
    set_text(i, k, next, sizeof next); set_text(i, xrr_test_profile(), is, sizeof is);
    if (k == xrr_test_profile()) snprintf(buf, n, "Saved. %s is on now, and stays", is);
    else snprintf(buf, n, "%s%s from the next power-on. Until then: %s", st == SL_SAVED ? "Saved. " : "", next, is);
    return 1;
}
const char *set_help(int i, char *buf, size_t n)
{
    int can = set_usable(i), at = real(i); char v[16];
    if (!strcmp(SET[at].key, "start") && xrr_cfg("start", v, sizeof v) && !strcmp(v, "stock")) return "Now MENU opens the stock menu, BROWSE the stock list. SHIFT + MENU: back to this menu";
    if (can > 0 && set_locked(i)) return "Settings are locked. To unlock: MENU > Safety > Lock settings, PUSH";
    if (set_way(i) >= 0) { snprintf(buf, n, "Pause one deck to use VJ View. PUSH: go to %s", set_name(set_way(i))); return buf; }
    if (can >= 0 && without(i, buf, n)) return without(i, buf, n);
    if (set_door(at) == PG_LOADING) {
        int autoplay = live_now(LV_AUTOPLAY), lock = live_now(LV_PLAYER + PS_LOADLOCK);
        snprintf(buf, n, "Autoplay %s, Load lock %s", autoplay < 0 ? "?" : autoplay ? "ON" : "OFF",
                 lock < 0 ? "?" : lock ? "ON" : "OFF");
        return buf;
    }
    if (SET[at].live == LV_STYLE) return set_says(at);
    uint32_t hole = 0; const unsigned stops = xrr_sound_stops && !strcmp(SET[at].key, "sound_guard") ? xrr_sound_stops(NULL, &hole) : 0;
    if (stops) { snprintf(buf, n, "Restarted the sound %u time%s since power-on. Last silence: %u ms", stops, stops == 1 ? "" : "s", (unsigned)hole); return buf; }
    if (SET[at].live) { const char *now = live_help(SET[at].live); if (now) return now; }
    if (gone("flac") && !strcmp(SET[at].key, "cdjview_file")) return "A small badge for a file of that kind beside its title. The title itself does not change";
    if (SET[at].live == LV_DECKS && !set_now(at)) return "2: only decks 1 and 2. 3 or 4: PUSH on a song can load Deck 3 or 4 too";
    if (!strcmp(SET[at].key, "deckc_fader") && set_now(row_of("MODS/Number of decks")) == 2) return "CHANNEL: press VINYL, then use the fader and EQ of that side. MIC KNOBS: HI = 3, LOW = 4";
    for (int p = 0; p < 3 && !strncmp(SET[at].key, "beatfx_", 7); p++)
        if (!strcasecmp(SET[at].key + 7, xrr_rrfx_where(p)) && xrr_rrfx_wants(XRR_RRFX_MINE, p) != xrr_rrfx_place(XRR_RRFX_MINE, p)) return "This effect needs the FX page, which is off. Until then the stock effect plays";
    if (can < 0) return why_not(at, buf, n);
    if (!can) return why_not(at, buf, n);
    if (SET[at].live >= LV_RADIO && SET[at].live <= LV_RADIO_END && xrr_radio_help(SET[at].live - LV_RADIO)) return xrr_radio_help(SET[at].live - LV_RADIO);
    if (!strcmp(SET[at].key, "test_profile") && test_mode_says(at, buf, n)) return buf;
    if (!strcmp(SET[at].key, "keep_songs") && xrr_keep_says && xrr_keep_says(buf, (unsigned)n)) return buf;      /* it is on, and a song is not kept */
    if (SET[at].live == LV_AUTOPLAY && xrr_automix_brings && xrr_automix_brings()) return "Paused: Radio or Automix brings the next song";
    if (!strcmp(SET[at].key, "call_keys") && gone("fx_page")) return "SHIFT + > opens the Groovebox. Without SHIFT it is stock";
    if (!strcmp(SET[at].key, "call_keys") && gone("groove")) return "SHIFT + < opens the FX page. Without SHIFT it is stock";
    return set_says(at);
}

/* It is set. But a module follows its setting on the poll thread, and if that one stands (xrr_watch.c) nothing would happen: so it is said */
static int followed(const char *part)
{
    int on;
    if (!((xrr_poll_stuck && xrr_poll_stuck()) || (xrr_poll_lost && xrr_poll_lost(part))) || xrr_module_switch(part, &on) == -2) return 0;
    g_why = "STOPPED. RESTART"; return -1;
}
int set_apply(int i, int k)
{
    char v[24];
    i = real(i);
    g_why = NULL; g_why_at = i;
    if (set_door(i) || set_usable(i) <= 0 || set_locked(i)) return -1;
    if (SET[i].live == LV_ARCADE && xrr_arcade_why && (g_why = xrr_arcade_why())) return -1;      /* said here: once the menu has closed nobody would know why no game came */
    if (SET[i].live == LV_DECKS) {
        static const char *const N[] = { "2 decks", "3 decks", "4 decks" };
        if (k < 0 || k > 2 || xrr_cfg_set("deckc_decks", N[k]) || (!k && xrr_cfg_set("deckc", "off"))) return -1;
        return followed("deckc");
    }
    if (SET[i].live) return live_apply(SET[i].live, k);
    const set_pair *p = set_pair_of(i);
    if (p) {
        if (k < 0 || k > 2) return -1;
        char was4[8] = "off", was[8] = "off";
        if (!xrr_cfg(p->more, was4, sizeof was4)) snprintf(was4, sizeof was4, "off");
        if (!xrr_cfg(p->row, was, sizeof was)) snprintf(was, sizeof was, "%s", SET[i].def ? SET[i].def : "off");
        if (xrr_cfg_set(p->more, k == 2 ? "on" : "off")) return -1;
        if (xrr_cfg_set(p->row, k ? "on" : "off")) {
            (void)xrr_cfg_set(p->more, was4); (void)xrr_cfg_set(p->row, was);
            return -1;                                   /* rollback attempted; never claim the pair is applied */
        }
        return 0;
    }
    /* The file and existing profiles store whether names are visible. The switch asks the opposite question. */
    if (!strcmp(SET[i].key, "log_names")) {
        if (k < 0 || k > 1) return -1;
        k = 1 - k;
    }
    if (!choice(SET[i].choices, k, v, sizeof v)) return -1;
    if (k && !strcmp(SET[i].key, "view") && xrr_cdjview_why && (g_why = xrr_cdjview_why(k))) return -1;
    if (!strcmp(SET[i].key, "test_profile")) {               /* read at power-on, so it has to be on the stick (saveline.c) */
        char was[24]; int rc;
        if (!xrr_cfg(SET[i].key, was, sizeof was)) snprintf(was, sizeof was, "%s", SET[i].def);
        if (!strcmp(was, v)) return 0;
        rc = xrr_cfg_set(SET[i].key, v);
        if (!rc && savelog_line) savelog_line(SET[i].key, v, was);
        return rc;
    }
    if (xrr_cfg_set(SET[i].key, v)) return -1;
    return followed(SET[i].key);
}
/* A hand that chooses 3 or 4 decks sees them at once, still empty. A profile only sets the number */
/* What ends a song that the room hears asks first, as HOLD SHIFT + LOAD does: fewer decks, and the Groovebox, which takes the place of the extra decks.
 * The row stays open on that choice and says END DECK 3?. PUSH does it, TURN or BACK does not, and after ASK_MS the question is gone */
int set_choose(int i, int k)
{
    const setting *s = &SET[real(i)];
    const int first = s->live == LV_DECKS ? k + 2 : k > 0 && !strcmp(s->key, "groove") ? 2 : DECKS_MOST;
    if (k >= 0 && !set_locked(real(i)) && heard_above(first) && !asked(real(i), k)) {
        g_ask_row = real(i); g_ask_k = k; g_ask_first = first; g_ask_until = xrr_now_ms() + ASK_MS; return SET_ASKS;
    }
    g_ask_until = 0;
    int rc = set_apply(i, k);
    if (!rc && k > 0 && SET[real(i)].live == LV_DECKS && xrr_deckc_show && xrr_deckc_show(k + 2)) xrr_log("MENU_SET Number of decks %d: they come with their first song", k + 2);
    return rc;
}

#include "tree_impl.h"      /* the order and the names: one unit with the table */
