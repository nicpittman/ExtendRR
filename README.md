<!-- STUDIO-LINK: the address of Studio, in the next two lines and nowhere else here. Its capitals matter. -->
<p align="center"><a href="https://nicpittman.github.io/ExtendRR/"><picture><source media="(prefers-color-scheme: dark)" srcset="images/extendrr-logo-for-dark.svg"><img src="images/extendrr-logo-for-light.svg" alt="ExtendRR" width="420"></picture></a></p>
<p align="center"><b><a href="https://nicpittman.github.io/ExtendRR/">Open ExtendRR Studio</a></b>: try it in your browser, choose your settings and put it on a stick.<br><b><a href="releases/README.md">Download</a></b>: the ZIP for your stick.</p>

# ExtendRR v0.9.2 (beta): the complete overhaul for the Pioneer XDJ-RR

**Your XDJ-RR, completely overhauled.** Up to four decks, new deck screens, one smart song list, every effect on the pads, stems and FLAC: more than 60 features for the player you already own.
It is a free, unofficial mod, open source. It runs from a USB stick and **installs nothing**: switch the player off and on without the stick, and it is stock again.

![ExtendRR on the XDJ-RR: four decks, the new deck screen, every effect on the pads, and stems](images/extendrr-four-panels.png)

| | Stock XDJ-RR | With ExtendRR |
|---|---|---|
| **Decks** | 2 | up to 4 |
| **Deck screens** | 1 | 3: stock, CDJ View in four layouts, and VJ View |
| **Songs** | one stick at a time | both sticks in one list, with search, filters, best matches and preview |
| **Effects** | 3 Beat FX, 4 Color FX | 8 and 16, played from the pads, up to three at once |
| **Stems** | no | vocals, melody and drums, on prepared songs |
| **FLAC** | no | 16 and 24 bit |
| **The stick comes out** | emergency loop | a song in memory plays on to its end |

## Quickstart

