# Stems: local stem maker

Stems is a section of Studio (`#stems`; the old address `stems.html` leads there). It turns songs on a rekordbox stick into OverCue-compatible banks that ExtendRR can play.

## What it does

1. Reads `PIONEER/rekordbox/export.pdb` and the music folder, without changing them. Audio files can also be chosen or dropped from this computer in one batch, then matched to the identical song in that library. A local file never invents a player id.
2. Shows library songs, which already have stems, which files are missing, and how much space the selected banks are estimated to need.
3. Separates with a model whose **weights** have an explicit licence. The default is SCNet, which produces vocals, drums, bass and other. The model is downloaded on first use, not from its author but as a converted copy from the library makers' repositories on huggingface.co (`audiojs/scnet`, `audiojs/scnet-large`). It is not in this repository.
4. Writes four roles below `CDJMODS/stems/<bundle>/`: `vocal`, `drums`, `harmonics`, `full-mix`. `bass + other` becomes `harmonics`; the original decoded source is `full-mix` so the player can check timing.
5. Updates `CDJMODS/index.json` only after a bank is complete. Existing banks and other tracks are preserved. The music and `PIONEER` are never written.
6. **Download stems** needs no stick. It converts one or more computer files and downloads a ZIP of normal FLAC or WAV files plus a manifest, for listening or a DAW. It does not create an OverCue player bank or invent a player id.

FLAC pages are the default. WAV is available as a simple, much larger alternative. Both are 44.1 kHz stereo s16.

## Running it

From `studio/`:

```sh
npm install
npm run build:stems
npm start
```

Then open `http://127.0.0.1:8080/studio/#stems` in desktop Chrome or Edge. Choose the stick. A stick without `export.pdb` can be inspected, but the player cannot match banks to its tracks until the stick has been exported from rekordbox. If the normal folder choice fails, use **Choose it read-only**: it reads the same files without write access, and selected songs can use **Download stems**.

Several audio files can be chosen at once or dragged onto step 3, including a dropped folder. They remain in the browser. **Download stems** works without a stick and gives a ZIP of standard FLAC or WAV files. For player banks, files with a unique matching file name and byte size in the library of the stick are matched automatically; any others need an explicit match to the identical recording. The song itself must also be on the stick. This is useful when the browser should decode a local copy, and it does not change the music on the stick.

For a static/GitHub Pages preview, run `npm run build:stems` and publish the repository snapshot. The page needs HTTPS or localhost. The browser version needs a browser with the File System Access API. It cannot read the stick's free space; it shows the estimated requirement instead.

## Architecture

- `js/stems/models.js`: licence-checked model catalogue and size estimates.
- `js/stems/usb.js`: read-only USB scan and `export.pdb` mapping.
- `js/stems/local.js`: batch file intake, duplicate filtering and cautious matching to the USB library.
- `js/stems/local-export.js`: standard FLAC/WAV files and a non-player manifest for local downloads.
- `js/stems/zip.js`: stored ZIP writer for those local downloads.
- `js/stems/separate.js`: decode and local inference through `@audio/neural-separate`.
- `js/stems/overcue.js`: OverCue WAV and OVPGZ004 FLAC-page writer, index merge and checksums.
- `js/stems/page.js`: the UI. `tools/build-stems.mjs` bundles it and the ONNX Runtime assets for static hosting.
- `js/stems/api.js`: the same surface for integration tests.

The runtime and parser are bundled into `js/stems/dist/` at build time. They are not fetched from a CDN. Model weights are fetched from those repositories on huggingface.co on first use and are never bundled. `dist/` and `vendor/` are ignored build output: run `npm run build:stems` before serving or packaging, and the site packager includes them explicitly.

## Licences

- Studio code: GPL-3.0-or-later.
- `@audio/neural-separate`, `@audio/neural-runtime`, ONNX Runtime Web, libflac.js: MIT. libFLAC inside libflac.js: BSD-3-Clause.
- `rekordbox-parser`: LGPL-3.0-or-later; `kaitai-struct`: Apache-2.0. These are used to read the USB library.
- OverCue format: MIT. No OverCue application or model is bundled.
- SCNet and SCNet-large weights: MIT, with the author's explicit statement covering conversion and redistribution in `starrytong/SCNet#35`.
- Open-Unmix UMX-HQ is not offered: its weights are MIT, but the library has no hosted copy of them, so a browser cannot load them.
- HTDemucs/Demucs weights are deliberately absent: the author says they are for scientific/research use.

The authors' training-data provenance is recorded separately from their weight grants. A public release should include the licence notices, a final provenance review and a credits page. See `js/stems/THIRD_PARTY.md` and the vendored notices.

## Tests

```sh
npm run test:stems       # size estimates, catalogue, local file matching, ZIP/local export and WAV/FLAC writer tests
npm run build:stems      # browser bundle and ONNX Runtime assets
npm run check:browser    # includes a smoke test of Stems (after a build)
```

The browser conversion smoke test is a separate development check: it uses a synthetic tone, downloads SCNet on first run and writes a small FLAC bank in an in-memory USB. It is not part of the standard suite because it downloads a model.

## Not yet proven

- Playback of a bank made here on an XDJ-RR, including its timing check and mutes.
- MP3 encoder-delay/gapless alignment across a real library.
- Free-space reporting on GitHub Pages (the browser cannot read it).
- Long-library reliability, cancellation during inference, and model-cache eviction.
- Final legal review of model training-data provenance.
