# ExtendRR Studio

A static, local-first companion for **ExtendRR** on the **Pioneer XDJ-RR, firmware 1.08 only**.

Learn the controls, practise the real ExtendRR C menu in a browser, create `ExtendRR.txt`, prepare a USB carefully, and inspect local diagnostic logs. Studio does not change the ExtendRR firmware or its release/install format.

## Open Studio

From `studio/`, run:

```sh
npm start
# Open http://127.0.0.1:8080/studio/
```

The local server exposes only public Studio inputs, accepts loopback host names and rebuilds the emulator as source changes. You can also pack the site (`node tools/pack-site.mjs --out <folder>`) and serve that folder with a static HTTP server. A static deployment needs no runtime npm dependencies, framework or backend and works under a GitHub Pages subpath.

ES modules require HTTP(S); double-clicking `index.html` is not supported. Serve WASM with `application/wasm` where your host requires an explicit MIME mapping.

## Sections

- **Discover** is the landing page: what ExtendRR is, for which player, and the three ways on (try it, put it on a player, its code on GitHub). Below: stock beside ExtendRR, all it adds, the quickstart and common questions.
- **Learn** opens with the full ExtendRR manual (`README.md`). Beside it are the player's guide, what each button does (`#learn/tips`), and lessons for the emulator.
- **Emulator** runs the ExtendRR C code (menu, screens, song list, effects) on a simulated XDJ-RR, with lessons that respond to your input and tools for developers.
- **Stems** separates your songs in the browser and writes the banks for the player. It needs a build (`docs/stems.md`).
- **Video** makes a video of a recorded set, and a clip or film for the player.
- **Configure** starts from the release `source/config/ExtendRR.txt`, one page, and knows every other setting and its default from `source/config/defaults.txt`. It shows a short list of settings first and all others one step away, and imports, reviews, previews and exports settings while retaining unknown entries and comments. A module or setting Studio has never heard of gets a row by itself, from the comments in `defaults.txt` and the C source. What it exports is short too: the page, and a line for each setting that is not at its default. A file that you open keeps all its lines.
- **Install** guides manual USB preparation and offers verified writes where the browser supports them.
- **Diagnose** opens the folder `ExtendRR_LOG` or any one log as a story on a time line: screens, songs, every key, messages, tests, processor and memory, with what is worth a look on top. Below it: startup, module status, recovery steps and raw lines, a report without song names, and a copy of all logs without names (read it before you send it). The emulator's log opens here too, marked as simulated.
- **DJ Telemetry** reads session files: what the room heard of each song, every mix with its faders, EQ and timing, and habits over many evenings. One mix can be gone through beat by beat, and set beside another one.

## Emulator

`wasm/menu.wasm` is ExtendRR's production C code compiled to WebAssembly: its core and every module that
can run without sound, reading your `ExtendRR.txt` after the loader's filter. It runs on a simulated
player (`wasm/player.c`) that answers at the addresses the modules use. A new module, setting or menu
row appears after a rebuild, with no Studio edit. A module Studio cannot run, such as FLAC playback,
is listed as not simulated. The emulator sends firmware-shaped key events on a virtual clock and
composites the overlay plane over the play screen with its one global alpha, as the unit's i.MX
overlay does.

Studio supplies everything the player would: the stock play screen layout (redrawn, no vendor
graphics), synthetic tracks, transport, tempo, loops, pads and cue behaviour. It is **not**
firmware emulation and there is no audio. Controls with a known firmware key ID send it.
PLAY, CUE, SYNC, TEMPO and loops have no known ID, so they drive the Studio player model.
Faders and EQ knobs are drawn but not simulated.

### Using it

- **MODS / STOCK** switches the same decks between ExtendRR (booted with your `ExtendRR.txt`) and
  the player as shipped. Use it to see exactly what a mod changes.
- **ExtendRR version** selects the live local source, saved WASM, or a published source preview when available.
  Releases without source are listed for installation only. Each hosted preview has its matching C build, defaults and manual. Switching to another
  build starts a new emulator session.
- **Live effects** shows the selected Beat FX and depth, Color FX and shared Parameter knob, and each
  deck's active Slip, reverse, loop and stems state. Values describe simulated control settings.
  The panel can be collapsed from More. Studio has no audio engine or audio-level measurements.
- **Open menu** opens the menu of ExtendRR for you, whichever way the keys are set. **Hints** shows what you can do right now,
  explains the highlighted menu row, and has **Show me** demos that press the real controls.
  Guided lessons appear at the top of the Hints panel.
- **HOLD** (or the H key) makes buttons stay down until clicked again, so one pointer can
  press SHIFT + BACK, both BEAT arrows, or hold a Color FX button for a bank change.
  Alt + click latches a single button.
- A press that changes nothing on screen says why in the message line. Example: SHIFT + MENU
  opens the stock menu, which Studio does not draw (with `screen_keys = stock`, MENU alone does).
- Dimmed controls (trim, EQ, faders, crossfader, master) are drawn but not simulated: there is
  no audio. The panel follows the manual's layout and scales to fit the window.
