# ExtendRR Studio architecture

The map of the whole repository: [ARCHITECTURE.md](../../ARCHITECTURE.md).

Studio is a static companion for ExtendRR on the XDJ-RR with firmware 1.08. Serve the public files from the repository layout so relative links resolve to the original manual, release and artwork.
Studio runs without a build step, backend, account, analytics or external runtime assets.
The browser holds files and session state until the user exports them or explicitly confirms
a supported USB write.

## Application structure

| Section | Entry point (mounts) | Pure modules (Node-tested) | Styles | Responsibility |
| --- | --- | --- | --- | --- |
| Discover | `index.html` itself | | `css/discover.css` | The landing page: what ExtendRR is, for which player, three ways on, one picture with a word for each side of ExtendRR, stock beside ExtendRR, every feature by name, the start, questions, who made it. The whole quickstart and more pages are folded. Keep it short: one picture at a time. |
| Learn | `js/features.js` `mountFeatureDirectory`, `js/manual.js` (`manual-contents.js`), `js/guide.js`, `js/tips-page.js` | `js/readme.js`, `js/markdown.js`, `js/guide-table.js`, `js/tips-text.js` | `css/learn.css`, `css/tips.css` | Feature cards derived from `README.md` at runtime, the player's guide, the README rendered as the manual, and every tip of the player. |
| Emulator | `sim/ui.js` `mountSimulator`, `js/lessons.js` | `sim/engine.js` and friends | `sim/simulator.css`, `sim/panel.css` | Run the ExtendRR C code on a simulated XDJ-RR, with lessons, a log strip and developer tools. |
| Configure | `js/config-panel.js` (`config-quick.js`, `config-features.js`, `config-rows.js`, `config-banks.js`, `config-review.js`) | `js/config.js`, `js/feature-table.js`, `js/feature-areas.js`, `js/starting-points.js`, `js/player-limits.js`, `js/config-groups.js`, `js/config-details.js`, `js/config-derived.js`, `js/config-source.js`, `js/config-install.js`, `js/config-io.js`, `js/splash-preview.js` (`SplashRun`) | `css/configure.css` | Edit, review, validate and export `ExtendRR.txt`; pass supported visual settings to the simulator. |
| Install | `js/install.js` (`release-picker.js`, `stick-sounds-panel.js`) | `js/releases.js`, `js/release-verify.js`, `js/install-plan.js`, `js/install-usb.js`, `js/zip.js`, `js/stick-sounds.js` | `css/install.css` | Guide manual preparation and optionally verify a ZIP and inspect or prepare a selected USB directory. |
| Stems | `js/stems/page.js` `mountStems`, bundled to `js/stems/dist/` | `js/stems/` `local.js`, `usb.js`, `overcue.js`, `models.js`, `local-export.js`, `zip.js` | `css/tools.css`, `css/stems.css` | Separate songs in the browser and write banks for the player, or a ZIP to listen to. |
| Video | `js/setvideo/page.js` `mountSetVideo`, `js/clip-page.js` `mountClips` | the pure modules of `js/setvideo/`, `js/clip-core.js` | `css/tools.css`, `css/setvideo.css`, `css/clips.css` | Set video: the recording of a set as a video. Clip or film: a video for the player. |
| Diagnose | `js/diagnostics.js` (`diagnostics-loading.js`, `js/story/` `view-run.js`, `view-top.js`, `view-moment.js`, `view-list.js`, `lanes.js`, `dense.js`) | `js/story/` `lines.js`, `story.js`, `words.js` with `words-*.js`, `keys.js`, `screens.js`, `decks.js`, `trials.js`, `look.js`, `pair.js`, `open-files.js`, `report.js`; `js/log-parts.js`; `js/diagnostics-parse.js`, with `-lines`, `-rules`, `-telemetry`, `-words` and `-report`; a made-up log: `js/story/made-up.js` | `css/story.css`, `css/diagnose.css` | Tell a player's log as a story on a time line, explain how it was loaded, and explicitly export a report without names. |
| DJ Telemetry | `js/telemetry/page.js` (`frame.js`, `view-one.js`, `view-top.js`, `view-set.js`, `view-mix.js`, `view-learn.js`, `view-evening.js`, `view-review.js`, `view-all.js`, `draw-session.js`, `draw-all.js`, `svg.js`) | `js/telemetry/` `session-file.js`, `timeline.js`, `curves.js`, `mixes.js`, `strips.js`, `shape.js`, `learn.js`, `verdict.js`, `habits.js`, `many.js`, `mix-more.js`, `review.js`, `from-log.js`, `evening.js`, `numbers.js`, `words.js`, `aside.js`; made-up sessions: `made-up.js`, `demo.js` | `css/telemetry.css`, `css/telemetry-set.css`, `css/telemetry-review.css` | Read session files locally and answer three questions: how a set went, how to improve, how somebody mixes; each number with what it rests on. |

