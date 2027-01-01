# AGENTS.md: working on ExtendRR

ExtendRR runs inside the player process of a Pioneer XDJ-RR while somebody plays a set. **The sound never dies** is
rule number one: when a feature and the sound compete, the feature gives way.

How to help, with or without code: [CONTRIBUTING.md](CONTRIBUTING.md). This page is for whoever changes files here, people and coding assistants.

## Read before the first edit

- Where a thing is, and who owns it: [ARCHITECTURE.md](ARCHITECTURE.md), the map. What the player itself is and does, with its key map: [HARDWARE.md](HARDWARE.md). A new mod: [EXTENDING.md](EXTENDING.md), `python3 source/tools/new_mod.py`.
- Any change under `source/`: [source/AGENTS.md](source/AGENTS.md). Hard rules, build and test cycle, how to add a module.
- Any change under `studio/`: [studio/AGENTS.md](studio/AGENTS.md), then [studio/CONTRIBUTING.md](studio/CONTRIBUTING.md) for recipes.
- A change to C code that Studio's emulator runs touches both: read both, and rebuild `studio/wasm/menu.wasm` (`sh wasm/build-menu.sh` in `studio/`).

## What holds everywhere

- **Every feature stays.** Removing, hiding or switching off something that exists needs a maintainer's yes first. Propose it, with the reason.
- **New is off.** A new feature stays off, in the code and in `source/config/defaults.txt`, until it has run on a real XDJ-RR.
- **Everything has a way back.** SHIFT + BACK leaves any screen of ours, both SHIFT buttons held switch all mods off, power off brings back the stock player. A change keeps all three working.
- **Claims match the evidence.** Name what you ran: host test, emulator, or an XDJ-RR. Only a run on a player proves sound, timing and touch. Nobody has listened until a person has.
- **Own work only.** Firmware, keys, `rbp`, the unit's libraries, Pioneer / AlphaTheta code, texts and pictures, and other people's music or clips stay out. Read a stock value from the player at run time and check it there.
- **Song names are private.** Logs and DJ Telemetry files can hold them. Tests, issues and commits use made-up songs.
- **Screens look like the player's own:** slate, white and grey. Red is on air and beat lines, amber is MASTER and waiting, green is what is on. Words are the ones a DJ uses.

## A new setting is complete when it is in all of these

`source/config/defaults.txt` (then `python3 -I source/tools/gen_shipped.py`), `source/src/mods/menu/settings.c`, `source/src/mods/menu/tree_order.h`, `source/src/core/features.c`,
the guide (`source/src/mods/guide/guide_text.c`), `FEATURES.md` (its section and the settings table), and its picture
(`node studio/tools/feature-pictures.mjs`). A new module also needs its `module.json`, generated registry/source entries, a line in `ARCHITECTURE.md`
and in `studio/js/starting-points.js`; [source/AGENTS.md](source/AGENTS.md#adding-a-module) has the steps.
The tests `features`, `guide`, `settings`, `tree` and `studio/tests/consistency.test.js` name what is missing.

## Tests that do not take the computer down

[CONTRIBUTING.md](CONTRIBUTING.md#tests) has the commands and the memory limits. For assistants, on top of that:

- Three commands from the root: `make quick` after every change (it finds the tests that the change touches; `BASE=<folder>` where there is no Git),
  `make check` once at the end, `make player` only before a build goes on a stick. Name in your report which of them you ran, with its last line.
- `unchanged, passed at ...` in `make check` is a pass of the same program, byte for byte. `failed beside the others` and then passed alone is a pass, but
  report it: a test that does so again and again has a fault. `quick` and `check` are never enough for a package.
- One test by name is quicker still while you look for a fault. The whole set comes once, at the end.
- Studio: `node tools/run-tests.mjs <words>`. Never `node --test tests/*.test.js`: it starts one file for each processor, whatever memory is left, and not every file has its limit then.
- Containers: only through `tools/docker_test.sh`, one at a time. A `docker run` of your own needs `--memory` and `--memory-swap`.
- `MEMORY` or exit code 137 is a result, not bad luck: find what took it. Do not raise the limit and do not run it again unchanged.
- Leave nothing running. Stop only what you started, by its process id, never by its name.

## Done means

1. A test fails without the change and passes with it.
2. `make check`, green, with `menu.wasm` rebuilt when C code changed. It runs `sh tools/test_host.sh` in `source/` and Studio's tests without those of the Stems page. For a change
   to the Stems page also `npm run test:stems` in `studio/`, which needs `npm ci` once; `npm run check` there includes it.
3. For anything that touches the player: `sh tools/docker_test.sh player <modes>` from `source/` too.
4. `source/tools/check_no_secrets.sh`, clean.
5. The report lists the files changed, what was run with its result, failures included, and what still needs a player.

Commit, push or open a pull request only when the person you work for asks for it.