- The rotary selector turns with the scroll wheel, a drag or the arrow keys. On the play screen
  it zooms the waveforms, as on the unit. **Big screen** (F, Esc to leave) makes the screen large
  and the controls compact. **More** has Screenshot, Reboot, Pause clock, the developer panels
  and the keyboard keys.

### For developers

- `npm start` serves Studio and rebuilds `menu.wasm` from your checkout whenever the C in
  `source/src`, `ExtendRR.txt`, XZ's painter or `studio/wasm` changes. The page reboots onto the new build
  and its badge says which build is running. If the build fails, the terminal shows the
  compiler output and the page keeps the last good build (or the bundled one). Set
  `STUDIO_STATIC=1` to serve only the bundled file.
- On GitHub, `.github/workflows/tests.yml` builds the emulator and the Stems bundle for each pull request and runs the Node tests. It does not run
  the browser check and makes no package: run `npm run check:browser` yourself. `.github/workflows/studio-site.yml` publishes Studio on GitHub Pages.
  A maintainer starts it by hand, from the default branch. Each packaged build offers its corresponding source archive and GitHub revision in Licences and notices. That archive holds the source of both, Studio and the library for the player with its loader and scripts, but never the key for `autoexec.bin` or the player's own libraries. See the contributor guide.
- **Developer** shows the event log, with every key event and the C code's own log lines;
  outlines each control with its firmware key ID; boots any `ExtendRR.txt` with module
  overrides; and records and replays input. A recording is the input stream on the virtual
  clock, so it replays identically.
- **Performance** times each frame in this browser: the C waveform painter, the C menu
  passes, the overlay composite and the whole frame, with a 10 s stress test. Compare a
  change before and after on the same machine. These are not XDJ-RR timings.

## USB safety

Only root `autoexec.bin` and `ExtendRR.txt` are targeted. Studio never formats, partitions or recursively deletes a drive. It requires a full USB backup acknowledgement, inspection, an explicit plan and confirmation, SHA-256 verification against the chosen release, known-file backups and read-back verification. The release configuration header must explicitly name firmware 1.08. Settings the player would reject, cut or never receive stop the install with the reason.

A ZIP is accepted only as `ExtendRR-<tag>.zip`, or `RRMODS-<tag>.zip` as the original project names its own, from the release page. The SHA-256 comes from GitHub over HTTPS and must match Studio's saved list where both have it. The releases are not signed, so this shows the file is the one published there, not who built it.

Install lists the releases of ExtendRR (`js/project.js`) from the GitHub Releases API. Stems downloads its model from huggingface.co when you first separate a song. Studio makes no other requests to other sites, and sends no songs, settings or logs with these two. Offline or rate-limited, it uses `js/releases.json`. When a release ships, run `npm run releases` from `studio/` to rebuild that file; it checks every ZIP against GitHub's SHA-256 and records its file list and stated firmware.

Studio has no account and no tracking. The browser keeps two emulator choices (Hints, and the log strip open or closed) in local storage; the footer has a button that clears them. Settings and logs are never stored.

Direct filesystem writing requires File System Access support in a secure context (normally Chromium). Other browsers get local release/config verification and manual instructions. A file read-back is not proof of hardware injection, playback timing or safe use during a set.

Keep a full USB backup and a known-good stick. Test at home before using ExtendRR live. Power off/on returns the player to stock firmware.

## Development checks

Studio has its own test suite and does not invoke ExtendRR debug, research, injection, hardware or full-build scripts.

```sh
npm run check            # every JS file parses, and the Node tests pass
npm run check:browser    # Studio in Chrome, on its own temporary server
npm run verify           # both
```

[`CONTRIBUTING.md`](CONTRIBUTING.md) covers setup (Playwright and Chrome for the browser check), recipes for common changes, the PR checklist and known gaps.

## Rebuild the C code

The bundled `menu.wasm` lets Studio run without a compiler. After changing the C code, either
let `npm start` rebuild it, or run:

```sh
sh wasm/build-menu.sh
```

This compiles ExtendRR's core and modules with Studio's simulated player and a small freestanding
libc. It does not build the injected ExtendRR library. It needs Node, Clang with `wasm32` support and
`wasm-ld`, or Rust's `rust-lld` instead. Override the tools with
`STUDIO_CLANG` and `STUDIO_WASM_LD`. `npm test` fails if the bundled file is older
than the C, so rebuild it with any change there.

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for the design, ecosystem lessons, evidence standards and future extension contracts, and [`CONTRIBUTING.md`](CONTRIBUTING.md) for the workbench and known gaps.

## Attribution

ExtendRR is built on [RRMODS](https://github.com/DJJohanLi/RRMODS), which is made by **Johan Li and contributors**, co-authored by **Claude**. All names are in the manual under [Credits](../README.md#credits). Studio is an independent companion, not affiliated with or endorsed by Pioneer DJ or AlphaTheta. Both are GPL-3.0-or-later; [`NOTICES.txt`](NOTICES.txt) holds the notices for the third-party code in `menu.wasm`.
