/* cdjview_draw.h -- ExtendRR: CDJ View, two small CDJ screens or one large one (renderer only).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Draws an 800 x 480 RGB565 picture of both decks from one state struct: deck 1's screen on the
 * left, deck 2's on the right, half the screen each, or one deck's over the whole width. By itself it shows
 * what a CDJ shows; what goes beyond that is an extra, switched on one by one (cdjv_state.extra). Pure: no xrr.h, no
 * player addresses, clock, allocation or log, so the same C runs in the tests and the preview
 * tool. The module that fills the state and puts the picture on the screen is cdjview.c.
 *
 *   static struct cdjv_canvas canvas;              (zeroed, or cdjv_reset() first)
 *   cdjv_draw(&state, &canvas);
 *   copy canvas.rect[0 .. canvas.nrects - 1] of canvas.px to the screen
 *
 * cdjv_draw() keeps what it drew last, redraws only what changed and lists it in rect[]. If the list
 * cannot hold every change, it becomes one rectangle for the whole picture instead: nothing is left stale.
 *
 * Every field has a "have" bit. Bit clear = the field is never looked at. What the screen then
 * shows depends on the field: time, BPM, waveform, beat grid and phase say they are unknown;
 * everything else (master, sync, range, loop points, cue names ...) is left out and its space is
 * closed or stays empty. Nothing is ever shown as 0 because it is missing.
 */
#ifndef CDJVIEW_DRAW_H
#define CDJVIEW_DRAW_H
#include "../../ask/view.h"          /* xrr_cdjview_foot_ */
#include <stddef.h>
#include <stdint.h>
#include "cdjview_quick.h"
#include "../../platform/songfile.h"

#define CDJV_W 800
#define CDJV_H 480
#define CDJV_LANE_W 388                   /* a pane's width in DOUBLE: its waveform, columns */
#define CDJV_WIDE_W 792                   /* the same in SINGLE */
#define CDJV_GAP 16                       /* between the two decks, with a line down its middle */
#define CDJV_PANE_X(d) (4 + (d) * (CDJV_LANE_W + CDJV_GAP))
#define CDJV_EXT_MAX 97                   /* rows from a lane's centre to the top of its waveform, at most */
#define CDJV_THIN_MAX 32                  /* the same for the other deck's thin lane */
#define CDJV_SMP_PER_ENTRY 294u           /* 44100 / 150: samples per PWV7 waveform entry, exact */
#define CDJV_MAX_CUES 40                  /* cues looked at per deck; more are ignored */
#define CDJV_MAX_RECTS 40
#define CDJV_PEAKS 8192                   /* a song in small: the loudest of every 8 entries, up to 7:17; 16 up to 14:34 ... */

