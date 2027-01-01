/* fx_unit.h -- ExtendRR: one effect of the FX page at work: ON and OFF, the change to another, the way out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A unit knows samples, a beat position and what is wanted of it. It knows no player and no channel,
 * so it works on any buffer: a deck, MASTER, or a deck of our own engine. Two units can run at once;
 * each has its own memory and takes no notice of the other.
 */
#ifndef XRR_FX_UNIT_H
#define XRR_FX_UNIT_H
#include "fx_core.h"

#define FX_WAY   (1u << 15)              /* stereo frames for the way out: 3/4 beat from 61 BPM up, a slower song gets 3/8 */
/* floats a unit needs: two effects (one fades out while the next comes in), the way out. 0.9 MB */
#define FX_MEM   ((size_t)2 * (FX_LINE + FX_WAY))

struct fx_want {
    const struct fx_def *fx;             /* NULL = none */
    int   on;
    float level, beats;                  /* 0 .. 1; BEAT as a length in beats */
    int   pick, speed;                   /* BEAT as a choice; fx_in */
};
struct fx_beat { double beats; float bpm; int grid, bar; };             /* position at the first frame; grid = 0: only the tempo is known */

struct fx_slot {
    const struct fx_def *fx;             /* NULL = free */
    float share, share0;                 /* how much of the song goes through it, 0 .. 1: after and before this piece */
    float out, out0;                     /* how much of it is heard: 1, or on the way to 0 when it has to leave at once */
    int   leave, stays;                  /* has to go; stays though nothing of it is heard: its course goes on */
    float lv, beats; int pick, speed;    /* its own LEVEL and BEAT: the controls may be another effect's by now */
    float *line;
    uint32_t quiet;                      /* frames since anything was heard of it */
    _Alignas(16) char st[FX_STATE];
};
struct fx_unit {
    struct fx_slot s[2];
    float *way_line;
    float level, sr;
    double pos; float step;              /* the beat, as this unit counts it */
    float peak;                          /* the song's highest peak lately */
    float guard;                         /* gain that keeps peaks where the song's are */
    int way_press, way_held;             /* the button: pressed since the last piece; still down */
    int way_over;                        /* after it the effect stays off until FX was OFF once */
    int way;                             /* 0 none, 1 the sound goes into the echo, 2 only the echo */
    float way_t, way_song, way_in;       /* beats since the press; how much of the song is heard; how far its echo is fed */
    uint32_t way_quiet;
    struct fx_ramp way_send, way_fb;
    _Alignas(16) char way_st[256];
};

void fx_unit_init(struct fx_unit *u, float *mem);                        /* mem: FX_MEM floats of zeros */
/* one block, in place; at most 1024 frames. With nothing running not one bit of it is changed. */
void fx_unit_run(struct fx_unit *u, const struct fx_want *w, const struct fx_beat *b, float sr, float *lr, int n);
void fx_unit_way(struct fx_unit *u, int press, int held);                /* the way out: before fx_unit_run, press = 1 once */
float fx_unit_far(const struct fx_unit *u, const struct fx_def *f);       /* how far f is on its course, 0 .. 1; 0 = it has none, or does not run */
void fx_unit_clear(struct fx_unit *u);                                   /* forget everything heard: another song comes in here */
int  fx_unit_busy(const struct fx_unit *u);                              /* something is heard of it, tails too */
static inline int fx_unit_plays(const struct fx_unit *u) { return u->s[0].fx || u->s[1].fx; }        /* the same without the way out's own echo */
#endif
