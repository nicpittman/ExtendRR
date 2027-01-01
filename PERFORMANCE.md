# Performance, before and after

ExtendRR adds screens and effects to a player that was not built for them. So it also takes work away from it. This page has the measured numbers,
with their conditions and their gaps.

**One player so far:** one XDJ-RR with firmware 1.08, December 2026, with 0.8.15 and 0.8.16, two private builds before 0.9.2. [Yours would help](#measure-your-own-player).

## In short

| Songs playing, mean of three runs | Core 0 busy, before | after | Less |
|---|---|---|---|
| Stock screen | 85 % | 60 % | 25 points |
| CDJ View | 62 % | 35 % | 27 points |

With CDJ View on and the savings on, core 0 has more time left than with the stock screen and without them. Every run is below.

The player has two processor cores. Core 0 does the screens and reads the songs, core 1 does the sound and the effects. "Before" is ExtendRR with
its savings switched off, so it does the work that the stock player does. "After" is ExtendRR as it is delivered.

## Every run

From the [Performance profile](docs/TESTS-AND-LOGS.md#performance-profile), a test that anyone can start. Each number is the mean of 8 seconds.

**The stock screen, without a picture of ExtendRR:**

| Run | Core 0, before | after | Core 1, before | after | Longest sound block, before | after |
|---|---|---|---|---|---|---|
| 0.8.15 | 86.4 % | 62.3 % | 59.6 % | 47.8 % | 740 us | 597 us |
| 0.8.16, run 1 | 83.7 % | 60.2 % | 57.3 % | 47.0 % | 634 us | 504 us |
| 0.8.16, run 2 | 85.2 % | 57.5 % | 51.8 % | 54.4 % | 671 us | 603 us |

**CDJ View over it, with the stock screen drawn on under it, and at rest:**

| Run | Core 0, before | after | Core 1, before | after | Longest sound block, before | after |
|---|---|---|---|---|---|---|
| 0.8.15 | 64.1 % | 33.5 % | 55.2 % | 50.2 % | 639 us | 572 us |
| 0.8.16, run 1 | 62.8 % | 37.2 % | 53.9 % | 49.9 % | 500 us | 459 us |
| 0.8.16, run 2 | 58.0 % | 34.6 % | 78.2 % | 73.9 % | 606 us | 574 us |

A sound block has to be ready every 1,451 us. A longer one is a gap you can hear, so the **longest** block counts, not the mean. No block came too late
in these runs.

Two songs played, but the second run of 0.8.16 is a special one: decks 3 and 4 were loaded, and in the CDJ View part they played too. So core 1 is busier there. The
REVERB was not running on, so there was nothing to save on core 1 with the stock screen.

## What brings it

| Saving | What the stock player does | What ExtendRR does | Setting |
|---|---|---|---|
| Quick waveform | takes a lock for every column of the waveform, and with it raises and lowers the priority of a thread | leaves out that lock, which this drawing does not need. The same picture | `wave_quick` |
| Rest the screen | goes on drawing and copying its own screen, 20 times a second, when another picture covers it. One update costs 6 to 9 ms | draws it once a second, and completely before it can be seen again | `screen_rest` |
| Rest the REVERB | goes on calculating the REVERB for ever after Beat FX OFF: 138 us of each block, 9.5 % of core 1, for something that cannot be heard | stops when the tail is under -280 dB. The sound is the same, bit for bit | `reverb_rest` |

Longest rests seen in one evening: the REVERB 34 minutes, which saved 198 seconds of core 1; the hidden screen 37,391 updates, 293 seconds of core 0.
Each saving has its own switch: Menu > Advanced > Performance.

## What it costs

| Two songs playing | Core 0 | Core 1 | Longest sound block |
|---|---|---|---|
| Stock screen | 58 to 62 % | 47 to 54 % | 504 to 603 us |
| CDJ View | 34 to 43 % | 50 to 51 % | 547 to 580 us |
| VJ View, from the calmest to the heaviest picture, one run | 36 to 44 % | 60 to 83 % | |
| Four decks with effects | | | 1,170 us, 81 % of the time there is |

VJ View is the most expensive part, and it works on the core that also does the sound. That is why it cannot be used together with four decks.

## What these numbers do not show

- **Not measured without ExtendRR.** A player with nothing on it cannot measure itself. Before the first saving existed, seven runs with the stock screen gave 78 to 92 %
  for core 0. That agrees with the 84 to 86 % "before".
- **The order is not mixed.** The two halves of a pair were measured one after the other, at different places in the songs. The test **Find savings** repeats each one on, off,
  off, on from the same place. It has not run to its end with two songs on a player yet.
- **One player.** Other sticks and other songs give other numbers.
- **Not measured:** the temperature, and what the player saves when it is not playing.

## Measure your own player

At home, not in a set: about 6 minutes, two songs playing.

1. Use the Beat FX **REVERB** once, on and off.
2. Choose **Menu > Advanced > Test mode: SUPPORT** and switch the player off and on. Then **Menu > Advanced > Tests > Performance profile**, **PUSH**, **PUSH**. Leave the player alone until the result is shown.
3. For the better comparison, about 13 minutes: **Find savings**, choose **ALL**.
4. Leave the log without names: [logs/README.md](logs/README.md).

In a copy of this repository, `node studio/tools/compare-players.mjs LOG LOG` puts the logs of several players side by side, before and after included.

## Publish a number here

Only with its conditions: which build, how many songs, how long, how many runs. The longest block, not the mean. At least three runs of "before" and "after". A
number that disappears in the spread is written down as "not proven", not left out. The emulator counts instructions, it never proves a time.