enum {                                    /* cdjv_deck.have */
    CDJV_POS        = 1 << 0,             /* pos_smp */
    CDJV_ELAPSED    = 1 << 1,             /* elapsed_ms */
    CDJV_TOTAL      = 1 << 2,             /* total_ms */
    CDJV_BPM        = 1 << 3,             /* bpm_x100: with the tempo slider */
    CDJV_PITCH      = 1 << 4,             /* pitch_x100: % x 100 */
    CDJV_RANGE      = 1 << 5,             /* range: 6, 10, 16; 100 = WIDE */
    CDJV_KEY        = 1 << 6,
    CDJV_TITLE      = 1 << 7,
    CDJV_ARTIST     = 1 << 8,
    CDJV_GRID       = 1 << 9,             /* beats */
    CDJV_WAVE       = 1 << 10,            /* bands */
    CDJV_PLAY       = 1 << 11,            /* playing */
    CDJV_SLIP       = 1 << 12,            /* slipping, and slip_smp while slipping */
    CDJV_LOOP       = 1 << 13,            /* loop_active */
    CDJV_LOOP_PTS   = 1 << 14,            /* loop_in_smp, loop_out_smp */
    CDJV_LOOP_BEATS = 1 << 15,            /* loop_beats_x32 */
    CDJV_HOT        = 1 << 16,            /* the hot cues in cues[] are the whole set */
    CDJV_HOT_NAME   = 1 << 17,            /* ... and have their names */
    CDJV_HOT_COLOR  = 1 << 18,            /* ... and their colours */
    CDJV_CUE        = 1 << 19,            /* the CUE point in cues[] */
    CDJV_MEM        = 1 << 20,            /* the memory cues in cues[] */
    CDJV_MASTER     = 1 << 21,            /* master */
    CDJV_SYNC       = 1 << 22,            /* sync */
    CDJV_QUANTIZE   = 1 << 23,            /* quantize */
    CDJV_MTEMPO     = 1 << 24,            /* master_tempo (key lock) */
    CDJV_SOURCE     = 1 << 25,            /* source: "USB1" */
    CDJV_MSG        = 1 << 26,            /* msg, msg_bad: the player's text over this deck; also without a track */
    CDJV_MIX        = 1 << 27,            /* level, low, mid, high: this deck's part of the mixer */
    CDJV_BPM_OWN    = 1 << 28,            /* bpm_own_x100: the track's own, without the tempo slider */
    CDJV_PHRASES    = 1 << 29,            /* phrases, nphrases >= 1, phrase_end: rekordbox's own, for this grid */
    CDJV_FLAC       = 1u << 31,           /* file_type == RRP_FILE_FLAC, with CDJV_X_FILE set; only then is it read */
    CDJV_WAVE_SOON  = 1 << 30             /* without CDJV_WAVE: the bands are being read; else there are none */
};
enum {                                    /* cdjv_state.have */
    CDJV_FX_NAME = 1 << 0, CDJV_FX_ON = 1 << 1, CDJV_FX_CH = 1 << 2, CDJV_FX_VALUE = 1 << 3,
    CDJV_SET = 1 << 4,                    /* set_s, set_len_s: how long the set runs */
    CDJV_REC = 1 << 5,                    /* rec_s: the player records, for so long */
    CDJV_CFX = 1 << 6                     /* cfx_name: the SOUND COLOR FX that is on, "" = none is */
};
/* cdjv_state.layout. DOUBLE: a pane for each deck. SINGLE: one pane over the whole width, for deck "show", with a
 * box for the other deck. STACKED: a row for each deck over the whole width.
 * VERTICAL: half the screen each, waveforms upright and side by side. */
enum { CDJV_DOUBLE = 0, CDJV_SINGLE = 1, CDJV_STACKED = 2, CDJV_VERTICAL = 3, CDJV_DJ = 4, CDJV_TOP = 5 };        /* DJ: both decks, low, in the rows from CDJV_DJ_Y on; above them somebody else draws (VJ View). TOP: the same in the first CDJV_TOP_H rows; below is the FX page (cdjview_top.c) */
#define CDJV_DJ_Y 240
#define CDJV_DJ_TOP(decks) (432 - (decks) * 74)          /* the same with 3 or 4 decks (../deckc/dc_three.c), and their next step under them */
#define CDJV_TOP_H 289
#define CDJV_LESS_H 22
enum {                                    /* cdjv_state.extra. Without them the deck's own waveform has the room */
    CDJV_X_OTHER    = 1,                  /* the other deck's waveform, thin, on the same playhead and beat scale; in SINGLE its box too */
    CDJV_X_SECTIONS = 2,                  /* the song's sections: named in the waveform, in colour at the whole song; in SINGLE named over the next 64 bars instead */
    CDJV_X_BARS     = 4,                  /* bar numbers above the waveforms */
    CDJV_X_KEY      = 8,                  /* a key that fits the other deck's is green */
    CDJV_X_AIR      = 16,                 /* the fader, red, and ON AIR once it is open */
    CDJV_X_METER    = 32,                 /* a phase meter: how far this deck is beside the other one */
    CDJV_X_LESS     = 128,                /* TOP: CDJV_LESS_H rows less, a line of somebody else's lies there (the sample pad's names) */
    CDJV_X_STEP     = 64,                 /* and it goes beat by beat, as a CDJ's: only which beat each deck is on */
    CDJV_X_CLASSIC  = 128,                /* no waveforms: large digits, a turning ring and large beats (cdjview_classic.c). Not in CDJV_DJ. In TOP this bit is LESS: who feeds that picture takes CLASSIC out first */
    CDJV_X_FILE     = 256                 /* [FLAC] beside a loaded title whose file type is known. The old 8-bit extra is left alone */
};

