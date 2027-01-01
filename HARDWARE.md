# The player: hardware, keys and stock firmware

What we know about the Pioneer DJ XDJ-RR with firmware 1.08, in one place: for people who want to change something, and for coding assistants.
It describes the player itself, not ExtendRR. How ExtendRR is built is in [ARCHITECTURE.md](ARCHITECTURE.md).

**How sure is a line?**

| Mark | Means |
| --- | --- |
| **MEASURED** | A number or an event from the logs of a real XDJ-RR |
| **READ** | Seen in the firmware or a kernel setting, not tried on a player |
| **GUESS** | Likely, and not settled |

The measured lines come from one XDJ-RR, so another may differ a little. Addresses and patch points are not repeated here: they are in `source/src/abi/rr108.h`, each with its proof.

## 1. Key map

Every button, knob and fader arrives as one event: a number, a channel and a kind ("op"). In a key event the number is a 16-bit word, the channel
is byte 10, the op is byte 11 and the value starts at byte 12.

| Op | Means |
| --- | --- |
| 0 | Pressed (or touched) |
| 1 | Still held. The player sends it only for a press it has seen itself |
| 2 | Let go |
| 3 | Cancelled |
| 4 | Turned: the big knob (steps at byte 12), the jog wheels (a counter at byte 20) |
| 5 | Knob, fader or switch: where it stands, 0 to 1023 at byte 12, and 0 to 1 as a float at byte 16 |

Channel 1 is the left deck, 2 the right deck, 0 everything they share. **Logs** says in how many of 100 logs from a real player the number arrived.
"Never" means that the number is READ from the firmware and nobody has seen it yet.

### Decks

| Number | Key | Channel | Kind | Logs | Notes |
| --- | --- | --- | --- | --- | --- |
| `0x4101` | PLAY/PAUSE | 1, 2 | button | 98 |  |
| `0x4102` | CUE | 1, 2 | button | 62 |  |
| `0x4103` | SHIFT | 1, 2 | button | 78 | The player asks for SHIFT in three keys only: DECK SELECT, QUANTIZE and TIME MODE |
| `0x4104` | VINYL | 1, 2 | button | 63 | Jog mode. With VINYL off (CDJ mode) a paused deck keeps the screen saver away |
| `0x4107` | TEMPO RANGE | 1, 2 | button | 18 |  |
| `0x4108` | MASTER TEMPO | 1, 2 | button | 23 |  |
| `0x4109` | TEMPO slider | 1, 2 | knob or fader | 29 | 14 bits: 0 to 16383, not 0 to 1023 as the others |
| `0x410a` | SYNC | 1, 2 | button | 83 | Acts when a short press is let go. A press of 1 s does nothing |
| `0x410d` | LOOP IN | 1, 2 | button | 49 | Held for 0.7 s: a second function |
| `0x410e` | LOOP OUT | 1, 2 | button | 49 |  |
| `0x410f` | RELOOP/EXIT | 1, 2 | button | 37 | Acts on the press |
| `0x4111` | MASTER (sync) | 1, 2 | button | 43 | Acts on the press |
| `0x4112` | HOT CUE (pad mode) | 1, 2 | button | 20 |  |
| `0x4113` | BEAT LOOP (pad mode) | 1, 2 | button | 20 |  |
| `0x4114` | BEAT JUMP (pad mode) | 1, 2 | button | 14 |  |
| `0x4115` | SLIP LOOP (pad mode) | 1, 2 | button | 20 |  |
| `0x4117` | Pad 1 | 1, 2 | button | 75 |  |
| `0x4118` | Pad 2 | 1, 2 | button | 46 |  |
| `0x4119` | Pad 3 | 1, 2 | button | 45 |  |
| `0x411a` | Pad 4 | 1, 2 | button | 49 |  |
| `0x411f` | SEARCH &gt;&gt; | 1, 2 | button | 62 | Held: after 0.33 s |
| `0x4120` | SEARCH &lt;&lt; | 1, 2 | button | 64 | Held: after 0.33 s |
| `0x4124` | DELETE (memory cue) | 1, 2 | button | 25 |  |
| `0x4125` | MEMORY | 1, 2 | button | 25 |  |
| `0x4211` | TRACK SEARCH &gt;&#124; | 1, 2 | button | 23 |  |
| `0x4212` | TRACK SEARCH &#124;&lt; | 1, 2 | button | 47 |  |
| `0x4305` | Jog wheel, turn | 1, 2 | jog | 18 | Op 4. A counter that only runs on, at byte 20: a step is new minus last |
| `0x4306` | Jog wheel, touch | 1, 2 | button | 87 | Down = touched, up = let go |
| `0x4310` | LOAD | 1, 2 | button | 99 | Channel 1 = LOAD 1, 2 = LOAD 2 |
| `0x4322` | CUE/LOOP CALL &gt; | 1, 2 | button | 52 |  |
| `0x4323` | CUE/LOOP CALL &lt; | 1, 2 | button | 30 |  |

