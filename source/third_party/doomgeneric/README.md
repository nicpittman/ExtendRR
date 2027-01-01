# Doom, by way of doomgeneric

The engine of DOOMRR in RR Arcade. `upstream/` holds unchanged files of [ozkl/doomgeneric](https://github.com/ozkl/doomgeneric), pinned in
`UPSTREAM.lock`; `tools/doom_build.sh` refuses to build when one of them differs. Our part is in `src/doom/` (screen, keys, clock, reading the game file)
and `src/mods/arcade/doom.c` and `doom_port.c` (the arcade's side). Files of doomgeneric that have no licence line of their own are not used: ours take their place.

## Where it comes from

- [id-Software/DOOM](https://github.com/id-Software/DOOM): the source of the game of 1993, released in 1997 and under the GPL in 1999
- [Chocolate Doom](https://github.com/chocolate-doom/chocolate-doom) by Simon Howard and others: the careful port most of these files come from
- [fbDOOM](https://github.com/maximevince/fbDOOM): Doom without a window system
- [doomgeneric](https://github.com/ozkl/doomgeneric): Doom with six functions to fill in
- [Freedoom](https://freedoom.github.io): a complete free game file (BSD licence). To get it: [the download page](https://freedoom.github.io/download.html), *Phase 1 + Phase 2*
- Doom on a Pioneer player was done first by TheRasteri, on an XDJ-RX2 in November 2020
  ([DJ TechTools](https://djtechtools.com/2020/11/23/yes-you-can-now-play-doom-on-a-xdj-rx2/), [DJ Mag](https://djmag.com/news/you-can-now-play-doom-pioneer-dj-controller)). No code of that is used here.

Licence: GPL version 2 or any later version, see `LICENSE`. **No game file is in this repository, and none may be committed.**

## To test it

Put `freedoom1.wad` (from [Freedoom 0.13.0](https://github.com/freedoom/freedoom/releases/tag/v0.13.0)) into `build/doom/`, which Git ignores. From `source/`:

    sh tests/arcade_test.sh host doom                                     the page, without the program
    sh tools/docker_test.sh modes arcade_doom arcade_doom_play            in the emulated player, with the real library
    sh tests/doom_test.sh build/doom/freedoom1.wad [folder for pictures]  the program and its start alone (in the container, see the file)
