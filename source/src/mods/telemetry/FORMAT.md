# The DJ Telemetry file, version 1

Copyright (C) 2026 Johan Li and contributors. License: GPL-3.0-or-later (see LICENSE).

One file is one session, up to the moment of Save: `ExtendRR_LOG/session-N.rrt` on the stick with the mods. A session
begins when `telemetry = on` first takes effect after the player was switched on, and ends when the player is switched
off. The file holds song names and file names, so treat it like a diary. Nothing sends it anywhere.

All numbers are little-endian. Times are milliseconds since the session began: the player's clock is wrong, so there is
no date in the file.

Saving twice gives two files with the same session id. The longer one has everything the shorter one has, unless
records were thinned out in between. `session-N.tmp` is a file whose writing was cut off, for example because the stick
was pulled; the reader can still open what is there.

## Chunks

The file is a row of chunks. Each one can be checked by itself, so damage costs that chunk only.

| Bytes | What |
|---|---|
| 4 | name: `RRT1`, `SONG`, `EVTS` or `DONE` |
| 4 | n, length of the content |
| n | content |
| 4 | CRC-32 of name, length and content (the usual one, `zlib.crc32`) |

1. `RRT1`, always first. In Python: `struct.unpack_from("<HHIIIIIHH", content)`, 28 bytes:
   format version (1), record size (8), session id (random), length of the session in ms, number of records, number of
   songs, keys lost because they came too fast, times records were thinned out, 1 if recording ended because the memory
   was full. Then the versions of the mod and the firmware as text, to the end of the chunk.
2. `SONG`, one for each song, or two if something about it was found out later: the later one counts.
3. `EVTS`, at most 512 records each, in order of time.
4. `DONE`, always last, empty. Not there: the file was cut short, and what is there still counts.

A reader skips chunks and record kinds it does not know. A new version number means that a known one changed.

## A song

number (u16, from 1), stick (u8, 1 or 2), key (u8, 0 = unknown, 1 to 12 = 1A to 12A, 13 to 24 = 1B to 12B), BPM x 100
without the tempo slider (u16, 0 = unknown), number of phrases (u16, at most 64), length in ms (u32), rekordbox's track
number (u32), checksum of the file name (u32, FNV-1a, the same as in the song history), then for each phrase 4 bytes
(start in ms, 24 bits; kind, 8 bits), then title, artist and file, each a length (u8) and UTF-8 text.

The same song loaded twice has the same number. After 512 different songs the number is 65535 and the song has no
entry. Phrase kinds: 1 intro, 2 up, 3 down, 4 verse, 5 bridge, 6 chorus, 7 outro.

## A record: 8 bytes