### Mixer

| Number | Key | Channel | Kind | Logs | Notes |
| --- | --- | --- | --- | --- | --- |
| `0x5018` | TRIM | 1, 2 | knob or fader | 35 |  |
| `0x5019` | EQ HI | 1, 2 | knob or fader | 41 |  |
| `0x501a` | EQ MID | 1, 2 | knob or fader | 47 |  |
| `0x501b` | EQ LOW | 1, 2 | knob or fader | 62 |  |
| `0x501d` | Channel fader | 1, 2 | knob or fader | 73 |  |
| `0x509c` | COLOR | 1, 2 | knob or fader | 54 |  |
| `0x5020` | Headphone CUE | 1, 2 | button | 35 |  |
| `0x50a3` | Color FX: FILTER | 1, 2 | button | 64 | Each press of the four comes twice, once for each channel |
| `0x50a4` | Color FX: PITCH | 1, 2 | button | 34 |  |
| `0x50a5` | Color FX: DUB ECHO | 1, 2 | button | 45 |  |
| `0x50a6` | Color FX: NOISE | 1, 2 | button | 30 |  |
| `0x6016` | Crossfader | 0 | knob or fader | 69 |  |
| `0x6017` | Crossfader curve | 0 | switch | 29 | 0, 1, 2 |
| `0x4402` | Headphones MIX | 0 | knob or fader | 44 |  |
| `0x4403` | Headphones LEVEL | 0 | knob or fader | 46 |  |
| `0x4405` | MASTER LEVEL | 0 | knob or fader | 57 |  |
| `0x4407` | AUX switch | 0 | switch | 15 | 0 = off, 1 = on, 2 = on and 6 dB louder. Missing in our list until 27 December 2026; found in the logs |
| `0x4408` | AUX LEVEL | 0 | knob or fader | 52 |  |
| `0x0813` | MIC switch | 0 | switch | never | Asked for in the deck test, and nothing came. It may have been off already |
| `0x0814` | MIC EQ HI | 0 | knob or fader | 40 |  |
| `0x0815` | MIC EQ LOW | 0 | knob or fader | 40 |  |

### Middle: screen, sources, Beat FX

| Number | Key | Channel | Kind | Logs | Notes |
| --- | --- | --- | --- | --- | --- |
| `0x0201` | MIDI (source) | 0 | button | never |  |
| `0x0202` | rekordbox (source) | 0 | button | 4 |  |
| `0x0203` | USB 1 (source) | 0 | button | 30 |  |
| `0x0204` | USB 2 (source) | 0 | button | 46 |  |
| `0x0205` | INFO | 0 | button | 76 |  |
| `0x0208` | BROWSE | 0 | button | 100 |  |
| `0x0209` | TAG LIST | 0 | button | 5 |  |
| `0x020a` | MENU/UTILITY | 0 | button | 82 |  |
| `0x4206` | Big knob | 0 | knob, button | 100 | Op 4 = turned, signed steps at byte 12. Down and up = PUSH |
| `0x4207` | BACK | 0 | button | 96 |  |
| `0x420b` | TAG TRACK | 0 | button | 16 | Held: after 0.33 s |
| `0x420e` | DECK SELECT | 0 | button | 84 | SHIFT has a use in the player |
| `0xc30c` | QUANTIZE | 0 | button | 19 | The top bit is part of the number. SHIFT has a use in the player |
| `0x430b` | TIME MODE/AUTO CUE | 0 | button | never | Held: after 1 s. SHIFT has a use in the player |
| `0x0401` | REC | 0 | button | 14 | Also wakes the player |
| `0x0409` | TRACK MARK | 0 | button | 31 |  |
| `0x8002` | USB STOP | 1, 2 | button | 37 | Channel 1 or 2 = which stick |
| `0x448b` | Beat FX ON/OFF | 0 | button | 72 |  |
| `0x448f` | Beat FX select | 0 | switch | 51 | 1 to 5 |
| `0x4490` | Beat FX channel | 0 | switch | 37 | 0 to 5 |
| `0x448e` | Beat FX LEVEL/DEPTH | 0 | knob or fader | 62 |  |
| `0x4491` | BEAT &lt; | 0 | button | 73 |  |
| `0x4492` | BEAT &gt; | 0 | button | 73 |  |
| `0x048c` | Beat FX QUANTIZE | 0 | button | never | Known to the program. Nobody has seen it arrive |

