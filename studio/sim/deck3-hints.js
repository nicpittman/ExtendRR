/* Deck 3 in the Hints panel: the gestures, with demos that press the real
 * controls (see GESTURES in hints.js for the fields).
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { KEY, OP } from "./input.js";

const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
const HOLD_MIXER_MS = 750;       /* deckc: DECK 1/2 held half a second */
const HOLD_SYNC_MS = 950;        /* deckc: SYNC held 0.7 s */
const LIST_MS = 500;             /* the song list comes up and reads its rows */
const DECK_SELECT = '[data-control="deck-select"]';
const LOAD_1 = '[data-control="load"]';

const deck3 = (ui) => ui.api.engine.snapshot().deck3;

/* Press DECK 1/2 until the left side works Deck 3. */
async function handsOn(ui) {
  for (let i = 0; i < 3 && !deck3(ui)?.hands; i += 1) { await ui.press(DECK_SELECT, () => ui.player("deck-select", 0)); await wait(250); }
}

/* A song on Deck 3 from our list: the way the DJ does it. */
async function loadSong(ui) {
  if (deck3(ui)?.song) { await handsOn(ui); return; }
  const list = () => ui.api.engine.snapshot().menu.overlay === "browser";
  if (!list()) { await ui.tap('[data-control="browse"]', KEY.BROWSE, 0); await wait(LIST_MS); }
  if (!list()) return;
  for (let i = 0; i < 2; i += 1) { await ui.tap('[data-control="knob"]', KEY.KNOB, 0); await wait(LIST_MS); }
  for (let i = 0; i < 3; i += 1) { ui.light(".hw-encoder", true); ui.key(KEY.KNOB, 0, OP.TURN, 1); await wait(160); ui.light(".hw-encoder", false); }
  await wait(LIST_MS);
  ui.light(`.xdj-deck-1 [data-control~="shift"], ${LOAD_1}`, true);
  ui.key(KEY.SHIFT, 1, OP.DOWN);
  await wait(200);
  ui.key(KEY.LOAD, 1, OP.DOWN); await wait(180); ui.key(KEY.LOAD, 1, OP.UP);
  ui.key(KEY.SHIFT, 1, OP.UP);
  ui.light(`.xdj-deck-1 [data-control~="shift"], ${LOAD_1}`, false);
  await wait(1400);
  if (list()) await ui.tap('[data-control="browse"]', KEY.BROWSE, 0);
}

export const DECK3_GESTURES = [
  {
    title: "Deck 3: play a third song", module: "deckc", wakes: true,
    how: "In the ExtendRR song list, hold SHIFT and press LOAD 1: the song loads on Deck 3, and the left side controls Deck 3. PLAY starts it on the beat of the MASTER deck, at first only in your headphones. CUE of channel 1 switches the headphones on and off, and so does SHIFT + MASTER TEMPO or TEMPO RANGE on the left side.",
    run: async (ui) => {
      await loadSong(ui);
      if (deck3(ui)?.song && !deck3(ui).plays) { await wait(500); await ui.press('[data-control~="play-1"]', () => ui.player("play", 0)); }
    },
  },
  {
    title: "Which deck do I control?", module: "deckc", wakes: true,
    how: "Press DECK 1/2 (D on the keyboard): 1, 2, 3. The large number on the screen shows the deck you control.",
    run: async (ui) => { await ui.press(DECK_SELECT, () => ui.player("deck-select", 0)); },
  },
  {
    title: "Mixer for all decks", module: "deckc", wakes: true, how: "Hold DECK 1/2 for half a second. To close the mixer, press BACK or hold DECK 1/2 again.",
    run: async (ui) => {
      ui.light(DECK_SELECT, true);
      ui.player("deck-select", 0, "held"); await wait(HOLD_MIXER_MS); ui.player("release", 0, "deck-select");
      ui.light(DECK_SELECT, false);
    },
  },
  {
    title: "Mix Deck 3 in", module: "deckc", wakes: true,
    how: "Press VINYL on the left side: FADER 1, TRIM 1 and the EQ of channel 1 now work Deck 3, and deck 1 keeps its sound. Move FADER 1 all the way down once, then up: the room hears Deck 3. VINYL again: back to deck 1. TO EDIT on the screen names each control that stands somewhere else. With Menu > Decks > Extra decks > Volume of 3/4 on MIC KNOBS, MIC EQ HI is the volume instead, and the faders stay with decks 1 and 2.",
    run: async (ui) => {
      if (deck3(ui)?.mode !== 2) return;
      const by = deck3(ui).knob ? "mic-high" : deck3(ui).one ? "fader-1" : "crossfader";
      if (by === "fader-1") await handsOn(ui); else if (by === "crossfader") await ui.press('[data-control="crossfader-curve"]', () => ui.player("crossfader-curve", 0, 0));
      const slide = async (from, to) => { for (let i = 0; i <= 20; i += 1) { ui.player(by, 0, from + (to - from) * i / 20); await wait(50); } };
      ui.light(`[data-control="${by}"]`, true);
      await slide(ui.api.engine.panel[by], 0); await wait(500); await slide(0, 1023);
      ui.light(`[data-control="${by}"]`, false);
    },
  },
  {
    title: "Move the song to deck 1 or 2", module: "deckc", wakes: true,
    how: "Stop deck 1 or 2 and close its fader, then hold SYNC on the left side twice. The song of Deck 3 continues on that deck in time. Open the fader, and Deck 3 is free again.",
    run: async (ui) => {
      const { decks } = ui.api.engine, to = decks[1].playing ? 0 : 1, button = '[data-control~="sync-1"]', fader = `[data-control="fader-${to + 1}"]`;
      if (!deck3(ui)?.plays || decks[to].playing) return;
      await handsOn(ui);
      await ui.press(fader, () => ui.player(`fader-${to + 1}`, 0, 0));
      await wait(300);
      ui.light(button, true);
      ui.player("sync", 0, "held"); await wait(HOLD_SYNC_MS); ui.player("release", 0, "sync"); await wait(700);        /* it asks */
      ui.player("sync", 0, "held"); await wait(HOLD_SYNC_MS); ui.player("release", 0, "sync");
      ui.light(button, false);
      await wait(3000);
      ui.light(fader, true);
      for (let i = 1; i <= 20; i += 1) { ui.player(`fader-${to + 1}`, 0, 1023 * i / 20); await wait(80); }
      ui.light(fader, false);
    },
  },
];
