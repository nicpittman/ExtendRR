# Technical notes

Facts for developers and for reading a log, which are not in [FEATURES.md](../FEATURES.md) because a DJ does not need them. How a module works is at the top of its source file.

## Lines in the log

| Line | From |
|---|---|
| `FINGERPRINT` | at the start of each log and with every check: processor, clock, temperature, memory, firmware, kernel, graphics driver, screen layers, USB sticks, main settings. The player has a code like `~a1b2`, made from its network number. Never written: that number, the serial number and the name of a stick |
| `TEST_PROFILE developer, settings 1a2b3c4d` | the test mode, and a number for the settings. The same number means the same settings |
| `TEST_END` | the test, why it ended, how far it was. After USB STOP nothing is written for 6 seconds |
| `HEADROOM`, `DECKTEST` | the measured values, for the deck test with the limit beside each |
| `GRIDCHECK` | Grid check: the measured values |
| `GRIDLOG` | one line for each loaded song: Grid check against a second, finer method. Needs Debug log and Error messages on. No grid is moved |
| `SPLASH` | why the power-on picture waited, was skipped or ended early |
| `RISER_STATE` | the noise riser: look here if it is silent on MASTER, then try `riser_sel` |
| `CHIP_OFF` | why the graphics chip no longer copies VJ View |

After 1 MB, Log to USB continues in `log-1-part2.txt`. `debug = on` writes up to 20 lines a second and 1 MB in total.

## Performance profile

One fact a line, `PROFILE_<WHAT> name=value`.

- Before the screens: `AREA` and `BLOCK` (the memory of the player's program and of ExtendRR), `LIB`, `DEVICE`, `TASK` (every thread and what it waits for), `PROCESS`, `KERNEL`, `MEMINFO`.
- `WHERE` is the place where a thread last called the system, **not where it spends its time**. Do not add these numbers up.
- Then `STEP` (how busy each core is on a screen), `SOUND` (a block of the sound: mean, longest, gap), `SCREEN`, `THREAD`, `HOOK`, `INTERRUPT`, `CLOCK`, `PIECE` (parts of known length, to convert emulator counts into time), `EFFECT`, `MEMORY`, `COPY`, `STICK`, `SUMMARY`, `END`.

It opens no driver and no sensor. The clock is calculated from a task of known length. `python3 source/tools/profile_read.py extendrr_log.txt` reads the lines. With two logs it shows what became slower or faster.
`node studio/tools/compare-players.mjs <log or folder> <another>` compares two players: [HARDWARE.md](../HARDWARE.md#7-compare-players).

## Find savings

Each saving runs on, off, off, on, 20 seconds each, from the same place of the same songs. What brings less than two equal quarters differ is **not proven**. A point is one hundredth of one processor.
In the load part the effects run on a copy and Deck 3 is silent. The sound part counts every block in steps of 25 us, and what ran in the ten longest.

`PROFILE_BEGIN kind=savings`, then `QUARTER` and `SAVING`; `LOAD`, `GOOD`, `MOST` and `YARDSTICK`; `NEAR` (blocks in steps of 25 us); `PART`, `LONG` and `WAITED` (the longest blocks); `COST` (what the counting takes); `FACT`, `CACHE`, `READING`; `AFTER` (a Beat FX after it is switched off); `SUMMARY`, `END`.

A new saving needs one line in `source/src/mods/rest/savings.c`: its setting, its module, its name and the screen on which it works.

## Limits and measurements

- **Song rescue** uses at most 128 MB, and 80 MB stay free. With large songs on Decks 3 and 4, a playing Deck 1 or 2 still gets up to 8 MB, and then 64 MB stay free. It pauses for two minutes when a read takes over 0.3 s, or when sound ahead or memory runs low.
- **Trim helper:** against a loudness measurement of 77 songs the typical error was 0.4 dB, nine of ten were under 1.3 dB, and one was 5 dB.
- **Noise riser:** a 1 kHz low-cut at 24 dB/oct, a dense stereo reverb with +5 dB above 6 kHz. MIC ON, TALKOVER and All mods OFF fade it out within 20 ms. The noise gives way above -0.4 dBFS. The MIC LEVEL knob is analogue, so the firmware cannot read it.
- **Pause silent REVERB:** the tail takes about 9 seconds at 25 %, 41 seconds at 50 %, 4 minutes at 75 %, and never ends at 100 %.
- **Grid check** needs a kick on every beat for a large part of the song, and the rekordbox file `.2EX`.
- **Look inside** and the terminal never open devices, pipes, links, `/sys` and most of `/proc`: reading them could freeze the player or change something.
- The texts of the tips are in `source/src/mods/tips/tips_text.c`.

## What is in ExtendRR, and what it reads from your player

**What is in it**

- ExtendRR's own code, and that of RRMODS by Johan Li and contributors, on which it is built. The loader is a separate program by Johan Li:
  [source/src/loader/ORIGIN.md](../source/src/loader/ORIGIN.md).
- Code and letters of others, each with its licence: [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md). The loader's program and the Doom
  program of DOOMRR also have parts of glibc and of GCC's runtime in them.
- Facts about firmware 1.08, in [`rr108.h`](../source/src/abi/rr108.h): addresses, checksums, and single instructions and numbers that must be
  there, at most ten in a row. ExtendRR compares them before it changes anything, so that it refuses on any other firmware.
- Short names from the stock screen (`SYNC ON`, `AUTO CUE LEVEL`), so that you find the same thing under the same name.

**What is not in it**

- No firmware of the player, no file or library from it, and no key. To build `autoexec.bin` you need your own key and your own player's libraries.
- No routine of the player's program, and no sentence of its messages: `source/tools/player_text.py` looks for those.
- No picture, letter, colour table or sound of the player.
- No music, film or sound of anybody: samples, clips and films are your own, from your stick.

**What it reads from your player, while it runs**

In memory only, and gone at power-off: the words of the player's messages and the blues of its waveform, for the same look, and the numbers of its
EQ curves, from which ExtendRR works out its own (`eq600.c`). Each is checked first. Besides them, what it needs to know: which songs are loaded,
where they are and how the controls stand. All sound that is the player's is still made by the stock code, in its place. Where ExtendRR
steps into it, single instructions or addresses are replaced in memory until power-off.