**Good to know**
- With SHIFT held, a key sends the same number. Only DECK SELECT, QUANTIZE and TIME MODE do something else in the stock player (READ), so SHIFT + any other key is free for a mod.
- A press that a mod keeps must be kept to its end: the player then never sees the press, and sends no "held" for it. Time a long press yourself.
- Never pass on a release whose press was kept, and never keep a release whose press was passed on.
- Knobs report 0 to 1023, but many stop short of both ends. Do not test for exactly 0 or 1023.
- Standing knobs are quiet: 20 knobs and faders sent not one step in 10.3 hours (MEASURED).
- To check a map on your own player: **Tests > Controls** lists each key as you press it, and writes the whole map into the log as `FULLCHECK_MAP`.

The list for the code is `source/src/platform/input.h`. The repository check fails when a number there is missing here.

## 2. The machine

| Part | Fact | Mark |
| --- | --- | --- |
| Processor | Freescale i.MX6, two ARM Cortex-A9 cores in use, 983 to 991 MHz | MEASURED |
| Exact chip | Revision 63515: the Dual or Quad family, not the DualLite as we first thought. 3D part GC2000, 1 MB second cache | MEASURED |
| Memory | 486 MB for Linux. About 190 MB free after the start with ExtendRR, 104 MB with two songs. No swap | MEASURED |
| Memory speed | 432 MB/s copying, 1,411 MB/s clearing. One number: 8 to 10 ns from the first cache, about 175 ns from memory | MEASURED |
| Kernel | Linux 3.0.101, C library 2.13. Built with lock checks on, which makes every lock dearer | MEASURED, READ |
| Player program | One process, `rbp`, with 100 to 115 threads. Fixed addresses: nothing moves between two starts | MEASURED |
| USB sticks | 4 to 5 MB/s in small first reads, 17 to 60 MB/s while a song loads. A read can take 34 ms | MEASURED |
| Screen | 800 x 480, 16 bits. Two layers: the player draws on the first, the second is free and lies on top at no cost | MEASURED |
| Copying one whole screen | 1.8 ms from ordinary memory, worked out from the speed above; 3.2 ms by the processor in the graphics test | MEASURED |
| Sound chips | Two AK4382A for the outputs, one AK5358 for MIC and AUX. There is no sound processor: EQ, filters, effects and Master Tempo run on the two cores | READ |
| Knobs and buttons | A small processor of their own, over SPI | READ |

### The graphics chip

- It works. A copy of a whole picture takes the chip 0.7 to 1.3 ms, and the processor is free for 81 to 98 % of that time; the processor alone needs 3.2 ms (MEASURED).
- The player itself uses it only for song pictures. Its screen is drawn by the processor, because the maker starts DirectFB with `no-hardware` (READ). Why, we do not know.
- Many small pieces do not pay: 100 small ones took the chip 3.1 ms and the processor 1.0 ms (MEASURED). Whole pictures, fills and enlarging do.
- ExtendRR gives it one job: it copies the finished picture of VJ View to the screen (`graphics_chip`, on by default). It ran once at home, for about six minutes, without a wrong picture in its own check.
- An order cannot be taken back, and the library's wait has no end (READ). So an answer that is late may still be carried out later. `source/src/platform/chip.h` says how that stays harmless.
- There is no video decoder to use: the VPU is not switched on in this kernel (MEASURED: no device).

