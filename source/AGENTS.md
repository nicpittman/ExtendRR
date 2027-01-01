# AGENTS.md: working on ExtendRR

Instructions for anyone changing this code, human or AI coding assistant. Read this before the
first edit. The overview and build commands are in [README.md](README.md).

ExtendRR is a shared library injected into the Pioneer XDJ-RR's player process (`rbp`,
firmware 1.08, ARM, glibc 2.13). It patches the player in RAM only. A mistake here can crash
a DJ's player in the middle of a set, so the rules below are strict.

## Hard rules

1. **RAM only.** Never write to the unit's flash. Never kill or restart `rbp`. A power cycle
   must always return the unit to stock.
2. **Check before patching, all or nothing.** Before a module changes any code word, vtable
   slot or table, it checks that every one of them holds the expected stock value. If any
   check fails, the module patches nothing, logs why and refuses; other modules carry on.
   Use `xrr_patch_all()` for vtable patches.
3. **Every firmware address and stock value goes in `src/abi/rr108.h`**, nowhere else. Mark
   each meaning you give a field or call as CODE (seen in the disassembly where it is used),
   MEASURED (on a player) or *unconfirmed*. Don't state guesses as facts.
4. **Device glibc is 2.13.** Every import must exist there; `build.sh` checks this. Host
   headers bind some calls to newer symbols (`prctl`, `stat`, `atol`, `strtol`, `sscanf`,
   `time`): use the raw system call, parse by hand, or `src/core/compat_time.h`.
5. **Export nothing** into rbp's symbol namespace. The build uses `-fvisibility=hidden` and
   checks it.
6. **No secrets or vendor material in the repository:** no keys, firmware, `XDJRR.UPD`,
   the unit's libraries, `rbp` or Pioneer / AlphaTheta code and graphics. Run
   `tools/check_no_secrets.sh` (with `RR_KEY=...`) before every commit.
7. **Third-party code:** files in `third_party/xz/upstream/` are pinned, byte-identical copies
   of XZ Mods (checked against `UPSTREAM.lock`). Never edit them; put changes in
   `third_party/xz/patches/`, which `tools/xz_sync.sh` applies at build time. MPL-licensed
   files are refused by the build. New code must be GPL-3.0-or-later or compatible, with its
   licence notice kept.
8. **Light logging.** The log is kept in RAM (tmpfs) and stops at 8 MB, statistics at 6 MB, lines that say a key at 1 MB of their own; the loader copies it to
   the stick (`ExtendRR_LOG/`). Log summaries
   and rate-limited lines, never one line per frame or audio block. A rate limit must still
   keep everything a test needs.
9. **Audio thread: no locks, no allocation, no log.** Do slow work on the poll thread or a
   module's own thread; count on the audio side and log the totals elsewhere.

## Build and test cycle

