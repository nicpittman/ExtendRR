/* harness_bfxeq.c -- ExtendRR bench: FX EQ while an extra takes the player's effect's place (xrr_bfx.c), a part of the
 * mode `beatx`. The two have filters of their own and are faded, so nothing jumps; the song that is let through (the way
 * out CUT, and the FX page's effects) is no effect and stays as it is.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define BE_TYPE 14                         /* rr108.h BEM_TYPE_NEXT: which Beat FX; 0 = none, and then it counts as OFF */
typedef void (*be_op)(void *, float *, int, int);
static struct { double ph, sum; float last, step, off; } be;
static void be_play(void *mgr, uint32_t *obj, int on, int blocks)      /* 60 Hz at half volume, an effect that adds nothing of its own */
{
    float out[128], in[128];
    be.step = be.off = 0; be.sum = 0;
    for (int b = 0; b < blocks; b++) {
        ((uint8_t *)obj)[56] = (uint8_t)on;
        for (int i = 0; i < 64; i++) { in[2 * i] = in[2 * i + 1] = 0.5f * (float)sin(be.ph); g_wet[2 * i] = g_wet[2 * i + 1] = 0; be.ph += 2 * M_PI * 60 / 48000; }
        memcpy(out, in, sizeof in); ((be_op)(uintptr_t)0x6b59c)(mgr, out, 64, 0);
        for (int i = 0; i < 64; i++) {
            float s = fabsf(out[2 * i] - be.last), o = fabsf(out[2 * i] - in[2 * i]);
            be.last = out[2 * i]; if (s > be.step) be.step = s; be.sum += (double)out[2 * i] * out[2 * i]; if (o > be.off) be.off = o;
        }
    }
}
static void be_checks(void *mgr, uint32_t *obj)
{
    typedef void (*mf)(int, uint32_t); void (*way)(int, unsigned) = (void (*)(int, unsigned))ar_find("xrr_beatx_way");
    float mid = 0.5f, low = 0.f; uint32_t m, l; memcpy(&m, &mid, 4); memcpy(&l, &low, 4);
    CV(way != NULL, "X20 the way out is in the library"); if (!way) return;
    { uint32_t *w = mgr; w[120 / 4] = w[128 / 4] = w[136 / 4] = w[144 / 4] = w[148 / 4] = 0; ((uint8_t *)mgr)[156] = 1; float one = 1.f; memcpy(&obj[6], &one, 4); obj[7] = 100; w[BE_TYPE] = 5; }      /* Beat FX ON, all of it the effect's */
    ((mf)(uintptr_t)W32(0x47795c))(0, 0); ((mf)(uintptr_t)W32(0x477968))(0, m); ((mf)(uintptr_t)W32(0x477964))(0, m); ((mf)(uintptr_t)W32(0x477968))(0, l);      /* mic OFF, both knobs to the centre, LOW down */
    be_play(mgr, obj, 1, 400); be_play(mgr, obj, 1, 100);
    CV(be.off < 1e-3f, "X21 FX EQ LOW down, an effect that adds nothing: the song as it is");
    { char v[80]; be_play(mgr, obj, 1, 1); snprintf(v, sizeof v, "grep -q 'FXEQ knob: .*low -26' /dev/shm/extendrr/extendrr.log"); usleep(350000); ((mf)(uintptr_t)W32(0x477968))(0, l); CV(system(v) == 0, "X21b ... and the EQ is down, so this says something"); }
    way(3, 1000); be_play(mgr, obj, 1, 200); printf("     CUT, EQ LOW -26 dB: largest step %.4f, farthest from the song %.4f\n", be.step, be.off);
    CV(be.step < 0.006f && be.off < 1e-3f, "X22 CUT takes its place: no click, and no EQ on the song");
    be_play(mgr, obj, 0, 100); be_play(mgr, obj, 1, 1); be_play(mgr, obj, 1, 200); printf("     back: largest step %.4f, farthest from the song %.4f\n", be.step, be.off);
    CV(be.step < 0.006f && be.off < 1e-3f, "X23 the effect is back: the same");
    mk_choose("Effects", "Replace Beat FX", 2); be_play(mgr, obj, 0, 200); be_play(mgr, obj, 1, 900); be_play(mgr, obj, 1, 750);
    double down = 20 * log10(sqrt(be.sum / (750 * 64)) / (0.5 / sqrt(2)));      /* not its peaks: each turn of the roll is an edge, and that is not low */
    printf("     REV ROLL, EQ LOW -26 dB: a 60 Hz tone comes out %.1f dB\n", down);
    CV(down < -12, "X24 REV ROLL is an effect: FX EQ takes its lows out, as before");
    mk_choose("Effects", "Replace Beat FX", -2); be_play(mgr, obj, 1, 60); be_play(mgr, obj, 1, 200);
    CV(be.off < 1e-3f, "X25 extra OFF: the song as it is again");
    { float out[128]; for (int i = 0; i < 128; i++) g_wet[i] = i == 7 ? NAN : 0.f; memset(out, 0, sizeof out); ((be_op)(uintptr_t)0x6b59c)(mgr, out, 64, 0); }
    be_play(mgr, obj, 1, 3); be_play(mgr, obj, 1, 100);
    CV(be.off < 1e-3f, "X26 one bad number out of an effect: gone with its block, it does not stay in the EQ");
    ((mf)(uintptr_t)W32(0x477968))(0, m); be_play(mgr, obj, 0, 100);
    system("grep -E 'FXEQ' /dev/shm/extendrr/extendrr.log | tail -8 | cut -c1-200 | sed 's/^/    | /'");
}
