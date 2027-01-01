/* The Groovebox in the Hints panel: the gestures, with demos that press the
 * real controls (see GESTURES in hints.js for the fields).
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { KEY, OP } from "./input.js";

const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
const HOLD_MS = 700;             /* gro_keys.c: SLIP LOOP held half a second */
const BAR_MS = 2100;             /* about one bar: a part comes in with the next one */
const SLIP_LOOP = '.xdj-deck-1 [data-control~="slip-loop"]';
const OFF = "The Groovebox is off. Menu > Pads and cues > Groovebox: ON. Groovebox and Deck 3 cannot be on at the same time.";

const groove = (ui) => ui.api.engine.snapshot().groove;
async function open(ui) {
  if (groove(ui)?.panel) return;
  ui.light(SLIP_LOOP, true);
  ui.key(KEY.SLIP_LOOP, 1, OP.DOWN); await wait(HOLD_MS); ui.key(KEY.SLIP_LOOP, 1, OP.UP);
  ui.light(SLIP_LOOP, false);
  await wait(500);
}
const pad = (ui, deck, n) => ui.tap(`[data-control~="pad-${deck}-${n + 1}"]`, KEY.PAD1 + n, deck);

export const GROOVE_GESTURES = [
  {
    title: "Groovebox: drums over the song", module: "groove", off: OFF,
    how: "Press SHIFT + CUE/LOOP CALL ▶, or hold SLIP LOOP for half a second. The pads of deck 1 start HATS, CLAP, PERC and KICK with the next bar, in time with the song. Studio plays no sound.",
    run: async (ui) => {
      await open(ui);
      for (const part of [0, 3, 1]) { if (!(groove(ui)?.parts >> part & 1)) await pad(ui, 1, part); await wait(BAR_MS); }
    },
  },
  {
    title: "Chords in the key of the song", module: "groove", off: OFF,
    how: "With the Groovebox open, the pads of deck 2 play four chords that match the song. Hold a pad to repeat its chord. Hold a pad and TURN to choose another chord. The field SYNTH changes the sound.",
    run: async (ui) => {
      await open(ui);
      for (let n = 0; n < 4; n += 1) {
        const button = `[data-control~="pad-2-${n + 1}"]`;
        ui.light(button, true); ui.key(KEY.PAD1 + n, 2, OP.DOWN); await wait(BAR_MS / 2); ui.key(KEY.PAD1 + n, 2, OP.UP); ui.light(button, false);
      }
    },
  },
];
