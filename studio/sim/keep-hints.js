/* Songs that play on without the stick, in the Hints panel (see GESTURES in
 * hints.js for the fields).
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
const WHOLE = 2;                 /* source/src/mods/keep/keep.h KEEP_ALL */
const COPY_MS = 4000, LOOK_MS = 4500;

export const KEEP_GESTURES = [
  {
    title: "Remove the stick, and the music continues", module: "keep_songs", off: "Song rescue is off. Menu > Safety > Song rescue > Keep songs in memory: ON.",
    how: "ExtendRR copies the song of each deck into memory while you play. Press Remove USB 1: the song can play to its end, with its cues and loops. Studio plays no sound.",
    run: async (ui) => {
      const { engine } = ui.api, stick = '[data-control="stick-1"]';
      if (!engine.snapshot().sticks[0]) { ui.player("stick", 0, 1); await wait(COPY_MS); }
      for (let waited = 0; waited < COPY_MS && !engine.snapshot().keep.includes(WHOLE); waited += 100) await wait(100);
      ui.light(stick, true); ui.player("stick", 0, 0); await wait(300); ui.light(stick, false);
      await wait(LOOK_MS);
      ui.light(stick, true); ui.player("stick", 0, 1); await wait(300); ui.light(stick, false);
    },
  },
];
