# What comes next

A direction, not a promise, and without dates. What is there now: [FEATURES.md](FEATURES.md). What has been proven: [TESTING.md](TESTING.md).

## Now: a beta that people can trust

No new features until these are done.

- Show that the sound output does not stop after USB STOP any more. It did once. The likely cause is removed, and Sound guard restarts the output.
- More players. Nearly everything we know comes from one XDJ-RR. [Yours would help](logs/README.md).
- Whole sets with the settings as they ship, with the logs kept.
- Four decks with effects, loops and quick loading, all at the same time.
- A computer with rekordbox takes control while ExtendRR runs: try it on a player.
- The old stock screen that flashes when a page of the menu opens.

## Version 1.0

When several players have played whole sets with it, and no fault of the sound and no crash is open. Versions 0.9.x before it are repairs.

## After that

- **Key shift and key sync**, the first big feature after the beta. Key shift moves a song up or down by semitones without changing its tempo. Key sync
  matches it to the other deck. Decks 3 and 4 come first, off by default, and the processor is measured on a player. Decks 1 and 2 only follow if that
  sounds good and leaves enough to spare.
- Beat FX and Color FX on Decks 3 and 4, and Deck 3 or 4 as the MASTER.
- Stems on decks 3 and 4, longer FLAC files on the extra decks, dimming before sleep: they are there and off, until they have run on a player.
- A calmer screen with four decks.
- Songs on a stick without a rekordbox library in the ExtendRR song list. [Open Library](FEATURES.md#open-library-experimental) is a first step: a waveform and a beat grid to look at. It is there and off, until it has run on a player.
- Fewer ties between the modules, so that a mod is one folder and nothing else.
- Studio's emulator built by GitHub, not kept in the repository.
- Signed releases.

## What you could work on

Pick anything here. For something small, just send a pull request. For anything larger, [open an issue](../../issues) first, so that nobody does it twice.
How to build and test: [CONTRIBUTING.md](CONTRIBUTING.md). Paths below start in `source/src/mods/`, unless they say otherwise.

### With an XDJ-RR, no code

The most useful help there is. Try it at home, and send your logs [without song names](logs/README.md).

| Try this | Why |
|---|---|
| Play for two hours with the settings as they ship | Nearly all long sessions come from one player |
| Load two songs, press **USB STOP**, then PLAY | Once, with an earlier build, the sound stopped. The likely cause is removed, and Sound guard restarts the output: not yet seen at work |
| Connect a computer with rekordbox while ExtendRR runs | Nobody has tried it. Not in a set |
| Run **Full check, hands off** (Menu > Advanced > **Test mode: SUPPORT**, then off and on, then Tests) | Shows whether other players have as much to spare as ours |
| Play an AAC file (.m4a) on Deck 3 and in Preview | It has only run in the emulator |
| Use anything on the list [Waiting for a first run on a player](TESTING.md#waiting-for-a-first-run-on-a-player) | One report that it works is enough to take it off |

### A good first change

| What | Where to start |
|---|---|
| The line below the song list shows a deck as empty when its stick is gone, though its song plays on from memory | `browse/deckfoot.c`, function `real()`. `keep/keep.h` has the answer: `xrr_keep_sounds()` |
| Run the tests on Windows with WSL, and write down what trips you up | [CONTRIBUTING.md](CONTRIBUTING.md#one-test-by-name) |
| Any sentence on the player or in the manual that you had to read twice | the strings of the mod, or [FEATURES.md](FEATURES.md) |

### Larger, and no player needed to begin

| What | Where to start |
|---|---|
| Cyrillic, Greek and Japanese letters are shown as `?` in the song list | `browse/letters.c`, and the font: `source/tools/gen_ui_font.py`. The font has to stay small |
| Stems with a 96 kHz profile, OverCue's default, are refused | `stems/stembank.c`. The processor has little to spare, so measure it |
| Apple Lossless and HE-AAC files do not play on decks 3 and 4 or in Preview | `decks/`, where the other formats are decoded |
| VJ View pictures that cost less | `visual/`. `source/tools/visual_cost.sh` measures them on a computer |
| Shorter functions and fewer ties between modules | `python3 source/tools/check_tangles.py` counts them. The numbers may only go down |

### Needs a player to finish

| What | Where to start |
|---|---|
| Very quick presses on beat jump page 4 can be missed | `jump/` |
| A muted stem can be heard for a moment after a long jump | `stems/` and `jump/` |
| The graphics chip copies VJ View to the screen (`graphics_chip`). It has run once at home. Numbers from other players help: the log line `CHIP_PICTURES` says what it saves | `platform/chip.h`, [HARDWARE.md](HARDWARE.md#the-graphics-chip) has the numbers |
| Let the graphics chip enlarge VJ View too. A simulation shows bands in dark areas, because it does not mix neighbouring colours as our own code does, and the saving is about 1 ms a picture | `visual_post.c`, `gfxtest/` has a test |
| Deck 3 or 4 as the MASTER | `deckc/`. Open an issue first: it touches how the player keeps time |

**New ideas** are welcome as an issue. During the beta we add no new features to ExtendRR, but you can build your own mod now: [EXTENDING.md](EXTENDING.md).

Something missing? [Open an issue](../../issues), or see [how to help](CONTRIBUTING.md).