`js/project.js` holds the project's name, its credit line and the address of its repository; no other file has them.

Shared: `js/dom.js` (`el`, `routeLink`, `escapeHtml`, `download`), `js/files.js` with `css/tools.css` (choose and drop files, the cards, forms and tables of a tool), `js/repo-files.js` (fetching `README.md`,
the release `ExtendRR.txt` and the C source), `js/preferences.js`, `js/picture.js` and `js/lightbox.js` with `css/pictures.css` (every picture), `js/timeline-view.js` with `css/timeline-view.css` (the time line with lanes of Diagnose and DJ Telemetry) and `css/base.css`. Each file starts with a short header
saying what it owns.

`js/app.js` holds one `SECTIONS` table of pages (route, root element, `load`, mount function, own styles). A section is one page, or has
parts with tabs (`#learn` opens the manual, `#video` the set video): `learn/manual`, `learn/guide`, `learn/tips`, `learn/lessons`, `video/set`, `video/clip`. Every section has the same header, navigation and footer of
`index.html`; there is no second page. It fetches the code of a section with
`import()` and mounts it the first time its route is shown, and preserves its in-memory state across navigation. So the first
screen needs neither the README nor WebAssembly nor the C source: `tests/first-screen.test.js` and the browser step `landing`
fail when something heavy moves into the static imports. A mount function
returns the section's API object, kept in `mounted[route]`. Navigation moves focus to what it shows: the
linked heading or card, the emulator itself (its shortcuts need focus), else the section's title.
Examples include `#emulate/color-fx` for a lesson, `#learn/keys` for a feature entry in the lessons,
`#learn/manual/troubleshooting` for a manual section (older `#learn/reference/<section>` links still land) and
`#configure/menu_alpha` for a setting. `#configure/all` and `#learn/features` open what is folded there. The manual begins with only the quickstart open; an address, a link of Contents and **Open all chapters** open them.

Configure shows the starting points and a short list first (`FIRST_SETTINGS` in `js/config-quick.js`). All features and their settings are one
button, one search or one address away; both rows of a setting edit the same file. The step `landing` checks that every feature of
`features.c`, every row of the player's menu and every setting of `defaults.txt` still has its row there.

One rule for work: when the visitor leaves a page, its sound and preview stop (`leave()` of the mounted page), and a long job goes on. The
menu then marks the section, and the browser asks before Studio is closed or reloaded (`working(page, on)` in `js/app.js`, given to the
mount function). Stems, Set video, Clip or film and the writing of Install report their jobs there; no page has a question of its own.

The addresses `clips.html`, `setvideo.html`, `stems.html` and `tips.html` were pages of their own until December 2026. They stay as small files
that lead to `#video/clip`, `#video/set`, `#stems` and `#learn/tips` (`js/old-address.js`); what stood behind `?` and `#` goes along.

One Content-Security-Policy in `index.html` holds for the whole app. It allows what any section needs: the GitHub API for Install, huggingface.co for the
model of Stems, and scripts from `blob:` for the runtime of Stems. `tests/one-app.test.js` therefore checks that the code of
the video pages and of the tips names no other address.

A lesson reboots the emulator with the current `ExtendRR.txt`. Leaving Emulator pauses its virtual clock.
The emulator's log strip hands its `extendrr_log.txt`-format text to Diagnose through
`mountSimulator(root, { onOpenLog })`; `app.js` routes it to `mounted.diagnose.loadLog(text, { source: "simulator" })`.
A manual heading stays at the top while README images above it load (`manual.js` re-targets the scroll).
While reading, `manual-contents.js` marks the Contents entry in view (`aria-current="location"`) and
keeps the address bar on that section with `history.replaceState`, which adds no history and does not
route; a pinned deep link keeps its address until the reader scrolls.
Configure's "Install with these settings" sets Install's "Use the configuration from Configure". Install
reads Configure through `getConfig()` (`{ text, changes, problem }`) when it verifies and again when it
plans, and an edit in Configure drops an earlier verification and closes an open review, so the stick
gets the latest text. `confirmInstall` runs the same check (`recheck`) once more right before its first write.

