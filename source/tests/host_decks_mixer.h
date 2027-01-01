/* host_decks_mixer.h -- ExtendRR: the player's mixer as far as the extra decks see it, for tests/host_decks_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two channels that take their sound from a table, with a fader that arrives one block later, a CUE button each, and the
 * headphones' sum, and the master's sum of both channels. t_slot is which update runs now: the vtable words the engine changes. In
 * the player the order of a round is the same: channels, master, headphones (measured in the real program).
 */
typedef void (*t_fn)(void *, int);

static xd_f2 t_own[2][64], t_pre[2][64], t_out[2][64], t_ears[64];    /* a deck's sound; in the channel; after its fader; headphones */
static uintptr_t t_entry[2][4], t_route[2], t_chan[2][48], t_head[8];
static volatile float t_loud = 1; static volatile int t_wrong;       /* the decks' sound x this; deck 2's channel is of another kind */
static volatile float t_fader[2]; static volatile int t_cue[2], t_plays[2];
static volatile int t_step;                         /* the sound of a channel became another one while it could be heard */
static uintptr_t t_master[32], t_list[2]; static float t_knob[16] = { 0, 0, 1, 1, 1, 1 }; static xd_f2 t_sum[64];        /* the master, its channels, its knob, its sum */
#undef A_MIXCH_UPDATE
#define A_MIXCH_UPDATE ((uintptr_t)t_channel)
#undef A_HPCH_UPDATE
#define A_HPCH_UPDATE ((uintptr_t)t_phones)
#undef MIXCH_ROUTE
#define MIXCH_ROUTE ((uintptr_t)t_route)
#undef HPCH_CODE
#define HPCH_CODE { (uintptr_t)&g_word, 1 }
#undef MIXCH_CODE
#define MIXCH_CODE { (uintptr_t)&g_word, 1 }
#undef MIXJOIN_CODE
#define MIXJOIN_CODE { (uintptr_t)&g_word, 1 }

static float *t_gain(int d, int at) { return (float *)((char *)t_chan[d] + at); }
static void t_update(void *self, int n)
{
    if (!self) return;
    const xd_f2 *a = (const xd_f2 *)U32(U32(U32(self, MO_CHANNELS), 0), IC_SOUND), *b = (const xd_f2 *)U32(U32(U32(self, MO_CHANNELS), sizeof(uintptr_t)), IC_SOUND);
    for (int i = 0; i < n; i++) t_sum[i] = (xd_f2){ a[i].l + b[i].l, a[i].r + b[i].r };
}
static void t_channel(void *self, int n)
{
    int d = (int)U32(self, IC_NUMBER);
    const xd_f2 *s = (const xd_f2 *)U32(t_route[d], ROUTE_SOUND);
    float g = *t_gain(d, IC_FADE_NOW);
    static const xd_f2 *from[2];
    int loud = 0;
    memcpy(t_pre[d], s, sizeof t_pre[d]);
    for (int i = 0; i < n; i++) { t_out[d][i] = (xd_f2){ s[i].l * g, s[i].r * g }; loud |= s[i].l != 0 || (from[d] && from[d][i].l != 0); }
    if (from[d] && from[d] != s && loud && (g != 0 || *t_gain(d, IC_FADE_TO) != 0)) t_step = 1;
    from[d] = s;
    *t_gain(d, IC_FADE_NOW) = *t_gain(d, IC_FADE_NOW + 4) = *t_gain(d, IC_FADE_TO);
}
static void t_phones(void *self, int n)
{
    xd_f2 *b = (xd_f2 *)U32(self, HPCH_BUFFER);
    memset(b, 0, (size_t)n * sizeof *b);
    for (int d = 0; d < 2; d++) if (*((uint8_t *)t_chan[d] + IC_CUE_ON)) for (int i = 0; i < n; i++) { b[i].l += t_pre[d][i].l; b[i].r += t_pre[d][i].r; }
}
static volatile t_fn t_slot[3] = { t_update, t_channel, t_phones };
#define MIXCH_SLOT_NOW ((uintptr_t)t_slot[1])
/* Automix's hook, once it was used: the player's update, then its own volume on what came out */
static volatile int t_automix; static volatile int t_faded;
static void t_fade(void *self, int n) { t_channel(self, n); t_faded++; }
uintptr_t xrr_fade_hook(void) { return t_automix ? (uintptr_t)t_fade : 0; }
int xrr_fade_init(void) { if (t_automix && t_slot[1] == t_channel) t_slot[1] = t_fade; return t_automix && t_slot[1] == t_fade ? 0 : -1; }
/* one block, as the player's audio thread does it */
static void t_round(int n)
{
    static uint32_t at;
    U32(t_head, HPCH_BUFFER) = (uintptr_t)t_ears; U32(t_master, MO_CHANNELS) = (uintptr_t)t_list; U32(t_master, MO_KNOB) = (uintptr_t)t_knob;
    for (int d = 0; d < 2; d++, at++) {
        int plays = t_plays[d];
        for (int i = 0; i < 64; i++) t_own[d][i] = plays ? (xd_f2){ t_loud * (float)((at * 7 + (uint32_t)i) % 1000 + 1) / -4000.f, (t_loud > 1 ? 1.2f : 1.f) * (float)(d + 1) / 8.f } : (xd_f2){ 0, 0 };
        U32(t_entry[d], ROUTE_SOUND) = (uintptr_t)t_own[d]; t_route[d] = (uintptr_t)t_entry[d]; U32(t_chan[d], IC_NUMBER) = (uint32_t)d;
        *t_gain(d, IC_FADE_TO) = *t_gain(d, IC_FADE_TO + 4) = t_fader[d]; *((uint8_t *)t_chan[d] + IC_CUE_ON) = (uint8_t)t_cue[d];
        t_list[d] = (uintptr_t)t_chan[d]; U32(t_chan[d], 0) = t_wrong && d ? 5 : MIXCH_VPTR; U32(t_chan[d], IC_SOUND) = (uintptr_t)t_out[d];
        t_slot[1](t_chan[d], n);
    }
    t_slot[0](t_master, n);
    t_slot[2](t_head, n);
}
