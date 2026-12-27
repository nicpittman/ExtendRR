<p align="center">
  <img src="images/extendrr.png" alt="ExtendRR" width="420">
</p>

<h1 align="center">Your XDJ-RR, extended. Not replaced.</h1>

<p align="center">
  <strong>Keep the workflow. Expand the possibilities.</strong><br>
  A free, unofficial performance layer for the Pioneer XDJ-RR, built by a DJ and RR owner.<br>
  Loads from USB into RAM. ExtendRR is not installed on the player; power off and it unloads.
</p>

<p align="center">
  <a href="#beta-testers-wanted"><strong>Volunteer to beta test</strong></a> ·
  <a href="#features">Explore the features</a> ·
  <a href="../../issues/new?title=Feature%20request">Request a feature</a>
</p>

> **Pre-release · No public downloads yet**
>
> ExtendRR currently targets the **Pioneer XDJ-RR running firmware 1.08 only**. I'm looking for a small group of owners to test the beta before the first public pre-release. That release is targeted for the next couple of weeks, subject to final hardware checks. This is a target, not a fixed date.

<p align="center">
  <img src="images/cdj-stacked.png" alt="ExtendRR CDJ View on an XDJ-RR, showing two large colour waveforms with track and beat information" width="800">
</p>

<p align="center">
  <em>CDJ View in STACKED layout. Two decks, three-band waveforms and the information you mix with. Experimental.</em>
</p>

## What is ExtendRR?

ExtendRR adds an optional performance layer to the XDJ-RR without replacing its stock firmware. It loads from a FAT32 USB stick into the player's memory and adds new screens, library tools, effects, playback features, extra decks and a browser-based companion called Studio.

You keep the jog wheels, pads, faders and familiar workflow. The stock screen and library remain available, and you can switch the mods off while playing or simply power-cycle the player to unload ExtendRR.

I'm **Nic Pittman**, a DJ, Product/R&D Engineer and XDJ-RR owner. ExtendRR builds on **[RRMODS](https://github.com/DJJohanLi/RRMODS) by Johan Li and contributors**. The idea is simple: the RR is still a great piece of hardware, and I'd like to explore what more it can do without replacing it.

## Beta testers wanted

I'm looking for a small group of XDJ-RR owners to help test ExtendRR on real hardware before the public pre-release.

**You need:**
- A Pioneer XDJ-RR running **firmware 1.08**.
- A FAT32 USB stick and a computer for preparing builds and reviewing logs.
- Some time to test at home over the next couple of weeks.
- A willingness to describe what worked, what didn't and how long you tested. No coding experience is required.

**What testing involves:**
1. Receive a numbered test build and a short test sheet.
2. Try it at home with the amplifier turned down, not during a performance.
3. Report the features you tried, any problems and the length of the session.
4. If you're comfortable, return an anonymised log. Optional performance tests are welcome.

Testers get early access, a direct line to development, a say in what gets polished next and optional credit in the release notes. There's no payment or pressure to be positive; a careful negative report is useful feedback.

<p align="center">
  <a href="../../issues/new?title=Beta%20tester%20volunteer"><strong>Volunteer to beta test</strong></a>
</p>

When you volunteer, please include your firmware version, computer and browser, the music formats you use (for example MP3, WAV, AIFF or FLAC), the features you most want to try, how much time you can spare and whether you're happy to return anonymised logs. **Please don't post your player's serial number.**

If the first group is full, you can still follow development, request features and try the public pre-release when it becomes available.

## Features

The feature set is broad, but not everything has had the same amount of real-player testing. The labels below are deliberate:

- **On hardware**: observed working in logs from the project's XDJ-RR.
- **Experimental**: has run on hardware, but testing is limited or the feature is still changing.
- **Awaiting hardware**: computer-tested, but not yet used on a real player.

Testing on one player is useful evidence, not a compatibility guarantee.

### CDJ View: see the mix

<p align="center">
  <img src="images/cdj-vertical.png" alt="CDJ View VERTICAL layout with two upright waveforms meeting in the middle" width="800">
</p>

Choose from four layouts: **STACKED**, **DOUBLE**, **SINGLE** and **VERTICAL**. CDJ View adds large three-band waveforms, a phase meter, track sections, bar numbers, key match, ON AIR status and an end-of-track warning. Zoom from a single bar to the whole song. Prefer a simpler display? CLASSIC puts BPM and time front and centre.