### The tips page

`#learn/tips` (Learn > Buttons) says what each button does on each screen, as shipped and each one once. `js/tips-text.js` reads them out of `source/src/mods/tips/tips_text.c`
and `source/src/mods/menu/buttons.c`, `js/tips-page.js` draws them. No text of a tip stands in Studio.

### Stems

`#stems` reads a rekordbox stick or audio files from this computer, separates songs with a licence-checked model, and writes OverCue-compatible banks below `CDJMODS`. Local files stay in the browser and must be matched to the identical recording in `export.pdb`; a loose file never gets a made-up player id. `js/stems/local.js` owns batch intake and matching, `usb.js` the read-only library scan, `separate.js` local inference, and `overcue.js` the WAV/FLAC bank writer and index merge. Its ONNX, parser and FLAC runtimes are bundled locally; model weights come from huggingface.co on first use (`docs/stems.md`). libFLAC puts a wrapper around `fetch` when it loads; `loadFlac` in `js/stems/page.js` gives the browser's own back, so the other sections keep it.

### Clip or film

`#video/clip` turns a piece of the visitor's own video into a film for VJ View and
Rickroll (`NAME.rrclip`), all in the browser. `js/clip-page.js` is the page, `js/clip-make.js` takes the pictures and the sound out of the video with the
browser's own decoders, and `js/clip-worker.js` runs `js/clip-core.js` beside the page. The film code is ExtendRR' own: `wasm/clip.wasm` holds the
encoder of `source/tools/clip` and the reader the player uses (`source/src/mods/clip/clip_dec.c`), built by `wasm/build-clip.sh`, which `build-menu.sh` runs too.
What the page shows after a clip is made is read back from the finished file. The video, the clip and its sound stay in the page.

### Set video

`#video/set` turns the recording of a set and its set list into one MP4, all in the browser. `js/setvideo/page.js` owns the
state, `form.js`, `table.js` and `preview.js` what is seen, `worker.js` the long work. The recording is never in memory as a whole: `sound.js` reads it in pieces
(`wav.js`, `mp3.js`; MP3 goes through WebCodecs), `bands.js` keeps 450 bytes a second of it. `setlist-text.js` reads lists in the forms people have, `session.js` the player's session
file through `js/telemetry/`, and `align.js` finds where the recording begins in it: by the log, by REC, else by the sound. `plan.js` says what is on the picture at a moment, `paint.js` draws it, the same for
the preview and the file. The pictures behind it are those of VJ View: `wasm/vj.wasm` is `source/src/mods/visual`, unchanged, built by `wasm/build-vj.sh`. `make.js` uses the browser's own H.264 and AAC encoders, no codec
is bundled, and `mp4.js` writes the file to the disk while it is made, with its list at the front. The pure modules (all but `form`, `table`, `preview`, `page`, `paint`, `make`, `work` and `worker`) are tested in Node.

### Learn reads the README

Learn has no copy of the manual. `js/readme.js` fetches `README.md` and derives the feature cards:
each `###` heading is a card under its `##` section, with the section's first sentences as the
summary and the matching row of the README's first table as "How". `##` sections without `###`
headings are listed after them. `js/features.js` keeps only what the README lacks:
short words and the lesson or tool for a feature, tied to README heading ids. The manual view
renders the same file with `js/markdown.js` and links setting names to Configure when the release's
`defaults.txt` or the schema has them. A new README feature appears without a Studio edit. A reworded heading falls back to the closest title.

### The quickstart

The names of all features on the first page (`#discover/features`) are the headings of `FEATURES.md`: after a new one run `node tools/feature-wall.mjs`, and a test says so if you forget.

The quickstart on the first page (`#discover/quickstart`) is `docs/QUICKSTART.md`. `node tools/quickstart.mjs` writes it into `index.html`, so that the first
screen fetches nothing for it; `tests/quickstart.test.js` fails when the two differ, when it gets long, or when a button is not the player's.
Printing the first page prints the quickstart alone (`css/discover.css`).