struct cdjv_beat { uint32_t ms; uint8_t in_bar, pad[3]; };             /* sorted; in_bar 1..4, 0 = unknown */

enum { CDJV_CUE_HOT = 0, CDJV_CUE_POINT = 1, CDJV_CUE_MEMORY = 2 };
struct cdjv_cue {
    uint32_t smp;
    uint8_t  kind, index;                 /* index: hot cue 0..7 = A..H */
    uint8_t  rgb[3], pad;                 /* hot cue colour (CDJV_HOT_COLOR) */
    char     name[14];                    /* hot cue name, UTF-8 (CDJV_HOT_NAME); "" = none */
};

/* A part of the track: rekordbox's names for it (UP .. CHORUS), or ours (FULL, BREAK, BUILD). beat: its first, an entry of the beat grid; rising */
enum { CDJV_PHR_NONE, CDJV_PHR_INTRO, CDJV_PHR_UP, CDJV_PHR_DOWN, CDJV_PHR_VERSE, CDJV_PHR_BRIDGE, CDJV_PHR_CHORUS, CDJV_PHR_OUTRO, CDJV_PHR_FULL, CDJV_PHR_BREAK, CDJV_PHR_BUILD, CDJV_PHR_KINDS };
struct cdjv_phrase { uint16_t beat, kind; };

