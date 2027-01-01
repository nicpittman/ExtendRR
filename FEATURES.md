# ExtendRR features and settings

Every feature: what it is for, its buttons, its settings. At the end: [installing in detail](#install-each-time-you-power-on) and [what to do when something is wrong](#troubleshooting). What ExtendRR is: [README](README.md).
In ExtendRR Studio both are one manual, with search.

---

## The features in detail

You do not have to read all of this. Play as usual, and try one new thing at a time.

**Start with these:**

| Try | How |
|---|---|
| [Menu](#menu) | **MENU**. Its first page has what you change during a set |
| [Song list](#extendrr-song-list) | **BROWSE**. Hold it to search. BEST MATCHES shows what fits the playing song |
| [CDJ View](#cdj-view) | Open from power-on. TURN zooms, PUSH changes the layout |
| [FX page](#fx-page) | Hold both **BEAT** buttons. The pads play the effects |
| [Color FX banks](#color-fx-12-new-effects-in-4-banks) | Hold a **COLOR FX** button for a second |
| [Slip and reverse](#slip-mode-reverse-and-vinyl-brake) | **SHIFT + MEMORY** and **SHIFT + DELETE** |
| [Song rescue](#song-rescue) | On by default. When the small disk beside a song is full, its stick can come out |
| [Set list](#set-list-and-dj-set-timer) | Record your set, and the list of songs is saved beside it |

**Lost?** **Hold SHIFT** to see what the buttons do. **SHIFT + BACK** closes any ExtendRR screen.

> **PANIC BUTTON: hold both SHIFT buttons for half a second.** All mods are off at once. Decks 1 and 2 play on. Decks 3 and 4 and the Groovebox stop. Hold them again to switch ExtendRR back on.

**How to read this page**

- **TURN** and **PUSH** mean the browse knob. **HOLD** is about half a second, for a few buttons up to a second.
- A change in the menu lasts until power off. To keep it, write it in [`ExtendRR.txt`](#settings-extendrrtxt) or save a [profile](#profiles).
- **The ExtendRR stick** is the stick with `ExtendRR.txt`. Your own files go beside that file. ExtendRR saves its files there too, in `ExtendRR_LOG`.
- **Experimental**: little tested on a real player, or it still changes. Try it at home first.
- What has run on a real player, and what still waits for its first run: [TESTING.md](TESTING.md).

**Find it by what you want to do**

- **Load and find:** [Song list](#extendrr-song-list) · [FLAC](#flac) · [Where songs start](#songs-start-at-experimental) · [Trim helper](#trim-helper-experimental) · [Fast load](#fast-load-experimental) · [Check a stick](#set-preflight-experimental) · [Notes on songs](#track-memory-experimental) · [Sticks without rekordbox](#open-library-experimental) · [Key names](#key-notation) · [Set list and timer](#set-list-and-dj-set-timer)
- **Mix:** [Slip, reverse, brake](#slip-mode-reverse-and-vinyl-brake) · [Beat jump](#beat-jump-pages-3-and-4) · [Tempo ranges](#your-own-tempo-ranges) · [Tempo glide](#tempo-glide-experimental) · [Launch on the bar](#launch-on-the-bar-experimental) · [Jog adjust](#jog-adjust-experimental) · [Gate cue](#gate-cue-and-hot-cue-protect-experimental) · [Channel EQ](#channel-eq-like-a-djm-600) · [Light Master Tempo](#light-master-tempo-experimental) · [Radio and Automix](#radio-and-automix-experimental)
- **Effects:** [FX page](#fx-page) · [8 Beat FX](#all-8-beat-fx) · [Free time](#free-beat-fx-time) · [Pairs](#fx-chains) · [Snapshots](#snapshots-the-current-effects-on-a-pad) · [Buttons](#buttons-what-the-effect-buttons-play) · [Backspin](#backspin-and-rev-roll) · [Color FX](#color-fx-12-new-effects-in-4-banks) · [PARAMETER](#parameter-the-aux-knob) · [FX EQ](#fx-eq-eq-the-effects-not-the-music) · [Noise riser](#noise-riser-on-mic-eq-hi-experimental) · [MIC or AUX](#beat-fx-on-mic-or-aux)
- **Stems, samples, drums:** [Stems](#stems) · [Sample pad and loops](#sample-pad-experimental) · [Instant Sample](#instant-sample-experimental) · [Groovebox](#groovebox-experimental) · [Pad lights](#pad-light-show-experimental)
- **More decks:** [Deck 3](#deck-3-a-third-song-experimental) · [Deck 4](#deck-4-a-fourth-song-experimental)
- **Screen:** [ExtendRR or stock](#what-the-player-shows) · [CDJ View](#cdj-view) · [VJ View](#vj-view) · [Waveforms](#3-band-waveforms) · [Playhead](#playhead-to-the-left) · [Bar numbers](#bar-numbers) · [Page lights](#page-lights) · [Screen saver](#screen-saver) · [Splash screen](#splash-screen)
- **Safety:** [Song rescue](#song-rescue) · [Warnings](#warnings-experimental) · [TEMPO slider lock](#tempo-slider-lock-experimental) · [Safety net](#safety-net-experimental)
- **Fun:** [Arcade](#rr-arcade) · [Movies](#movies-experimental) · [Rickroll](#rickroll-experimental) · [Beatmatching](#beatmatching-practice-experimental) · [Demo](#demo-experimental)
- **Menu and help:** [Menu](#menu) · [Profiles](#profiles) · [Guide](#guide-on-the-player) · [SHIFT](#shift) · [Tips](#tips) · [Screenshots](#screenshots) · [Leave features out](#leaving-features-out) · [All settings](#settings-extendrrtxt)
- **Tests and logs:** [Tests](docs/TESTS-AND-LOGS.md#tests) · [Performance](docs/TESTS-AND-LOGS.md#performance) · [DJ Telemetry](docs/TESTS-AND-LOGS.md#dj-telemetry) · [Files](docs/TESTS-AND-LOGS.md#file-browser)

## What's inside

| Feature | How you use it |
|---|---|
| **All 8 Beat FX**: Echo, Delay, Reverb, Flanger, Trans, Roll, Spiral, Pitch | Hold both BEAT buttons, then TURN and PUSH |
| **Beat FX banks**: other effects on ECHO, REVERB and FLANGER | Menu > Beat FX |
| **Free Beat FX time**, to the millisecond | SHIFT + turn LEVEL/DEPTH |
| **Backspin and Rev Roll** | Menu > FX and EQ > Backspin or Rev Roll |
| **FX page**: the pads play the effects, up to three at once | SHIFT + a COLOR FX button, or hold both BEAT buttons |
| **12 new Color FX** in **4 banks** | Hold a Color FX button for 1 s |
| **PARAMETER knob** for Color FX | The AUX knob, with the AUX gain switch OFF |
| **FX EQ**: EQ only the effects | The mic EQ HI / LOW knobs, with the MIC switch OFF |
| **Snapshots**: save the current effects and loop on a pad | FX page, SNAPSHOTS: press a pad that says KEEP |
| **Noise riser** (experimental), on the master | MIC EQ HI, with MIC OFF, Beat FX on MASTER and Menu > FX and EQ > EQ and knobs > **Mic EQ knobs** on RISER |
| **Slip mode** | SHIFT + MEMORY |
| **Reverse and slip reverse** | SHIFT + DELETE |
| **Vinyl brake and spin-up** | SHIFT + AUX knob, per deck |
| **3-band waveforms** | Menu > Screen > Waveform colour |
| **Playhead to the left**: more of the song ahead | On by default; menu > Screen > ExtendRR or STOCK > Playhead |
| **Beat jump pages 3 and 4**: 16, 32, 64 or 128 beats | Press BEAT JUMP again on page 2 |
| **Stems**: mute vocals, melody or drums | Press BEAT LOOP on a deck with stems, then the pads |
| **EQ and knobs**: see what the EQ does, up to +12 dB, or LOW only for the sub | Menu > FX and EQ > EQ and knobs |
| **Beat FX on MIC or AUX** | SHIFT + the Beat FX channel switch |
| **FLAC playback** | Load FLAC files as usual |
| **Key notation**: Camelot, classic, Open Key | Menu > Screen > Key names |
| **Menu**: all settings | MENU |
| **Player settings**: the stock UTILITY settings | hold MENU |
| **Screenshots** | Menu > Advanced > Screenshot |
| **Another screen**: STOCK, CDJ View, VJ View | Hold SHIFT and turn the browse knob, then let go |
| **What does SHIFT do?** | hold SHIFT |
| **[Decks 3 and 4](README.md#decks-3-and-4-experimental)** (experimental) | PUSH on a song in the ExtendRR song list, then LOAD DECK 3. For Deck 4: Menu > Number of decks: 4 |
| **Groovebox** (experimental): drums and chords over the song, in its beat and key | hold SLIP LOOP, with Menu > Pads, stems and cues > Groovebox |
| **Splash screen**: the ExtendRR name, then your view | Automatic after loading, about 5 s. Any button ends it. `splash` |

---

## Load and find

### ExtendRR song list

All songs of both sticks in one list, with search, sort, filters and the songs that fit the playing one. It only reads your rekordbox library.

| Press | What it does |
|---|---|
| **BROWSE** | opens and closes the list. **SHIFT + BROWSE**: the stock list |
| **TURN**, **PUSH** | moves, opens a folder. On a song PUSH asks: LOAD DECK 1, 2, 3 or 4, with a free deck chosen. While both decks play it starts on PREVIEW, until you have used Deck 3 or 4 once. With **Number of decks: 2** it loads on the stopped deck, and asks only if both are free |
| **LOAD 1**, **LOAD 2** | loads on that deck. A playing deck refuses, as set with Load lock |
| **SHIFT + LOAD 1** or **2** | loads on [Deck 3](#deck-3-a-third-song-experimental), or on Deck 4 with 4 decks |
| **SHIFT + PUSH** | loads and returns to the decks |
| **TRACK >**, **TRACK <** on a deck | the next or previous song of the same list. TRACK < first returns to the start of the song |
| hold **BROWSE** | **Search**: TURN to a letter, PUSH. BACK deletes a letter. SONGS, left of the A, opens the results. It searches title, artist, album, label and comment. In a playlist, folder, genre, TAG LIST or UP NEXT it searches only there; ALL USB1 searches the stick |
| **SHIFT + TURN** | **Sort**: another order with each step. Fully left: the original order. In TAG LIST, UP NEXT and your own playlists it moves the song |
| **HOLD PUSH**, then TURN | **Jump** to the next letter, BPM, key or month. In a playlist: by pages |
| **HOLD TRACK MARK** | **Filters** above the songs: matching key, similar BPM, same genre, not played. PUSH: on or off. BACK, then BACK again: all songs. With the song map off, TRACK MARK alone does this |
| **TRACK MARK** | the [song map](#song-map) |
| **MENU** | the list menu: sort, search, jump, more like it, fewer songs, preview, playlists, favourite, UP NEXT, the stock list. **BEAT <** and **BEAT >** on *Sort by* change the order. **HOLD MENU**: the main menu |
| **INFO** | the song's details beside the list. Again: over the whole list. Again: closed. IN names its playlists |
| hold **CUE/LOOP CALL >** | **Preview** in the headphones only, from the first chorus. TURN: 8 bars forward or back. Let go: it stops. Turn MIXING away from MASTER |
| **TAG TRACK**, **HOLD TAG TRACK** | adds or removes the song in TAG LIST, or in UP NEXT. On a playlist, artist or genre: all its songs |
| **TAG LIST**, **HOLD TAG LIST** | opens TAG LIST, or UP NEXT, from any screen |
| **USB 1**, **USB 2** | the list of that stick |
| **BACK**, hold **BACK** | one level up, or the opening page |

**What is in the list**

- **The opening page** has your sticks, and above them BEST MATCHES, SONGS WITH STEMS, THIS SESSION, MY PLAYLISTS, IN MEMORY and your favourites (up to 24, with MENU, Favourite).
- **BEST MATCHES**: up to 200 songs that fit the playing song, best first. KEY in a solid block is the same key, outlined is related. TEMPO is the change it needs. WHY says the reason, for example CLOSE IN A SET or KEY + BPM. For another deck: turn up once more at the first song, to **DECK**, and PUSH.
- **HISTORY**: songs played for 20 seconds with the fader up, newest first, until power off. Then the stock history lists of the stick.
- **UP NEXT**: up to 99 songs in the order you want. A song leaves it when it was played. Empty after power off. NEXT marks the song that is loaded next.
- **TAG LIST**: up to 500 songs from both sticks. It is saved on the ExtendRR stick (`ExtendRR_LOG/taglist.txt`, a copy in `taglist-copy.txt`) and stays after power off. MENU has **Clear TAG LIST**.
- **Your own playlists**: MENU, *Add to playlist* or *Make a playlist of it*. Up to 16 with 500 songs each, 1500 in all, saved in `ExtendRR_LOG/playlists.txt`, and for the computer as `ExtendRR_LOG/playlists/<NAME>.m3u8`. Favourites are in `ExtendRR_LOG/favourites.txt`.
- **Fewer songs** (in MENU) keeps the songs like this one: the same key, BPM (3 up and down), artist, genre, rating or date, by the sorted column. A second time it adds those of the whole stick. BACK or *Show again*: all songs.

**Signs:** a green key fits the playing song. A grey row with a tick: played. Grey with OUT: its stick is not in. Teal bars: it has stems.

#### Song map

All your songs on one page, in rows. Left is slower, right is faster. White names fit in key and tempo, green numbers are the five best next songs.

| Press | On the map |
|---|---|
| **TRACK MARK** | from the list to the map, and back. It shows the playlist, folder, artist or stick you were on |
| **BROWSE**, **TAG LIST**, **INFO**, **MENU** | arrange by folder, key, playlist, genre. The button that is lit does its usual job |
| **TURN**, **SHIFT + TURN** | left and right, up and down. Turn slowly for the next song, fast to go far |
| **PUSH**, **BACK** | closer, wider. When every song shows its name, PUSH loads it. **HOLD BACK**: the widest at once |
| **BEAT >**, **BEAT <** | the next best song, and back |
| **LOAD 1**, **LOAD 2** | loads at once |

MENU with GENRE lit has Look, Knob, Arrange by SOUND, Colour and Choose lists. The looks from before (`galaxy = stars`, `islands`, `names`) differ in two buttons:
**HOLD PUSH** goes nearer (TURN with PUSH held: up and down), and **HOLD TRACK MARK** chooses the groups FOLDERS, HARMONIC, SOUND, SETS or GENRE. PUSH asks for the deck.

**Good to know**

- Only in the stock list: the tag list of the stick, HOT CUE BANK, rekordbox link, the CUE/LOOP list, changing a rating, and folders of a stick without a rekordbox library.
- BEST MATCHES needs keys, BPM and genres from rekordbox. With Master Tempo off it uses the key you will hear: `~8A` sounds like 8A.
- Cyrillic, Greek and Japanese letters show as `?`. The map needs 80 MB of free memory; `ExtendRR_LOG/songmap.txt` only says that you have seen its hint.
- With `screen_keys = stock`, SHIFT + TAG TRACK in the stock list adds to UP NEXT. TRY AGAIN: the list was still moving.

**Menu:** Menu > Browse and songs, with **Song list** (ExtendRR or STOCK), **Preview**, **Tag list**, **Song map**, **Map knob** and **List layout** (Show contents, Middle column, Last column, the decks below the list).

### FLAC

FLAC files play like any other song, from the rekordbox library or from folders: 16 and 24 bit, mono or stereo, 44.1 to 192 kHz. Above 48 kHz they are converted.

- A folder does not list a FLAC file? Remove the stick and insert it again.
- **Show file type** puts `[FLAC]` beside the title of a FLAC song on every deck. Off by default.
- **Fast start on 3/4** starts a FLAC on Deck 3 or 4 before all of it is loaded. Off by default. Leave it off for a set.

**Menu:** Menu > Browse and songs > FLAC. Menu > Screen > CDJ View > Show file type. Menu > Decks > Extra decks > Fast start on 3/4.

### Songs start at (experimental)

Choose where a song waits after LOAD, on every deck.

| Value | The song waits at |
|---|---|
| **STOCK** (default) | 0:00, or where the stock AUTO CUE sets it |
| **FIRST BEAT** | the first beat of the beat grid once there is sound |
| **FIRST BAR** | beat 1 of its first bar |

- With **Auto cue level** on MEMORY a memory cue has priority, and so has a cue that you load with the song.
- A vocal before the first beat loses its start. Set a memory cue there.
- Without a beat close to its first sound, the song waits at that sound. A playing deck plays the new song at once, as before.

**Menu:** Menu > Loading > Songs start at. It counts from the next load.

### Trim helper (experimental)

Makes the next song as loud as the playing one.

- **SHOW** (default): when the next song is 3 dB or more too loud or too quiet, the last line of CDJ View says so, for example `TRIM -4 DB`. Turn TRIM of that deck until it shows `TRIM OK`. Smaller differences only show while you turn the knob.
- **AUTO**: corrects each song by -6 to +4 dB after loading, never while the room hears the deck. TRIM works on top of it, and headphones and recording have it too.
- It works from the rekordbox waveform, so trust your ears. A song without analysis gets no correction.

**Menu:** Menu > Loading > Trim helper.

### Fast load (experimental)

Decks 1 and 2 load songs with saved hot cues faster. Off by default.

A song without hot cues loads about as before. A playing deck has priority, so a load can take its usual time.

**Menu:** Menu > Decks > Fast load.

### Set Preflight (experimental)

Checks a stick or a playlist before the set. The result is **READY**, **WARNINGS** or **DO NOT USE**, with a list of problems, the worst first.

1. **Menu > Browse and songs > Set Preflight**. PUSH switches it on until power off.
2. Choose the stick or a playlist, and PUSH. A playlist takes seconds, a whole stick minutes.
3. **PUSH** on a line: what to do. *Save as text* saves the result in `ExtendRR_LOG`. **BACK** stops the check.

- It finds missing, damaged and duplicate songs, types that the player cannot play, no beat grid or key, an impossible BPM, cues after the end, and a slow stick.
- **DO NOT USE** is about the stick: read errors, very slow, or one song in ten does not play.
- Read-only. It pauses while a deck loads or plays from that stick. It does not listen to the whole sound of a file.

Permanent: `preflight = on`.

### Track Memory (experimental)

Your own notes for a song. They show for some seconds when it loads.

1. **Menu > Browse and songs > Track Memory**, with the song on a deck. PUSH switches it on until power off.
2. TURN to a line, PUSH to add it, PUSH again to remove it: a short note such as *Long intro*, a **rating**, a **suggested trim**.
3. **Vocal starts here** and **Mix out here** use the position of the deck. **Great with** uses the song on the other deck.
4. **Save on the stick**, and wait for *saved*. Unsaved notes are gone after power off.

- The notes are in `ExtendRR_NOTES.txt` on the ExtendRR stick, the version before in `ExtendRR_NOTES.old`. rekordbox files do not change.
- A song is known by title and artist, on any stick. With `warnings = off` the notes are only on the page.

Permanent: `track_memory = on`.

### Open Library (experimental)

For a stick without a rekordbox library. The player already lists and plays its songs from the **FOLDER** list. Open Library adds the 3-band waveform and a beat grid to look at,
and reads the title and artist from the file. Off by default. Try it at home first, not in a set.

- Load a song from the FOLDER list. It plays at once. CDJ View shows `MAKING WAVEFORM` with the percentage, then the whole waveform.
- It is made in the player's idle time and pauses while a deck loads or needs the stick, so a new song takes a while. The next time its waveform is there at once.
- **The beat grid is only shown, nothing follows it:** not SYNC, quantise, loops, Radio or Automix. CDJ View draws it in blue with `OUR GRID` and its tempo, VJ View with `OURS`. A question mark: we are not sure.
- About 4 songs in 10 get a grid. In a comparison on a computer with 1,993 songs that had a rekordbox grid, every beat line was within 30 ms in 94 of 100 of these. A live drummer, a changing tempo or a broken beat often gives none. The first beat of a bar is marked only where the song shows it clearly.
- **Beat grid range** (`grid_bpm_range`): a tempo outside it is doubled or halved until it fits. With 100-200 a song at 87 shows as 174, and hip-hop at 90 as 180. For slower music choose a lower range.
- The music stick is only read. The player itself saves its own waveform and cues on it, as without ExtendRR.
- Waveforms and grids are kept on the ExtendRR stick, in `ExtendRR_ANALYSIS`: about 27 KB for each minute, at most 1,000 songs, no song names. You can delete the folder. With ExtendRR and the music on one stick nothing is kept.

**What does not work**

- **Sticks:** exFAT, NTFS, APFS and Linux formats. The player cannot open them. The stick must be FAT32 or HFS+.
- **Formats without a waveform:** songs that are not 44.1 or 48 kHz, plain `.aac` files, and songs over 60 minutes. They play and show `NO WAVEFORM DATA`.
- **Files that the player cannot play:** WAV and AIFF with 8 or 32 bit, or 88.2 kHz and up, Apple Lossless, Ogg Vorbis, Opus and WMA.
- **Songs on a rekordbox stick** are left as they are, also those that were never analysed.
- There is no key and there are no sections. The ExtendRR song list, Preview, Radio, Automix, stems and Decks 3 and 4 still need a rekordbox library.

**Menu:** Menu > Browse and songs > Open Library.

Permanent: `open_library = on`. It also needs `browse = on`, which is the default.

### Key notation

Shows keys the way you know them, on every screen and for every rekordbox export: AS EXPORTED, CAMELOT (1A to 12B), CLASSIC (Abm, B, F#m) or OPEN KEY (1m to 12d).

Only the shown name changes, also for songs that are already loaded.

**Menu:** Menu > Screen > Key names. Permanent: `keys = camelot`.

### Set list and DJ set timer

Record your set, and ExtendRR saves the songs as text beside the recording: `PIONEER REC/REC001.txt` for `REC001.WAV`.

```
REC001.WAV, 1:02:31, 14 tracks

0:00 Artist - Title [126 BPM, 8A]
5:42 Another Artist - Another Title [125.5 BPM, 9A]
```

- A song counts after 20 seconds with its fader up. Its time is when you brought it in.
- Wait for `SET LIST` on the screen before you remove the stick. An existing text is never overwritten.
- SHIFT + TRACK MARK starts a new recording file, with its own list. Songs from folders show their file names.

The **DJ set timer** starts with your first song and shows in CDJ View. **ON** counts up. A number of minutes counts down, with `10 MIN` and `SET END` at the end. For a new set, switch it off for a few seconds.

**Menu:** Menu > Browse and songs > Set list (on by default). Menu > Screen > DJ set timer.

---

## Mix

### Slip mode, reverse and vinyl brake

With slip on, scratch or loop, let go, and the song continues where it would have been. The player had slip, reverse and brake all along, only no buttons for them.

| Press | What it does |
|---|---|
| **SHIFT + MEMORY** | **SLIP** on or off for that deck. The playhead turns yellow |
| **SHIFT + DELETE** | **Reverse** on or off. With SLIP on: hold it, up to 8 beats, then the song continues where it would have been |
| **SHIFT + AUX knob** | **Brake and start time** of that deck: left is instant (stock), centre about 0.3 s, right about 5.5 s |

| Row in Menu > Decks | Values |
|---|---|
| **Reverse button** | SLIP HOLD: as above. HOLD: only while you hold it. PRESS: on and off |
| **SLIP after load** | ON (default): SLIP stays on for the next song |
| **Brake mode** | TOUCH & RELEASE, TOUCH (only the stop), RELEASE (only the start) |
| **Brake deck 1**, **Brake deck 2** | 0 ms to 5.54 s |

- With SLIP on, the song starts again at full speed when you let go of the jog wheel, without a slow start. That is stock.
- Without SHIFT, MEMORY and DELETE are stock, and with SHIFT your memory cues are safe.

**Menu:** Menu > Decks > Slip and reverse switches all of it off.

### Beat jump pages 3 and 4

Longer jumps, on two more pages of the stock beat jump.

| Press **BEAT JUMP** | Pads | The button |
|---|---|---|
| again on page 2: **page 3** | −16 / +16 / −32 / +32 beats | blinks evenly |
| again on page 3: **page 4** | −64 / +64 / −128 / +128 beats | flashes twice, then pauses |
| again on page 4 | page 1 | |

- The screen shows the pages (`JUMP 16/32`, `JUMP 64/128`) and each jump (`JUMP −16`). The stock number cannot show them.
- They work like the stock pads: playing or paused, with QUANTIZE, and they move a loop. Very quick presses can be missed.
- **Remember jump page** (on): BEAT JUMP returns to the page you left. A new song or SHIFT + pad: back to page 1.

**Menu:** Menu > Pads, stems and cues > Beat jump 3 + 4.

### Your own tempo ranges

Change the steps of the TEMPO RANGE button, for a finer or wider slider. Stock is ±6, ±10, ±16 and WIDE.

- **Own tempo range**: TURN to one number from 1 to 100 % and PUSH. It replaces the nearest step. In the file: `tempo_own = 12`.
- **Tempo ranges**: another set of four. In the file your own: `tempo_ranges = 4,8,16,50`, whole numbers from 1 to 100, smallest first.
- A change waits until both decks are stopped and no deck has a tempo from SYNC: `RNG WAIT`, then `RNG SET`. `SLIDER 1` or `SLIDER 2`: move that slider past the tempo of the deck. Then match the tempo again.

**Good to know**

- The widest range is the limit for SYNC.
- The player has range pictures only for the stock ranges. Other ranges show as `RNG 8%`.
- The steps of the slider get coarser with the range: 0.02 % at 6, 0.05 % at 16, 0.5 % above 64.
- After a power off without ExtendRR your third range is ±16 again. My Settings selects by position too.

**Menu:** Menu > Decks > Tempo and practice.

### Tempo glide (experimental)

After a mix, returns a deck to the original BPM of its song, in steps too small to hear.

- **SHIFT + MASTER TEMPO** starts it, over 8, 16, 32 or 64 beats. `TO 126.0` shows the target. Again: back to the tempo of the slider.
- `PICK UP` on the screen: move the slider until it reaches the tempo, then it works again. A new song does that too.
- No effect while SYNC is on (`SYNC ON`), or in the WIDE range, whose steps you would hear.

**Menu:** Menu > Decks > Tempo and practice > Tempo glide. Off by default.

### Launch on the bar (experimental)

Press early, and the deck starts with the next bar of the other one.

- Set the start position, then **SHIFT + PLAY**. `BAR IN 3` counts the beats.
- **PLAY**: starts at once. **CUE** or loading another song: cancels.
- If the other deck is stopped or has no beat grid, it starts at once. If it stops while you wait, nothing starts: `BAR OFF`.

**Menu:** Menu > Decks > Tempo and practice > Launch on bar. Off by default.

### Jog adjust (experimental)

How long the song spins after you let go of the jog wheel, with VINYL on: **LOW** shorter, **MEDIUM** stock (default), **HIGH** longer, **CUSTOM** -8 to +8, which you can try on the deck while you TURN.

It has no effect with VINYL off. Scratching and nudging do not change.

**Menu:** Menu > Decks > Jog adjust.

### Gate cue and hot cue protect (experimental)

Two helpers for hot cues, both off by default.

- **Gate cue**: on a stopped deck, a hot cue plays while you hold its pad. Let go: it returns to the cue. **PLAY** while you hold it: the song continues. On a playing deck and with SLIP on, the pads are stock.
- **Hot cue protect**: **SHIFT + pad** deletes a hot cue only if you press it twice within 2 seconds.

**Menu:** Menu > Pads, stems and cues > Gate cue. Menu > Safety > Hot cue protect.

### Channel EQ like a DJM-600

Other curves for LOW, MID and HI, up to +12 dB, with a picture that follows the knobs.

| Row | What it does |
|---|---|
| **EQ curve** | the stock setting: EQUALIZER lowers a band by up to 26 dB, ISOLATOR cuts it to silence. Stays after power off |
| **EQ style** | the styles below, on a page of its own |
| **AUX knob** | with the AUX switch OFF: STOCK or [COLOR FX](#parameter-the-aux-knob) |
| **Mic EQ knobs** | with the MIC switch OFF: STOCK, [FX EQ](#fx-eq-eq-the-effects-not-the-music) or [RISER](#noise-riser-on-mic-eq-hi-experimental) |

On the page EQ style, **TURN** previews a style on the screen only, **PUSH** sets it, **PUSH** again returns to STOCK. **DECK 1/2**: both decks, or one.

| Style | `eqcurve` | What it does |
|---|---|---|
| **STOCK** | `stock` | the stock EQ |
| **SUB** | `sub` | LOW removes only the deepest bass, up to 100 Hz. MID works on the low mids, around 500 Hz |
| **WIDE** | `wide` | LOW up to 400 Hz, HIGH from 1600 Hz: the bands overlap more. A small difference |
| **PRECISE** | `precise` | LOW up to 200 Hz, HIGH from 3200 Hz: one knob has little effect on the others |
| **+12 DB** | `djm600` | fully right is +12 dB, not +6 |
| **OWN** | `custom` | your own borders. Move LOW or HI on the mixer to choose one, TURN changes it: `eq_low`, `eq_mid`, `eq_high`, based on `eq_from` |

**Good to know**

- **+12 dB can clip the master on a loud song: turn TRIM down first.**
- With the knobs in the centre all styles sound the same.
- SUB, WIDE, PRECISE and OWN work only with EQ curve on EQUALIZER. The menu says so. **DJM600 EQ** or **DJM600 ISO** in the row: only that curve has the boost.
- A style lasts until power off. A [profile](#profiles) saves it, or `eqcurve`, and `eqcurve2` for a different one on deck 2.

**Menu:** Menu > FX and EQ > EQ and knobs. The styles need Menu > FX and EQ > Mixer extras.

### Light Master Tempo (experimental)

Master Tempo takes less of the processor on decks 1 and 2, with the same sound. Off by default.

- It first compares itself with the player for some seconds, unheard, and again once a minute. If one number differs, it stays off until power off.
- Decks 3 and 4 do not change. OFF: the stock Master Tempo at once, without a gap.

**Menu:** Menu > Decks > Tempo and practice > Light Master Tempo.

### Radio and Automix (experimental)

The player chooses the next song, mixes it in, or both. Two rows set this, and songs in **UP NEXT** always come first.

| Next song | Transition: MANUAL | JUST START | MIX |
|---|---|---|---|
| **MANUAL**: your list | off | your list continues | Automix |
| **RADIO**: songs that fit | it loads the next song, you start and mix it | Radio, no mix | Radio and Automix |

**To start:** set **SHIFT + SYNC** to ON in the menu page, or `automix_key = on`. Play one song, both faders up, crossfader in the middle.

| Press | What it does |
|---|---|
| **SHIFT + SYNC** | starts the mode you used last. Again: opens and closes its window |
| **HOLD SHIFT + SYNC**, 0.8 s | off. The song continues |
| **TURN**, **PUSH** in the window | **MIX NOW**, **WAIT** (play this song longer), **OTHER SONG**, the settings. **HOLD PUSH**: play this song to its end |
| **BACK** or **TRACK MARK** | closes the window, and the mode stays on. TRACK MARK opens it again |
| a **channel fader** or **LOW** | that control is yours at once, without a jump. The mix continues |
| **PLAY**, **CUE**, a pad, a loop, **SEARCH** or **LOAD** | the whole mix is yours: YOUR MIX. It continues about 8 seconds after your last action |

| Setting | Values |
|---|---|
| **After Up Next** (MANUAL) | LIST: the list you loaded from. MATCHES: what fits best |
| **Choose from** (RADIO) | SAME VIBE: like the last songs, first from your playlist, then similar lists, then the genre. THIS LIST, a genre, or EVERYTHING |
| **Order** | STEADY (within 2.5 %), FASTER, SLOWER, SHUFFLE, IN ORDER |
| **Key change** | STAY, MOVE (also neighbouring keys), ANY |
| **Which songs** | ALL, STARRED, NEVER PLAYED |
| **Mix style** | SMOOTH (16 to 32 bars, 8 if the keys clash), QUICK (8 bars), CUT (on beat 1) |

**Good to know**

- The window shows the next step, the reason for the song and what Automix turns now. A dashed line in the waveforms shows where the mix starts. It also opens 45 seconds before a mix, and when something is missing.
- Automix matches tempo and beats without SYNC, and may switch SYNC off on a deck. If the tempos are more than about 8 % apart, there is no mix, but a clean change at the end of a phrase.
- A deck whose fader or TRIM is down for 3 seconds does not count as playing. It never plays a song twice, and never changes your cues, playlists or faders.
- It uses decks 1 and 2 only and needs `browse = on`. AUTO PLAY MODE pauses meanwhile.

**Menu:** Menu > Radio and Automix. Off by default.

---

## Effects

### FX page

All effects on one page, with both decks visible above it: **COLOR FX on the left, BEAT FX on the right**, like their controls on the player. The row marked **PADS** is on the 8 pads, in the same places.

**Open it:** hold both **BEAT** buttons, press **SHIFT + a COLOR FX button**, or **SHIFT + CUE/LOOP CALL <**. **Close it:** BACK, or SHIFT + a COLOR FX button.

| Do this | What it does |
|---|---|
| tap a pad | that effect, in place of the other one on its side. Again: off, at the press |
| one pad on the left, one on the right | a COLOR FX and a BEAT FX at the same time |
| on the right: two pads together, or hold one and tap another | both BEAT FX stay on |
| hold a pad | that effect until you let go |
| hold a pad and **TURN**, or press **BEAT < >** | the level, or the beat, of that effect. If the press switched it off, it returns for that |
| **TURN**, **PUSH** | moves to an effect, switches it on or off |
| **SHIFT + PUSH** | adds a second effect. A **+** marks what fits |
| **SHIFT + TURN** | the next row goes on the pads |
| **LEVEL/DEPTH**, **BEAT**, channel switch, **COLOR** | as for a stock effect. The line below the rows shows what is on: the COLOR FX and both COLOR knobs on the left, the BEAT FX, level, beat and channel on the right |
| **FX ON/OFF** | all off, also a COLOR FX that you chose on the page |
| **SHIFT + FX ON/OFF** | with no effect on: **BACKSPIN**, also with the page closed, but not in the first second after an effect ended. With an effect on: ends it the way you chose, CUT, ECHO OUT or BACKSPIN |
| **SHIFT + a pad of deck 1** | a bank for the four COLOR FX buttons. The same pad again: MY BANK |
| **SHIFT + a pad of deck 2** | a bank for the Beat FX switch, in the same way |
| **HOT CUE**, **BEAT LOOP**, **SLIP LOOP**, **BEAT JUMP** | the pads of that side are stock again |
| **TRACK MARK** | hides the page and shows it again. The pads are stock meanwhile |

Pad lights: green is on, dim is off, white fits the effect you hold, flashing amber waits for its beat. A held pad flashes with the beat while its effect plays. When the page opens, a light runs once over all eight pads.

**TURN A COLOR KNOB** flashes when a COLOR FX is on and both COLOR knobs are in the middle: you hear nothing of it until you turn one.

**What is on it**

| Row | Left, pads of deck 1: COLOR FX | Right, pads of deck 2: BEAT FX |
|---|---|---|
| 1 | DUB ECHO, PITCH, NOISE, FILTER | DELAY, ECHO, SPIRAL, REVERB |
| 2 | FILTER ECHO, PITCH+, NOISE+, GATE COMP | TRANS, ROLL, FLANGER, PITCH |
| 3 | SPACE, CRUSH, SWEEP, JET | REV ROLL, BACKSPIN, TRANS GATE, TREMOLO |
| 4 | TREMOLO, ZIP, C. SWEEP, VOWEL | FILTER, CRUSH, JET, VOWEL |
| 5 | CUT, ECHO OUT, ALL OFF: the ways to end an effect | SPACE, NOISE UP, NOISE RISER, PHONE |

The COLOR FX are those of the [COLOR FX banks](#color-fx-12-new-effects-in-4-banks). The first eight BEAT FX are stock. After row 5, each alone on the page:

- **PATTERN**, while TRANS GATE is on: STEADY, OFFBEAT, GALLOP, 3-3-2, TRIPLET, MANUAL
- [PAIRS](#fx-chains), [SNAPSHOTS](#snapshots-the-current-effects-on-a-pad), [BUTTONS](#buttons-what-the-effect-buttons-play)

**How it plays**

- **CUT** ends the effect at once. **ECHO OUT**: hold it, the song fades into an echo and returns when you let go. **BACKSPIN**: two beats backwards.
- **TRANS GATE**: BEAT < > changes the pattern. On MANUAL, PUSH, then TURN for the speed, also with the page closed.
- **NOISE RISER** is noise with reverb for a build-up. LEVEL/DEPTH is its volume: turn it to **0 once** first. BEAT < > gives it a tremolo. It is silent without a song.

**Good to know**

- The player can play one stock Beat FX at a time. You can add one ExtendRR effect and one COLOR FX. If something does not fit, it replaces the other, and a line says why.
- While an ExtendRR effect is selected, the stock screen may show TRANS. Moving the Beat FX switch returns to the stock effect.
- An effect sounds thin or dull? The MIC EQ knobs may be on [FX EQ](#fx-eq-eq-the-effects-not-the-music).
- Sample pad, Groovebox, stems and Deck 3 keep their pads. With **Beat FX now** on STOCK, or too little memory, the page says what is not possible.

**Menu:** Menu > FX and EQ > FX page settings: **FX page**, **Effects on the pads**, **Pad tap** (ONE EFFECT, or STACK: each tap adds one), **FX page size** (ALL EFFECTS, WITH DECKS, SMALL, FULL SCREEN), **FX page: more effects**, **FX page: pairs**, **End effect with** (CUT, ECHO OUT, BACKSPIN) and **Backspin length**.

### All 8 Beat FX

The player contains eight Beat FX, but its switch reaches only three. ExtendRR makes them all selectable: **Reverb, Trans, Roll, Flanger, Echo, Delay, Spiral, Pitch**.

The quickest way is the [FX page](#fx-page). Or give the three switch positions other effects, in **Menu > Beat FX**:

| Position | STOCK | BANK 2 | BANK 3 | BANK 4 |
|---|---|---|---|---|
| ECHO | ECHO | DELAY | ROLL | REV ROLL |
| REVERB | REVERB | SPIRAL | PITCH | CRUSH |
| FLANGER | FLANGER | TRANS | FILTER | TRANS GATE |

**MY BANK** is your own three: *ECHO plays*, *REVERB plays* and *FLANGER plays* in Menu > FX and EQ.

- The beat ranges are stock: Echo and Delay 1/16 to 8 beats, Trans, Roll and Spiral 1/16 to 16, Flanger 1/16 to 64, Reverb 1 to 100 %, Pitch -50 to +100 %.
- With the FX page off: **hold BEAT < and BEAT > together** for 1.2 s, tap one of them to choose, hold both again to set it. It ends after 10 s without a button.
- FILTER, REV ROLL, CRUSH and TRANS GATE need the FX page. Without it, their positions are stock.
- A bank lasts until power off. With `beatfx_echo`, `beatfx_reverb` or `beatfx_flanger` in the file, the player starts with MY BANK.

**Menu:** Menu > Beat FX, and Menu > FX and EQ > Beat FX now for one effect.

### Free Beat FX time

Hold **SHIFT** and turn **LEVEL/DEPTH**: the effect time changes freely between the beat steps, down to 1 ms. A box shows it in ms, or in % for Reverb and Pitch.

- A quarter turn doubles or halves the time. FX quantize switches off. The **BEAT** buttons return to the beat values.
- The effect level does not change meanwhile. Afterwards it waits: turn the knob without SHIFT until it passes its old place, then it controls the level again. Until then the screen shows the level.

**Menu:** Menu > FX and EQ > Beat FX time.

### FX chains

Two effects on one pad, one after the other, in one more row of the FX page: PAIRS. Off by default.

| Pair | Good for | BEAT changes |
|---|---|---|
| ECHO+GATE | tension before a drop: chopped repeats | ECHO |
| REVERB+GATE | a trance gate over a pad or a held chord | REVERB, in % |
| ECHO+FILTER | ending a vocal or a break | both |
| ECHO+CRUSH | a rough echo, like an old sampler | ECHO |
| ROLL+CRUSH | a fill that gets rougher with LEVEL | ROLL |
| OWN | two effects that you choose | as shown |

- **LEVEL/DEPTH** changes both. **SHIFT + FX ON/OFF** ends a pair like one effect.
- **OWN**: PUSH, choose the first, then the second. **BACK**: one step back. **SHIFT + PUSH**: choose again. It lasts until power off.
- The second must be an ExtendRR effect, not REV ROLL.
- On a loud song a pair is quieter than the stock ECHO or ROLL, because it has a limiter. It needs about 1 MB of memory. If the row is grey, the page says why.

**Menu:** Menu > FX and EQ > FX page settings > FX page: pairs.

### Snapshots: the current effects on a pad

Save the effects that are on now on a pad, and bring them back with one press.

On the FX page, **SHIFT + TURN** to **SNAPSHOTS**:

| Do this | What it does |
|---|---|
| press an empty pad (**KEEP**) | saves the effects with BEAT and pattern, the COLOR FX with its bank, and a beat loop |
| press a saved pad | on. Again: off, and the effects from before return |
| hold a saved pad | on until you let go |
| **TURN** to it, **SHIFT + PUSH** | empties it |

- EQ, faders, LEVEL/DEPTH and the channel switch are not saved.
- The loop needs a playing deck: the one of the channel switch. A loop made with LOOP IN and OUT is not saved.
- Snapshots last until power off.

### BUTTONS: what the effect buttons play

The last row of the FX page shows what each effect button of the player plays now: the four COLOR FX buttons and the three Beat FX positions. Change them here.

- **PUSH** on one, **TURN** to another effect, **PUSH** to set it. **BACK**: cancel.
- A pad plays its effect like the button. The last pad switches to the next COLOR FX bank.
- A changed button makes your set **MY BANK**. An effect can be on one button only, so two buttons may swap.
- It lasts until power off, then the file or your profile is used again.

**Menu:** the same rows are in Menu > FX and EQ, while Beat FX or Color FX is on MY BANK.

### Backspin and Rev Roll

Two effects for the end of a phrase, in place of the selected Beat FX. FX ON/OFF, BEAT and LEVEL/DEPTH work as usual.

- **BACKSPIN**: the song spins backwards like a record and slows to a stop over the beat length, 0.12 to 8 s.
- **REV ROLL**: plays the last beat length backwards and repeats it until FX OFF.

**Menu:** Menu > FX and EQ > Backspin or Rev Roll. OFF: the stock Beat FX.

### Color FX: 12 new effects in 4 banks

Three more banks for the four COLOR FX buttons. **Hold a COLOR FX button for a second**: the first button is bank 1, the second bank 2, and so on. The screen says `FX BANK 2`, for example.

| Bank | DUB ECHO button | PITCH button | NOISE button | FILTER button |
|---|---|---|---|---|
| 1, stock | Dub Echo | Pitch | Noise | Filter |
| 2 | Filter Echo | Pitch+ | Noise+ | Gate/Comp |
| 3 | Space | Crush | Sweep | Jet |
| 4 | Tremolo | Zip | Classic Sweep | Vowel |

**What COLOR and [PARAMETER](#parameter-the-aux-knob) do**

| Effect | COLOR left | COLOR right | PARAMETER left / right |
|---|---|---|---|
| Filter Echo | low-pass and echo | high-pass and echo | short / long echo |
| Pitch+ | pitch down | pitch up, to 1 octave | 1 semitone / 2 octaves |
| Noise+ | noise filter down | noise filter up | noise -12 / +12 dB |
| Gate/Comp | gate | compressor | softer / harder |
| Space | reverb | reverb | shorter / longer tail |
| Crush | bit crush | bit crush | lighter / deeper |
| Sweep | gate, to -24 dB | band-pass | band lower, gate looser / band higher, gate tighter |
| Jet | flanger, lower | flanger, higher | little / strong resonance |
| Tremolo | wobble | chop, in time | depth |
| Zip | pitch zips down | pitch zips up | length |
| Classic Sweep | notch sweep | band-pass sweep | bandwidth |
| Vowel | "oo" | "ee" | resonance |
| Filter, stock | low-pass | high-pass | no / strong resonance |
| Dub Echo, stock | stock | stock | shorter / longer echo |

- An effect that is on changes at once to the effect of the new bank. COLOR keeps its value.
- Noise+ follows TRIM, like the stock Noise.
- Your own banks: [the settings](#settings-extendrrtxt) `colorfx_bank2` to `colorfx_bank4`, and MY BANK.

**Menu:** Menu > Color FX.

### PARAMETER: the AUX knob

Larger Pioneer mixers have a PARAMETER knob that changes the character of each Color FX. Here the **AUX knob** does it, for both decks.

1. **AUX gain switch OFF.**
2. **Turn the knob to its centre once.** Until then it has no effect. In the centre every effect sounds stock.
3. Switch a Color FX on and turn **COLOR** away from its centre. In the centre a Color FX makes no sound of its own, so there is nothing to change.
4. Turn the AUX knob. What it changes is in the [Color FX table](#color-fx-12-new-effects-in-4-banks).

While you turn it, the screen says what it does:

| On the screen | What it means |
|---|---|
| `PARAM +40` | it changes the Color FX, from -100 to +100 |
| `NO COLOR FX` | no Color FX is on |
| `NOT FOR PITCH`, `NOT FOR NOISE` | the stock Pitch and Noise have no PARAMETER. Pitch+ and Noise+ do |
| `AUX TO CENTRE` | turn it to its centre once |
| `TURN AUX BACK` | after SHIFT + AUX knob: turn it back to where it was |

- It is for the Color FX only. A Beat FX does not change with it.
- With AUX on LINE or PORTABLE the input is stock. If you turned the knob meanwhile, turn it through the centre again.

**Menu:** Menu > FX and EQ > EQ and knobs > AUX knob: **COLOR FX** (default). The line below says whether the knob is active.

### FX EQ: EQ the effects, not the music

The **MIC EQ HI** and **LOW** knobs change only the sound of the effects: take the lows out of an echo tail while the song stays full.

1. **MIC switch OFF.**
2. Turn each knob to its **centre once**. Until then it has no effect.
3. Fully left is -26 dB, fully right +6 dB.

- With the MIC switch on, or TALKOVER, they are the microphone EQ again.
- It works on the stock Beat FX and on Color FX, except FILTER. It does not work on the ExtendRR effects of the FX page.

**Menu:** Menu > FX and EQ > EQ and knobs > Mic EQ knobs: **FX EQ** (default).

### Noise riser on MIC EQ HI (experimental)

White noise with a long reverb on the master, for a build-up. It needs no song and no fader.

1. **MIC switch OFF**, Beat FX channel switch on **MASTER**. Menu > FX and EQ > EQ and knobs > Mic EQ knobs: **RISER**.
2. Turn **MIC EQ HI** to its **centre once**.
3. Turn right: the noise rises. Back to the centre: it stops, and the reverb fades out in about 5 s.
4. **MIC EQ LOW** is its volume: silent fully left, half at the centre, full on the right.

- The centre is needed again after loading, MIC ON, TALKOVER, another channel or All mods OFF. The noise never starts automatically.
- MIC ON, TALKOVER, another channel or All mods OFF stops it. When music and noise are too loud together, the noise gets quieter, not the music.
- FX EQ is off meanwhile: both use the same knobs.
- `riser_db` is its peak level at full volume, `riser_hz` a higher value for a thinner sound, `riser_knob = lo` swaps the two knobs. If it is silent on MASTER, try `riser_sel`.

The noise riser on the [FX page](#fx-page) is a separate one. Both are after the noise riser by Asis Aziz.

### Beat FX on MIC or AUX

Put a Beat FX on the microphone or on the AUX input. **Hold SHIFT and move the Beat FX channel switch**: fully left is **MIC**, the middle is **AUX**. Without SHIFT the switch is stock.

- **Echo or Reverb on a live microphone can cause feedback.** Start with LEVEL/DEPTH low.

**Menu:** Menu > FX and EQ > Beat FX channel (SWITCH, MIC, AUX).

---

## Stems, samples and drums

### Stems

Switch voice, melody and drums on or off while you mix. The stems are made on your computer, in Studio or with [**OverCue**](https://overcue.gg), and must be on the same stick as the songs.

**Prepare the stick with OverCue:** export with a **44.1 kHz profile** of OverCue (CDJ-2000NXS2 FLAC or CDJ-2000NXS WAV). Its default CDJ-3000 profile is 96 kHz and does not work.
ExtendRR looks in the folder `STEMS` first (`index.json` and one folder for each song), then in `CDJMODS` (`index.json` and `CDJMODS/stems`), as OverCue Desktop writes it.

**Press BEAT LOOP** on a deck with stems. The STEMS page opens:

| Press | What it does |
|---|---|
| **pad 1**, **2**, **3** | VOICE, MELODY, DRUMS on or off |
| **pad 4** | ALL ON. Again: your choice returns |
| **SHIFT + pad** | only this part |
| hold a pad and **TURN** | the level of that part. If the press switched it off, it returns for that |
| **TURN**, **PUSH** | a quick move: NO VOICE, VOICE ONLY, DRUMS ONLY, SWAP DRUMS. Again: all parts return. **SONGS** lists the songs with stems |
| **TRACK MARK** | reduces the page to a line, and opens it again |
| **BACK** | closes the page. The music does not change |
| **BEAT LOOP** again, or another pad mode | stock pads. Muted parts stay muted until you change them or load a song |

- **SWAP DRUMS** moves the drums to the other deck with the next bar. DRUMS must be off on one deck, and both decks must play with SYNC on. The page says what is missing.
- After each load ExtendRR checks the timing of the stems. Until then, or if it fails, you hear the full song.
- Songs with stems have four teal bars in every list. BEAT LOOP blinks while a part is muted.
- **ON + 3/4** adds Decks 3 and 4, without SWAP DRUMS. Off by default.

**Menu:** Menu > Pads, stems and cues > Stems (OFF, ON, ON + 3/4) and Stems page.

### Sample pad (experimental)

The pads play your own short sounds over the music, or catch a loop from the playing song. **The room hears them.**

1. **Your sounds:** a folder `SAMPLES` next to `ExtendRR.txt`, WAV or MP3, 44.1 or 48 kHz, the first 10 seconds of each. A number sets the pad: `1 Air horn.wav` is pad 1. You need no sounds for CATCH.
2. Switch on **Menu > Pads, stems and cues > Sample pad**.
3. **HOLD HOT CUE** for half a second. The pads of that deck are samples now: four on deck 1, four on deck 2.

| Press | On SAMPLES | On CATCH |
|---|---|---|
| **pad** | plays the sound. Again: from the start | saves the last 4 bars. Again: the loop plays in time. Again: it stops |
| **SHIFT + pad** | stops the sound | empties the pad. Again within 10 seconds: undo |
| hold a pad, **BEAT < >** | | 1, 2, 4 or 8 bars |
| **HOLD HOT CUE** | to CATCH | to SAMPLES |
| **SHIFT + HOT CUE** | stops all loops | stops all loops |
| **BACK**, **TRACK MARK** | a thin line. TRACK MARK opens it again | the same |
| a pad mode button, or **SHIFT + BACK** | hot cues again, for one deck or both | the same |

- **Each pad** is ONE SHOT, HOLD (while you hold it) or BEAT (from the next beat of the MASTER).
- **CATCH:** press right after the part you like. READY means saved, but still silent. It needs a beat grid. The loop continues when you load the next song, and its pitch follows the tempo.
- **NO LOWS**: the loops have no bass while a deck plays bass. AUTO, CUT or FULL on the page.
- Meanwhile you cannot play, set or delete hot cues on those pads. A new song on the deck ends the sample pad (`sample_load_ends`).

**Menu:** Menu > Pads, stems and cues > Sample pad, with the volume, the button that opens it and the mode of each pad.

### Instant Sample (experimental)

One short sound of your own over the music: **SHIFT + INFO** plays it once. Press again to restart it. **The room hears it.**

- Put `sample1.wav` or `sample1.mp3` next to `ExtendRR.txt`, 44.1 or 48 kHz. The first 10 seconds are used.
- It works in every view, but not in RR Arcade or with a computer.

**Menu:** Menu > Pads, stems and cues > Instant Sample. Off by default.

### Groovebox (experimental)

Drums and chords for the current song, on its beat and in its key. The player makes all the sounds. You hear it in the headphones first.

**To start:** Menu > Pads, stems and cues > **Groovebox: ON**, headphones **MIXING** towards CUE, then **HOLD SLIP LOOP** or press **SHIFT + CUE/LOOP CALL >**. The songs need a beat grid.

| Press | What it does |
|---|---|
| **pads 1 to 4** (deck 1) | hats, clap, percussion, kick: start and stop with the next bar. With **SHIFT**: one hit |
| **pads 5 to 8** (deck 2) | a chord in the key of the song. Hold: repeat. With **SHIFT**: an octave up. Hold and **TURN**: another chord |
| **PUSH**, **TURN** | the next field, and its value |
| **TRACK MARK** | hides and shows the panel. **BACK**, SHIFT + BACK and HOLD SLIP LOOP hide it too. The sound continues |
| **HOT CUE**, **BEAT LOOP**, **BEAT JUMP**, **SLIP LOOP** | stock pads on that deck |
| **SHIFT + SLIP LOOP** | ends it with the next beat |

| Field | Values |
|---|---|
| **OUT** | HEADPHONES. **ROOM: the room hears it**, after PUSH. **FADER**: it uses the channel of the stopped deck, with TRIM, EQ and Color FX. **STOP** |
| **ENERGY** | 1 is a few hits, 4 is every 16th with fills |
| **KIT** | HOUSE, 808, GARAGE, DUB |
| **SYNTH** | AUTO (as the kit), STAB, KEYS, ORGAN, DUB, PAD, PLUCK, SUB, ACID |
| **CHORDS** | 7THS, COMMON, 9THS, DARK, SUS |
| **BEAT OF** | MASTER, DECK 1, DECK 2 |
| **FOLLOW** | **DRUMS** (default): fewer hits in a break, a build without kick, fills between the parts. **ALL**: also chords. **OFF** |

**VOLUME** starts at 50 %; 100 % is as loud as a song at full level. **RHYTHM** and **KEY** are fields too.

- **SUB** is a bass: turn the LOW of the song down first, or you hear two basses.
- FOLLOW needs the phrases of rekordbox, otherwise NO PHRASES. The chords fit the key, not the chords of the song.
- **It cannot run together with Decks 3 and 4.** Switching it on switches them off. If the player gets too busy, the Groovebox switches off and says so.

**Menu:** Menu > Pads, stems and cues > Groovebox and Groovebox synth. **DEMO** plays about 75 bars in the headphones and explains the buttons.

### Pad light show (experimental)

The pads of a playing deck flash to the beat. They work as usual.

- **BEAT** counts the beats of the bar, **CHASE** moves a light across the pads, **SHOW** changes its pattern every four bars, **COLOUR** is the show in colours. It is not yet known if the pads can show colours.
- The stock lights return for 2.5 seconds after you press a pad, while you hold SHIFT, and on a stopped deck.

**Menu:** Menu > Pads, stems and cues > Pad lights. Off by default.

---

## More decks

### Deck 3, a third song (experimental)

A third song next to the two decks. You hear it in the headphones first, and the room hears it only when you bring it in. Practise at home first.

**The main rule:** the **left side** controls deck 1 or Deck 3, and **VINYL** changes it. A sign on every screen names the deck and the side: **DECK 3, LEFT SIDE**. Buttons, pads, jog wheel, FADER 1, TRIM 1, EQ and CUE of channel 1 all go with it. Deck 1 keeps its sound.

**The first time:** Menu > Decks > Extra decks > **Deck 3 lesson**. It shows every step with your own songs, only in the headphones. BACK ends it.

| To | Press |
|---|---|
| **load** | **SHIFT + LOAD 1** in either list, or PUSH on a song and LOAD DECK 3. **The left side controls Deck 3 from now on**: press **VINYL** before you use PLAY, CUE or FADER 1 for deck 1. Headphones MIXING towards CUE |
| **start** | **PLAY** on the left: on the nearest beat of the MASTER, in its tempo. One beat off? **BEAT JUMP** and a pad |
| **bring it in** | **FADER 1 all the way DOWN once**, then slowly up. LOW 1 down first, because the song has its full bass |
| **mix** | FADER 1, TRIM 1, HI 1, MID 1, LOW 1 |
| **listen** | headphones **CUE of channel 1**. It is on for every new song |
| **fade out**, **remove** | FADER 1 down. **HOLD SHIFT + LOAD** removes the song. If the room hears it, hold once more |
| **change the side** | **VINYL**, or **DECK 1/2**: 1, 2, 3. **SHIFT + BACK**: deck 1 again |
| **see all decks** | **HOLD DECK 1/2**: the mixer. Again, or BACK: closed |
| **sync** | **SYNC**: on and off. Flashing: on, but off the beat. The **TEMPO slider** sets your own tempo and switches SYNC off |
| **nudge, scratch** | the **jog wheel**, as on deck 1. **SHIFT + VINYL** is the stock VINYL switch |
| **cue** | **CUE** and the jog wheel. **TRACK <**: the start. Hold **SEARCH**: move. **CALL < >** while stopped: memory cues |
| **hot cues** | **HOT CUE** and a pad. Again: E to H. An empty pad sets one, **SHIFT + pad** deletes it. They last until the next song |
| **loop** | **BEAT LOOP** and a pad: 2 to 16 beats. Again: 1/8 to 1. Or **LOOP IN**, **LOOP OUT**. **CALL < >**: shorter, longer. **RELOOP/EXIT**: ends it |
| **slip loop** | **SLIP LOOP** and hold a pad: 1/16 to 1/2 beat. Again: 1, 2, 1/3, 3/4 |
| **jump** | **BEAT JUMP** and a pad: 1 or 2 beats. Again: 4 or 8 |
| **move it to deck 1 or 2** | stop that deck, its fader down. **HOLD SYNC** on the left, then **HOLD it again** within five seconds. Raise the fader when the line says so. HOLD SYNC cancels |
| **let it sleep** | nothing to do: after ten minutes without a song on Deck 3 or 4 they go to sleep. The next song wakes them |
| **switch it off** | Menu > Number of decks: **2**. If the room hears it, the row asks END DECK 3?: **PUSH** once more, and the sound fades out |

**Good to know**

- **MOVE TO MATCH** on the screen names a knob or fader whose position differs from the deck, and the value to move it to. Until then it has no effect, so the level never jumps. FADER 1 has to be all the way down once after every new song.
- **When the player gets too busy**, Deck 3 loops its last 16, 8 or 4 bars and continues automatically. It pauses only if that does not help. PLAY starts it again, then the fader has to be down once. Decks 1 and 2 are never touched.
- **All mods OFF silences Deck 3.** With the mods on again its song waits, stopped, at the same place.
- **Beat FX and Color FX do not reach Deck 3.** They work on decks 1 and 2. To use them, move the song there with HOLD SYNC.
- Deck 3 cannot be MASTER and has no SLIP. If three songs together are too loud, only Deck 3 is turned down. Automix uses decks 1 and 2 only.
- MP3, WAV, AIFF, FLAC and AAC (.m4a, .mp4), up to 96 MB, 44.1 and 48 kHz. Not HE-AAC, Apple Lossless or protected songs.

**Menu:** Menu > Decks > Extra decks

| Row | Values |
|---|---|
| **Volume of 3/4** | **CHANNEL**: as above. **MIC KNOBS**: MIC EQ HI is the volume, MIC EQ LOW the bass, FADER 1 stays with deck 1. MIC switch at OFF, turn HI fully left once, and set both knobs again before you talk. With the MIC on they are the microphone's, and the deck keeps its volume. FX EQ and RISER wait. **CROSSFADER LEFT** or **RIGHT**: curve switch on THRU, silent at that end, starts without bass (MIC EQ LOW brings it in). **EMPTY FADER**: the fader of a stopped deck |
| **SYNC on 3/4** | ON AND OFF, or TO THE BEAT: each press puts it back on the beat |
| **DECK 1/2 selects 3/4** | ON, or OFF: only VINYL selects it |
| **3/4 on stock screen** | SWAP: in the place of deck 1. WAVEFORM: only the upper part. STRIP: between the two waveforms |
| **CUE off, fader up** | its headphones CUE switches off near full volume |

### Deck 4, a fourth song (experimental)

A fourth song, on the right side. It works like Deck 3. Four songs with effects leave the player little to spare: start with 3 decks, and practise with 4 at home.

**To start:** Menu > **Number of decks: 4**. With 3 decks the song list says DECK 4 IS OFF.

| To | Left side | Right side |
|---|---|---|
| **load** | **SHIFT + LOAD 1**: Deck 3 | **SHIFT + LOAD 2**: Deck 4 |
| **change the side** | **VINYL**: 1 or 3 | **VINYL**: 2 or 4 |
| **volume, EQ, TRIM, CUE** | channel 1 | channel 2 |
| **the next deck** | **DECK 1/2**: 1, 2, 3, 4 | the same |

**Good to know**

- **If it gets too much**, a line warns you: *Getting busy: Deck 4 may loop*. Then Master Tempo may switch off where nobody hears it. Then a deck loops its last bars: first one that the room does not hear, then Deck 4, then Deck 3. A pause comes last. Decks 1 and 2 are never changed.
- If memory is low, Decks 3 and 4 take no new song, and a stopped one may be unloaded.
- *VINYL switches: BOTH SIDES*: one press changes both sides.
- With MIC KNOBS, HI is the volume of Deck 3 and LOW that of Deck 4, without EQ. CROSSFADER and EMPTY FADER are for 3 decks only.

---

## Screen

### What the player shows

After power-on **CDJ View** is open. Every stock screen is still there.

| To get | Do this |
|---|---|
| one stock screen now | **SHIFT + MENU**, **BROWSE**, **TAG LIST** or **INFO** |
| another main screen | Menu > **View**: STOCK, CDJ VIEW, VJ VIEW. Or **hold SHIFT and TURN** |
| all screens stock, the features stay | Menu > Screen > **All screens: STOCK**. Permanent: `start = stock` |
| some screens stock | Menu > Screen > **ExtendRR or STOCK**. **Screen buttons** there swaps the buttons with and without SHIFT |
| the stock player | Menu > **All mods: OFF**, or **hold both SHIFT buttons** |

Stock warnings, errors and questions are always shown. With all mods off, [Song rescue](#song-rescue) continues with one small sign.

### CDJ View

The decks as on a newer CDJ: large waveforms with bar lines, cues and loops, key, tempo and a phase meter.

| Press | What it does |
|---|---|
| **TURN** | zoom: 1 to 64 bars, or the whole song |
| **PUSH** | the settings line, on Layout. TURN changes, PUSH: the next setting, BACK closes. **SHIFT + PUSH** opens it too |
| **TRACK MARK** | the same line, on the setting you used last. **BEAT < >** change it too |
| **HOLD PUSH** | the stock **GRID ADJUST**. Again: back. **The player saves a moved grid on the stick** |
| **INFO** | both loaded songs, with cover and comment |
| **DECK 1/2** | the selected deck. In SINGLE: the deck you see |
| **SHIFT + BACK** | closes what is open, then the view |
| **SHIFT + TRACK MARK**, **TIME MODE** | stock: splits a recording, changes the time |

| Setting | Values |
|---|---|
| **Layout** | STACKED (default): one above the other. DOUBLE: side by side. SINGLE: one deck, large. VERTICAL: side by side with upright waveforms |
| **Deck look** | WAVEFORMS, or CLASSIC: large digits, beats and a turning ring |
| **Phase meter** | SLIDE: you see how far the beats are apart. STEP: beat by beat. OFF. With three decks, a red row is out of time |
| **Cue marks** | large, SMALL or hidden, on the full waveform |
| **Sections** | the parts of the song, in the waveform. **Section names** KEY: INTRO, FULL, BREAK, BUILD, OUTRO by the bass. REKORDBOX: its phrase names |
| **Other deck**, **Bar numbers** | the other waveform beside this one, the number of each bar |
| **Key match**, **Fader, ON AIR** | green when the keys fit. The fader, and whether the room hears the deck |
| **Hide BPM, key** | hides them, to mix by ear |
| **Zoom**, **Deck colours** | how much you see at the start, the colours of the decks |
| **Smooth waveform**, **Frame rate** | finer steps, and 20, 30 or 40 frames per second. Higher is more work for the player |

**Good to know**

- Red lines are the first beat of a bar. Decks are in time when the red lines meet.
- Title and time flash red in the last 30 seconds. Bottom right: the set timer and REC.
- The rate falls when the player is busy: the sound comes first.
- With `screen_keys = stock`, SHIFT + BROWSE changes between the stock screen and the last view.

**Menu:** Menu > Screen > CDJ View. Colours, Smooth waveform and Frame rate: Menu > Screen > Waveforms and colours.

### VJ View

Moving pictures of your music on the whole screen. They follow the beat, your faders and your EQ.

| Press | What it does |
|---|---|
| **TURN** | the next picture |
| **TRACK MARK** | below the picture: both decks in full to mix by, mini waveforms, or nothing |
| **PUSH**, **INFO** | settings: Sensitivity, Tracks, Pads, Picture. PUSH: the next one, TURN or BEAT < > changes it |
| **SHIFT + pad** | a picture: aurora, lasers, pulsar, kaleido, tunnel, terrain, swarm, ring |
| **HOLD SHIFT + pad** | saves the current picture on that pad, until power off |
| hold a hot cue pad of a **playing** deck | mirror, colour, freeze, burst |
| **SHIFT + BACK** | closes the settings, then the view |

**Pictures:** AURORA, LASERS, PARTY, PULSAR, KALEIDO, TUNNEL, TERRAIN, SWARM, RING, WORMHOLE, VORTEX, PRISM, NEBULA, RIPPLE, HYPER, HIVE, FRACTAL (`julia` in the file), CRYSTAL, your own [CLIP](#clips-your-own-video-in-vj-view), and **AUTO**, which follows the music. Menu > Fun > Lizard adds one.

**Good to know**

- With the decks in full (FULL), the controls are those of CDJ View and every pad is stock.
- On a stopped deck the hot cues are stock. **Pads: OFF** makes all pads stock.
- It runs with up to 3 playing songs. With 4 it shows NOT ENOUGH POWER until you pause one.
- The sound has priority: when the player is busy, there are fewer frames. If the picture looks wrong, switch off Menu > Advanced > Performance > VJ View by chip.

**Menu:** Menu > View, and Menu > Screen > VJ View.

#### Clips: your own video in VJ View

A short video of your own as a picture in VJ View. Use only videos that you own or have permission to use.

1. Convert it: [the clip page of Studio](studio/clips.html), or `python3 source/tools/clip/make_clip.py VIDEO --to STICK`. It makes `NAME.rrclip`, up to 24 MB, about two minutes.
2. Copy it to a folder **`CLIPS`** next to `ExtendRR.txt`. Up to 16 are used.
3. In VJ View, TURN to **CLIP**. **Clip** in the settings chooses the file.

- **Clip to the beat** plays it in time with the music, silent. **Clip sound: ON** adds its sound: **the room hears it**.
- The stick can come out once the clip is loaded. A damaged or too large clip is refused, and the screen says so.

### 3-band waveforms

Waveforms in three colours, as on newer Pioneer players: blue bass, amber mids, white highs. On the stock screen and in CDJ View.

| Waveform colour | Shows |
|---|---|
| **REKORDBOX** (default) | the colour set in rekordbox for the stick: 3Band, BLUE or RGB. With no setting: 3-BAND |
| **3-BAND** | bass, mids and highs |
| **BASS**, **LOUDNESS** | the kick and bass stand out; one colour, brighter where it is louder |
| **STOCK** | the stock waveform |

**3-BAND colours** changes the set for all decks: STANDARD, RED, FIRE, ICE or NEON. With RED and FIRE the beat lines are harder to see.

- Songs from an old rekordbox keep the stock waveform: export them again. ExtendRR only reads the analysis.
- With two sticks the setting of the first one counts.

**Menu:** Menu > Screen > Waveform colour, and Menu > Screen > Waveforms and colours > 3-BAND colours.

### Bar numbers

The number and a thin line of each bar on the stock PLAY screen, as in CDJ View. They follow the beat grid and the zoom. Off by default.

A cue flag has priority over a number.

**Menu:** Menu > Screen > ExtendRR or STOCK > Stock bar numbers.

### Playhead to the left

The playhead of the stock PLAY screen moves from the centre to the left, so you see more of the song ahead at the same zoom. The waveform and its marks move with it.

**Menu:** Menu > Screen > ExtendRR or STOCK > Playhead: LEFT (default) or CENTRE (stock).

### Page lights

BROWSE, TAG LIST, INFO, MENU, USB 1 and USB 2 light up for the ExtendRR page that is open, as they do for the stock pages.

It is on by default and has no menu row. `pagelights = off` switches it off from the next power-on.

### Screen saver

When nothing plays and nobody touches the player, a calm picture comes after 10 minutes, and the screen goes black an hour later. **Any touch brings the screen back**, and does its job.

| Row | Values |
|---|---|
| **Screen saver** | 10 MIN (default), NEVER, 1 minute to 12 hours. Not while music plays through MASTER, or while Automix or Radio is on. STOCK: only the stock one, which dims |
| **Saver time** | how long the picture stays: 1 HOUR (default). OFF: black at once. ALWAYS: never black |
| **Saver picture** | AURORA, another VJ View picture, or none: the screen is only dimmed |
| **Saver brightness** | 1 to 5, default 2, or SAME |
| **ExtendRR sleep** | AT ONCE (default): all lights go out with the screen saver. 1 to 30 MIN: so long after black. OFF: they stay on. REC / WAKE UP stays lit; pressing it only wakes the player and does not record. Both SHIFT buttons wake it first as well: hold them again for the panic button. The mods stay loaded |
| **Stock power off** | BLOCK (default): the player stays on. **ALLOW: it can switch off after 20 minutes without a stick, and the next start is stock** |

- It waits while there is music: a deck (also with Automix, Radio or Auto Play), a sample, the Groovebox, a film, or anything on MASTER, such as AUX or MIC. Also while a deck loads and during a test. A loaded, paused song does not keep it away.
- Our menu and song list make way for the picture and open again with the touch. Over a game or a message of the player the screen is only dimmed.
- A new message of the player ends the picture and the black screen.

**Menu:** Menu > Screen > Screen off and sleep.

### Splash screen

A short picture when ExtendRR has loaded: the screen breaks into points that form its name. If a song plays, it moves on the beat.

- **Every control works at once**, and any button ends it. Messages of the player come first. The sound does not change.
- **Kinds:** EXPLODE (default), TRANSFORM, PAGE TURN, LOAD, SIMPLE (a small card, which also says if a feature did not start), INSTANT (none).
- **Splash length**: SHORT, NORMAL, LONG: 3, 4 or 5 seconds. **Splash in a set**: FULL, SIMPLE or NONE while a song plays. **Splash with both SHIFT**: the picture when the mods return.

**Menu:** Menu > Screen > Splash screen.

---

## Safety

### Song rescue

If a stick is removed or fails, the song plays on. ExtendRR copies the song of each deck into memory, and the deck plays from there. On by default.

**Look at the small disk beside the song:**

| Sign | Meaning |
|---|---|
| `USB1` and a full disk | the whole song is in memory: **the stick can come out** |
| `USB1 40%` | only this part is in memory: **leave the stick in** |
| `NOT PROTECTED` | without the stick this song stops: **leave it in**. The Song rescue page says why. Songs on the stick you are recording to are never copied: a message says so once in each recording |
| `FROM MEMORY`, amber disk | the stick is out, and the song plays to its end |
| `STICK OUT 1:40 LEFT` | the song plays for this long, then it loops |
| `RESCUE` | the song loops. Load another one. LOOP 1/2X and 2X work |
| `USB1 IS BACK` | the stick is in again. A song that was only partly in memory continues to its end |

**USB STOP** works as usual. Hold it, and a deck with only a part says `ONLY 40% IS IN MEMORY`. A stopped deck with a part unloads. A playing one plays the part, then loops.

| Row | What it does |
|---|---|
| **Keep songs in memory** | ON or OFF |
| **Messages** | CLEAR, SIGN ONLY (the disk), SILENT (only when a song will loop) |
| **Also with all mods off** | stays on while the mods are off |
| **Quick restart** | TRACK SEARCH < jumps to the start without loading again. Twice within 2 seconds: the previous song |
| **Folder in the song list** | IN MEMORY: the songs that are in memory now |

- A song up to 80 MB (8 minutes of WAV) is copied completely, up to 128 MB if there is room. Of a longer one: the current part and the hot cues.
- If you leave the loop and go past the part in memory, there is no sound: `THIS PART IS NOT IN MEMORY`. The song stays on the deck, and you can go back.
- A stick is used again only if it has exactly the same file. To play from the stick again, LOAD the song.
- After **USB STOP**, the stock screen shows the deck as empty, although its song plays on. CDJ View, the song list and the menu keep it. `rescue_screen = on` keeps them on the stock screen too. Off by default, only in the file.
- `rescue_share = on` keeps one copy when both decks have the same song. Off by default, only in the file.

**Menu:** Menu > Safety > Song rescue. It also shows how much of each song is safe.

### Warnings (experimental)

Messages of the player appear as one line on every ExtendRR screen, and never cover the time or the waveform. White is information, yellow needs you, red is an error with its number.

- Questions of the player open on the stock screen. PUSH, TURN and BACK answer them.
- Over the song list you see only what cannot wait.

ExtendRR adds seven, each with its own switch: the song ends in 30 seconds and **the other deck is empty**, little **room for the recording**, the **master in the red**, a **slow stick**, the **player too busy**, **a deck that plays but is not heard** because its fader is down (off by default), and **Grid check**.

**Grid check** (off by default) compares the beat grid of each loaded song with its kicks:

| Message | What to do |
|---|---|
| `BEAT GRID 40 MS LATE` or `EARLY` | **HOLD PUSH**: the grid moves onto the kicks. HOLD PUSH again: back. On a playing deck you turn it yourself |
| `BEAT GRID HALF A BEAT OFF` | set CUE on a kick, HOLD PUSH, then SHIFT + MENU: SNAP GRID CUE (MENU alone with `screen_keys = stock`) |
| `GRID 60 MS OFF FROM 3:25` | the tempo changes there: mix that part by ear |
| `BPM 128.06, GRID SAYS 128.00` | analyse the song again in rekordbox |

**HOLD PUSH changes the stick:** the player saves the moved grid with the song. MENU > RESET restores the rekordbox grid. Grid check needs a clear kick and never moves a grid automatically.

**Menu:** Menu > Safety. With `warnings = off` every message opens on the stock screen.

### TEMPO slider lock (experimental)

Protects the tempo of a playing deck from a bump. After 10, 30 or 60 seconds without a move, a small touch of the TEMPO slider has no effect.

A clear move, more than 2 % of its travel, unlocks it without a jump. It does not lock a stopped deck or a tempo from SYNC.

**Menu:** Menu > Safety > TEMPO slider lock. Off by default.

### Safety net (experimental)

If an ExtendRR screen fails, only that screen closes. The music continues, the buttons are stock, and that screen stays off until power off.

- The reason is saved in `ExtendRR_LOG/crash.txt`.
- It cannot catch every fault: one in the sound, in the stock player, or a second one can still stop the player.

**Menu:** Menu > Safety > Safety net. On by default.

---

## Fun

### RR Arcade

Games for one or two, one deck each, played with the jog wheel: PONGRR, TAPRR, INVADERR, RACERR, FISHRR and BLOCKRR. With a game file of yours, also [DOOMRR](#doomrr-experimental).

**TURN** and **PUSH** choose the game, players, difficulty and song. **BACK** or **CUE**: one step back, or pause. **SHIFT + BACK** closes the game.

| Game | Controls |
|---|---|
| all | **jog wheel**, **PLAY**, **CUE** and the pads. The screen shows them |
| **TAPRR** | press the lit pads to your song, hold them for long notes. Late sound? **TURN**: TIMING |
| **RACERR** | the jog wheel steers. **PAD 1**: your item. **PAD 3**, **PAD 4**: gear down, up. **TEMPO slider**: the speed of the car. **CUE** before the start: the colour of the car |
| **BLOCKRR** | **JOG** or **PAD 1 / 2**: move. **CUE** or **PAD 3**: turn. **PLAY** or **PAD 4**: drop, on the beat for double rows |

- **During a game PLAY, CUE, the pads and the jog wheels do not control the decks.** A playing song continues. Faders, EQ, SYNC and loops work as usual.
- **In RACERR the TEMPO slider steers the speed of the car, and the song keeps its tempo.** Afterwards move the slider the way the screen says (SLIDER UP or SLIDER DOWN) until it works again.
- LOAD, BROWSE, MENU, INFO, TAG LIST and the source buttons close the game. 30 seconds before the last song ends, it pauses and the buttons are stock.
- **PAD 4** after a game saves the score, in `ExtendRR_LOG/scores.txt`. Your TAPRR timing and car colour are kept in `ExtendRR.txt`.

**Menu:** Menu > Fun > RR Arcade.

#### DOOMRR (experimental)

The real Doom, in the arcade. It is only in the list if a stick has a game file, and ExtendRR contains none.

1. Make a folder **`DOOM`** next to `ExtendRR.txt`.
2. Copy one game file into it: `freedoom1.wad` or `freedoom2.wad` (free and complete, from [freedoom.github.io](https://freedoom.github.io/download.html)), `doom1.wad` (the free first episode), or `doom.wad` or `doom2.wad` of a game that you own.
3. Open RR Arcade. DOOMRR is the last game.

| Press | What it does |
|---|---|
| **jog wheel** | turns |
| **PAD 2**, **PAD 3** | walk, back |
| **PAD 1**, **PAD 4** | step left, right |
| **PLAY** | fires |
| **CUE** | opens doors, and starts the level again after you die |
| **PUSH** | the map, and back |
| **TURN** | another weapon |
| **BACK** | pause |

- Both decks have the same controls, so use one hand on each.
- You cannot look up or down: this is the Doom of 1993. A shot finds its height.
- It needs about 100 MB of free memory. With four decks loaded there is not enough: switch Decks 3 and 4 off first. The start page says so. If memory gets short during a game, DOOMRR ends.
- It has no sound, and it saves nothing. The music is yours.
- **The music has priority.** Doom waits while a deck loads a song, or when the sound was nearly late. If that happens three times in a minute, it ends.

### Movies (experimental)

Plays your own film, up to 12 hours, with its sound while no music plays. Use only videos that you own or have permission to use.

1. Convert it: `python3 source/tools/clip/make_clip.py --movie VIDEO --to STICK`. `--plan` shows only the size, about 1.2 GB for 90 minutes. Up to 15 minutes, [the clip page of Studio](studio/clips.html) can do it.
2. Copy `NAME.rrmovie` to a folder **`MOVIES`** next to `ExtendRR.txt`. Up to 32 films are listed.
3. Stop all decks. Menu > Fun > **Movie list**, PUSH on a film.

| Press | What it does |
|---|---|
| **PUSH**, or **PLAY** on an empty deck | pause, continue |
| **TURN** | 10 seconds. With **SHIFT**: a minute |
| **CUE** on an empty deck | back to the cue point. In a pause: sets it |
| **jog wheel** of an empty deck | moves through the film |
| **BACK** | ends it. It continues there next time, until power off |

- **Music has priority:** PLAY or CUE on a deck with a song ends the film. With **SHIFT** that deck controls the film.
- **FAT32 sticks cannot store a file over 4 GB**, about 5 hours. If the stick is too slow or removed, the film ends.
- Clips from `CLIPS` play here too. One level of folders is shown in each.

**Menu:** Menu > Fun > Movies. The rows appear only with a film or clip on the stick.

### Rickroll (experimental)

Arm it, and the next **PLAY** mutes the music and plays your clip on the whole screen for up to 30 seconds. Then your song starts. It works once.

- **Arm:** Menu > Fun > Rickroll: **ARM**, or **SHIFT + MASTER** with **Rickroll key: ON**. Again: cancel. MASTER is beside SYNC.
- **End it early:** **PLAY**, **SHIFT + BACK** or **SHIFT + MASTER** starts the song. **CUE** ends it without the song.
- You need your own clip in `CLIPS`, with a name that starts with `rickroll`. The package has none.
- **The master is silent meanwhile, also for the other deck**, except for the clip. Microphone and headphones are not muted. If the clip cannot play, the music returns.

**Menu:** Menu > Fun.

### Beatmatching practice (experimental)

Match two songs by ear, with the numbers hidden, and get a score out of 100. Not for use in a set.

1. Menu > Decks > Tempo and practice > **Beatmatching**: 1 (easy) to 5.
2. Follow the line on the screen: play one song, start the other.
3. Match it with TEMPO and the jog wheel, and keep it matched until the round ends. **PUSH** or **BACK** closes the score. Stop one deck for the next round.

- **TURN** changes the level. **SHIFT + BACK** ends the practice.
- From level 2 the waveforms are hidden, from 3 nothing shows when the decks match. SYNC cannot be switched on.

### Demo (experimental)

Shows every screen and menu page with a line that explains it, about 6 minutes, then again. It makes no sound.

- **START** starts now. **WHEN IDLE** starts after 2 minutes without a button or a playing deck.
- **TURN**: the next screen. **PUSH**: use this screen. **BACK** or any other button ends it.
- For a shop display, set Screen saver to NEVER.

**Menu:** Menu > Fun > Demo.

---

## Menu and help

### Menu

All settings, and the ones for a set on the first page. While it is open, only the browse knob and BACK belong to it. All other controls play as usual.

| Press | What it does |
|---|---|
| **MENU** | opens and closes it. In the song list: **HOLD MENU** |
| **TURN**, **PUSH**, **BACK** | move, choose, one step back. **SHIFT + TURN**: the next heading |
| **INFO** on a row | what it does. INFO or BACK returns |
| **SHIFT + BACK** | closes it from any page |
| **HOLD MENU** | the stock settings: Player settings |
| **SHIFT + MENU** | the stock menu |
| **hold both SHIFT buttons** | the **panic button**: all mods off, on any screen. Again: all settings return |

The first page starts with what you change in a set, as far as All mods. All groups are below it. **Loading** has Autoplay, Load lock, where songs start, hot cues, auto cue and Trim helper.

Items: View, Number of decks, Layout, CDJ View settings or VJ View settings, Beat FX, Color FX, Loading, All mods, Screen, Browse and songs, Decks, Pads, stems and cues, FX and EQ, Radio and Automix, Safety, Fun, Player settings, Setup and help, Advanced.

**How long a change lasts**

- **Until power off.** To keep it, write it in `ExtendRR.txt` or save a [profile](#profiles).
- **Player settings stay after power off**, as if you had set them in UTILITY: Load lock, Quantize, Auto cue, EQ curve, brightness and others. **Master level: going back up makes the sound 6 or 12 dB louder at once.**
- Autoplay ON switches Auto cue off. That is stock.

**Good to know**

- Green is active now, white is only selected. A grey row says why it cannot be changed. A row that would do nothing is hidden.
- If you switch a feature off, its buttons are stock at once.
- UTILITY, the stock song list and GRID ADJUST have rows that open them, for settings that exist only there.

**Menu:** Menu > Setup and help > Menu and tips: **Menu size** (FULL SCREEN, SMALL) and its transparency, **Menu opens** (FIRST PAGE, LAST PLACE), **Close after a choice**, **Menu style** (PROFESSIONAL; ORIGINAL is the small look of RRMODS 1.1.0, without Player settings), **Lock settings** in Safety.

### Profiles

Change many settings at once, or save your own. Some come ready:

| Profile | What it does |
|---|---|
| **DEFAULT** | the settings from power-on. The way back from any other |
| **STOCK** | stock screens and buttons. **SHIFT + MENU** opens the ExtendRR menu |
| **CLUB** | warnings on, hot cues protected, settings locked |
| **MINIMAL** | both waveforms and little else. Two warnings stay on |
| **MY OWN** | **Save current settings**, or **Save as new profile**: up to twelve |

- **Write a name:** TURN to a letter, PUSH enters it, BACK deletes one, SHIFT + TURN moves faster. SAVE is at the left end. **Edit a profile** overwrites, renames or deletes it.
- **Undo last profile** goes back, up to three times. If a deck plays, or Song rescue or warnings change, PUSH twice.
- A profile never starts or stops music, and lasts until power off. With locked settings only DEFAULT and Undo work.
- Your profiles are files in the folder `ExtendRR_PROFILES` on the ExtendRR stick, with lines as in `ExtendRR.txt` (`eq_style` is the whole EQ). You can copy, share and rename them. The first 12 are read.

**Menu:** Menu > Setup and help > Profiles.

### Guide on the player

A short text for every feature, on the player: what it does, its buttons and its settings. It starts with **I want to ...**, the common tasks.

**TURN** scrolls, **PUSH** opens a text and then the next one, **BACK** goes back. **INFO** on a menu row opens the text for that row. Studio has the same texts under Learn > The guide.

**Menu:** Menu > Setup and help > Guide.

### SHIFT

Three rules: SHIFT + a button at the top opens a screen, SHIFT + a deck button changes that deck, SHIFT + a knob is fine control.

- **Hold SHIFT** for a moment: the SHIFT page lists the buttons for the current screen, those of this screen first. With a third or fourth deck on the screen it leaves out the stock pages; the page **Buttons** in the menu has them all. Let go: it closes. A quick combination does not open it.
- **Hold SHIFT and TURN** on the decks: STOCK, CDJ VIEW, VJ VIEW. Let go to open it.

**Menu:** Menu > Setup and help > Menu and tips > SHIFT help.

### Tips

A line with the main buttons when a screen opens, and a hint at the right moment, for example when a song has no stems. It closes after four seconds or with any button.

ON, FIRST TIME ONLY (default) or OFF. No tips appear while the room hears two decks.

**Menu:** Menu > Setup and help > Menu and tips > Tips.

### Screenshots

**SHIFT + REC** saves a picture of any screen on the ExtendRR stick, as `ExtendRR_LOG/screenshots/shot-1.png` and so on.

While you record to that stick, or while it is out or almost full, up to 9 pictures wait. They are lost at power off. During a recording, REC alone only ends the recording.

**Menu:** Menu > Advanced > Screenshot.

### Leaving features out

A feature that is off is still in the menu. One line in `ExtendRR.txt` leaves features out completely, from the next power-on: no memory, no button, no menu row.

```
leave_out = arcade, demo, radio
```

**The names:** `cdj view`, `vj view`, `clips`, `tips`, `song list`, `preview`, `radio`, `automix`, `arcade`, `movies`, `demo`, `beatmatching`, `instant sample`, `sample pad`, `waveform`, `bar numbers`, `playhead`, `page lights`, `keys`, `beat fx`, `beat fx extra`, `fx page`, `fx chains`, `fx more`, `beat fx time`, `color fx`, `aux knob`, `mic eq knobs`, `eq style`, `slip`, `beat jump`, `jog adjust`, `gate cue`, `hot cue protect`, `song start`, `trim helper`, `fast load`, `pad lights`, `stems`, `flac`, `keep songs`, `tempo ranges`, `tempo glide`, `slider guard`, `launch on bar`, `light master tempo`, `set list`, `telemetry`, `track memory`, `set preflight`, `terminal`, `performance`, `headroom test`, `tests`, `groovebox`, `deck 3`, `deck test`, `probes`, `open library`.

- Some need another: without `song list` no `preview`, `radio`, `automix`, `track memory` or `set preflight`. Without `waveform` no `open library` or `cdj view`, and without that no `vj view`, `clips`, `arcade`, `movies` or `demo`. Without `beat fx extra` no `fx page`, `fx chains` or `fx more`.
- The menu, All mods, warnings and Save log are always there. An unknown name is ignored.

---

## Settings: `ExtendRR.txt`

One `name = value` on each line. Text after `#` is ignored. **A setting without a line has its default**, so you add only what you want to change. To switch something off, write `slip = off`.
Keep at least one setting in the file: an empty file is refused. The file of an older version still works.

In the table, `on` / `off` with no other note is on by default.

**Menu, screens and lists**

| Setting | Values |
|---|---|
| `start` | `extendrr` (default) / `stock`: the screens after power-on |
| `view` | `cdj view` (default) / `vj view` / `player`: the main screen. `player` is stock |
| `mods` | `on` (default) / `off`: `off` starts with the stock player |
| `leave_out` | names, with commas: [Leaving features out](#leaving-features-out) |
| `menu` | `on` / `off` |
| `menu_size` | `full screen` (default) / `small` |
| `menu_alpha` | `0` to `255`, default 235: how solid the small menu is |
| `menu_opens` | `first page` (default) / `last place` |
| `instant_settings` | `off` (default) / `on`: closes after a choice that changes the deck screen |
| `menu_style` | `professional` (default) / `original` |
| `club_lock` | `open` (default) / `locked`: Lock settings |
| `screen_keys` | `extendrr` (default) / `stock`: `stock` swaps the buttons with and without SHIFT |
| `menu_screen`, `info_screen` | `extendrr` (default) / `stock`: what MENU and INFO open on the decks |
| `call_keys` | `extendrr` (default) / `stock`: SHIFT + CALL < and > open FX page and Groovebox |
| `shift_help` | `on` (default) / `off`: the SHIFT page |
| `tips` | `first time only` (default) / `on` / `off` |
| `pagelights` | `on` (default) / `off`: page lights, from the next power-on |
| `song_art` | `large` (default) / `small` / `off`: covers |
| `keys` | `exported` (default) / `camelot` / `classic` / `openkey` / `off` |
| `browse` | `on` / `off`: the library reader. The list, song info and Radio need it |
| `browser` | `mods` (default) / `stock`: the list that BROWSE opens |
| `list_foot` | `extendrr` (default) / `stock`: the decks below the list |
| `foot_phones` | `on` (default) / `off`: a headphones sign there |
| `foot_wave` | `colour` (default) / `stock` / `white`: the waveforms there |
| `list_inside` | `off` (default) / `on`: Show contents, the list in two halves |
| `list_middle` | `artist` (default) / `album` / `label` / `genre` / `comment` |
| `list_last` | `time` (default) / `rating` / `year` / `plays` / `date added` / `color` |
| `tag_list` | `extendrr` (default) / `up next` / `stock`: what TAG TRACK and TAG LIST work on. With `stock`, SHIFT + TAG LIST opens UP NEXT |
| `galaxy` | `on` (default) / `off` / `stars` / `islands` / `names`: song map, and its looks |
| `galaxy_knob` | `left and right` (default) / `up and down`: TURN on the map |
| `preview` | `on` (default) / `off`: MP3, FLAC, WAV, AIFF and AAC |

**CDJ View, VJ View and waveforms**

| Setting | Values |
|---|---|
| `cdjview_layout` | `stacked` (default) / `double` / `single` / `vertical` |
| `cdjview_look` | `waveforms` (default) / `classic` |
| `cdjview_zoom` | `normal` (default) / `1 bar` / `2 bars` / `4 bars` / `8 bars` / `16 bars` / `32 bars` / `64 bars` / `whole song` |
| `cdjview_meter` | `slide` (default) / `step` / `off`: phase meter |
| `cdjview_cues` | `large` (default) / `small` / `off` |
| `cdjview_other` | `off` (default) / `on`: the waveform of the other deck |
| `cdjview_phrase` | `off` (default) / `on`: sections |
| `sections` | `key` (default) / `rekordbox` / `off`: section names |
| `cdjview_bars` | `off` (default) / `on` / `beats`: bar numbers, or beats from the playhead |
| `cdjview_key`, `cdjview_air` | `on` (default) / `off`: Key match; Fader, ON AIR |
| `cdjview_hide` | `nothing` (default) / `bpm` / `key` / `bpm and key` |
| `cdjview_file` | `off` (default) / `on`: `[FLAC]` beside the title |
| `cdjview_fps` | `20` (default) / `30` / `40` |
| `smooth_wave` | `on` (default) / `off` |
| `deck_colors` | `neutral` (default) / `mint-magenta` / `lemon-violet` / `cyan-pink` / `custom` |
| `deck_color_1`, `deck_color_2`, `deck_color_3`, `deck_color_4` | with `custom`: `mint`, `lemon`, `cyan`, `blue`, `pink`, `magenta`, `violet`, `white` |
| `vj_picture` | `aurora` (default) / `auto` / `lasers` / `party` / `pulsar` / `kaleido` / `tunnel` / `terrain` / `swarm` / `ring` / `wormhole` / `vortex` / `prism` / `nebula` / `ripple` / `hyper` / `hive` / `julia` / `crystal` / `clip` |
| `vj_favorites` | eight of these names, with commas: SHIFT + pad |
| `vj_sense` | `normal` (default) / `low` / `high` / `max` |
| `vj_tracks` | `on` (default) / `off`: `mini`, the mini waveforms. `full` is `vj_decks = on` |
| `vj_decks` | `off` (default) / `on`: both decks in full |
| `vj_pads` | `playing` (default) / `deck1` / `deck2` / `off` |
| `vj_lizard` | `off` (default) / `on` |
| `vj_clip` | `first` (default), or the name of a clip |
| `vj_clip_sound`, `vj_clip_beat` | `off` (default) / `on` |
| `wave` | `on` / `off`: 3-band waveforms |
| `wave_overview` | `on` (default) / `off`: also the overview |
| `wave_look` | `rekordbox` (default) / `3-band` / `bass` / `loudness` |
| `wave_colors` | `standard` (default) / `red` / `fire` / `ice` / `neon` |
| `bar_numbers` | `off` (default) / `on` |
| `screen` | `on` / `off`: allows the playhead to move |
| `playhead` | `left` (default) / `centre` |
| `phrases` | `on` / `off`: uses the phrases of rekordbox. Needs `wave = on` |

**Screen saver and splash**

| Setting | Values |
|---|---|
| `screen_off` | `10 min` (default) / `never` / `stock` / `1 min` / `2 min` / `5 min` / `20 min` / `30 min` / `1 hour` / `2 hours` / `5 hours` / `12 hours`: Screen saver |
| `saver_time` | `1 hour` (default) / `off` / `always`, or a time as above |
| `saver_picture` | `aurora` (default) / `none` / `auto` / `lasers` / `party` / `pulsar` / `kaleido` / `tunnel` / `terrain` / `swarm` / `ring` / `wormhole` / `vortex` / `prism` / `nebula` / `ripple` / `hyper` / `hive` / `julia` / `crystal` |
| `saver_light` | `2` (default) / `1` to `5` / `same` |
| `custom_sleep` | `at once` (default) / `off` / `1 min` / `2 min` / `5 min` / `10 min` / `20 min` / `30 min`: ExtendRR sleep |
| `stock_power_off` | `block` (default) / `allow` |
| `splash` | `explode` (default) / `transform` / `page turn` / `load` / `simple` / `instant` |
| `splash_length` | `long` (default) / `normal` / `short` |
| `splash_playing` | `full` (default) / `simple` / `none` |
| `splash_shift` | `on` (default) / `off` |

**Effects and EQ**

| Setting | Values |
|---|---|
| `rrfx` | `on` / `off`: all 8 Beat FX |
| `rrfx_select` | `1` to `8` or a name, such as `spiral`: selected at the start |
| `beatfx_echo`, `beatfx_reverb`, `beatfx_flanger` | MY BANK: `stock` (default), `delay`, `echo`, `spiral`, `reverb`, `trans`, `flanger`, `pitch`, `roll`, `trans gate`, `rev roll`, `filter`, `crush` |
| `fxtime` | `on` / `off`: free Beat FX time |
| `beatx` | `on` (default) / `off` / `backspin` / `revroll` |
| `fx_page` | `on` / `off` |
| `fx_page_size` | `all effects` (default) / `with decks` / `small` / `full screen` |
| `fx_pads` | `on` (default) / `off`: effects on the pads |
| `fx_tap` | `one effect` (default) / `stack` |
| `fx_more` | `on` (default) / `off`: seven more effects |
| `fx_chains` | `off` (default) / `on`: pairs |
| `fx_out` | `echo out` (default) / `cut` / `backspin`: SHIFT + FX ON/OFF |
| `spin_beats` | `2 beats` (default) / `1 beat` / `4 beats`: length of BACKSPIN |
| `colorfx` | bank 1: `stock` (default), `off`, or your own list |
| `colorfx_bank2`, `colorfx_bank3`, `colorfx_bank4` | your own list, or `stock` |
| `colorfx_my_echo`, `colorfx_my_pitch`, `colorfx_my_noise`, `colorfx_my_filter` | MY BANK: an effect or `stock`. Defaults: `filterecho`, `crush`, `sweep`, `vowel` |
| `parameter` | `on` / `off`: AUX knob as PARAMETER |
| `fxeq` | `on` / `off`: FX EQ |
| `fxeq_low_hz`, `fxeq_high_hz` | 40 to 2000 (default 250), 500 to 16000 (default 2500) |
| `riser` | `off` (default) / `on`: has priority over `fxeq` |
| `riser_knob` | `hi` (default) / `lo` |
| `riser_db`, `riser_hz`, `riser_sel` | -30 to -1 (default -6), 300 to 16000 (default 1000), 0 to 15 (default 5: the MASTER position) |
| `riser_debug` | `off` (default) / `on`: more lines in the log |
| `mixer` | `on` / `off`: Mixer extras |
| `eqcurve` | `stock` (default) / `djm600` / `wide` / `precise` / `sub` / `custom` |
| `eqcurve2` | the same for deck 2. No line: as deck 1 |
| `eq_from`, `eq_low`, `eq_mid`, `eq_high` | for `custom`: `stock` / `wide` / `precise` / `sub`; 60 to 400 Hz (default 250), 400 to 2500 Hz (default 1000), 1500 to 6000 Hz (default 2200) |

**Loading, decks and mixing**

| Setting | Values |
|---|---|
| `song_start` | `stock` (default) / `first beat` / `first bar` |
| `trim_helper` | `show` (default) / `auto` / `off` |
| `autoplay` | `on` (default) / `off`: the stock Autoplay also continues the ExtendRR list |
| `fast_load` | `off` (default) / `on` |
| `flac` | `on` / `off` |
| `slip` | `on` / `off`: slip, reverse and brake |
| `slipkeep` | `on` (default) / `off`: SLIP after load |
| `rev_key` | `slip hold` (default) / `hold` / `press`: SHIFT + DELETE |
| `jog_adjust` | `medium` (default) / `low` / `high`, or -8 to 8 |
| `jump` | `on` / `off`: beat jump pages 3 and 4 |
| `jump_remember` | `on` (default) / `off` |
| `gate_cue` | `off` (default) / `on` |
| `hotcue_protect` | `off` (default) / `on` |
| `tempo_ranges` | four numbers from 1 to 100, such as `4,8,16,50`, or `off` (default) |
| `tempo_own` | `1` to `100`, or `off` (default) |
| `tempo_glide` | `off` (default) / `8` / `16` / `32` / `64` beats |
| `tempo_guard` | `off` (default) / `10` / `30` / `60` seconds: TEMPO slider lock |
| `launch_bar` | `off` (default) / `on`: SHIFT + PLAY waits for the next bar |
| `mtlight` | `off` (default) / `on`: Light Master Tempo |
| `practice` | `off` (default) / `1` to `5`: beatmatching level |
| `deckc` | `off` (default) / `mix` / `headphones`: extra decks. They switch on with their first song |
| `deckc_decks` | `3 decks` (default) / `2 decks` / `4 decks` |
| `deckc_teach` | `off` (default) / `on`: Deck 3 lesson |
| `deckc_fader` | `fader 1` (default) / `mic knobs` / `left` / `right` / `empty`: Volume of 3/4. `fader 1` is CHANNEL |
| `deckc_vinyl` | `this side` (default) / `both sides` |
| `deckc_stock` | `swap` (default) / `waveform` / `strip` |
| `deckc_hand` | `on` (default) / `off`: DECK 1/2 selects 3/4 |
| `deckc_sync` | `on and off` (default) / `to the beat` |
| `deckc_cueoff` | `off` (default) / `on` |
| `deckc_stream_flac` | `off` (default) / `on`: Fast start on 3/4 |
| `automix` | `off` (default) / `on` |
| `radio` | `off` (default) / `on`: Next song is RADIO |
| `automix_key` | `off` (default) / `on`: SHIFT + SYNC |
| `auto_change` | `mix` (default) / `just start` / `manual` |
| `automix_style` | `smooth` (default) / `quick` / `cut` |
| `automix_next` | `list` (default) / `matches` |
| `radio_play` | `same vibe` (default) / `this list` / `everything`, or a genre such as `techno` |
| `radio_order` | `steady` (default) / `faster` / `slower` / `shuffle` / `in order` |
| `radio_key` | `move` (default) / `stay` / `any` |
| `radio_songs` | `all` (default) / `starred` / `never played` |

**Pads, stems and sounds**

| Setting | Values |
|---|---|
| `stems` | `on` / `off` |
| `stems4` | `off` (default) / `on`: also Decks 3 and 4 |
| `stems_page` | `on` (default) / `off` |
| `sample_pad` | `off` (default) / `on` |
| `sample_key` | `hot cue` (default) / `slip loop` / `beat jump`: the button to hold |
| `sample_volume` | `50` / `75` / `100` (default) / `125` / `150` % |
| `sample_load_ends` | `on` (default) / `off`: a new song ends it |
| `sample_1` to `sample_8` | `one shot` (default) / `hold` / `beat` |
| `catch` | `on` (default) / `off` |
| `catch_lows` | `auto` (default) / `cut` / `full`: the bass of the loops |
| `instant_sample` | `off` (default) / `on` |
| `groove` | `off` (default) / `on` / `demo` |
| `groove_synth` | `auto` (default) / `stab` / `keys` / `organ` / `dub` / `pad` / `pluck` / `sub` / `acid` |
| `pad_lights` | `off` (default) / `beat` / `chase` / `show` / `colour` |

**Safety, library and fun**

| Setting | Values |
|---|---|
| `keep_songs` | `on` (default) / `off`: Song rescue |
| `rescue_says` | `clear` (default) / `sign only` / `silent` |
| `rescue_stock`, `rescue_jump`, `rescue_list` | `on` (default) / `off`: with all mods off, Quick restart, IN MEMORY |
| `rescue_share` | `off` (default) / `on`: one copy for both decks |
| `rescue_screen` | `off` (default) / `on`: after USB STOP the stock screen keeps the song of a deck that plays from memory |
| `warnings` | `on` (default) / `off` |
| `warn_next`, `warn_room`, `warn_red`, `warn_stick`, `warn_busy` | `on` (default) / `off`: other deck empty, recording room, master in the red, slow stick, player busy |
| `warn_fader` | `off` (default) / `on`: a deck plays and nothing is heard |
| `warn_grid` | `off` (default) / `on`: Grid check |
| `sound_guard` | `on` (default) / `off`: restarts the sound output if it stops, also with all mods off |
| `safety_net` | `on` (default) / `off` |
| `set_list` | `on` (default) / `off` |
| `set_timer` | `off` (default), `on`, or 5 to 600 minutes |
| `preflight` | `off` (default) / `on` |
| `track_memory` | `off` (default) / `on` |
| `open_library` | `off` (default) / `on`: [Open Library](#open-library-experimental) |
| `grid_bpm_range` | `60-120` / `70-140` / `80-160` / `100-200` (default): the tempo range of its beat grid |
| `movies` | `on` (default) / `off` |
| `rickroll_key` | `off` (default) / `on`: SHIFT + MASTER |
| `demo` | `off` (default) / `start` / `when idle` |
| `tap_timing`, `race_colours` | written by the arcade |

**Performance, tests and logs**

| Setting | Values |
|---|---|
| `monitor` | `off` (default) / `sign` / `on`: On-screen meter |
| `stock_covered`, `screen_rest` | `on` (default) / `off`: Skip hidden waveforms, Pause hidden screen: they rest while a view covers them. [Measured](PERFORMANCE.md) |
| `reverb_rest` | `on` (default) / `off`: the stock REVERB rests once its tail is silent. [Measured](PERFORMANCE.md) |
| `wave_quick` | `on` (default) / `off`: draws stock waveforms faster. [Measured](PERFORMANCE.md) |
| `graphics_chip` | `on` (default) / `off`: VJ View by chip |
| `test_profile` | `standard` (default) / `support` / `developer`: Test mode, from the next power-on |
| `tests` | `off` (default) / `all` / `stick` / `screen` / `sound` / `lights` |
| `fullcheck`, `profile` | `off` (default) / `run` |
| `headroom` | `off` (default) / `run` / `log` |
| `find_savings` | `off` (default) / `all` / `switches` / `load` / `sound` / `facts` / `graphics` |
| `decktest` | `off` (default) / `quick` / `long` |
| `deckdemo` | `off` (default) / `start` |
| `terminal` | `on` (default) / `off` |
| `telemetry` | `off` (default) / `on` |
| `log_autosave` | `on` (default) / `off`: with telemetry, saves while no deck plays |
| `log_usb` | `off` (default) / `on`: saves the log every 5 seconds |
| `log_names` | `off` (default) / `on`: song names in the log, not codes |
| `cpu_log`, `debug` | `off` (default) / `on`: more in the log, for bug reports |

**Your own Color FX banks:** a list of `effect button` pairs, such as `colorfx_bank2 = space dubecho, crush pitch`. A button that is not in the list stays stock.

- Effects: `crush`, `sweep`, `space`, `noiseplus`, `pitchplus`, `jet`, `gatecomp`, `filterecho`, `tremolo`, `zip`, `classicsweep`, `vowel`.
- Buttons: `dubecho`, `pitch`, `noise`, `filter`.
- After about six changes of the banks without a power off, Color FX accepts no more until the next power-on.

---

## Install (each time you power on)

**The package.** Download `ExtendRR-v0.9.2.zip` from the folder [releases](releases/README.md), or from [the release page](../../releases), and unzip it.
To be sure that it is the file that was published, compare its SHA-256 with the one in `releases/SHA256SUMS.txt`: `shasum -a 256 ExtendRR-v0.9.2.zip` on a Mac,
`Get-FileHash ExtendRR-v0.9.2.zip` in PowerShell on Windows, `sha256sum ExtendRR-v0.9.2.zip` on Linux.

**Your own build.** To build `autoexec.bin` you need your own key and your own player's libraries. We cannot give them to you: [source/README.md](source/README.md).

**The stick.** FAT32, with both files at the top. Your music can be on the same stick. Formatting a stick erases it, so copy your music off it first. Windows' own window formats FAT32 only up to 32 GB.
Eject the stick from the computer before you take it out. ExtendRR stays on until power off, and you can remove the stick.
After a power off, insert it again, when the player has **fully booted**, and wait until the USB light stops blinking. On our player this took 3 to 13 seconds: use a fast stick.
`START-HERE.txt` in the package has the steps on one page. You can copy it to the stick too.

**Power:** ExtendRR keeps the player on while it runs (**Stock power off: BLOCK**), because waking from standby is a new start,
without ExtendRR. If you set that row to ALLOW, set **Auto power off** in Player settings (Power Management in UTILITY) to **NEVER**.

**Back to stock:** switch the player off and on without the stick. ExtendRR writes no program to the player. One page of the menu changes
stock settings, and these stay after power off, as if you had changed them in UTILITY:
**Menu > Player settings** (Autoplay, load lock, quantize step, load hot cues, AUTO CUE for each deck and its level, EQ curve, headphones, brightness).
Autoplay ON switches the stock AUTO CUE off. OFF switches it on again for the decks that had it, but only if you switched Autoplay on in the menu too, since the last
power-on. Otherwise switch AUTO CUE on again yourself: each deck has its own row there.

**Changing settings:** in the menu, until power off. To keep a change, edit `ExtendRR.txt` in Studio or on your computer and insert the stick again. A setting without a line
has its default, and [all settings](FEATURES.md#settings-extendrrtxt) can be added. A few apply only at the first insert after power-on: if you do not see a change,
switch the player off and on. Without `ExtendRR.txt` on the stick, `autoexec.bin` does nothing.

**An older stick:** `RRMODS.txt` is used if there is no `ExtendRR.txt`, and scores in `RRMODS_LOG` are still read.
New files are saved in `ExtendRR_LOG`. ExtendRR replaces [RRFX](https://github.com/DJJohanLi/xdj-rr-rrfx): all 8 Beat FX are still here.

---

## Troubleshooting

**In a hurry?** Hold both SHIFT buttons for half a second: all mods are off, and Decks 1 and 2 play on. If that does not help, switch the player off and on without the stick: it is stock again.

**To find out why,** open `ExtendRR_LOG/attempt-N/log.txt` on the stick (the highest N). The last `RESULT=` line shows
what happened:

| RESULT | Meaning |
|---|---|
| `LOADED` | Working. The `MODULE` lines show each part. |
| `ALREADY_LOADED` | Working. ExtendRR was already loaded since power-on. New settings are applied. |
| `RBP_IDENTITY_REFUSED` | The firmware is not 1.08. Nothing was changed. (Only in older versions of ExtendRR. This version writes no log in this case.) |
| `SETTINGS_EMPTY_REFUSED`, `SETTINGS_TOO_LARGE_REFUSED` | `ExtendRR.txt` is not a settings file. Nothing was changed. Save your settings to the stick again. |
| `OTHER_BUILD_..._REBOOT_FIRST` | Another version of ExtendRR (or RRFX, RRMODS) runs since power-on. It continues unchanged, with its own settings, and nothing from this stick was loaded. To change over, switch the player off and on with only this stick in. |
| `SELECT_OK_<name>` | `rrfx_select` selected that Beat FX. |
| `INJECT_FAILED_CHECK_LOG`, `..._CORE_NOT_CONFIRMED`, `..._CORE_UNKNOWN` | ExtendRR did not finish loading. Switch the player off and on before you play, and please report it (below). |
| anything else | ExtendRR did not load. Please report it (below). |

`MODULE <name> REFUSED` means that this feature did not start because something was not as expected. It changed nothing. The
other features still work.

**No log folder at all?** The stick must be FAT32, with `autoexec.bin` and `ExtendRR.txt` at the
top level. Insert it when the player has started completely. The player must be an XDJ-RR with firmware 1.08.
With any other player or firmware, ExtendRR does not start and writes nothing to the stick.

**Bug reports:** open a [GitHub issue](../../issues) and attach the logs of your folder `ExtendRR_LOG`. They can hold the names of your songs: the page
**Diagnose** of ExtendRR Studio makes a copy without names under **All logs without names, to share**, on your own computer.
Please do not send bug reports through social media.

## Small things we know about

- Beat jump **page 4**: very quick presses can be missed. Press at an even
  pace.
- **Stems**: after a long jump (beat jump page 3 or 4), a muted stem can be heard
  for a moment.
- **Key notation**: when you insert or remove a USB stick, the key on the decks can change
  for a moment between the exported style and the one you selected in menu > Screen > Key names.
- **Song rescue**: when you remove the stick, the colours of a waveform can change. The sound is not affected.
- **Screen saver and auto standby:** the stock screen saver works as before: with a song loaded and paused it waits about 100 minutes. The
  stock auto standby does not start while ExtendRR runs, see [Install](#install-each-time-you-power-on). For a screen that goes black with songs
  loaded, see [Screen saver](FEATURES.md#screen-saver).
- **ExtendRR creates a log folder** `ExtendRR_LOG/attempt-N/` on the stick each time you insert it, for bug
  reports. After `attempt-100` the folders move into `ExtendRR_LOG/old-1/` (then `old-2`, ...) and
  the count starts again. You can delete the `attempt` and `old` folders at any time to save
  space. Keep the other files in `ExtendRR_LOG`: they are your screenshots, tag list, favourites and scores.
