# The map of ExtendRR

Where things are and how they fit, for people and for coding assistants. It names folders and entry points, not every function: the header
comment of each file is the reference. New here? Do [Change one thing and see it in ten minutes](CONTRIBUTING.md#change-one-thing-and-see-it-in-ten-minutes) first.

| You need | Read |
| --- | --- |
| How to help, tests, pull requests | [CONTRIBUTING.md](CONTRIBUTING.md) |
| Rules that hold everywhere | [AGENTS.md](AGENTS.md) |
| Rules for the C code, and how to add a module | [source/AGENTS.md](source/AGENTS.md) |
| Building the library | [source/README.md](source/README.md) |
| Studio: rules, recipes, inside | [studio/AGENTS.md](studio/AGENTS.md), [studio/CONTRIBUTING.md](studio/CONTRIBUTING.md), [studio/docs/ARCHITECTURE.md](studio/docs/ARCHITECTURE.md) |
| A mod of your own: how, and what the core offers | [EXTENDING.md](EXTENDING.md) |
| Logs that players have shared, without names | [logs/README.md](logs/README.md) |
| The player itself: key map, chips, sound, faults of the stock firmware | [HARDWARE.md](HARDWARE.md) |
| What users are promised | [README.md](README.md), every feature and setting in [FEATURES.md](FEATURES.md) |
| Why it is built this way | [DEVELOPMENT.md](DEVELOPMENT.md) |
| What has run on a real player | [TESTING.md](TESTING.md) |
| How busy the player is, before and after | [PERFORMANCE.md](PERFORMANCE.md) |
| The lines in a log, limits, measurements | [docs/TECHNICAL-NOTES.md](docs/TECHNICAL-NOTES.md) |
| What comes next | [ROADMAP.md](ROADMAP.md) |

Words for evidence: **host** is C against stand-ins, **emulator** is ARM code under QEMU or Studio's simulated player, **hardware** is a real XDJ-RR.
Only hardware proves sound, timing, touch, LEDs and recovery. What you read in the source is read, not measured: say so.

## 1. The two parts

ExtendRR has two separate parts:

- **Player mod** (`source/`): a C library injected into the running `rbp` process from USB. It checks stock code/data before patching anything, in RAM only. Power-off restores stock: nothing of ours is written to the player's flash.
- **Studio** (`studio/`): a local static web app for the manual, emulator, settings, careful USB install, diagnostics and telemetry. Its emulator runs the real C core through WebAssembly; JavaScript models the stock player. Studio never injects, flashes or controls a player.

```text
USB: autoexec.bin + ExtendRR.txt
  -> loader/autoexec.in.sh     identity checks, RAM staging, safe settings, logs
  -> loader/rbp_inject.c       checked ptrace/dlopen into rbp
  -> extendrr_<build>.so       core + modules, in modules.c order
       key thread              button/knob ownership
       message thread          module init and player calls
       audio thread            sound only: no locks, allocation or logging
       poll thread             poll() every 250 ms; summaries/logging
       module workers          long jobs, usually background/idle on cpu1
  -> ExtendRR_LOG/ on stick
```

Settings flow: `ExtendRR.txt` → sanitised RAM copy → `xrr_cfg()` / `xrr_cfg_on()`. A setting without a line has the value of `source/config/defaults.txt` (`core/shipped.h`). Menu changes last until power-off and never write to `ExtendRR.txt`; a profile that the DJ saves is a file of its own in `ExtendRR_PROFILES/`. The rows of Player settings are the stock ones: the player itself saves them. `off` leaves a feature available; `leave_out` removes it and its dependents without patches, threads or UI. The loader and core have different size/line limits; Studio derives them from source, so do not hardcode another copy.

Screens: `fb0` is the player's screen; `fb1` is the overlay used by ExtendRR. `platform/display.c` owns plane mechanics. Yield it whenever the module's conditions fail or it cannot tell what is displayed. Covered-screen savings never justify stale pixels or held keys.

## 2. Folders

| Path | Owns |
| --- | --- |
| `source/src/core/` | Module lifecycle, config, log, hooks/patches, key/LED services, audio hooks, CPU accounting, safety net. |
| `source/src/loader/` | USB script, injector, SHA-1 identity and loader licences. |
| `source/src/abi/rr108.h` | Firmware-1.08 addresses, expected stock values and layouts. New addresses go here. |
| `source/src/platform/` | Deck, display, media, input, stock UI/key/text, memory and peek helpers. `chip.h`: the graphics chip, which only `display.c` calls, with the rule for an answer that comes too late. |
| `source/src/ui/` | Shared UI drawing, theme, text, deck colours and font. |
| `source/src/ask/` | Headers only: what one part may ask of another without knowing its folder. `busy.h`, `view.h`: who is at work, which view shows. `menu.h`, `page.h`, `full.h`, `look.h`, `settings.h`, `tree.h`: the menu. `live.h`: a feature's own rows in it. `rows.h`: the menu's single questions. The answers are in the module's own folder. These headers include no module. |
| `source/src/mods/<name>/` | Feature modules; one folder can expose several runtime modules. |
| `source/config/defaults.txt` | Every setting, its explanation and its default. `gen_shipped.py` makes `source/src/core/shipped.h` from it: what `xrr_cfg()` gives for a setting without a line. |
| `source/config/ExtendRR.txt` | The one page that goes on the stick: about 20 of them, with the same values. |
| `source/tests/` | ARM/QEMU harness, host tests, loader tests and fixtures. |
| `source/tools/` | Build, test, packaging, release and privacy tools. |
| `source/third_party/` | Pinned third-party source; XZ changes live in `third_party/xz/patches/`. |
| `studio/js/`, `studio/sim/` | Browser app and deterministic stock-player/emulator model. |
| `studio/wasm/` | Real C core/modules compiled to `menu.wasm`; simulated player around them. |
| `studio/tests/`, `studio/tools/` | Node/browser tests and build/package/generator tools. |
| `releases/` | The public ZIPs to download, with their checksums. `check_public.py` lets nothing else in. |
| `images/`, `studio/assets/`, `studio/css/` | Original visuals and styling. `images/share/`: posters for posts, which anybody may use. |
| `join/`, `rig/`, `work/` | Local integration/research/scratch, not release source. |

## 3. Core and loader

`source/src/core/xrr.h` is the main API reference. Search for these names before inventing a new mechanism:

| Area | Anchors and contract |
| --- | --- |
| Clock/log/context | `xrr_now_ms()`, `xrr_log()`, `xrr_is_msg_thread()`, `xrr_dj()`. No audio-thread logging. |
| Settings | `xrr_cfg()`, `xrr_cfg_on()`, `xrr_cfg_set()`, `xrr_mods_on()`. |
| Patching | `xrr_patch_all()` is all-or-nothing after stock checks; `xrr_inline_hook()`, `xrr_call_hook()`, `xrr_call_hook_plain()` use verified stock words/call sites. |
| Keys | `xrr_onkey_subscribe()` before stock, `xrr_onkey_first()`, `xrr_onkey_claim()` for a view, `xrr_onkey_watch()` read-only, `xrr_key_subscribe()` for the mixer path. Earlier subscribers matter. |
| LEDs | `xrr_led_set()` and the install/refresh helpers; overrides return to stock. |
| Threads | `xrr_thread_background()`, `xrr_thread_io_low()`, affinity helpers and `xrr_thread_tag()`. |
| Beat FX/master | `xrr_bfx_install()`, callback registration (`xrr_bfx_set_*`), state readers, `xrr_master_*()`. Audio callbacks obey the sound-thread rule. |
| What the core asks a feature | `xrr_at_ready()`, `xrr_deckc_plays()`: named in `xrr.h`, answered by the feature. `core/`, `platform/` and `ui/` are not to include `mods/`; `check_tangles.py` counts who does. |
| Module descriptor | `xrr_module` in `xrr.h`: `name`, `def_on`, `init`, `poll`, `dynamic`, `live`, `all`, `stock`. Each folder's `module.json` supplies identity, source and explicit order to `gen_modules.py`, which generates `modules.c`, `generated_sources.sh` and Studio's `modules.json`. |

Loader files: `autoexec.in.sh` owns identity checks, settings, staging and readiness; `rbp_inject.c` owns process/argument/library binding and its loader-side timeout; `inject_call.h` owns `take_hold()`, `put_path()`, `put_back()`, `call_dlopen()` and register/memory restoration. A loader returning is not proof that a stuck target is safe: an injector child may still be waiting to avoid abandoning the player mid-call.

## 4. Modules

Includes go one way: `core/`, `platform/` and `ui/` are at the bottom, then `ask/`, then the modules, and `menu/` on top, which no module includes. At run time the calls still go both ways: a feature asks the menu for a page through `ask/menu.h`, and the menu asks the feature through its table in `<name>_live.c`. `source/tools/check_tangles.py` counts the largest circle of modules (`ring`) and what in the base includes a module (`base`).

`source/src/core/modules.c` is generated from the per-folder `module.json` files by `source/tools/gen_modules.py`; explicit order values preserve runtime and key priority. `source/src/core/features.c` has the features and what `leave_out` takes with them. A folder and its
module do not always have the same name. Every folder of `source/src/mods/` is here.

### Effects and sound

| Directory | Owns |
| --- | --- |
| `rrfx/` | All eight stock Beat FX positions and RR integration. |
| `colorfx/` | Sound Color FX DSP, banks and assignments. |
| `beatx/` | Backspin/Rev Roll (`beatx`) and the FX page (`fxpage`), pairs (`fxchains`) and seven more (`fxmore`): rack, controls, snapshots and pads. |
| `fxtime/` | Free Beat FX time on SHIFT + LEVEL/DEPTH. |
| `fxeq/`, `param/`, `riser/` | Borrowed knobs: effects EQ, Color FX parameter and noise riser. |
| `mixer/` | EQ curves, Beat FX on MIC/AUX, mic peaks and EQ UI. |
| `gain/` | Runtime `trim_helper`, loudness matching. |
| `flac/` | FLAC playback through the WAV path. |
| `stems/` | Stem bank, cache, source, timing, mix, controls and lifecycle. |
| `sound/` | Restart a stalled player output. |
| `rest/` | Reverb-rest and combined savings; platform stock/screen-rest helpers are in `platform/`. |
| `prof/` | Watch-only audio/frame counters. |

### Decks and automatic playback

| Directory | Owns |
| --- | --- |
| `decks/` | Extra-deck `xd_*` engine: file/read/decode/load, work-ahead, tempo, mix, output and power. |
| `deckc/` | Deck 3 and 4 user control: headphones, fader, wheel, SYNC, cues, pads, which side controls which deck, and display. |
| `decktest/` | The deck test: measures whether a player can run three or four decks, and logs it. The decks that you play are `decks/` and `deckc/`. |
| `deckdemo/` | Visual three/four-deck demonstration. |
| `tempo/`, `glide/`, `guard/` | Tempo ranges, gradual return to original BPM and slider-bump guard. |
| `jump/` | Beat-jump pages, landing/phase logic and replays. |
| `slip/` | Slip, reverse, brakes and probes/controls. |
| `songstart/`, `launch/` | Load at first beat/bar; launch on the other deck's bar. |
| `open_library/` | For a stick without a rekordbox library, asleep until one is in: a waveform and a beat grid (`phrases/gridnew.c`, only shown) made in idle time, title and artist from the file. Off by default. |
| `fast_load/` | Decks 1 and 2 load songs with hot cues faster. |
| `mtlight/` | Five functions of the player's Master Tempo with NEON, the same to the bit; the comparison that comes before. |
| `hotcue/` | `gate_cue` and `hotcue_protect`. |
| `padlights/` | Pads following the beat. |
| `autoplay/` | AUTO PLAY integration with the ExtendRR list and AUTO CUE. |
| `automix/` | Next-song choice, load/SYNC arbitration, hand control, fades and mix window. |
| `radio/` | Automatic continuation and selection. |
| `keep/` | Song rescue: file identity (`keep_find`), RAM copy (`keep_core`), throttling (`keep_limit`), incomplete-song rescue (`keep_rescue`) and beats. |

### Library, screens and media

| Directory | Owns |
| --- | --- |
| `browse/` | PDB/library lists, sort/search, playlists/history/favourites, covers/previews, tags/Up Next and load/key ownership. |
| `galaxy/` | The song map, opened from the song list: groups (`gal_isles`), rows of names and the way through them (`gal_board`), their screen (`gal_page`). The looks from before: places (`gal_place`), drawing (`gal_sky`, `gal_draw`), steering (`gal_walk`), its work in idle time (`galaxy_work`). |
| `listen/` | Headphone preview before loading. |
| `phrases/` | Phrase/section/key/analysis data and beat-grid checks. |
| `keys/` | Camelot, Open Key and classic notation. |
| `wave/`, `bars/` | Three-band waveform and bar numbers. |
| `trackmem/`, `preflight/`, `setups/` | Per-song notes, read-only set checks and saved profiles. |
| `menu/` | MODS menu, settings/live/tree tables, looks, key ownership, screens, SHIFT help, both-SHIFT, player settings and Save Log. |
| `pagelights/` | BROWSE, TAG LIST, INFO, MENU, USB 1 and USB 2 follow the top page: corrects the words of the player's own ModeIndicator, on its screen task. Stock on close, warning or All mods OFF. |
| `guide/`, `tips/` | In-player help and contextual tips. |
| `screen/` | Playhead and stock-screen refresh controls. |
| `sleep/` | Auto screen off and the screen saver: picture, time and brightness, given back at the first touch. |
| `cdjview/` | CDJ View thread, deck feed, layouts, waveforms, cues/phrases/phase and stall fallback. |
| `visual/` | VJ View visualisers and shared pixel/post/text code. |
| `splash/` | Power-on picture, screenshots and related drawing/state. |
| `warn/` | Player and module warnings on ExtendRR screens. |
| `practice/` | Beatmatching practice without numbers. |
| `setlist/` | Recording track list and set clock. |
| `observe/`, `monitor/`, `pmwatch/` | Read-only event observation, performance diagnosis and power/screen-saver diagnostics. |
| `arcade/`, `groove/`, `demo/` | Games, Groovebox, and feature demonstration on CDJ View's thread. |
| `arcade/doom.c`, `arcade/doom_port.c`, `src/doom/` | DoomRR. The page and the keys; the player's side (starts, feeds and ends the program); the program itself, which runs beside the player as a process of its own. `src/doom/doom_share.h` is all that the two have in common. |
| `movies/`, `clip/`, `lizard/`, `samples/` | Long films, short clips/Rickroll, runtime `instant_sample`, and sample pads/catch. |

### Tests and tools

| Directory | Owns |
| --- | --- |
| `tests/` | Tools > Tests page and small sound/screen/light/control/deck tests. |
| `fullcheck/` | One-button player check and results. |
| `profile/`, `headroom/` | Power/CPU/memory profile and headroom test. |
| `gfxtest/` | Reads the graphics chip and compares pictures drawn by it and by the processor; off unless `gfxtest = on`. |
| `injaudit/` | The injector audit: reads how an injector would find this player (main thread, files, every changed word and whose it is). It only reads; off unless `inject_audit = on`. |
| `jog/` | `joglog` diagnostics and `jogadjust` feel. |
| `telemetry/` | RAM recorder, session save and autosave. |
| `terminal/`, `lookinside/` | Read-only activity/files/process inspection. |
| `ledtest/` | LED test/probe. |

Useful cross-folder paths:

- **Song rescue:** `keep/keep.c` → `keep_core.c`, `keep_find.c`, `keep_limit.c`, `keep_rescue.c`; signs also touch `cdjview` and `warn`.
- **Deck 3:** `decks/` plays it, `deckc/` controls it, `cdjview/` draws it.
- **A new effect:** usually `rrfx`/`colorfx`/`beatx`, audio hooks, config/features/menu/guide/README, Studio derivation and tests.

## 5. Studio

Detailed Studio design lives in `studio/docs/ARCHITECTURE.md`.

| Area | Start |
| --- | --- |
| Sections, each loaded when it is opened | `js/app.js`; the landing page is `index.html` itself |
| Emulator | `sim/ui.js`, `sim/engine.js`, `sim/menu-host.js`, `wasm/player.c` |
| Configure/validation | `js/config-panel.js`, `js/config-quick.js` (the short list), `js/config.js`, `js/config-install.js` |
| Address of the repository | `js/project.js`, one line |
| Derived player limits | `js/player-limits.js` |
| Install/verification | `js/install.js`, `js/release-verify.js`, `js/install-plan.js`, `js/install-usb.js`, `js/zip.js` |
| Releases | `js/releases.js`, `js/releases.json`, `tools/update-releases.mjs` |
| Diagnose | `js/diagnostics.js`, `js/diagnostics-parse.js`, `js/diagnostics-rules.js`, `js/diagnostics-tests.js`, `js/story/` |
| Private-log export | `js/diagnostics-anonymise.js`; output still needs human review. |
| WASM/site | `wasm/build-menu.sh`, `wasm/generate.mjs`, `tools/pack-site.mjs`, `tools/site-files.mjs` |
| Generated log strings | `tools/log-texts.mjs` → `js/diagnostics-texts.js` |

Derive module/setting/manual data from source where possible, but keep release allowlists, hosts, digests, paths and firmware checks strict. Do not reimplement production C in JavaScript. C changes that Studio runs require a rebuilt `menu.wasm` and tests on that exact WASM.

## 6. Find things fast

```sh
rg -n 'const xrr_module|xrr_mod_' source/src/core/modules.c source/src/mods
rg -n 'my_setting' source/src source/config/defaults.txt README.md studio
rg -n 'xrr_onkey_subscribe|xrr_key_subscribe|A_[A-Z0-9_]+' source/src/mods/<area>
sed -n '1,90p' source/src/mods/<area>/<file>.c
rg -n '<mode-or-symbol>' source/tests source/tools/test_host.sh studio/tests
rg -n '^export (async )?(function|const|class)' studio/js studio/sim
```

For a bug: read the header, the module descriptor, its neighbours in `modules.c`, callers and failure paths, the stand-ins of its test, then the
evidence for the exact build. A stand-in can hold the same wrong assumption as the code.

Which tests a change needs is worked out for you. `make quick` asks the compiler (`source/tools/touched.py`) and Studio's imports
(`studio/tools/touched.mjs`), `make check` runs all that need no Docker, `make player` runs everything over a frozen copy. All three are
`source/tools/test.sh`; when to use which is in [CONTRIBUTING.md](CONTRIBUTING.md).

## 7. Keep this map small

Change it when a folder or an entry point changes, not for every new function. `source/tools/check_repo_guide.sh` runs with the host tests and fails
when a folder of `source/src/mods/` is missing here, or when this page names something that is not there. No secrets, firmware, device
libraries, vendor material, raw player logs or private music in here or anywhere in the repository.