struct cdjv_deck {
    uint32_t have;
    uint32_t load_gen;                    /* another value for every load: the waveform cache follows it */
    uint8_t  loaded, playing, slipping, loop_active;
    uint8_t  loading;                     /* not loaded, but a song is on its way */
    uint8_t  master, sync, range, quantize, master_tempo, msg_bad;
    uint8_t  slip_armed, reverse;         /* SLIP is on, whether it slips or not; it runs backwards. 0 also when that is not known */
    uint16_t level; uint8_t low, mid, high;                /* faders 0 .. 256; EQ knobs 0 .. 255, 128 = centre */
    uint8_t  stems_off;                   /* muted stems: 1 vocal, 2 drums, 4 harmonics */
    uint8_t  file_type;                   /* platform/songfile.h; the renderers use it only with CDJV_FLAC set */
    uint8_t  hide;                        /* practice: 1 = tempo and BPM do not show, 2 = nor do the waveforms */
    struct cdjv_ours { double first, beat; int one; uint8_t sure; uint32_t end; } ours;         /* our own beat grid, where the song has none (../open_library): ms; beat 0 = none.
                                           * one: which beat is the 1, -1 = not known. Beside CDJV_GRID, never in its place: what counts beats must not follow it. Lanes draw it, as ours */
    uint8_t  making;                      /* no waveform yet, but it is being made: 1 .. 99 % (../open_library) */
    uint8_t  no_bpm;                      /* the DJ wants no BPM on it (cdjview_hide.c) */
    uint8_t  third;                       /* 1 = it is deck 3: SHIFT + LOAD 1 puts a song on it, LOAD 1 alone is deck 1; 2 = deck 4, SHIFT + LOAD 2 */
    uint16_t bar_px;                      /* with cdjv_state.bar_px: its own bar, as it is heard, has so many columns; 0 = not known, the scale alone counts */
    uint8_t  blue;                        /* Waveform is STOCK: as the player draws it, from stock[]; without that one blue wave, lighter where the highs are */
    uint8_t  look;                        /* ../wave/wave_look.h: BASS, LOUDNESS; 0 and 1 = 3-BAND */
    uint32_t pos_smp, slip_smp;           /* 44.1 kHz samples */
    uint32_t elapsed_ms, total_ms;
    uint32_t bpm_x100, bpm_own_x100;
    int32_t  pitch_x100;
    uint32_t loop_in_smp, loop_out_smp, loop_beats_x32;       /* beats x 32: 1/32 beat = 1 */
    char     key[8], source[20];                /* source: "USB1", "USB1 40%", "USB1 NOT PROTECTED", "FROM MEMORY", "USB1 IS BACK", "RESCUE", "STICK OUT 1:20 LEFT" (mods/keep) */
    int      disk;                        /* the small disk before source: xrr_keep_sign (../keep/keep.h), 0 = none */
    char     msg[32];                     /* 27 capitals fit, 28 with small letters; "" = none. Takes the phase meter's row while it is there */
    const char *title, *artist;           /* UTF-8, NUL-terminated. All pointers: valid during the call only */
    const uint8_t *bands;                 /* PWV7: low, mid, high per entry, 150 entries/s */
    const uint8_t *stock_whole;           /* the same for the whole song: WV_WHOLE_N columns of 6 bytes, outer and inner height 0 .. 34, their colours high and low; NULL = from stock[] */
    const uint8_t *stock; uint32_t stock_count;             /* 3 bytes for each entry: height 0 .. 52, colour RGB565 high and low (cdjstock.h); NULL = not known */
    uint32_t band_count, band_norm;       /* band_norm: the largest low + mid + high */
    const struct cdjv_beat *beats; uint32_t nbeats;
    const struct cdjv_cue  *cues;  uint32_t ncues;            /* any order */
    const struct cdjv_phrase *phrases; uint32_t nphrases, phrase_end;         /* phrase_end: the beat after the last one */
    uint32_t nticks;                      /* so many small edges inside them stand behind the nphrases */
    uint8_t  smooth;                      /* 1: a lane that runs stands at pos_fine, to 1/32 of a column (Smooth waveform, cdjview_smooth.h). Everything else goes by pos_smp */
    double   pos_fine;                    /* samples, never far from pos_smp */
    uint32_t plan_smp; char plan[6];      /* what Automix is going to do there: MIX, CUT, START, IN; "" = nothing (cdjview_plan.c) */
};
enum { CDJV_CUES_LARGE, CDJV_CUES_SMALL, CDJV_CUES_OFF };            /* cue marks on the whole song */
struct cdjv_state {
    struct cdjv_deck deck[2];
    uint32_t have;
    uint8_t  layout, show, extra;         /* show: 0 / 1, the deck in SINGLE; the low 8 bits of CDJV_X_* */
    uint16_t extra16;                     /* CDJV_X_FILE and any later bits; kept separate so old 8-bit extra assignments cannot set them */
    uint8_t  cue_marks;                   /* CDJV_CUES_*. The large waveform keeps its cues with all three */
    uint8_t  active;                      /* 1 / 2, the deck DECK 1/2 has chosen, a bold black line inside its number; 0 = not known */
    uint8_t  show_elapsed;                /* 1: deck 1's time counts up instead of down; 2: deck 2's */
    uint8_t  autoplay;                    /* the player goes on with the next song by itself */
    uint8_t  fx_on;
    uint8_t  foot_lent;                   /* another line wants the middle of the last one (cdjv_foot_free): the effects are short and end before it */
    uint8_t  key_fits;                    /* the two keys go together, as they sound now */
    uint8_t  ahead;                       /* 4 8 16 32 above the waveforms, so many beats from the playhead, in place of the bar numbers */
    uint8_t  readout_deck;                /* whose readout it is: 1, 2, 3 = both, 0 = no deck's */
    uint16_t zoom_q8;                     /* waveform entries per column x 256, for a deck at 0 % pitch */
    uint16_t bar_px;                      /* the same, exactly: a bar at bar_bpm (x 100) is so many columns (cdjv_zoom_fill); 0 = zoom_q8 counts: who sets that alone clears this */
    uint32_t bar_bpm;
    float    share;                       /* -0.5 .. 0.5 columns: what the leading deck's place is rounded by; those that play with a bar as long, share_px, are rounded by it too */
    uint16_t share_px;
    uint8_t  whole;                       /* the waveforms show the whole song, if its length is known; zoom_q8 counts when it is not */
    uint16_t playhead_q8;                 /* playhead position in the lane: 0 left .. 256 right */
    char     fx_name[16], fx_ch[8], fx_value[12], cfx_name[16];
    uint32_t set_s, set_len_s, rec_s;     /* seconds; set_len_s 0 = no planned length */
    uint32_t pos_us;                      /* when pos_smp of decks 1 and 2 was read: microseconds, starting anew every 71 minutes */
    uint32_t ms;                          /* this picture's moment, for what has to last a while before it is said; 0 = not known, then pictures are counted */
    char     readout[16];                 /* a short-lived ExtendRR readout (JUMP, BRAKE ...); "" = none */
    struct cdjv_quick quick;              /* the quick settings, in place of the Beat FX line while they are open */
};

