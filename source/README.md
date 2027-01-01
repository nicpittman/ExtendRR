# ExtendRR source code

ExtendRR adds features to the Pioneer **XDJ-RR (firmware 1.08)**: Beat FX and Color FX, the
on-screen menu, the 3-band waveform, FLAC playback, stems and more. It runs from a USB
stick and lives in RAM only. Nothing is flashed, and the unit is back to stock after a power
cycle.

The version is in `src/core/xrr.h` (`XRR_VERSION`). ExtendRR is built on [RRMODS](https://github.com/DJJohanLi/RRMODS) by Johan Li and contributors, whose
releases are published there. What it all does is in the main [README](../README.md).

> Not affiliated with or endorsed by Pioneer DJ or AlphaTheta.

## Layout

```
build.sh              builds and tests everything (see "Building")
config/ExtendRR.txt   the settings file that goes on the stick: one page
config/defaults.txt   every setting and its default; tools/gen_shipped.py builds them into the library
src/
  core/               module loading, settings, log, hooks, shared services
  loader/             rbp_inject and autoexec.sh: load the library into the running player, on firmware 1.08 only (ORIGIN.md: whose work)
  platform/           shared access to the player: decks, display, input, media
  ui/                 the Professional look: theme, drawing, lettering (tools/gen_ui_font.py)
  abi/rr108.h         every firmware 1.08 address and stock value the code checks
  mods/<name>/        one folder per feature module
tests/                the test bench, run under qemu by build.sh
tools/                packing, release, secret-check and research helpers
third_party/          XZ Mods files (MIT) with our patches, dr_flac and TJpgDec
```

## How it works, in short

`autoexec.bin` on the stick starts a small loader. The library is in it packed with gzip; the loader unpacks it into RAM, checks its
SHA-1 and injects the ExtendRR library into
the running player process (`rbp`) with ptrace. Each module checks that every address and
instruction it touches holds the expected stock value (`src/abi/rr108.h`), and only then
patches it, in RAM. A module that finds anything unexpected refuses and leaves the unit
stock; the other modules carry on. `ExtendRR.txt` on the stick switches modules on and off; without a line a module has its default.

## Host tests

From `source/`, `sh tools/test_host.sh` compiles the DSP, the USB log handling and the changed modules
against small stand-ins for the player, with no XDJ-RR, firmware, key or ARM tools needed. It uses
AddressSanitizer and UBSan where they run (Linux), and UBSan under Guard Malloc on macOS. On Linux it also
runs ThreadSanitizer over FLAC, the waveform, stems controls and the random key-sequence test, and fails on a data race.

`HOST_TESTS="flac wave"` limits the module tests; `HOST_KEEP=/some/folder` keeps the sanitizer output.
The ARM/QEMU bench below covers the firmware-facing controls and integration. Beat Jump's phase
and replay tests drive the production sampler logic with a simulated clock in a separate test
library. Noise and slow position reads are still modelled. To exercise the actual worker thread
and wall clock for investigation, run the following from `build/test` (host scheduling can affect these measurements):

```sh
JF_REALTIME=1 qemu-arm-static -L /usr/arm-linux-gnueabi ./harness jump
```

## Building

Needs Ubuntu 24.04 (or similar) with:

```sh
sudo apt-get install gcc-arm-linux-gnueabi libc6-dev-armel-cross qemu-user-static ffmpeg lame python3-cryptography python3-pycdlib
```

**To make an `autoexec.bin` that loads on a player you need files of your own.** They are not in this repository, and we cannot send them or help you
get them. To change the code, test it and see it in Studio you need none of them.

| You set | What it is | Needed for |
|---|---|---|
| `RR_RUNTIME` | a folder with `libc.so.6`, `libpthread.so.0`, `libm.so.6` and `ld-linux.so.3` from your own unit's firmware (glibc 2.13) | every device build |
| `RR_KEY` | your own XDJ-RR key file, for the encryption of `autoexec.bin` | every device build |
| `RR_UPD` | the official `XDJRR.UPD` 1.08: it proves that the key is right | a public release (`tools/make_release_zip.sh`), else optional |

**Keep them to yourself:** in a folder outside the repository, and never in a commit, an issue, a log or a release. The build only reads them. The finished
`autoexec.bin` does not have the key or these files in it.

```sh
RR_RUNTIME=/path/to/unit-libs RR_KEY=/path/to/key sh build.sh
```

The output is `build/autoexec.bin` and `build/ExtendRR.txt`. Copy both to the root of a stick.

Without them you can still compile everything and run the whole test bench. This checks the
logic only; the library it makes will not load on a unit:

```sh
mkdir stand-in && for f in libc.so.6 libpthread.so.0 libm.so.6 ld-linux.so.3; do
  cp -L /usr/arm-linux-gnueabi/lib/$f stand-in/; done
BENCH_ONLY=1 RR_RUNTIME=$PWD/stand-in sh build.sh
```

**In Docker, on any computer.** `tools/docker_test.sh` builds a container with all of the tools (`tests/docker/Dockerfile`) and gives it a fixed
amount of memory. There are two ways to run the emulator tests:

```sh
sh tools/docker_test.sh modes start home     # quick: many side by side
sh tools/docker_test.sh player start home    # like the player: 512 MB each, a Cortex-A9, no swap
```

With `RR_RUNTIME` set to your own unit's libraries, `player` also lets the player's own loader check that it finds every function the library
asks for. 512 MB is worked out from the player's logs, not read from its data sheet.

Never commit a key, firmware, the unit's libraries or `rbp`. Run `tools/check_no_secrets.sh`
(with `RR_KEY=...` set) before every commit.

## Contributing

How to help, with or without code: [CONTRIBUTING.md](../CONTRIBUTING.md). For code read [AGENTS.md](AGENTS.md) first. It has the rules, the build and test cycle and how to add a
module, for people and for AI coding assistants alike. The map of the whole repository is
[ARCHITECTURE.md](../ARCHITECTURE.md). Every change to the library needs a run on a real
XDJ-RR: the bench cannot do real injection.

Build IDs such as `d24` or `d38` in comments name the development builds a change was made
and tested in.

## License

ExtendRR is free software, as RRMODS by Johan Li and contributors is, on which it is built: **GPL-3.0-or-later**, see [LICENSE](LICENSE).
That goes for every file here and in `studio/`, also where it has no line of its own about it.
Third-party code keeps its own licence: XZ Mods (MIT, © 2026 VJ.Tools, `third_party/xz/LICENSE`),
dr_flac (public domain or MIT-0, `third_party/dr_libs/LICENSE`) and TJpgDec (© 2021 ChaN, free to use
with its notice, `third_party/tjpgd/LICENSE`); doomgeneric, the source of the Doom program (GPL-2.0-or-later,
`third_party/doomgeneric`); the letters are Inter and JetBrains Mono (SIL Open Font License). The loader and the Doom program
have parts of glibc and GCC's runtime in them. See
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

**Not in this folder:** the player's firmware, a file or library from it, a key, a routine of its program, a sentence of its messages, a picture, letter,
colour table or sound of it. **In it are** facts about firmware 1.08 (`src/abi/rr108.h`): addresses, checksums, and the single instructions and
numbers, at most ten in a row, that the code compares before it changes anything; and short names from the player's screen (`SYNC ON`). **Read from the player while it
runs**, checked, never stored: the words of its messages and the blues of its waveform (`src/platform/stocktext_read.c`), and the numbers of its EQ
curves (`src/mods/mixer/eq600.c`). The whole list is in the main [README](../README.md#license-and-source).

`python3 -I tools/player_text.py check <folder>` looks for the player's sentences, `tools/release_guard.py` for private files,
`tools/make_release_zip.sh` runs both. Its ZIP goes into [releases/](../releases/README.md), which says how.

By **Nic Pittman**, built on RRMODS by **Johan Li** and contributors. Who else helped: "Credits" in the main README.
