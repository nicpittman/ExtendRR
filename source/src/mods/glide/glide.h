/* glide.h -- ExtendRR: a deck's tempo set by another module (automix), as tempo glide does it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * While the tempo is not the slider's, the slider is kept until it is moved to the tempo that plays: nothing jumps when a
 * hand takes it. SYNC or another song on the deck ends it. Not from the audio, the key or the player's message thread:
 * the first two wait for that one.
 */
#ifndef XRR_GLIDE_H
#define XRR_GLIDE_H
int  xrr_glide_use(void);                        /* 1 = it runs, also with tempo_glide = off; 0 = not on this firmware */
int  xrr_glide_reach(int deck);                  /* how far the slider goes, 1/100 %; WIDE 10000; 0 = not known */
int  xrr_glide_to(int deck, int ppm);            /* this tempo now, against the song's own. 0 = done, -1 = not possible */
void xrr_glide_home(int deck, int beats);        /* slowly to the song's own BPM; beats 0: as many as tempo_glide says, else 64 */
int  xrr_glide_sync(int deck, int on);           /* SYNC, as its key does it. Off: the tempo it held stays until xrr_glide_to. 0 = done */
void xrr_glide_free(int deck);                   /* the slider counts again as it stands, at once: for a deck that is not heard */
#endif