1. Make the change. Keep it small and in one module where possible.
2. Add bench checks for every new behaviour (see "The test bench"). One of them fails without your change.
3. Run the full bench: `BENCH_ONLY=1 RR_RUNTIME=<stand-in libs> sh build.sh` (see README). With `BENCH_JOBS=1 BENCH_MODES="keep keep_refused"`
   before it, only those modes run. `BENCH_ONLY=1` makes no library that a player loads.
   All checks must pass. On a computer without the ARM tools: `sh tools/docker_test.sh full`. While working,
   run only the harness modes you touch: `sh tools/docker_test.sh modes <mode> ...` (quick, side by side), and
   before you hand in `sh tools/docker_test.sh player <mode> ...` (each with a player's memory and processor).
4. For a test on a unit: give the build its own ID in `src/core/xrr.h` (`XRR_BUILD`), make a
   device build with the real `RR_RUNTIME` and `RR_KEY`, and run it on an XDJ-RR. The bench
   can't do real ptrace injection, so every library change needs a hardware run. State what a
   build should do as "expected" until the hardware run shows it.
5. Before committing: `tools/check_no_secrets.sh`.

## The test bench

`tests/harness.c` recreates, at the player's fixed addresses, every function, vtable slot and
record the library touches. It loads the real library under qemu and drives each module, one
run per mode (the list is `MODES` in `build.sh`). Each module has a normal mode and usually a
`_refused` mode that changes a stock value and checks that the module refuses cleanly. Most module
tests are in `harness.c`; the bigger ones are in `tests/harness_<name>.c`, included by it. Separate unit tests
(`cfx_test`, `stemcache_test`, `stemmix_test`, `stemsync_test`, `cdjview_test`) cover the DSP, the
stems code and the CDJ View renderer.

## Adding a module

`python3 tools/new_mod.py` does steps 1 and 2 and all lists; [EXTENDING.md](../EXTENDING.md) explains the interface. By hand:

1. Create `src/mods/<name>/<name>.c` and define
   `const xrr_module xrr_mod_<name> = { .name = "<name>", .init = ..., .poll = ... };`
   All eight fields are in `src/core/xrr.h`: `name`, `def_on`, `init`, `poll`, `dynamic`, `live`, `all`, `stock`.
   `init` returns 0 when installed, anything else when it refused; `poll` runs every 250 ms on the
   poll thread (optional).
2. Describe it in `src/mods/<name>/module.json`: setting key, default, source and explicit order. Order matters: earlier modules see keys first. Run `python3 -I tools/gen_modules.py`, which generates `src/core/modules.c`, `src/generated_sources.sh` and `src/core/modules.json`; `--check` rejects stale output. There are `XRR_MAX_MODULES` slots. The folder gets a line
   in the root `ARCHITECTURE.md`, its feature one in `src/core/features.c` and in
   `studio/js/starting-points.js`: the tests ask for all three.
3. Read settings with `xrr_cfg()` / `xrr_cfg_on()`; the key is the module's name. Document a
   new setting in `config/defaults.txt` and run `python3 -I tools/gen_shipped.py`, off by default unless it is finished and tested. A setting
   that is a value rather than on / off, and can change while the player runs: `def_on` 0,
   `dynamic` 1, `init` only checks, and `poll` follows `xrr_cfg()` (see `src/mods/tempo`).
4. Put every address and stock value in `src/abi/rr108.h`; add a `<name>` and a
   `<name>_refused` mode to the bench.
5. To let the MODS menu switch it while it runs, add a `live` function (the sixth field) after
   which its hooks do exactly what the player does, and one line to the table in
   `src/mods/menu/settings.c`. Where the row stands and its name there: one line in
   `src/mods/menu/tree_order.h` (without one it comes last on its group's page).
   Without `live` its row is read-only. Bench check: `harness_live.c`. A row that offers more than its setting's
   words (a state, a reason, banks) is a `live_row` in the mod's own `<name>_live.c`: see `src/ask/live.h`.
   A menu row number is never saved and there may be up to 511 (`SET_MOST` in `src/ask/settings.h`).
6. **All mods off** has to give everything back. With `live`, the core calls `live(0)` for it. A module
   without `live` that changes what the player does needs `all` (the seventh field): `all(0)` remembers what is
   set and does what the player does, `all(1)` restores it.

## Style

- C (gcc's default GNU C17) for the ARM cross compiler `arm-linux-gnueabi-gcc`; no C++ runtime.
- Read the header of a file before you change it: settings, threads, ownership, failure and what has run on a player stand there. Change it with the code.
- New source files start with a header of this shape, as short as it can be, then
  `Copyright (C) <year> <who wrote it>.` and `GPL-3.0-or-later`. Files that came from RRMODS keep the line "Johan Li and contributors":

  ```c
  /* file.c -- what this owns, and what it does not.
   * Settings: keys, defaults, what changes at once.
   * Threads: key, message, audio, poll or worker, for each entry.
   * State: who owns it, how long it lives, order between threads.
   * Failure: checks before patching; what a refusal leaves behind.
   * Limits: exact units, sizes, rates and timeouts.
   * Evidence: host, emulator or hardware; what is still *unconfirmed*.
   */
  ```
- A public function that is not obvious says who calls it on which thread, inputs with units, what it returns and how it fails, side effects,
  who owns the memory, and where it must not be called. Say why, not what the next line does.
- Comments say what the code does and why, with exact numbers: addresses, sizes, timings.
- Commits: one topic each; the body says what changed and the bench result
  (e.g. "Bench: all checks green").