1. You need an XDJ-RR with **firmware 1.08** ([how to see it](docs/QUICKSTART.md#1-what-you-need)) and a USB stick formatted **FAT32**.
2. [Download](releases/README.md) the ZIP. Copy **`autoexec.bin`** and **`ExtendRR.txt`** to the top of the stick, not into a folder.
3. Switch the player on, wait until it is ready, then insert the stick. The ExtendRR name appears, then both decks.
4. **BROWSE** opens your songs. PUSH on one, choose the deck, and mix as you always do.

> **PANIC BUTTON: hold both SHIFT buttons for half a second.** All mods are off at once. Decks 1 and 2 play on. Decks 3 and 4 and the Groovebox stop. Hold them again to switch ExtendRR back on.

With pictures, on one page to print: **[Quickstart](docs/QUICKSTART.md)**. Every detail: [Install](FEATURES.md#install-each-time-you-power-on).

**Before you use it**

- Only for the **XDJ-RR on firmware 1.08**. On any other player or firmware it does not start and changes nothing.
- It runs in RAM only. Only stock settings that you change in **Menu > Player settings** stay after power off.
- **It is a beta.** Try it at home first, not in a set. What has been tested so far: [TESTING.md](TESTING.md).
- Not affiliated with or endorsed by Pioneer DJ or AlphaTheta.

ExtendRR is by Nic Pittman ([pco2.io](https://pco2.io)), built on [RRMODS](https://github.com/DJJohanLi/RRMODS) by Johan Li and contributors ([all credits](#credits)).

**Read on:** [Every feature](FEATURES.md) · [Troubleshooting](FEATURES.md#troubleshooting) · [Get help](SUPPORT.md) · [Help with ExtendRR](CONTRIBUTING.md) · [For developers](ARCHITECTURE.md) · [Security](SECURITY.md) · [All pages](docs/README.md)

## Everything in it

All of it is optional. Each name opens its page, with the buttons. A star (\*) means experimental.

![Fifteen of the features on the player's screen, with their buttons](images/extendrr-features.png)

**Load and find**

- [Song list](FEATURES.md#extendrr-song-list): both sticks in one list: search, sort, filters, songs that fit the playing one, and a listen in the headphones
- [FLAC](FEATURES.md#flac): 16 and 24 bit, up to 192 kHz
- [Key names](FEATURES.md#key-notation): Camelot, classic or Open Key
- [Set list and DJ set timer](FEATURES.md#set-list-and-dj-set-timer): the songs of your set, as text beside the recording
- [Set Preflight](FEATURES.md#set-preflight-experimental)\*: checks a stick before the gig
- [Track Memory](FEATURES.md#track-memory-experimental)\*: your own notes, shown when a song loads
- [Open Library](FEATURES.md#open-library-experimental)\*: waveforms and titles for sticks without rekordbox
- [Fast load](FEATURES.md#fast-load-experimental)\*, [Songs start at](FEATURES.md#songs-start-at-experimental)\*, [Trim helper](FEATURES.md#trim-helper-experimental)\*: load sooner, at the right place, at the right volume

**Decks and mixing**

- [Deck 3](FEATURES.md#deck-3-a-third-song-experimental)\* and [Deck 4](FEATURES.md#deck-4-a-fourth-song-experimental)\*: a third and a fourth song, each with its own waveform, cues, loops and SYNC
- [Slip, reverse and vinyl brake](FEATURES.md#slip-mode-reverse-and-vinyl-brake): on buttons of their own
- [Beat jump](FEATURES.md#beat-jump-pages-3-and-4): up to 128 beats
- [Tempo ranges](FEATURES.md#your-own-tempo-ranges): your own, from 1 to 100 %
- [Tempo glide](FEATURES.md#tempo-glide-experimental)\*, [Launch on the bar](FEATURES.md#launch-on-the-bar-experimental)\*: back to the song's own tempo unheard; a start exactly on the bar
- [Channel EQ like a DJM-600](FEATURES.md#channel-eq-like-a-djm-600): other curves for LOW, MID and HI, up to +12 dB
- [Jog adjust](FEATURES.md#jog-adjust-experimental)\*, [Gate cue and hot cue protect](FEATURES.md#gate-cue-and-hot-cue-protect-experimental)\*: the feel of the jog wheel and the pads
- [Light Master Tempo](FEATURES.md#light-master-tempo-experimental)\*: less work for the processor
- [Radio and Automix](FEATURES.md#radio-and-automix-experimental)\*: the player chooses the next song, mixes it in, or both

**Effects**

- [FX page](FEATURES.md#fx-page): all effects on the pads, up to three at once
- [All 8 Beat FX](FEATURES.md#all-8-beat-fx): Reverb, Trans, Roll, Flanger, Echo, Delay, Spiral and Pitch, with [any time down to 1 ms](FEATURES.md#free-beat-fx-time)
- [12 more Color FX](FEATURES.md#color-fx-12-new-effects-in-4-banks): in banks, with a [PARAMETER knob](FEATURES.md#parameter-the-aux-knob)
- [Backspin and Rev Roll](FEATURES.md#backspin-and-rev-roll): for the end of a phrase
- [FX chains](FEATURES.md#fx-chains), [Snapshots](FEATURES.md#snapshots-the-current-effects-on-a-pad): two effects on one pad; your whole effect sound on a pad
- [FX EQ](FEATURES.md#fx-eq-eq-the-effects-not-the-music): take the lows out of the echo, not out of the song
- [BUTTONS](FEATURES.md#buttons-what-the-effect-buttons-play): choose what each effect button plays
- [Beat FX on MIC or AUX](FEATURES.md#beat-fx-on-mic-or-aux), [Noise riser](FEATURES.md#noise-riser-on-mic-eq-hi-experimental)\*: for your voice, and for the build-up

**Stems, samples and drums**

- [Stems](FEATURES.md#stems): mute vocals, melody or drums, on songs you prepare in Studio or OverCue
- [Sample pad](FEATURES.md#sample-pad-experimental)\*, [Instant Sample](FEATURES.md#instant-sample-experimental)\*: your own sounds on the pads, or a loop caught from the song
- [Groovebox](FEATURES.md#groovebox-experimental)\*: drums and chords in the beat and key of the song
- [Pad light show](FEATURES.md#pad-light-show-experimental)\*: the pads flash to the beat

**Screens**

- [CDJ View](FEATURES.md#cdj-view): large waveforms with bars, cues, key and a phase meter, in four layouts
- [VJ View](FEATURES.md#vj-view): moving pictures that follow the beat, your faders and your EQ
- [3-band waveforms](FEATURES.md#3-band-waveforms), [Bar numbers](FEATURES.md#bar-numbers), [Playhead to the left](FEATURES.md#playhead-to-the-left): on the [stock screen](FEATURES.md#what-the-player-shows) too
- [Screen saver](FEATURES.md#screen-saver), [Page lights](FEATURES.md#page-lights), [Splash screen](FEATURES.md#splash-screen): the small things

**Safety**

- [Song rescue](FEATURES.md#song-rescue): the stick comes out, the song plays on
- [Warnings](FEATURES.md#warnings-experimental)\*, [Safety net](FEATURES.md#safety-net-experimental)\*, [TEMPO slider lock](FEATURES.md#tempo-slider-lock-experimental)\*: one clear line, and no surprises in a set

**Fun**

- [RR Arcade](FEATURES.md#rr-arcade): games for one or two players, on the jog wheels and the pads
  - **PONGRR**: first to 11
  - **TAPRR**: hit the lit pads to your own song
  - **INVADERR**: shoot them before they land
  - **RACERR**: a car race, and the jog wheel steers
  - **FISHRR**: the fish bite on the beat
  - **BLOCKRR**: fill the rows
  - [**DOOMRR**](FEATURES.md#doomrr-experimental)\*: the real Doom, with a game file of yours
- [Movies](FEATURES.md#movies-experimental)\*, [Rickroll](FEATURES.md#rickroll-experimental)\*: your own films and clips on the player's screen
- [Beatmatching practice](FEATURES.md#beatmatching-practice-experimental)\*, [Demo](FEATURES.md#demo-experimental)\*: train your ears, or let the player show itself

**Menu and help**

- [Menu](FEATURES.md#menu), [Profiles](FEATURES.md#profiles): every setting on the player, and your own sets of them
- [Guide](FEATURES.md#guide-on-the-player), [SHIFT page](FEATURES.md#shift), [Tips](FEATURES.md#tips): a manual on the player itself
- [Screenshots](FEATURES.md#screenshots), [Leaving features out](FEATURES.md#leaving-features-out): pictures of any screen; only what you want in memory

## The moves

TURN and PUSH mean the browse knob. Lost? **Hold SHIFT**, and the screen shows what every button does.

| Getting around | |
|---|---|
| **PANIC BUTTON**: everything off, and on again | **Hold both SHIFT buttons** for half a second. Decks 1 and 2 play on, Decks 3 and 4 stop |
| Your songs | **BROWSE**. Hold it to search |
| Another screen | **SHIFT + TURN** |
| All settings, and the Guide | **MENU** |
| Close what is open | **SHIFT + BACK** |

| Songs and decks | |
|---|---|
| Load | **PUSH** on a song, then choose the deck |
| Hear it first, in the headphones | hold **CUE/LOOP CALL >** in the list |
| Keep it for later in Up Next | hold **TAG TRACK** |
| A third deck | **PUSH** on a song, then **LOAD DECK 3**. Or **SHIFT + LOAD 1** |
| A fourth deck | **SHIFT + LOAD 2**, with Menu > **Number of decks: 4** |
| Swap to Deck 3 or 4, and back | **VINYL** on the left: 1 or 3. On the right: 2 or 4. Or **DECK 1/2**: the next deck |
| Zoom the waveforms in CDJ View | **TURN** |

| Effects | |
|---|---|
| All effects on the pads | **SHIFT + a COLOR FX button**, or both **BEAT** buttons |
| 12 more Color FX, in banks | hold a **COLOR FX** button for a second |
| Your own effect time | **SHIFT + LEVEL/DEPTH** |
| Beat FX on the microphone or AUX | **SHIFT + the Beat FX channel switch** |

| Mixing | |
|---|---|
| Stems on and off | **BEAT LOOP** on a song with stems, then the pads |
| Slip | **SHIFT + MEMORY** |
| Reverse | **SHIFT + DELETE** |
| Vinyl brake | **SHIFT + AUX knob** |
| Jump 16 to 128 beats | **BEAT JUMP** again on page 2 |
| Radio and Automix | **SHIFT + SYNC**. Switch it on first: Menu > Radio and Automix |

### Decks 3 and 4 (experimental)

Each has its own waveform, cues, loops, tempo, SYNC, EQ and volume. The steps, one by one: **[Deck 3 on one page](docs/DECK-3-ONE-PAGE.md)**.

- **Start with 3 decks.** They passed our deck test on a player, with effects. 4 decks work (Menu > Number of decks: 4), but the processor has little to spare.
- **Decks 1 and 2 come first.** If the player gets too busy, you get a warning. Then Deck 4 or 3 loops its last bars on the beat, and is paused only if that does not help.
- **Not there yet:** Beat FX and Color FX on Deck 3 or 4, slip mode, and Deck 3 or 4 as the MASTER. 4 decks do not go together with VJ View, and extra decks not with the Groovebox.

---

## Good to know

- **Anything wrong?** First the panic button: **hold both SHIFT buttons** for half a second. If that does not help, switch the player off and on, without the stick: it is stock again. Then look at [Troubleshooting](FEATURES.md#troubleshooting), or [ask](SUPPORT.md).
- **With a computer:** ExtendRR is made for standalone USB play. For rekordbox (PC) mode, switch the player off and on without the stick.
- **Known issues:**
  - **USB STOP:** once, with an earlier build, the sound output stopped shortly after USB STOP while both decks stood still. The likely
    cause, a check of ours at that moment, is removed. Sound guard also restarts the output if it stops. If PLAY makes no sound, switch the player off and on.
  - **Song rescue** needs free memory. With 4 decks, or while you record to the same stick, a song may not be protected: look at the
    disk sign beside the song before you remove a stick.
  - **MENU:** when a page of the menu opens or closes, the old stock screen can flash up for a moment.
  - **AAC** files (.m4a) play in Preview and on decks 3 and 4, and this is new. HE-AAC and Apple Lossless do not play there.
  - [Smaller things](FEATURES.md#small-things-we-know-about)

## Build on it

You do not need a player, a key or the firmware. With Git and [Node](https://nodejs.org) 20 or newer:

```sh
git clone https://github.com/nicpittman/ExtendRR.git
cd ExtendRR/studio && npm start
```

Open <http://127.0.0.1:8080/studio/>. The emulator there runs the real C code of the menu and the screens. Change it, load the page again, and see it: that takes about half a minute, and needs Clang with its `wasm32` target and `wasm-ld`. Everything else needs only Node.

| You want to | Start here |
|---|---|
| change one thing and see it, in ten minutes | [CONTRIBUTING.md](CONTRIBUTING.md#change-one-thing-and-see-it-in-ten-minutes) |
| make a mod of your own, with one command | [EXTENDING.md](EXTENDING.md) |
| find your way in the code | [ARCHITECTURE.md](ARCHITECTURE.md) |
| find something to do, also without code | [ROADMAP.md](ROADMAP.md#what-you-could-work-on) |

**Share it:** pictures for posts, stories and forums are in [images/share](images/share/). Use them as they are.

## Disclaimer

ExtendRR is provided **as-is, without warranty of any kind** (see sections 15 and 16 of the
[LICENSE](LICENSE)). It isn't custom firmware, and nothing is written to the unit's flash
memory. It runs in RAM, and switching it off and on without the stick always returns the unit to stock firmware 1.08, so a
problem is unlikely to be permanent. Still, **the author takes no responsibility for any failure,
damage or loss**, including a unit freezing during a live set.

## Credits

**ExtendRR** is by **Nic Pittman** ([pco2.io](https://pco2.io)), built on **[RRMODS](https://github.com/DJJohanLi/RRMODS)** by **Johan Li** ([linktr.ee/djjohanli](https://linktr.ee/djjohanli)) and contributors.

| | |
|---|---|
| Asis Aziz ([asis2-debug](https://github.com/asis2-debug)) | noise riser ([PR #10](https://github.com/DJJohanLi/RRMODS/pull/10)) |
| [XZ Mods](https://github.com/OpticMystic/XZ-Mods) by OpticMystic | rekordbox library reader, layered waveform |
| [dr_flac](https://github.com/mackron/dr_libs) by David Reid | FLAC files |
| [TJpgDec](http://elm-chan.org/fsw/tjpgd/00index_e.html) by ChaN | covers |
| [Doom](https://github.com/id-Software/DOOM) by id Software, through [doomgeneric](https://github.com/ozkl/doomgeneric) and [Chocolate Doom](https://github.com/chocolate-doom/chocolate-doom) by Simon Howard and contributors | the Doom engine in RR Arcade. No game file is included |
| [OverCue](https://github.com/OverCue-gg/overcue-stems-format) | the open format of the stems |
| Inter, JetBrains Mono | fonts |
| Claude (Anthropic), Codex (OpenAI), Ergo (Amazon), Kimi K3 (Moonshot AI) | help with development: code, tests, texts and finding out how the player works |

All licences: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License and source

ExtendRR is free software under the **GNU GPL v3.0 or later** ([LICENSE](LICENSE)). The source code of this version is in
[`source/`](source/), with the scripts that build it (see [source/README.md](source/README.md)). A release package has `SOURCE.txt` in it: the
address of exactly its source. There is no firmware, key, file, picture or sound of the player in it.
[What is in it, and what it reads from your player](docs/TECHNICAL-NOTES.md#what-is-in-extendrr-and-what-it-reads-from-your-player).