The three-band waveform and left-hand playhead are **on hardware**. CDJ View is **experimental** and has been used in **16 of 19** logged hardware starts.

### Song List: find the next record

<p align="center">
  <img src="images/song-list.png" alt="ExtendRR song list with search filters and BPM, key, artist and time columns" width="800">
</p>

Search using the browse knob. Sort by title, artist, BPM, key, time, rating, genre or date; filter by key, tempo, genre or played status. **BEST MATCHES** explains why a track fits, **UP NEXT** holds the queue and **HISTORY** remembers the set. You can build playlists on the player, view cover art and track details, and preview a track in your headphones without loading it onto a deck.

The Song List is **on hardware**; tracks have been loaded from it in **14** logged starts. Headphone preview is **awaiting hardware**.

### Effects: play them, not just configure them

<p align="center">
  <img src="images/fx-page.png" alt="ExtendRR FX page showing Beat FX, Color FX, pad assignments and effect controls" width="800">
</p>

Hold both BEAT buttons to open the FX page. The eight pads can trigger effects while both decks remain visible. The system combines the stock Beat FX with additional rhythmic and drop effects, four Color FX banks containing 12 effects, and the ability to layer up to three effects: one stock Beat FX, one ExtendRR effect and one Color FX.

Other tools include effect-and-loop snapshots, effect pairs, FX EQ for shaping effect tails and a dedicated PARAMETER control on the AUX knob.

The FX page and Color FX banks are **on hardware**. Newer effects and combinations have varying levels of validation; their individual status will be listed in the pre-release feature list. New features remain off in the public defaults until they have been tested on a real player.

### 2, 3 or 4 decks

<p align="center">
  <img src="images/four-decks.png" alt="Four decks on the XDJ-RR, with decks 1 and 2 on air and decks 3 and 4 cued in headphones" width="800">
</p>

Decks 3 and 4 add extra playback, with headphone cueing before they reach the room. They have waveforms, cues, loops, tempo, EQ and fader control alongside decks 1 and 2. Either side can take control of an extra deck without disturbing the deck already playing.

This is **experimental**. Deck 3 has appeared in **8** logged starts and Deck 4 in **2**. Four decks with effects have used **81% of the available audio time budget** on the development player. For that reason, four-deck operation is not combined with the heaviest VJ View scenes. A full set's worth of four-deck testing has not yet been completed.

### VJ View: make the screen part of the performance

<p align="center">
  <img src="images/vj-view.png" alt="Beat-reactive lights and lasers in VJ View, with deck information along the bottom" width="800">
</p>

VJ View creates moving visuals driven by the music's waveforms, beats, faders and EQ, while keeping the decks available underneath. Choose a scene or let AUTO select one. Pads on a playing deck can trigger mirror, colour, freeze or burst effects.

**Experimental.** VJ View has been used in **12** logged hardware starts. The newest scenes, clips and movies are **awaiting hardware**.

### Groovebox: add drums and chords

<p align="center">
  <img src="images/groovebox.png" alt="Groovebox showing drums, chords and the decks" width="800">
</p>

Play drums and chords from the pads, following the track's beat and key while keeping the decks on screen.

**Experimental and off by default.** Hardware use has been limited, and the feature is still being made easier to learn.

### Beatmatching practice: learn to trust your ears

<p align="center">
  <img src="images/beatmatching.png" alt="Beatmatching practice with BPM and tempo information hidden" width="800">
</p>

Hide the numbers, match two tracks by ear and receive a score out of 100. Five levels progressively remove waveforms, hints and match indicators.

**Awaiting hardware.** Computer-tested, but not yet used on a player.

### Radio and Automix: assistance when you want it

<p align="center">
  <img src="images/automix.png" alt="Automix bringing in the next track in time, with its mix plan shown on the waveforms" width="800">
</p>

Radio selects a track that fits. Automix can bring it in on the next phrase, with its plan shown on the waveforms. Move a fader, press PLAY or take over the mix to return to manual control.

**Experimental.** Radio has had limited hardware use. Automix completed a transition on an earlier build; the revised transition logic is **awaiting hardware**.

### More tools