### Pictures

The text comes first and a picture supports it. `css/pictures.css` is the only style sheet that says how wide one is; `tests/pictures.test.js` and the
browser step `pictures` hold it to that.

- In a card, under its words: as wide as the card, 296 to 460 px. Cards stand three in a row from about 1200 px, two on a small laptop, one on a phone.
- Beside text (the first screen, an open card in Configure): 400 px. In the manual: 460 px at most, a tall one 360 px high.
- `js/picture.js` makes every picture that a module draws, with the file's own size, so that nothing jumps while it loads. In a page it is `<a class="picture" data-lightbox>`.
- Any `data-lightbox` opens the large view (`js/lightbox.js`): `data-title` and `data-text` are its words, the arrow keys go through the pictures of the page.
  A player screen is shown in whole multiples of 800 x 480; where less than 60 % of it would fit, as on a phone, whole-size, to be dragged.

### What follows the repository, and what does not

| Source | Read at runtime for |
| --- | --- |
| `README.md` | Learn, the manual, Discover's list, Configure's Details, the meaning of `RESULT=` codes |
| `source/config/ExtendRR.txt` | Configure's start state and what it exports, the version Studio shows |
| `source/config/defaults.txt` | Every setting: its default, rows and help. The player has the same values built in (`core/shipped.h`) |
| `source/build.sh`, `source/src/generated_sources.sh` and the C files they list | Configure's fallback source discovery for older checkouts |
| `source/src/core/modules.json`, generated from per-folder `module.json` manifests | The current module index: identity, default, description, source order and Configure's module rows. `config-source.js` uses it when present, with C discovery as a fallback |
| `source/src` through `wasm/menu.wasm` (read when it is built) | The emulator: every module with its text and default, the MODS menu's rows, effect names, brake steps |
| GitHub Releases | Install's versions, digests and notes |

Written by hand on purpose: the settings schema (strict checks and better wording for known keys), the
features and lessons, the emulator's stock player, demos and lessons, and everything a write depends on: the two root files,
the release file allowlist, the release host and name, and firmware 1.08.

`tools/pack-site.mjs` collects the static site's public inputs from the selected checkout and builds a
catalogue of complete snapshots. `builds.json` identifies each build by source version and commit and
links to other approved snapshots if present. `js/release-picker.js` is shared by Emulator, Configure
and Install, and navigates between complete snapshots. Releases without
a source build are available in Install and disabled in the other two views, with source availability
help. In local development the picker switches between live source and the saved WASM.
`.github/workflows/studio-site.yml` rebuilds the WASM and runs the Node tests before it packages and publishes a site. Each snapshot contains a corresponding source archive from the same build inputs and links to it and its Git revision in Licences and notices.

## Emulator

```
 ExtendRR.txt ─ loader.js ────────┐                       sim/ui.js (mount, frame loop)
                                ▼                         │
 controls.js / controller.js ─► engine.js ─ key() ───────► menu-host.js ─► menu.wasm
   (buttons, jog, selector,     │  virtual clock, player     (StudioMenu)     ExtendRR' core and modules
    HOLD latching)              │  HOLD, long presses          ▲  │           (production, unchanged)
                                ├─ deck.js, pads.js ── state ──┘  │              │ player addresses
                                │  transport, tempo, loops  ◄─ jumps, slip, brake ▼
                                │                                             player.c, player_fx.c
                                └─ screenState() ─► screen.js ─► wave.js ─► wave.c, layered_wave.c (XZ)
                                                     stock layout   lanes, overview
                                                     + fb1 overlay at its global alpha
```

- **C code in WebAssembly.** ExtendRR' own core (`xrr_core.c`) and modules run on a simulated player.
  `wasm/generate.mjs` reads the module list, the settings' comments and the C when the build runs, and
  adapts two things only: a call through a fixed player address goes to `sim_find()`, and a thread's
  endless loop runs one pass per wake-up. `wasm/player.c` (engine, decks, keys, LEDs, frames) and
  `player_fx.c` (Beat FX, Color FX, mic, AUX) put the stock words and objects the modules check at their
  real addresses in low memory and stand in for the functions behind them. What those do follows the
  manual and the modules' notes, or is labelled an estimate. `host.c` is Linux: clock, files, threads, log,
  hooks. `library_host.c`, `screen_host.c` and `stems_host.c` stand in for the sticks, the fb1 device (ExtendRR' own
  `display.c` drives it) and the stems audio. `glue/*.c` is added at the end of the C file it is named after, to
  export its tables; a file its glue no longer fits is built without it, and the build says so.
