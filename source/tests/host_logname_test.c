/* host_logname_test.c -- ExtendRR: src/core/logname.c on this computer: no name of a song gets into a log.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "../src/core/logname.h"

static int checks, fails; static char t[800];
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL %s: %s\n", what, t); } } while (0)
static const char *of(const char *s) { memset(t, 0, sizeof t); snprintf(t, sizeof t, "%s", s); xrr_log_without_names(t); return t; }
static int has(const char *s) { return strstr(t, s) != NULL; }
int main(void)
{
    static const char *const SECRET[] = { "Some", "Artist", "Track", "Don't", "Album", "House" };
    static const char *const LINE[] = {
        "LOAD .mp3 source 0 rc=0 reader vptr 0x3a7320: /media/usb1/Contents/Some Artist/Album/Track (Don't).mp3",
        "FLAC_LOAD ok 44100 Hz 2 ch -> 44100 Hz, 1 frames, 45 ms: /media/usb2/sda1/Contents/Some Artist/Track.x.flac",
        "FLAC_LOAD failed rc=1 (not a FLAC): /media/usb2/Contents/Some Artist/Track that was too long for the li",
        "WAVE deck=1 3-band loaded: 62730 entries, norm 236, 44 ms, from the export's analysis path (/media/usb1/sda/Contents/Some Artist/Track.WAV)",
        "BROWSE_ID deck=1 device kind 3 track id 4 -> /media/usb2 MATCH (library '/Contents/Some Artist/Don't Track.mp3', deck plays '/media/usb2/Contents/Some Artist/Don't Track.mp3')",
        "BROWSE_ID deck=1 device kind 3 track id 4: not in any parsed library (deck plays '/media/usb2/Contents/Some Artist/Track.mp3')",
        "BROWSE_DB   sample id=1 bpm=126.00 key='8A' 500s rating=0 color=0 rate=44100 kbps=1411 title='Don't' artist='Some' album='Album' art='/PIONEER/Artwork/1.jpg' path='/Contents/Some/Track.mp3'",
        "BRW_VIEW level=2 src=2 cat=1 n=5 cur=1 'Some Don't Track'", "BRW_VIEW level=2 src=2 cat=1 n=5 cur=1 'Some Track without its en",
        "BRW_LOAD deck=1 USB2 track id 4 'Some 'Don't' Track': asked the player (rc=1)", "BRW_GALAXY back in the list, cur=6 'Track'", "BRW_FIND in 'House': 12 songs",
        "BRW_MIX 200 of 7393 songs listed, genre 'House', the first for: SAME KEY, 101 ms", "MOVIE a film /media/usb1/ExtendRR_CLIPS/Some Album.rrmovie",
        "SETLIST 5:42 Some Artist - Don't Track [125.5 BPM, 9A]", "SETLIST 1:05:42 Some Artist - Track [House] [9A]", "SETLIST 0:00 Track [Some Album]", "SETLIST 0:00 Some Artist - Track that was too long [12",
        "PLAYLISTS 'Some House' made", "PLAYLISTS one is 'Don't House' now" };
    for (unsigned i = 0; i < sizeof LINE / sizeof *LINE; i++) {
        int clean = 1; of(LINE[i]);
        for (unsigned k = 0; k < sizeof SECRET / sizeof *SECRET; k++) clean &= !has(SECRET[k]);
        CHECK(clean && has("~") && strlen(t) <= strlen(LINE[i]), "N1 no part of a name is left, the line is not longer");
    }
    of(LINE[0]); CHECK(has(": /media/usb1/~") && has(".mp3") && has("rc=0"), "N2 the stick and the kind of file stay");
    char a[800], b[800]; snprintf(a, sizeof a, "%s", of("LOAD .mp3: /media/usb1/Contents/A/Track.mp3")); snprintf(b, sizeof b, "%s", of("WAVE no analysis for /media/usb1/Contents/A/Track.mp3"));
    CHECK(!strcmp(strstr(a, "/media/"), strstr(b, "/media/")), "N3 the same song has the same code"); of("LOAD .mp3: /media/usb1/Contents/A/Truck.mp3"); CHECK(strcmp(a, t), "N4 another song another one");
    of(LINE[6]); CHECK(has("key='8A'") && has("bpm=126.00"), "N5 key and BPM stay"); of(LINE[12]); CHECK(has("SAME KEY, 101 ms"), "N6 why it fits stays");
    of("SETLIST 5:42 Some Artist - Track [125.5 BPM, 9A]"); CHECK(!strncmp(t, "SETLIST 5:42 ~", 14) && !strcmp(t + 20, " [125.5 BPM, 9A]"), "N10 a set list keeps its times, BPM and keys");
    static const char *const SAME[] = { "SETLIST end of the recording: 12 tracks", "SETLIST on", "PLAYLISTS one deleted: 3 songs of it", "FLAC on: .flac plays through the WAV path with our decoder (dr_flac 0.12)", "SAVELOG wrote /media/usb1/ExtendRR_LOG/0001.txt", "CPU_T tid 3059 'PcmReader' 19.3 % [brw] cpu1", "BRW_MIX for deck 2: key '8A' (18), BPM 129.58",
        "INSTANT_SAMPLE sample1.wav: 500 ms, mono, 43 KB", "MENU_FB1 before: id='DISP3 BG' smem=460800", "BROWSE_DB /media/usb1/PIONEER/rekordbox/export.pdb: 800 songs", "", "/media/", "BRW_VIEW " };
    for (unsigned i = 0; i < sizeof SAME / sizeof *SAME; i++) CHECK(!strcmp(of(SAME[i]), SAME[i]), "N7 a line without a name stays as it is");
    snprintf(a, sizeof a, "%s", of(LINE[4])); CHECK(!strcmp(of(a), a), "N8 a second time changes nothing");
    xrr_log_names_stay(1); CHECK(!strcmp(of(LINE[0]), LINE[0]), "N9 log_names = on: as it is");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