| Tool | What it does | Status |
|---|---|---|
| **Stems** | Switch vocals, harmonics and drums from the pads using prepared OverCue tracks | **Awaiting hardware** with prepared songs |
| **Slip, reverse and vinyl brake** | Perform without losing the underlying play position, with adjustable brake and spin-up times | **On hardware**, with limited slip and reverse use so far |
| **Extended beat jump** | Jump 16, 32, 64 or 128 beats, alongside the stock distances | **On hardware** |
| **FLAC and key notation** | Play FLAC files and display keys as exported, Camelot, Classic or Open Key | FLAC **on hardware** in **10** logged starts |
| **Song rescue** | Keep music playing if a USB stick is removed or stops responding | **Experimental; on hardware** in **6** starts, including **2** plays without the stick |
| **RR Arcade** | Five small games for one or two players, using the jog wheels and pads | **Experimental; on hardware** in **6** starts |

The full feature list, individual test labels, settings and known limits will accompany the pre-release.

## Controls and getting back to the music

<p align="center">
  <img src="images/extendrr-controls.png" alt="ExtendRR controls: MENU opens the menu, BROWSE opens songs, SHIFT shows button help and both SHIFT buttons switch mods off" width="800">
</p>

- Hold **SHIFT** to see what the buttons do on the current screen.
- Press **SHIFT + BACK** to leave an ExtendRR screen.
- Hold **both SHIFT buttons** for half a second to switch all mods off while the music continues. Hold them again to turn the mods back on.
- Power-cycle the player to unload ExtendRR and return to the stock experience.

New features start off until they have been run on a real player. Where a feature competes with audio, the feature gives way.

## ExtendRR Studio

Studio is a browser-based companion for work away from the decks. It runs the ExtendRR menu, screens and games in a playable emulator; lets you configure a build; prepares a USB stick with checks; diagnoses logs; and displays DJ Telemetry. It also includes tools for clips and set videos.

The emulator is useful for learning and testing logic, but it cannot prove sound, timing, touch or hardware behaviour. Studio and its public web address are planned to open with the public pre-release. There is no public app or download link yet.

<!-- MEDIA PLACEHOLDERS: add these when the public demos are ready.

Hardware tour:
<p align="center">
  <a href="YOUTUBE_URL"><img src="images/hardware-tour.jpg" alt="Watch the ExtendRR hardware tour on YouTube" width="800"></a>
</p>

FX pads GIF:
<p align="center">
  <img src="images/fx-pads.gif" alt="Playing effects from the pads on the XDJ-RR" width="800">
</p>

CDJ View GIF:
<p align="center">
  <img src="images/cdj-view.gif" alt="Switching between the four CDJ View layouts" width="800">
</p>
-->

## Development status

The current goal is a public **v0.9 beta**, followed by a **v1 stable release** when the hardware evidence supports it. Neither milestone means every feature is finished or equally validated.

| Real-player testing | Computer testing |
|---|---|
| One XDJ-RR running firmware 1.08 | Current test build: **321 emulator runs passed**, plus host and Studio tests |
| **19** logged starts and around **30 hours** powered on | The current build still needs its real-player run |
| No mod refused to start and no crash was recorded in those logs | Computer tests do not prove sound, timing or touch behaviour |
| Longest session: **12.5 hours**, mostly paused and at home | Tests cover startup, screens, settings, effects, extra decks and failure paths |

There has not yet been a club-night test, a second-player test or a long run using the exact public settings. One player cannot establish compatibility across every unit, USB stick or library.

### Before the public pre-release

1. Run the current candidate on the real player and fix any issues it reveals.
2. Complete a long run using the settings intended for the public build.
3. Prepare a USB stick through Studio using the release package, then test that exact package on the player.
4. Collect logs from a second XDJ-RR.

The feature set is frozen while these checks are underway: work is limited to repairs and polish. If the checks pass, the public pre-release will follow within the target window. If they do not, the date moves. **Beta testers hear first.**

## Compatibility, reversibility and safety