| Bytes | What |
|---|---|
| 4 | time in ms |
| 1 | kind (low 5 bits) and deck (high 3 bits: 0 none, 1, 2; 3 and up are kept free for decks of the mod's own) |
| 3 | value, 24 bits; called a (lowest byte), b, c below, or ab for the lower two |

| Kind | Value | Written when |
|---|---|---|
| 1 KEY | ab = key number, c = channel x 16 + action (0 press, 1 long, 2 release, 3 release after long) | every press and release |
| 2 KNOB | a = which, bc = position x 1000 (0 to 1000) | it moved 1/64 of its way, at most 10 a second, and where it came to rest; 0 and 1000 always |
| 3 LOAD | ab = song number, 0 = deck empty | the deck's song changed |
| 4 STATE | bits: 0 playing, 1 loop, 2 slip, 3 sync, 4 master, 5 master tempo, 6 quantize, 8 and 9 tempo range (0 to 3: 6, 10, 16 %, WIDE) | one of them changed |
| 5 PLACE | place in the song in ms | every 5 s while playing, after each start, stop and jump, and about 60 ms after a key of that deck |
| 6 JUMP | place it jumped away from, in ms; the next PLACE says where to | cue, hot cue, beat jump, search; not the way round a loop |
| 7 TEMPO | BPM x 100 as heard | it changed by 0.02 or more, at most 4 a second |
| 8 BEAT | ab = how far deck 2 is ahead of deck 1, in 1/1000 beat, -500 to 500, signed; c bit 0 = it is reliable: neither deck loops, slips or jumps | every second while both decks play and both songs have a beat grid |
| 9 LOOP | length in ms | a loop began or its length changed; its end is in STATE |
| 10 TURN | ab = steps, signed; c = 0 jog, 1 jog with the top touched, 2 browse knob | the sum of up to 250 ms |
| 11 COLOR FX | a = which (0 off, 1 filter, 2 noise, 3 dub echo, 4 pitch), b = bank of the mod's own effects + 1, 0 = the player's own | it changed |
| 12 BEAT FX | a = which, by the player's number, 0 = unknown; b = 1 if on | it changed |
| 13 CURVES | bits 0 to 3 channel fader curve, 4 to 7 cross fader curve, 8 and 9 side of deck 1, 12 and 13 side of deck 2 | it changed |
| 14 NOTE | a = what, bc = a number: 1 thinned out up to this time (which pass), 2 memory full, 3 keys lost (how many), 4 saved, 5 switched off, 6 switched on | |
| 15 RATE | ab = tempo in 1/100 %, signed | it changed by 0.02 or more, at most 4 a second |

Knobs of a deck: 1 fader, 2 TRIM, 3 HI, 4 MID, 5 LOW, 6 COLOR. Without a deck: 7 cross fader, 8 LEVEL/DEPTH, 9 AUX,
10 headphone level, 11 headphone mix, 12 master level, 13 mic HI, 14 mic LOW. Knobs 1 to 7 are what the sound engine
has, and are written once at the start of a session. Knobs 8 to 14 are known only from their key, so they appear when
they are first moved.

Keys are recorded before anything of ours looks at them. A key that our menu or one of our views kept for itself is
in the file as well, although the player never got it. Keys without a name in the reader stay visible as numbers.
The deck of a KEY is the side of the player it is on.

## What is exact, and what is thinned out

3 MB of records (393,216) and 128 KB of songs are taken once. When fewer than 2 % are free, records make room:

1. three times every second PLACE and BEAT goes, except a PLACE within 150 ms after a key, load, state, jump or loop;
2. then three times two TURN records in a row of the same deck and the same sort become one with the sum of both.

Each time a NOTE says up to when. If that is not enough any more, recording ends and the last record says so.

KEY is never thinned out. Each press and release has the millisecond in which the player's key thread brought it, and
they are in the order in which they came. If more than 512 come within one round of the recorder (50 ms, 250 ms when
nothing happens), the rest is lost, counted, and a NOTE says so.

## Playing it back through the emulator: what is missing

The keys are complete, so a session can become a test. These things are not in the file, or not exactly:

- Knobs 8 to 14 at the start: unknown until they are first moved.
- Knobs and faders in between: steps of 1/64 at most ten times a second, not every number the hardware sent.
- Jog wheels: the sum of up to 250 ms, longer after thinning. Not each step with its own time.
- The tempo slider: RATE says what the deck made of it, not where the slider stood. With SYNC on these are different.
- What was on the screen at the start (browser, menu, which list, which line), the pad mode, and whether SHIFT was held.
- What was on the sticks: only name, track number and checksum of the songs that were loaded.
- The player's own settings, and the settings in ExtendRR.txt. The versions of mod and firmware are in the file.
- If DJ Telemetry was switched on later than the player: everything before.

## In Python

`source/tools/telemetry/read_session.py` reads it, with nothing but Python. With numpy, for one `EVTS` content:

    import numpy as np
    r = np.frombuffer(evts, "<u4").reshape(-1, 2)
    ms, kind, deck, value = r[:, 0], r[:, 1] & 31, r[:, 1] >> 5 & 7, r[:, 1] >> 8
