# Support

ExtendRR is made by one person in their free time. It comes without warranty. It is not from Pioneer DJ or AlphaTheta, and they give
no support for it.

## What it runs on

| | |
|---|---|
| Player | Pioneer DJ XDJ-RR, no other model |
| Firmware | 1.08, no other version. With another one ExtendRR does not start |
| USB stick | FAT32, with `autoexec.bin` and `ExtendRR.txt` at the top, not in a folder |
| Studio | Chrome or Edge on a computer. Not yet tested on Windows |

This is a beta. Try it at home first, not in a set. Features marked "experimental" in the [README](README.md) have had less testing.

## If something is wrong now

1. **The sound plays, but a screen or button is odd:** use the **panic button**: hold **both SHIFT** for half a second. All mods are off. Decks 1 and 2 play on. **Decks 3 and 4 and the Groovebox stop**, so bring in Deck 1 or 2 first if you can.
2. **That does not help:** let the song end or play from another source. If the menu still opens, use **Save log** first ([why](#report-a-problem)). Then switch the player off and on **without** the stick. It is a stock player again.
3. **The player is stock again and you want ExtendRR back:** wait until the player is ready, then insert the stick.

ExtendRR runs in RAM only. It installs nothing on the player.

**The stock settings are the exception:** rows of the page Player settings (Master level, Load lock, Auto cue and others) are saved by the player,
as if you had changed them in UTILITY. Change them back there.

**The player shows E-8307 while it starts:** that was seen with a slow stick. Try a faster one.

## Before you report a problem

1. [Troubleshooting](FEATURES.md#troubleshooting) in the README.
2. [Known issues](README.md#good-to-know) in the README, and the notes of the release.
3. The [open issues](../../issues).

## Report a problem

**Before you switch the player off:** with the ExtendRR stick in, use **Menu > Setup and help > Save log**. With all mods off, **Save log** is on the first page of the menu.
Until then the log is only in the memory of the player, and switching off deletes it (unless **Log to USB** is ON). If the player froze and you cannot save, send what is in the folder `ExtendRR_LOG`.

Then [open an issue](../../issues) with:

- what you did, what you expected and what happened, and about when;
- the version (Menu > Setup and help > Info) and the settings you changed;
- the logs. **They can hold names of your songs.** Open the folder `ExtendRR_LOG` in Studio, page **Diagnose**, and choose
  **All logs without names, to share**. This happens on your computer. Read the copy before you post it.

Write it in the title if the sound stopped or the player froze. Those come first.

For anything that somebody could misuse: [SECURITY.md](SECURITY.md).

## Remove ExtendRR

Switch the player off, then delete `autoexec.bin` and `ExtendRR.txt` from the stick. The folders `ExtendRR_LOG`, `ExtendRR_PROFILES` and `ExtendRR_ANALYSIS` hold your logs, lists,
profiles and the waveforms ExtendRR made, and `ExtendRR_NOTES.txt` and `ExtendRR_NOTES.old` your notes: delete them too if you do not need them. Your songs and rekordbox data stay unchanged.