## 3. Sound

| | Fact | Mark |
| --- | --- | --- |
| Format | 44.1 kHz, 24 bits at the converter, 32-bit float inside | MEASURED, READ |
| Block | 64 samples = 1.451 ms, 689 times a second | READ, MEASURED |
| Ahead in the output | 2 blocks = 2.9 ms. After that a gap is heard | READ |
| Who does what | Core 1 makes the sound: only the sound thread and the two of Master Tempo live there. Core 0 does everything else | READ, MEASURED |
| Song reading | WAV, MP3, AAC and AIFF, chosen by the ending of the file name alone. No FLAC | READ |

### Headroom: how much of the player is still free

Judge a change by the **longest block**, never by the average. A gap needs only one block that is late.

| Measured | Longest block | Of 1,451 us |
| --- | --- | --- |
| Two decks, no mods that make sound | 0.29 ms on average, 0.54 ms at most | 37 % |
| Two decks, sound path test | 0.41 ms on average, 0.60 ms at most | 42 % |
| Four decks with effects | 1.17 ms at most | 81 % |

- Processor left in the busiest second, over the screens of ExtendRR: 6 to 50 % of core 0 and 53 to 57 % of core 1, no gaps (MEASURED, three runs of the Headroom test).
- Core 0 is short when a song loads or the stock waveforms run; core 1 when effects, Master Tempo and extra decks come together.
- The sound thread takes no lock on its normal way, but it does ask for small pieces of memory while Master Tempo works (READ). A thread of ours that holds the
  memory lock could hold the sound up. Allocate early, not while music plays.

### Quirks and faults of the stock firmware

| What | Detail | Mark |
| --- | --- | --- |
| **REVERB never stops** | After Beat FX OFF the player goes on calculating the REVERB for ever: 10 to 13 % of core 1 for something nobody hears. It ends at about -738 dB, not at zero. ExtendRR lets it rest once it is under -280 dB, with the same sound bit for bit | MEASURED |
| **The output can go silent for good** | If the sound chip once finds no block ready it stops asking. Each write then waits 10 s and fails, the decks run on, and nothing is heard until power off. Seen once, for 17 minutes, 1.5 s after USB STOP. The likely trigger was a look of ours through all open files at that moment, which is removed. ExtendRR also stops and starts the output again (about 60 ms); that repair is not proven on a player yet | MEASURED |
| **It copies a screen nobody sees** | With a picture of ours on the second layer the player still draws and copies its own: about 25 % of core 0. ExtendRR lets it rest then | MEASURED |
| **Stock waveforms are dear** | 17 to 20 % of core 0, and most of it is not drawing: the thread's priority is raised and lowered for each column | MEASURED |
| **The screen saver only dims** | 5 minutes with both decks empty, 100 minutes with a song loaded, never with a paused deck in CDJ jog mode. The first button brings the light back and also does its job | READ |
| **POWER MANAGEMENT at 20 MIN can stop** | The setter hands a wrong number to the timer. It stands still until a song plays or a stick goes out. While a stick is in, auto power off never comes at all | READ |
| **Without a stick it really powers off** | 20 minutes after the last key the player unloads the decks and asks its panel chip to cut the power. No key stops it once it has begun, and the next button is a cold start: everything that lives in RAM is gone. While ExtendRR is on it does not get there: that time begins anew before it is over | READ, and seen once: the player came back in stock |
| **Effects without a button** | Eight Beat FX are in the program, the switch reaches three. Slip reverse is there too, without a key | READ, and used by ExtendRR |
| **COLOR FX have a parameter nobody can turn** | It is fixed at the middle | READ |
| **A pulled stick** | The stock player plays a few beats in an EMERGENCY LOOP, no more | MEASURED |
| **Tiny numbers** | The sound code does not switch very small numbers to zero, so a filter that fades out for ever costs time. No case but the REVERB is known | READ |

## 4. Screen

- Draw on the second layer and leave the first to the player. Say what you cover: the player's warnings and questions are on the first.
- The brightness must not go to 0: on one of the two kinds of panel the light does not come back the normal way (READ). Use the lowest step and a black picture.
- The player's own picture is only whole again a moment after ours goes, if its drawing was paused. Wait for it, or you show half a screen.

