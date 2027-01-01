/* visual_voices.c -- ExtendRR: the visualiser, which decks a picture is made of.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every picture has two voices, the cold and the warm one (struct mus, d[2]). With two decks they are deck 1 and deck 2. With an extra deck they
 * are the two that the room hears most, so a picture shows any mix of two decks as it always did. A deck keeps its voice, and with it its
 * colours, for as long as it is heard; another one gets that voice only when it is free, or when it is a good deal louder. The voice fades
 * out first and comes back with the new song. What a deck without a voice adds to the room is laid over the louder of the two: its kicks are seen.
 * There is room for a fourth deck, and nothing here counts to three.
 */
#include "visual_int.h"

#define HEARD  0.06f                      /* less is not there */
#define LOUDER 0.2f                       /* by so much, before a deck loses its voice to another one */

int vis_decks(const struct vis_state *s) { return s->decks > 2 ? imin(s->decks, VIS_DECKS) : 2; }
float vis_loud(const struct vis_deck *d)          /* what the room gets of it, 0 .. 1 */
{
    if (!(d->have & VIS_PLAY) || !d->playing) return 0;
    return d->have & VIS_LEVEL ? (float)imin((int)(d->level & 0xffff), 256) / 256.0f : 1;
}
int vis_voice_of(const struct vis_priv *p, int deck) { return p->voice[0] == deck ? 0 : p->voice[1] == deck ? 1 : -1; }
struct sig *vis_sig(struct vis_priv *p, int deck)          /* what is known of a deck: its voice's, else its own few numbers */
{
    int v = vis_voice_of(p, deck), k = 0;
    if (v >= 0) return &p->m.d[v];
    for (int i = 0; i < deck; i++) k += vis_voice_of(p, i) < 0;
    return &p->rest[k < VIS_DECKS - 2 ? k : VIS_DECKS - 3];
}
/* Who shall have which voice. p->next[v]: who gets it as soon as it has faded, -1 = it stays */
void vis_voices(const struct vis_state *s, struct vis_priv *p)
{
    const int n = vis_decks(s); int out = -1; float most = HEARD;
    if (!p->started) { p->voice[0] = 0; p->voice[1] = 1; }
    p->next[0] = p->next[1] = -1;
    if (n == 2 && p->voice[0] == 0 && p->voice[1] == 1) return;
    for (int i = 0; i < n; i++) if (vis_voice_of(p, i) < 0 && vis_loud(&s->deck[i]) > most) { most = vis_loud(&s->deck[i]); out = i; }
    if (out >= 0) {
        float l[2]; for (int v = 0; v < 2; v++) l[v] = p->voice[v] < n ? vis_loud(&s->deck[p->voice[v]]) : 0;
        int v = l[0] <= HEARD && l[1] <= HEARD ? out & 1 : l[1] < l[0];          /* both are free: decks 1 and 3 are cold, 2 and 4 warm */
        if (l[v] <= HEARD || most > l[v] + LOUDER) p->next[v] = (int8_t)out;
    }
    if (n == 2) for (int v = 0; v < 2; v++) if (p->voice[v] > 1) p->next[v] = p->voice[!v] == v ? (int8_t)!v : (int8_t)v;          /* the extra deck is gone */
    for (int v = 0; v < 2; v++) if (p->next[v] >= 0 && p->ease[v] < 0.03f) { p->voice[v] = p->next[v]; p->next[v] = -1; p->ease[v] = 0; p->fresh[v] = 1; p->m.d[v].at = -1000000; }
}
