# Build your own mod

ExtendRR is a set of mods on a small core. The core loads into the player, checks that everything is as expected, and gives each mod its
turn, its settings, its keys, its place on the screen and its lines in the log. This page is for adding a mod of your own.

A mod is C code that is built into ExtendRR. There are no plug-ins that are loaded from the stick on their own: see [Limits](#limits).

## Start

```sh
python3 source/tools/new_mod.py say_hello "Say hello" "Says the BPM of a deck when it starts"
```

That makes a mod that already works, switched off, with its test, and writes it into every list that must know it. Then:

```sh
cd source && HOST_ONLY=1 HOST_TESTS="say_hello features settings tree guide" sh tools/test_host.sh     # seconds, no player needed
cd ../studio && sh wasm/build-menu.sh && npm start                                                  # see its row in the menu, in the browser
```

The first command needs Python 3 and a C compiler. The second needs [Node](https://nodejs.org) 20, and Clang with its `wasm32` target and
`wasm-ld`. On a Mac, Apple's own Clang has neither: `brew install llvm lld`, or `brew install llvm` and Rust, whose `rust-lld` is taken as well.
Without them `build-menu.sh` says so and stops, and `npm start` on its own still shows Studio, without your row.

Choose a name of your own: `say_hello` is the example. Its page is Decks, or the one you name with `--page`. A page that has no rows in
`settings.c`, such as Guide or Credits, is refused.

Open `source/src/mods/say_hello/say_hello.c` and put your idea in place of the example. [CONTRIBUTING.md](CONTRIBUTING.md) has the build for
the player, for which you need files of your own player's firmware.

## A mod's life

`xrr_module` in `source/src/core/xrr.h` describes a mod:

| Field | When | What it must do |
|---|---|---|
| `name` | | The setting in `ExtendRR.txt`, and the name in the log |
| `def_on` | | 1 = on when the file does not mention it. New mods: 0 |
| `init` | once, when ExtendRR starts | Check that the player is as expected. 0 = ready. Anything else = refused: this mod stays out, the others carry on |
| `poll` | four times a second, with `dynamic` also while the mod is switched off | Ask `xrr_cfg_on()` first. Look, compute, decide. Never wait and never read the stick here |
| `dynamic` | | 1 = it can be switched in the menu while the player runs |
| `live(on)` | its setting changed, or **All mods** was used | 0: let go of everything, the player does what it does by itself. 1: work again |
| `all(on)` | **All mods**, for a mod without `live` | The same |

**Both SHIFT keys switch all mods off, at any time.** That is the promise to everybody who plays with this. A mod that cannot give
everything back within one `poll` is not finished.

## What the core gives you

| You want | Use | In | A mod to learn from |
|---|---|---|---|
| Read a setting | `xrr_cfg()`, `xrr_cfg_on()` | `core/xrr.h` | `tempo/` |
| Is it switched on at all? | `xrr_mods_on()` | `core/xrr.h` | `guard/` |
| Which song, does it play, tempo, cues | `rrp_deck_transport()`, `rrp_deck_tempo()`, `rrp_deck_status()` | `platform/decks.h` | `launch/` |
| Hear about keys and knobs | `xrr_onkey_subscribe()`; names of the keys in `platform/input.h` | `core/xrr.h` | `glide/` |
| Take a key away from the player | `xrr_onkey_claim()`, only while your feature needs it | `core/xrr.h` | `guard/` |
| Button lights | `xrr_led_set()`. They return to stock by themselves | `core/xrr.h` | `colorfx/` |
| A short word on the screen | `xrr_say()`, `xrr_say_deck()` | `ui/say.h` | the mod that `new_mod.py` makes |
| Warn about something that is wrong | `xrr_warn_say()` | `ask/warn.h` | `keep/` |
| Is a game, a panel or a view of ours up? | `xrr_arcade_on()`, `xrr_samples_pads()`, `xrr_cdjview_info()` | `ask/busy.h`, `ask/view.h` | `groove/` |
| A menu row that is more than on and off | a `live_row` in `<name>_live.c` | `ask/live.h` | `keys/` |
| Draw a whole screen | `rrp_fb1_show()` and the parts in `ui/ui.h` | `platform/display.h` | `cdjview/` |
| Add sound to the mix | `xrr_master_install()`, `xrr_master_set_mix()` | `core/xrr.h` | `lizard/` |
| Change a Beat FX | `xrr_bfx_install()` and what follows it | `core/xrr.h` | `riser/` |
| Put a function in place of one of the player's | `xrr_patch_all()`, `xrr_inline_hook()` | `core/xrr.h` | `songstart/` |
| Write to the log | `xrr_log("MYMOD what happened")` | `core/xrr.h` | all |

The folders are in `source/src/`, the mods in `source/src/mods/`. Look in `ask/` first: what others may ask of a mod or of the menu is there, and including
it ties you to no mod. Nothing outside `mods/menu/` includes the menu's own headers. If there is no such question yet, another mod's public header (`its_name.h`) may be used too, never its private one
(`..._int.h`, `..._in.h`, `..._own.h`). On the player every mod is always there, but Studio and the host tests link only a part. So include the header, say that
the function may be missing, and ask before you call it:

```c
#include "../keep/keep.h"
XRR_MAY_LACK(xrr_keep_bare);        /* core/xrr.h */
...
const char *why = xrr_keep_bare ? xrr_keep_bare(deck) : NULL;
```

Never write the declaration again by hand: the compiler does not compare a copy with the function. `source/tools/check_tangles.py` counts the copies and
the uses of private headers. There are none, and a new one fails the tests. It also counts files of more than 800 lines, the modules that include each other in a circle,
and the files below the modules that include one: there may not be more of them.

Songs and lists of a stick: `browse/library.h`. Sound out of a song's file: `decks/xd_read.h`. Is a deck empty, loading or loaded: `platform/decks.h`.

What the player is, with the numbers of all its keys and lights: [HARDWARE.md](HARDWARE.md). Which mod does what: [ARCHITECTURE.md](ARCHITECTURE.md).

## Rules that keep the music playing

1. **The sound comes first.** On the sound thread: no lock, no file, no log, no memory request. A block has to be done within 1.4 ms, and the player needs most of that itself.
2. **Nothing permanent.** RAM only. No write to the player's flash, no change to a stick's music library.
3. **Check, then change.** Each address and what must stand there is in `abi/rr108.h`. If one word differs, refuse. Never patch without the check.
4. **Never wait on the key thread or in `poll`.** Slow work, such as reading a stick, has its own thread with low priority: `xrr_thread_background()`.
5. **Off by default**, until it has run on a player. Write in the file's header what has been tested and where. A test on the computer does not prove the player.
6. **No names of songs in the log** where they are not needed. Text in single quotes is taken out of shared logs.

## What makes it complete

`new_mod.py` fills in all of these. If you change one by hand, a test names what is missing.

| Place | What for | Test that finds a gap |
|---|---|---|
| `source/src/mods/<name>/` | the code | |
| `source/src/mods/<name>/module.json` | identity, default, source and explicit order. `gen_modules.py` generates `modules.c`, `generated_sources.sh` and Studio's index | `gen_modules`, `features` |
| `source/src/core/features.c` | `leave_out`, and which other features it needs | `features` |
| `source/src/mods/menu/settings.c` | its row in the menu. Its place on the page: `source/src/mods/menu/tree_order.h`. One home; a second place only if `LINKS` in `host_tree_test.c` allows it; at most 13 rows on a page (`sim-menu-tidy.test.js`) | `settings`, `tree`, `look` |
| `source/src/mods/guide/guide_text.c` | the guide on the player | `guide` |
| `source/config/defaults.txt`, `FEATURES.md` | the setting, its default and its explanation. `gen_shipped.py` makes `shipped.h` from it. `ExtendRR.txt` stays one page: a new setting does not go there | `repo_guide`, `shipped`, Studio |
| `ARCHITECTURE.md` | the map | `repo_guide` |
| `studio/js/starting-points.js`, `studio/tests/sim-menu-rule.test.js` | Studio's ready-made selections, and how the row behaves | Studio |
| `source/tests/host_<name>_test.c`, `source/tools/test_host.sh` | its own test | |

By hand, and a test asks for it: a picture for Studio. Build the menu first, then from the top folder
`node studio/tools/feature-pictures.mjs --only "say hello"`. It takes a second. By hand, when it is worth it: a mode of its own in the emulator
(`source/tests/harness_*.c`) for a mod that patches the player, with one mode where the check has to refuse.

## Limits

- **One player, one firmware.** Every address is for the XDJ-RR with firmware 1.08. Another version needs its own table and all tests again.
- **Built in, not plugged in.** A mod is part of the one library. A separate file from a stick would run as the player itself, with no
  protection: one fault stops the music. So for now code comes in through a pull request, where the tests run on it.
- **The interface can change.** There is no fixed version of it yet. Mods in this repository are changed along with it; the compiler finds what no longer fits.
- **Room.** 112 modules at most (`XRR_MAX_MODULES`), 83 are taken. 128 features (`g_out[]` in `features.c`), 60 are taken. 250 setting lines on a
  stick (`autoexec.in.sh`), of which the tests keep 10 free, 210 are taken. 512 rows in the menu (`SET_MOST`), about 270 are taken. So the lines of the stick are full first.
  `new_mod.py` stops before it writes when modules, features or orders run out.
- **One new mod at a time.** Two branches that each add a mod change the same lists, so Git reports conflicts in about ten files. Merge the first,
  then make the second again on top of it with `new_mod.py` and copy your code in. `gen_modules.py` writes its own files anew.
- **No command takes a mod out.** Before you commit: `git restore .` and delete `source/src/mods/<name>/` and `source/tests/host_<name>_test.c`.
  Later: revert the commit that brought it.
