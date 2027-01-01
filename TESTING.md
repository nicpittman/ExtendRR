# What has been tested

Tests on a computer find many faults, but only a real player shows how ExtendRR sounds and feels. So this page keeps the two apart.
It is a beta: try it at home before you take it to a set.

## On a real XDJ-RR

Everything so far was at home, nearly all of it on one player with firmware 1.08.

| Version | Time | What came out |
|---|---|---|
| **0.9.2**, the last build before the download | 17 minutes | No crash. Three decks, nine Color FX, one Beat FX and USB STOP. [The log](logs/~0f38/v0.9.2-log-22.txt) |
| **0.8.18**, late | 16 minutes, 100 seconds with four decks | No crash, no gap in the sound |
| **0.8.18**, early | 8.6 hours | No crash, the sound output never stopped |
| **0.8.17** | about 20 hours, 4.5 of them with sound | The sound output stopped once after USB STOP. It froze once after a test for developers, which is not in the public menu |
| **0.8.6 to 0.8.16** | 30 hours, 19 starts | No crash, and every feature started |

The 0.8 versions were private builds. Two more players have run 0.8.17. [A log from yours would help](logs/README.md).

**Not done yet:** a night in a club, a whole set with four decks, a long run of 0.9.2, 0.9.2 on a second player, and rekordbox on a connected computer.

## Feature by feature

**Used** features were at work in at least 4 of those 19 starts, or for hours in later ones. **A little** means only a few times.

| Feature | On a player | Good to know |
|---|---|---|
| Song list, CDJ View, menu | Used | |
| FLAC files | Used | |
| FX page, banks of Color FX | Used | |
| Song rescue | Used | With four decks, one song had no room in memory. Waveform colours can change when the stick is removed |
| VJ View | Used | The heaviest pictures run slower. Not together with four decks |
| Decks 3 and 4 (experimental) | Used, Deck 4 less | With four decks and effects the processor is nearly full. ExtendRR paused them twice for that reason |
| All mods off and on | Used | |
| Arcade | Used | |
| Screen saver | Used | The dimming before the black screen is new |
| Trim helper | Used | It shows the loudness. Nobody has said yet whether it helps |
| Stems on Decks 1 and 2 | A little | |
| Preview | A little | 19 songs played, 2 were refused for their file type |
| Slip, reverse, song map, screenshots | A little | |
| Radio and Automix (experimental) | A little | One Automix transition ran to its end |
| Groovebox (experimental) | A little | Hard to learn. Off by default |
| DOOMRR (experimental) | A little | Two short games, no gap in the sound. Not enough memory with four decks loaded |
| Fast load, Light Master Tempo | A little | Off by default |

**Repaired, but not seen again on a player yet:** without a stick the player switched itself off after 20 minutes, and ExtendRR now keeps it on. And when the
sound output stops, ExtendRR now starts it again.

### Waiting for a first run on a player

These have only passed their tests on a computer. Tried one? [Tell us](SUPPORT.md): one report is enough to take it off this list.

- **Off by default:** Open Library, stems on Decks 3 and 4, Fast start on 3/4, bar numbers on the stock screen, `rescue_screen`, `rescue_share`,
  and the warning for a deck that plays but is not heard.
- **Screen and lights:** Smooth waveform, 30 and 40 frames, the 3-BAND colours, the dimming before the black screen, the newer pictures of VJ View and its decks in full.
- **Sound and effects:** how LEVEL/DEPTH waits for its old place after SHIFT, MIC EQ LOW as the volume of the noise riser, and the corrected choice of
  transitions in Automix.
- **Messages and help:** the warnings on one line, parts of the Tests page, Find Savings, and the deck demo.
- **Fun:** Movies, Beatmatching practice, the map of DOOMRR, and how smoothly a clip made in Studio plays.
- **Files:** AAC in Preview and on Decks 3 and 4.

## Is there enough time for the sound?

The player needs a new block of sound every 1.451 ms. One late block is a gap, so the **longest** one counts, not the average.

| | Longest block | Share of the time |
|---|---|---|
| Two decks | 0.54 ms | 37 % |
| Four decks with effects | 1.17 ms | 81 % |

Four decks together with the heaviest picture of VJ View left gaps, so the two cannot be switched on together. More numbers: [PERFORMANCE.md](PERFORMANCE.md) and
[HARDWARE.md](HARDWARE.md#headroom-how-much-of-the-player-is-still-free).

## On a computer

Every build has to pass all of these. How to run them: [CONTRIBUTING.md](CONTRIBUTING.md#tests).

| Tests | What they show | What they cannot show |
|---|---|---|
| **Player code**, `make check` | logic, memory faults, races | anything about a real player |
| **Studio**, `make check` | every row of the menu, every setting, the manual | sound, speed, touch, lights |
| **Emulator**, `make player` | every feature starts, draws the right picture, and gives everything back | sound, speed, touch, lights |
| **Start from the stick**, `make player` | it can be interrupted anywhere, and does nothing on another firmware | a real stick |

After that comes a list of tests by hand on a player. **The rule for a beta:** a wrong pixel may happen. A gap in the sound may not.

## Test your own player

At home, not in a set. The tests only read and measure, unless a card says something else.

1. Choose Menu > Advanced > **Test mode: SUPPORT**, and switch the player off and on.
2. Open Menu > Advanced > **Tests**:
   - **Quick check**, **Full check, hands off** and **Hardware check** run by themselves.
   - **Controls** asks you to use every button, knob and wheel once.
3. Share the log, without names: [logs/README.md](logs/README.md).