## 5. Firmware and getting in

- The player starts `autoexec.bin` from a stick. Everything of ExtendRR lives in RAM and is gone at power off.
- A stick must do nothing at all on another model or another firmware: check the checksum of `rbp` first, before a file, a log or a line in RAM.
- The main thread mostly waits: 88 to 95 % of looks found it at one system call, on core 0. While a song loads it is 76 %, and it can go 124 ms without one (MEASURED). An
  injector that stops it must be ready for that, and must give back every register, the 32 floating point ones too.
- It has no handler for STOP, CHLD or TRAP, and nobody traces it (MEASURED).
- An injector that is killed at the wrong moment leaves the player frozen. Test it on the emulated computer at every step before a real player sees it.
- Nothing here writes to the player's flash memory, and nothing may until it is proven on a spare unit.

## 6. What we learned the hard way

- **The emulator never proves the player.** It finds wrong pictures, crashes and races. Sound, timing, touch and lights need a real one.
- **Leave memory free.** ExtendRR keeps 80 MB free, and under 50 MB it gives some back. How little the player itself can live with is not known.
- **Hidden work is the dearest.** The big savings were things nobody saw or heard, not faster arithmetic.
- **Waiting is more dangerous than work.** A stick can take 34 ms, a block has 1.5 ms. Never read a file, write a log or take a lock in the sound thread.
- **A function of the player may be called from one thread only.** Most things of its screen belong to the message thread. Post them there, with a time limit: it can be busy for seconds.
- **Look at the longest, not the mean.** A run without gaps and a good average still had blocks at 81 % of their time.
- **Logs carry names of songs.** ExtendRR writes a code in their place. Keep it so when you add a line.

Something here is wrong, or you can turn a GUESS into a fact? Send the log of **Tests > Hardware check**: [SUPPORT.md](SUPPORT.md).

## 7. Compare players

No two of these players have been compared yet. Every number on this page comes from one unit. This is how to add yours:

1. Menu > Advanced > **Test mode**: SUPPORT. Switch the player off and on.
2. Tests > **Quick check**, **Full check, hands off** and **Hardware check**. Then Menu > Setup and help > **Save log**.
3. On a computer: `node studio/tools/compare-players.mjs <folder ExtendRR_LOG of one player> <folder of another>`. It prints one table: a column for each player, and a mark where they differ.

What is in the log for it. The `FINGERPRINT` lines are at the top of every log file:

| Lines | What | How it is read |
|---|---|---|
| `FINGERPRINT player` | a code like `~a1b2`, the same every time for the same player | 16 bits of a hash of the network number. The number itself is never written |
| `FINGERPRINT processor`, `clock`, `heat` | revision, cores, clock speeds, temperature before and after each test | `/proc/cpuinfo`, `/sys/devices/system/cpu`, `/sys/class/thermal`. If the player does not say it, the line says so |
| `FINGERPRINT memory`, `firmware`, `sizes` | memory, release, a code of the kernel's own version line, sizes of the libraries that count | `/proc`, `/tmp/smdj.rev` |
| `FINGERPRINT stick`, `mount`, `flash_kb` | each USB stick: maker, model, size, free space, speed, size of its music library. The player's own storage | `/sys/block`, `/proc/mounts`, `/proc/mtd`. Never written: the serial number and the name of a stick |
| `FINGERPRINT sound`, `setup` | block size and rate of the sound, the main settings of ExtendRR | `/proc/asound`, `ExtendRR.txt` |
| `FINGERPRINT graphics`, `layer` | driver version, and each screen layer: size, bits, bytes in a line | `/sys/module/galcore`, `/sys/class/graphics` |
| `IA_FILE`, `HW_FACT` | SHA-1 of the program and its libraries, more facts about the hardware | Injector audit, Graphics chip |
| `STEMS_SPEED`, `CHIP_SUM`, `PROFILE_`, `TESTS_RESULT` | what the parts can do | the tests themselves |

To share your numbers with others: [logs/README.md](logs/README.md).

**Before you share a log:** song names are codes unless you changed Menu > Advanced > **Anonymise logs**. Years of manufacture are not in the player: write yours beside the log.
