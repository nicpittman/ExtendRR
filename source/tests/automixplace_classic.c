/* automixplace_classic.c -- ExtendRR: for host_automixplace_test.c, the rectangles of CDJ View without waveforms, which only its own file knows.
 *
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/cdjview/cdjview_classic.c"
int classic_rects(int layout, int i, int extra, struct cdjv_rect o[10])        /* num, head, time, tempo, bpm, bar, key, other, ring, meter; -> it stands upright */
{
    struct place p; place_of(layout, i, extra, &p);
    o[0] = p.num; o[1] = p.head; o[2] = p.time; o[3] = p.tempo; o[4] = p.bpm; o[5] = p.bar; o[6] = p.key; o[7] = p.other; o[8] = p.ring; o[9] = p.meter;
    return p.up;
}
