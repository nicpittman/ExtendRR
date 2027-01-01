# Tests and logs

You need none of this to play. It helps to find a fault and to send a good report. **Do not run a test in a set.**

## Tests

Checks of the player. Each has a card that says what it needs. The result is **OK**, **LOOK AT THIS** or **NOT TESTED**.

**PUSH** opens a card, **PUSH** again starts it, **BACK** stops it at once. While it runs, PUSH makes its box small or large.

| Line | What it does | Time |
|---|---|---|
| **Quick check** | stick, screen and sound | 1 minute |
| **Controls** | every button, knob and jog wheel once. **The buttons do not control the player meanwhile: stop the music first** | 3 minutes |
| **Full check, hands off** | also headroom, extra decks and profile | 10 to 14 minutes |
| **Full hands-on** | [Full check](#full-check) and every button once | 20 minutes |
| **Hardware check** | graphics chip, screen, speed for stems | up to 4 minutes |
| **One test at a time** | each alone, also **Lights** and **Speed for stems** | |

**Test mode** decides what is there: STANDARD (default: Quick check, Lights, Controls), SUPPORT (also Full check, Headroom, Performance profile, Find savings) or DEVELOPER (all, with extra logs on). The menu saves it in `ExtendRR.txt`, and it counts from the next power-on.

**Good to know**

- **Some tests need two playing songs.** PUSH can load and start them: **the room hears them if the faders are up**. Radio, a game or the Groovebox must be off.
- A test that needs Deck 3 asks first, and loads its song again afterwards, paused and silent.
- **The log is saved on the stick after every test.** It has the player's hardware and settings, but no serial number, and codes instead of song names (Menu > Advanced > Anonymise logs).
- **Save log** in Menu > Advanced writes `ExtendRR_LOG/saved_log-1.txt`, and never overwrites one. **Log to USB** adds new lines every 5 seconds to `ExtendRR_LOG/log-1.txt`.

## Full check

Tests the whole player in about twelve minutes, and shows **GOOD**, **LOOK AT THIS** or **NOT TESTED** for each part.

1. Insert your stick and play two songs. Without them some parts are skipped.
2. Menu > Advanced > Tests > Full check, **PUSH**. About ten minutes run automatically. **PUSH** skips a part.
3. Then use every button, knob, fader and jog wheel once. **PUSH** skips one, **HOLD PUSH** a page, **TURN** opens another page.

- **In step 3 buttons, pads and jog wheels do not control the music, but knobs, faders and switches do.** Move them only a little and back.
- The result is in `ExtendRR_LOG/full_check-1.txt`, without song names. Studio reads it under Diagnose. **BACK** stops the check at any point.

## Headroom test

Shows how much processor time and memory is still free. It only measures, for about five minutes.

1. Play both decks with Master Tempo and a Beat FX on, as in a busy moment.
2. Menu > Advanced > Tests > Headroom test, **PUSH**, **PUSH**.
3. The box shows the busiest moment and its screen. The numbers are in `ExtendRR_LOG/saved_log-N.txt`.

Run it with All mods OFF to compare with the stock player. `headroom = log` writes a line every 10 seconds instead.

## Performance profile

Measures how much work each screen and effect is for the player, in about six minutes with two playing songs. It only reads, and stops before a gap in the sound.

Menu > Advanced > Tests > Performance profile, **PUSH**, **PUSH**. The result is on one screen and in `ExtendRR_LOG/profile-1.txt`, without song names. Studio reads it under Diagnose.

## Find savings (experimental)

Finds out which settings make the player lighter, and whether the sound is as good. About 13 minutes with two playing songs. **The screen changes, and All mods is off for a moment.**

1. Use the Beat FX **REVERB** once, on and off.
2. Menu > Advanced > Tests > Find savings, choose **ALL**, **PUSH**. **BACK** stops it. All settings return afterwards.

The parts are Savings, Load, Sound, Facts and, only in DEVELOPER, Graphics. The numbers are in `ExtendRR_LOG/savings-1.txt`. The load test does not start with the Groovebox on, and asks before it stops Deck 3.

## Performance

Shows while you play how busy and how warm the player is, and how much of the work is ExtendRR. The line at the top says **All good**, or what to switch off.

- **Processor 0** is the screen, **Processor 1** the sound and loading. Grey is stock, white is ExtendRR.
- **Sound** warns below 25 % free time and counts dropouts. **Memory** warns below 40 MB.
- **On-screen meter: SIGN** is a small light: green is good, amber is close to the limit, **red means the sound dropped out or is about to**. **ON** is a line at the bottom of every screen. **PUSH** in CPU and temperature does that too.

**Menu:** Menu > Advanced > Performance > CPU and temperature.

## Live log

The latest lines of the ExtendRR log, on the player. **TURN**: all lines, warnings, processor, buttons or sound. **PUSH**: pause, then TURN scrolls back.

**DECK 1** or **DECK 2** keeps the last four lines on the screen after you close the menu. Lines for buttons need Menu > Advanced > Debug log.

**Menu:** Menu > Advanced > Tests > Live log.

## File browser

The folders and files of your sticks and of the player. Read-only.

- **TURN** moves, **PUSH** opens, **BACK** goes back. In a text, TURN moves by lines and **SHIFT + TURN** by pages. **PUSH** changes between text and bytes.
- It starts with USB 1, USB 2, The player and ExtendRR files, and then opens where you were last.

**Menu:** Menu > Advanced > File browser.

## Look inside (experimental)

Processor, temperature, memory and files of the player, with a chart of the last minute. Read-only.

- The controls are those of the [File browser](#file-browser). Songs also show their parts: sound, cover, beat grid, phrases. With an open file, **SHIFT + TURN** goes to the next part.
- It never opens items that could freeze the player.

**Menu:** Menu > Advanced > Tests > Look inside.

## Terminal (experimental)

A read-only command line for the curious. You do not type: **TURN** to a command, **PUSH** to choose it, then its file or word.

- **BACK**: one step back. **HOLD BACK**: the empty line, then the menu. **SHIFT + TURN** scrolls. **SHIFT + PUSH** or `save` saves the text as `ExtendRR_LOG/terminal-1.txt`, **with the names of files you listed**.
- **SHIFT + pad**: `files`, `top`, `log`, `mods`, `free`, `df`, `dmesg`, `tour`. In `files` it opens a place.
- **Commands:** `tour` (start here), `help keys`, `top`, `cpu`, `free`, `ps`, `uptime`, `log`, `mods`, `hooks`, `profile`, `version`, `files`, `ls`, `ll`, `cd`, `cat`, `head`, `tail`, `grep`, `df`, `usb`, `mount`, `dmesg`.
- No command changes, starts, moves or deletes anything.

**Menu:** Menu > Advanced > Terminal. `terminal = off` hides it.

## Deck test: 3 decks, or 4?

Tests if this player has the power for one or two more decks. They are silent during the test. At the end you can hear Deck 3: headphones first, the speakers only if you confirm.

1. Menu > Advanced > Tests > **Deck test: QUICK**, about 8 minutes. **PUSH** loads and sets the two songs it needs.
2. Do what the box asks: a Beat FX, a Color FX, the list, another song, then some knobs. **BACK** skips a knob, or stops the test.
3. The result is **YES**, **ONLY JUST** or **NO** for 3 and for 4 decks.

A YES is no proof for a whole set. **LONG** takes 20 minutes while you play as usual.

## Deck demo

Shows three and four decks on the screen, with songs from your stick. **Decks 3 and 4 are silent.**

**TURN**: the next picture. **PUSH**: another zoom. **BACK** ends it.

**Menu:** Menu > Advanced > Deck demo.

## DJ Telemetry

Records every button, fader and knob of your set, with times, so that Studio can show it to you on your own computer. Off by default.

- **Save log** writes it as `ExtendRR_LOG/session-1.rrt`. It is also saved automatically while no deck plays, as `auto_session-N.rrt` with `auto_log-N.txt`. `log_autosave = off` stops that.
- **The file contains the names of your songs.** Remember this before you share it.

**Menu:** Menu > Advanced > DJ Telemetry.

---