| Question                                            | Answer                                                                                                                                                                                                                                                                                           |
| --------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| **Which player and firmware?**                      | The Pioneer XDJ-RR on **firmware 1.08 only**. On any other model or firmware, ExtendRR does not start and changes nothing.                                                                                                                                                                       |
| **Does it replace the operating system?**           | No. ExtendRR is not a firmware replacement. It loads from a FAT32 USB stick into RAM and leaves the stock firmware in place.                                                                                                                                                                     |
| **Is ExtendRR installed permanently?**              | No. ExtendRR itself is unloaded when the player is powered off. It does not install its code on the player or write to the player's flash memory.                                                                                                                                                |
| **How do I return to stock while playing?**         | Hold both SHIFT buttons for half a second to switch the mods off while the music continues. Power-cycle the player to unload ExtendRR.                                                                                                                                                           |
| **Do any settings persist?**                        | Yes. Stock player settings deliberately changed through ExtendRR's Player settings page persist just as they do when changed in UTILITY. Examples include Autoplay, load lock, quantize, hot-cue loading, auto cue, EQ curve, headphones and brightness. ExtendRR itself does not remain loaded. |
| **What happens to my music and rekordbox library?** | The Song List reads the library. ExtendRR writes its own logs, playlists and tag lists to its USB stick; it does not rewrite the rekordbox database. If you use a stock grid-adjust function, that can save a grid as it would without ExtendRR.                                                 |
| **Can I use it in rekordbox computer mode?**        | ExtendRR is designed for standalone USB playback. In rekordbox computer mode, the computer controls the effects.                                                                                                                                                                                 |
| **Is it ready for a club set?**                     | No. It is pre-release software. Test at home first, with the amplifier turned down, and read the tester notes and known limits. The project is provided without warranty.                                                                                                                        |

**Important:** test at home, not during a performance. The project has not yet been validated across multiple players or a full range of live conditions.

## Feature requests and contributions

The public source release is still ahead, but feature ideas are welcome now. Describe the DJ workflow or problem you'd like to solve; real use cases are more helpful than a list of feature names.

- **[Request a feature](../../issues/new?title=Feature%20request)**: explain the situation and what you wish the player would do.
- **[Volunteer for the beta](../../issues/new?title=Beta%20tester%20volunteer)**: help validate features on real hardware.
- Once the source is public, share hardware reports, anonymised logs, documentation improvements or code fixes.
- Fixes that belong in RRMODS should also be offered upstream to Johan.

Code and documentation contributions will open with the corresponding source release. Until then, careful hardware reports and well-described feature requests are the most useful contributions. Please use GitHub Issues for bug reports so they can be tracked.

## Credits, upstream and licence

**ExtendRR is developed by Nic Pittman** ([pco2.io](https://pco2.io)) and builds on **[RRMODS](https://github.com/DJJohanLi/RRMODS) by Johan Li and contributors** ([Johan's links](https://linktr.ee/djjohanli)). RRMODS remains Johan's upstream project; ExtendRR does not claim ownership of it.

| Contributor / project | Contribution |
|---|---|
| **Johan Li and RRMODS contributors** | Loader, original mod framework and many core effects and playback features |
| **Asis Aziz** ([asis2-debug](https://github.com/asis2-debug)) | Mid isolator and noise riser, from [RRMODS PR #10](https://github.com/DJJohanLi/RRMODS/pull/10) |
| **OpticMystic** | [XZ Mods](https://github.com/OpticMystic/XZ-Mods), including the rekordbox library reader and layered waveform work |
| **David Reid** | [dr_flac](https://github.com/mackron/dr_libs) for FLAC |
| **ChaN** | [TJpgDec](http://elm-chan.org/fsw/tjpgd/00index_e.html) for cover art |
| **OverCue** | The open [stems format](https://github.com/OverCue-gg/overcue-stems-format) |
| **Inter and JetBrains Mono** | Fonts |
| **Claude, Codex, Ergo and Kimi K3** | Development assistance with code, tests, documentation and reverse-engineering research |

ExtendRR is free software under the **[GNU GPL v3.0 or later](https://www.gnu.org/licenses/gpl-3.0.html)**. Corresponding source code and third-party notices will accompany the public release. No Pioneer or AlphaTheta firmware, code, keys or graphics are included.

ExtendRR is an **independent community project**. It is not affiliated with, endorsed by, sponsored by or supported by Pioneer DJ or AlphaTheta. Pioneer DJ, XDJ-RR and rekordbox are trademarks of their respective owners. The software is provided as-is, without warranty. The author accepts no responsibility for failure, damage or loss, including a player freezing during a set.

## Contact

Interested in testing, contributing, or just want to chat?

**Nic Pittman** · [nic@pco2.io](mailto:nic@pco2.io)

Feature requests and bug reports are also welcome via [GitHub Issues](../../issues).

## Your RR. Your ideas.

The next useful feature might not come from a roadmap. It might come from something you've wished the player could do every time you pressed PLAY.

<p align="center">
  <a href="../../issues/new?title=Feature%20request"><strong>Request a feature</strong></a> ·
  <a href="../../issues/new?title=Beta%20tester%20volunteer"><strong>Volunteer to test</strong></a>
</p>

<p align="center"><strong>What have you always wished your XDJ-RR could do?</strong></p>