struct cdjv_rect { int16_t x, y, w, h; };
struct cdjv_peaks { uint32_t shift, gen, count, norm; uint8_t v[CDJV_PEAKS][3]; };      /* of 1 << shift entries each; shift 0 = none (cdjview_zoom.c) */
#ifdef CDJV_GUARD                         /* tests only: room around the arrays, to catch a write outside them */
#define CDJV_GUARD_ROOM(name) uint16_t name[CDJV_W * 2];
#else
#define CDJV_GUARD_ROOM(name)
#endif
struct cdjv_canvas {                      /* owned by the caller, about 1 MB: make it static */
    CDJV_GUARD_ROOM(guard0)
    uint16_t px[CDJV_W * CDJV_H];
    CDJV_GUARD_ROOM(guard1)
    struct cdjv_rect rect[CDJV_MAX_RECTS]; uint32_t nrects;   /* what the last cdjv_draw() changed */
    uint32_t px_new, px_drawn;            /* last call: waveform pixels painted into the rings; pixels written to px */
    uint16_t ring[CDJV_WIDE_W * (CDJV_EXT_MAX + CDJV_THIN_MAX)];         /* private from here on; lane_store() has who is where */
    CDJV_GUARD_ROOM(guard2)
    struct cdjv_peaks peaks[4];           /* by deck, also decks 3 and 4 (../decks/deck_columns.c) */
    uint64_t priv[5200];
    CDJV_GUARD_ROOM(guard3)
};

void cdjv_reset(struct cdjv_canvas *c);   /* forget everything: the next draw is a full one */
void cdjv_changed(struct cdjv_canvas *c, struct cdjv_rect r);       /* one changed part; on overflow, the whole canvas, once */
int  cdjv_draw(const struct cdjv_state *s, struct cdjv_canvas *c);        /* -> nrects */

void cdjv_plan_feed(struct cdjv_state *s);                                 /* cdjview_plan.c: where Automix is going to do something, into deck[].plan */
int  cdjv_lane_length(int layout);        /* columns of a deck's waveform, upright its rows */

/* The line at the foot on its own, for a picture that is not one of the above */
void cdjv_fx_line(const struct cdjv_state *s, struct cdjv_canvas *c, const struct cdjv_rect *r);
/* The quick settings, if they are open, over the foot of a picture that is not one of the above, 800 x 480 */
int  cdjv_foot_free(const struct cdjv_state *s);              /* 260 columns from 386 on in the last line have nothing in them */
void cdjv_quick_over(const struct cdjv_quick *q, const char *name, uint16_t *px);

#endif
