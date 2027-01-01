/* pre_rules.c -- ExtendRR: Set Preflight, the rules. What counts as what is decided here and nowhere else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One line for each fault, the worst first: the list on the page has this order.
 *   PL_STOP   the stick itself is not fit                      -> DO NOT USE
 *   PL_SONG   this song does not play, or not to its end       -> WARNINGS; DO NOT USE once it is too many of them (MANY_*)
 *   PL_WARN   it plays, but look at it before the set          -> WARNINGS
 *   PL_NOTE   good to know                                     -> READY all the same
 * The speeds are those of Full check (fullcheck/fc_stick.c): four WAV decks need 0.8 MB/s, and a load should not take for ever.
 */
#include <stdio.h>
#include <string.h>
#include "preflight.h"

#define MANY_OF     10                           /* one song in so many ... */
#define MANY_LEAST  3                            /* ... and at least so many; or all there are */
#define SLOW        30                           /* MB/s x 10 */
#define VERY_SLOW   10
#define PAUSE_MS    700                          /* 64 KB took that long: the decks have a few seconds in store, but not for many of these */
#define BPM_LEAST   4000                         /* x 100 */
#define BPM_MOST    25000
#define BPM_OFF     50                           /* the list and the grid may differ by 1/50 */

const pre_rule pre_rules[PR_N] = {
    [PR_READ_ERROR]   = { PL_STOP, "read-error",   "The stick has read errors", "Use another stick", "Parts of the stick cannot be read. Copy your music to another stick." },
    [PR_NO_ANSWER]    = { PL_STOP, "no-answer",    "The stick does not answer", "Insert it again", "Remove the stick and insert it again. If this happens twice, use another stick." },
    [PR_VERY_SLOW]    = { PL_STOP, "very-slow",    "The stick is too slow", "Use another stick", "Songs can stop during playback. Use another stick." },
    [PR_MANY]         = { PL_STOP, "many",         "Too many songs do not play", "Export them again", "One song in ten, or more. Export the songs again with rekordbox." },
    [PR_SLOW]         = { PL_WARN, "slow",         "The stick is slow", "Load your songs early", "The stick is fast enough to play, but songs load slowly." },
    [PR_PAUSES]       = { PL_WARN, "pauses",       "The stick makes long pauses", "Load songs early", "Reading paused for a moment. The stick can be old or worn." },
    [PR_MISSING]      = { PL_SONG, "missing",      "Not on the stick", "Export it again", "Export this song again with rekordbox." },
    [PR_NOT_OPENED]   = { PL_SONG, "not-opened",   "The file cannot be opened", "Export it again", "Export this song again with rekordbox." },
    [PR_EMPTY]        = { PL_SONG, "empty",        "The file is empty", "Export it again", "Export this song again with rekordbox." },
    [PR_DAMAGED]      = { PL_SONG, "damaged",      "The file is damaged", "Export it again", "Try the song on the computer. If it plays there, export it again." },
    [PR_CUT]          = { PL_SONG, "cut",          "The file is incomplete", "Export it again", "The music stops before the end. Export it again with rekordbox." },
    [PR_KIND]         = { PL_SONG, "kind",         "This player cannot play it", "Convert it to MP3", "The player plays MP3, AAC, WAV and AIFF. WAV and AIFF: 44.1 or 48 kHz, 16 or 24 bit." },
    [PR_FLAC_OFF]     = { PL_SONG, "flac-off",     "FLAC is off", "MENU > Browse and songs > FLAC", "To play it, switch on MENU > Browse and songs > FLAC." },
    [PR_NOT_ANALYSED] = { PL_WARN, "not-analysed", "Not analysed", "Analyse and export it again", "No waveform and no beat grid. Analyse it in rekordbox, then export it again." },
    [PR_ANLZ_BAD]     = { PL_WARN, "analysis",     "The analysis is damaged", "Export it again", "Waveform, beat grid or cues can be missing. Export it again with rekordbox." },
    [PR_NO_GRID]      = { PL_WARN, "no-grid",      "No beat grid", "Analyse and export it again", "SYNC, QUANTIZE and beat loops need a beat grid. Analyse the song in rekordbox." },
    [PR_BPM]          = { PL_WARN, "bpm",          "The BPM looks wrong", "Check its beat grid", "Check the beat grid in rekordbox." },
    [PR_CUE_END]      = { PL_WARN, "cue-end",      "A cue is after the end", "Check its cues", "The file can be another version of the song. Check the cues in rekordbox." },
    [PR_LOOP_END]     = { PL_WARN, "loop-end",     "A loop goes past the end", "Check its loops", "The file can be another version of the song. Check the loops in rekordbox." },
    [PR_NO_KEY]       = { PL_NOTE, "no-key",       "No key", "Analyse it for matches", "No key, so no matches for this song. rekordbox finds the key during analysis." },
    [PR_TWICE]        = { PL_NOTE, "twice",        "The song is there twice", "Fine if intended", "Same title, artist and length. This does no harm." },
};
const char *const pre_word[3] = { "READY", "WARNINGS", "DO NOT USE" };

void pre_line(const struct pre_hit *h, char *o, size_t n)     /* "Song, Artist: The file is cut off, it ends at about 2:10 of 5:04. Export it again" */
{
    const pre_rule *r = &pre_rules[h->rule]; char why[sizeof h->why]; int it;
    snprintf(why, sizeof why, "%s", h->why); it = !strncmp(why, "It ", 3) || !strncmp(why, "Its ", 4) || !strncmp(why, "The ", 4);
    if (it) why[0] = (char)(why[0] + 32);
    if (h->nr) snprintf(o, n, "%s%s%s: %s%s%s. %s", h->title[0] ? h->title : "(no title)", h->artist[0] ? ", " : "", h->artist, r->what, why[0] ? ", " : "", why, r->todo);
    else snprintf(o, n, "%s%s%s. %s", r->what, why[0] ? ", " : "", why, r->todo);
}
int pre_verdict(const uint32_t by[PR_N])
{
    int word = PW_READY;
    for (int i = 0; i < PR_N; i++) {
        if (!by[i]) continue;
        if (pre_rules[i].level == PL_STOP) return PW_DO_NOT;
        if (pre_rules[i].level != PL_NOTE) word = PW_WARNINGS;
    }
    return word;
}
int pre_many(uint32_t dead, uint32_t looked) { return dead && (dead == looked || (dead >= MANY_LEAST && dead * (uint64_t)MANY_OF >= looked)); }
int pre_speed(int mb10, int worst_ms) { return mb10 <= 0 ? PR_N : mb10 < VERY_SLOW ? PR_VERY_SLOW : mb10 < SLOW ? PR_SLOW : worst_ms > PAUSE_MS ? PR_PAUSES : PR_N; }
int pre_bpm(uint32_t x, uint32_t lo, uint32_t hi, char *why, size_t n)
{
    if (!x && !lo) return 0;                     /* that is a song without a grid, which has a line of its own */
    if (!x) { snprintf(why, n, "The list has no BPM, the grid %u.%02u", lo / 100, lo % 100); return 1; }
    if (x < BPM_LEAST || x > BPM_MOST) { snprintf(why, n, "It says %u.%02u", x / 100, x % 100); return 1; }
    if (!lo || (x + x / BPM_OFF >= lo && x <= hi + hi / BPM_OFF)) return 0;
    snprintf(why, n, "The list says %u.%02u, the grid %u.%02u", x / 100, x % 100, (x < lo ? lo : hi) / 100, (x < lo ? lo : hi) % 100);
    return 1;
}