- **Old and new source.** Studio follows the source it sits next to, also one without a newer feature. Look at the
  source (`#ifdef` on a header's guard in `glue/`, `hasModule()` in the tests), never at a version number. Tests of a
  feature skip only when its module or page is not in the source.
- **Code Studio cannot run.** A module that does not compile, refuses the simulated player or calls a
  function it lacks still starts as ON, so the rest of ExtendRR sees what it would on a unit. It is marked
  "not simulated", the log says why (`STUDIO ...`), and Hints shows its text from `ExtendRR.txt` or
  `modules.c`. A fault while running restarts ExtendRR without that module; the decks play on.
- **Input.** `sim/input.js` holds the firmware key IDs and operations. `StudioEngine.key()` sends each
  event through the key stream ExtendRR hooks, then to the player model if no module kept it. The engine
  sends the player's HOLD at 330 ms, except for a key a module kept (`input.h`) and the mixer section.
- **JavaScript models the stock player only**: transport, cues, loops, pads, long presses and the panel's
  switches, after the Operating Instructions. Deck state is pushed to the C before each call; slip,
  reverse, brake, jumps and loads are taken back after it.
- **Screen.** `sim/screen.js` redraws the stock 800×480 layout: waveform window 536×268 at
  132,18, lane centres 65 and 201, playhead at column 268 (CENTRE) or 144 (LEFT), Beat FX
  panel, deck panels from y 312 with 300×34 overviews. It then composites the plane the C code
  drew at the plane's position with one global alpha. A frame is drawn only when `screenKey()` changed and the
  player is in view.
- **The splash** (`source/src/mods/splash`) begins with what is on the screen: `menu.stockPicture` gives the C the stock
  screen as pixels, where the player has `/dev/fb0`. `js/splash-preview.js` plays it in Configure with the settings as they
  are there, on a player of its own that loads at the first press. One picture back = that player starts again.
- **Determinism.** Nothing reads wall-clock time except the frame loop, which only decides how
  far to step: the clock moves in fixed 5 ms steps, with the C passes every 15 ms. `reset`, `step`, `key`,
  `player` and `snapshot` are deterministic, so a replay (`sim/replay.js`) reproduces a session exactly. `StudioMenu.start` restores pristine
  WASM memory instead of re-instantiating; caches that live in that memory check
  `menu.generation`.
- **Tools.** `sim/perf.js` times each frame (C painter, C menu passes, composite). `sim/dev-panel.js`
  shows key events and C log lines, firmware key IDs on the controls, boot with any config, and
  record/replay. `dev-server.mjs` with `dev-menu.mjs` rebuilds `menu.wasm` from the checkout.

`js/lessons.js` advances steps from `snapshot()` (the C menu's page, row label, edit state and
settings, plus the deck models) and highlights the controls named by `data-control`.
Walkthroughs for hardware-only behaviour use a manual Next button.

### Sources for the preview

- The control labels and grouping follow the XDJ-RR Operating Instructions (Pioneer DJ, DRI1568-A, 2018),
  "Part names and functions": power and USB sections p. 10, deck section p. 11, browse section p. 16,
  mixer/effect section p. 23. Display icons are on p. 32. The manual is cited, not bundled. (The
  hardware-diagram PDF cited here earlier now redirects to a generic support page.)
- The [ExtendRR manual](../../README.md) and [release configuration](../../source/config/ExtendRR.txt) establish supported behavior, shortcuts and bank assignments.
- [XZ Mods release notes](https://github.com/OpticMystic/XZ-Mods/releases) are a reference for a compact Beat FX readout and distinct deck layouts.
- [XDJ-700 Mod Studio](https://github.com/inter55/xdj-mod-studio) distinguishes RGB and 3-band drawing and labels emulator versus hardware evidence. Studio uses original graphics.
- [DeckVolve](https://github.com/DeckVolve/emulators#mods) separates waveform refresh and live clocks from hardware mods. That distinction informs the emulator redraw rules.

The Studio notation bug came from fixture defaults and conversion code. The separate [RRMODS hardware report #1](https://github.com/DJJohanLi/RRMODS/issues/1)
concerns stock browsing on the device.

## Configuration, USB and logs

The config model preserves comments, unknown keys, ordering and duplicates where possible.
`config.js` is an overlay, not a gate: `config-derived.js` describes a key it lacks from the
comments in `defaults.txt` and the C source, and such facts only warn. Configure starts from `source/config/ExtendRR.txt`, so Studio must be served from the repository
root; keys missing from the file use the player's built-in defaults, which are those of `defaults.txt`.
A setting put back to its default loses its line, unless the open file had one; versions before built-in defaults are
known by their limits (`defaults` in `js/player-limits.js`), and Install says what a short file would leave off there. The reviewed raw export and
the "Export loader copy" button in Review serve different purposes. The latter
reflects the loader's character filter and its line limit. Both show a warning when the
sanitized file exceeds what the core reads. These limits differ between versions, so
`player-limits.js` reads them from the loader and core source of this checkout, and
`releases.json` keeps them for each published release; no other file has a number. Where the loader stops because of the file as a
whole (too long, or no setting in it), `loaderRefusal` in `config-install.js` stops every way out of Studio; `tests/loader-limits.test.js`
runs the loader's own lines and this check on the same files. Before an install, `config-install.js` turns
those warnings into refusals: an invalid known setting, or any setting the loader or core would drop
or change, stops it. Unfamiliar settings can be installed when their effective values are preserved.

When the source has a feature table (`source/src/core/features.c`), Configure is a list of features:
`feature-table.js` reads that table and the menu's rows, `feature-areas.js` the headings, and
`config-features.js` draws one line for each, included or not, with its settings below. What is not
included goes into the one line `leave_out`; what a feature needs comes from the table, never from a
list here. `starting-points.js` names modules for ESSENTIALS, DJ and EVERYTHING, and a test asks for a
decision about every new feature. A source without the table gets the older groups.

Install can also make files that go beside the mod: `stick-sounds.js` turns up to eight sounds into
WAVs that the player takes and stores them in a ZIP with the folder `SAMPLES`. It is saved like any
download: the USB write path and its allowlist do not know these files.

Install defaults to the active source's published release when available, otherwise the newest
installable stable release. The shared selector starts with the saved catalogue and asks the GitHub Releases API for tags, dates, notes and each ZIP's published
SHA-256; when GitHub cannot be reached it uses `js/releases.json`, which `npm run releases`
(`tools/update-releases.mjs`) rebuilds from the same API and the release ZIPs. That file also
holds each version's ZIP file list and the firmware its ExtendRR.txt states. Studio checks a
ZIP against that version's SHA-256, its own allowed entries and per-entry CRC
(`js/zip.js`). Only `RRMODS-<tag>.zip` on the RRMODS release page counts, and where GitHub and the
saved list disagree on a digest, the version cannot be installed. The verified archive must explicitly
name firmware 1.08 in its configuration header, and conflicting firmware metadata blocks installation. Releases are not signed, so trust
ends at GitHub ([SIGNED-MANIFEST.md](SIGNED-MANIFEST.md) is a design for more, not built). The ZIP provided with the site can be verified directly; a downloaded ZIP can also
be imported. The same verified files provide a standalone ExtendRR.txt download, with the chosen
configuration applied. Configure settings are offered only for the active source release. In browsers with File System Access, the
assisted flow requires a full backup acknowledgement, a fresh target inspection and explicit
confirmation of the named-file manifest. It verifies all known-file backups before changing
the USB root, then reads the changes back; a read-back that fails or cannot be done ends in recovery
steps, never in success. It only targets `autoexec.bin` and `ExtendRR.txt`
plus their named backups. Firmware version, FAT32 format and on-device boot are manual checks.

The download at the top of Install is `js/download-box.js`. The public ZIPs lie in `releases/` with their checksums in `releases/SHA256SUMS.txt`. `npm run releases -- --offline`
compares the two and writes `here` for such a ZIP into `js/releases.json`. The button, **Verify release** and the folder on GitHub then give the same file. For any other release the button
leads to GitHub. Without a published SHA-256, or with two different ones, there is no button. `tools/pack-site.mjs` stops when folder, checksums and list do not agree.

Diagnose reads the newest attempt in `log.txt` and the newest start in `extendrr_log.txt`.
`diagnostics-parse.js` compares their version, process number and times since power-on. Only a core
log from the same start can confirm an attempt; one from another start is left out and said to be. A
load counts as confirmed when its own `CORE=READY` or a matching `CORE_READY` says so and no failed
`RESULT` follows. A log that stops early, was shortened (`# studio: N lines omitted`) or reached the
core's 8 MB limit never reads as a clean success. `diagnostics-rules.js` sorts single lines into
failed, check, note and not recognised. `diagnostics-words.js` says how sound, screen, processor and
memory were over the whole log, what a crash line means, and which logs a chosen `ExtendRR_LOG` folder has.

That is the part for support, folded away under the story (`diagnostics-loading.js`); it opens by itself when the load failed. It
presents startup, loaded and refused modules, lines to check, recovery and raw evidence in that order. It keeps `RESULT=` codes and distinguishes `INJECT_OK` from `CORE_READY`. Raw logs are only
displayed locally. The user can review and explicitly save the redacted report; names of songs, lists and files are
taken out of it (`story/report.js`). A log from the
emulator is labelled "From Studio's emulator (simulated player)." It has no loader `log.txt`,
injection, firmware identity, CPU or RAM lines; those read as "not part of a simulated log",
never as failures or missing evidence.

**All logs without names** (`diagnostics-anonymise.js`, from Diagnose) works the other way round from a search for names. A line stays only
as far as it is a text of the program itself; `diagnostics-texts.js` has those, written by `tools/log-texts.mjs` from the source of the mods
and the loader. What the program filled in stays when it is a number or one of the program's own words, else it becomes `Song_1` or `Name_2`,
the same name the same one in every log. With an old list a line loses more, never less. Run `node tools/log-texts.mjs` after changing log texts.

The story (`js/story/`) reads the whole log in pieces: `lines.js` gives every line its time, `words.js` says what it means (one rule file
for each area, by the first word of the line), and `story.js` makes one event of what belongs together. Nothing is dropped: a line
without words stands there as it is, and every event knows the numbers of its lines. A new `xrr_log` line needs nothing here to be
seen, and one rule in a `words-*.js` to be nicely said. `look.js` decides what is worth a look; what the player's own tests do on purpose
never is. A long log in parts (`log-9.txt`, `log-9-part2.txt`) becomes one in `log-parts.js`, for DJ Telemetry too.

DJ Telemetry pairs a session with the log that saved it (`telemetry/from-log.js`: as many records, the same
length). The log then says when a test, practice or a game ran; changes of song in a test or practice
are marked `during` and count in no number. The two pages lead to each other: a mix to its moment in the log (`openLog`), a moment in the
log to its session (`openSession`, `showAt`), both on the log's own clock.

Every tab is built from `frame.js`: the answer to its question in one line, cards, then folds. "How it went" (`view-one.js`) is one set with a verdict
on each mix, "How to improve" (`view-learn.js`) at most three points with the mixes they come from, "How I mix" (`view-all.js`) the habits over all sessions.
`verdict.js` gives the verdicts and the points: each is a limit that a measured number has passed (`AGAIN` in `evening.js`, `BEST` in `learn.js`) and
carries that number. What was not measured gets no verdict, and nothing is added up to a score.

One mix step by step (`review.js`, `view-review.js`) is one level below its set. It puts a mix on an axis of beats, 0 = both songs can first be heard, so that two mixes at different tempos can
stand one above the other. Each number in `numbersOf` carries the sentence that says how it was measured (`HOW`). The table
does not judge; the verdict stands above it. A number that is not known says so.

## Checks

`npm run check` parses every Studio JavaScript file and runs the Node tests; `npm run check:browser`
drives the site in Chrome; `npm run verify` runs both. Setup, recipes and the PR checklist are in
[`CONTRIBUTING.md`](../CONTRIBUTING.md). Browser tests use synthetic fixtures. USB writes run
against Chrome's private file system, and their failures against an in-memory one; a real FAT32 stick is
not covered. `tests/site.test.js` and the `deploy` step check a clean checkout below a subpath, offline. Studio work leaves the production build, hardware scripts and
firmware untouched.
