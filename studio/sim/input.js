/* ExtendRR Studio: firmware key IDs and operations (XDJ-RR firmware 1.08).
 * Numeric values mirror source/src/platform/input.h, and for the Beat arrows
 * and Color FX buttons rrfx.c and colorfx.c (tests/simulator.test.js checks
 * them). ABSOLUTE (op 5, a 10-bit knob value) is named only in
 * input.h's comments. This is an input model, not a claim that the firmware
 * or its stock key handlers are running.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */

export const OP = Object.freeze({
  DOWN: 0,
  HOLD: 1,
  UP: 2,
  CANCEL: 3,
  TURN: 4,
  ABSOLUTE: 5,
});

export const KEY = Object.freeze({
  PLAY: 0x4101,
  CUE: 0x4102,
  SHIFT: 0x4103,
  VINYL: 0x4104,
  MASTER_TEMPO: 0x4108,
  TEMPO: 0x4109,
  SYNC: 0x410a,
  TEMPO_RANGE: 0x4107,
  PHONES_CUE: 0x5020,
  LOOP_IN: 0x410d,
  LOOP_OUT: 0x410e,
  RELOOP: 0x410f,
  MASTER: 0x4111,
  SEARCH_FWD: 0x411f,
  SEARCH_REV: 0x4120,
  TRACK_FWD: 0x4211,
  TRACK_REV: 0x4212,
  CALL_NEXT: 0x4322,
  CALL_PREV: 0x4323,
  CUE_DELETE: 0x4124,
  CUE_MEMORY: 0x4125,
  AUX_LEVEL: 0x4408,
  LEVEL_DEPTH: 0x448e,
  BEAT_LEFT: 0x4491,
  BEAT_RIGHT: 0x4492,
  COLOR_FILTER: 0x50a3,
  COLOR_PITCH: 0x50a4,
  COLOR_ECHO: 0x50a5,
  COLOR_NOISE: 0x50a6,
  HOT_CUE: 0x4112,
  BEAT_LOOP: 0x4113,
  BEAT_JUMP: 0x4114,
  SLIP_LOOP: 0x4115,
  PAD1: 0x4117,
  PAD4: 0x411a,
  JOG: 0x4305,
  JOG_TOUCH: 0x4306,
  KNOB: 0x4206,
  FXON: 0x448b,
  BACK: 0x4207,
  LOAD: 0x4310,
  SOURCE_FIRST: 0x0201,
  SOURCE_LAST: 0x0204,
  INFO: 0x0205,
  BROWSE: 0x0208,
  TAG_LIST: 0x0209,
  TAG_TRACK: 0x420b,
  DECK_SELECT: 0x420e,
  MENU: 0x020a,
  USB_STOP: 0x8002,
});

const NAMES = Object.freeze({
  [KEY.PLAY]: "PLAY/PAUSE",
  [KEY.CUE]: "CUE",
  [KEY.SHIFT]: "SHIFT",
  [KEY.VINYL]: "VINYL",
  [KEY.MASTER_TEMPO]: "MASTER TEMPO",
  [KEY.SYNC]: "SYNC",
  [KEY.TEMPO]: "TEMPO SLIDER",
  [KEY.SYNC]: "SYNC",
  [KEY.CUE_DELETE]: "CUE DELETE",
  [KEY.CUE_MEMORY]: "CUE MEMORY",
  [KEY.AUX_LEVEL]: "AUX LEVEL",
  [KEY.FXON]: "BEAT FX ON/OFF",
  [KEY.LEVEL_DEPTH]: "LEVEL/DEPTH",
  [KEY.BEAT_LEFT]: "BEAT LEFT",
  [KEY.BEAT_RIGHT]: "BEAT RIGHT",
  [KEY.COLOR_FILTER]: "COLOR FX FILTER",
  [KEY.COLOR_PITCH]: "COLOR FX PITCH",
  [KEY.COLOR_ECHO]: "COLOR FX D.ECHO",
  [KEY.COLOR_NOISE]: "COLOR FX NOISE",
  [KEY.KNOB]: "BROWSE KNOB",
  [KEY.BACK]: "BACK",
  [KEY.TAG_TRACK]: "TAG TRACK",
  [KEY.DECK_SELECT]: "DECK 1/2",
  [KEY.LOAD]: "LOAD",
  [KEY.INFO]: "INFO",
  [KEY.BROWSE]: "BROWSE",
  [KEY.TAG_LIST]: "TAG LIST",
  [KEY.MENU]: "MENU",
  [KEY.HOT_CUE]: "HOT CUE",
  [KEY.BEAT_LOOP]: "BEAT LOOP",
  [KEY.BEAT_JUMP]: "BEAT JUMP",
  [KEY.SLIP_LOOP]: "SLIP LOOP",
  [KEY.PAD1]: "PAD 1",
  [KEY.PAD1 + 1]: "PAD 2",
  [KEY.PAD1 + 2]: "PAD 3",
  [KEY.PAD4]: "PAD 4",
  [KEY.JOG]: "JOG",
  [KEY.JOG_TOUCH]: "JOG TOUCH",
  [KEY.USB_STOP]: "USB STOP",
});

/** A firmware key ID in hex, as input.h writes it: 0x4206, 0x0201. */
export const hexId = (id) => `0x${Number(id).toString(16).padStart(4, "0")}`;

export function keyName(id) {
  return NAMES[id] || `KEY ${hexId(id)}`;
}

/* The panel's switches, left to right (manual p.23-24), and the value each position sends. */
export const STOCK_FX = Object.freeze([["ECHO", 5], ["REVERB", 1], ["FLANGER", 4]]);
export const FX_CHANNELS = Object.freeze([["1", 0], ["2", 1], ["MASTER", 5]]);
export const AUX_POSITIONS = Object.freeze(["OFF", "LINE", "PORTABLE"]);
export const MIC_POSITIONS = Object.freeze(["OFF", "ON", "TALK OVER"]);
/* studio_fx's channel and beat button numbers (player_fx.c). */
export const FX_CHANNEL_NAMES = { 0: "CH1", 1: "CH2", 2: "MIC", 5: "MASTER", 6: "AUX" };
export const FX_BEATS = ["1/16", "1/8", "1/4", "1/2", "3/4", "1", "2", "4", "8", "16", "32", "64"];
/* ESTIMATE: the manual does not say where the switches stand when the player is new. */
export const PANEL = Object.freeze({ "fx-switch": 0, "fx-channel": 2, "aux-select": 0, "mic-switch": 0, "mic-high": 512, "mic-low": 512, level: 512, aux: 512,
  "fader-1": 1023, "fader-2": 1023, "crossfader": 512, "eq-high-1": 512, "eq-mid-1": 512, "eq-low-1": 512, "eq-high-2": 512, "eq-mid-2": 512, "eq-low-2": 512, "trim-1": 512, "trim-2": 512, record: 0,
  "phones-1": 0, "phones-2": 0, "phones-mixing": 512, "phones-level": 512, "crossfader-curve": 1 });
/* ESTIMATE: the positions' order. THRU takes the crossfader out of decks 1 and 2, and Deck 3 may have it. */
export const CURVES = Object.freeze(["THRU", "◠", "∧"]);
export const PANEL_SEND = {
  "fx-switch": (menu, value) => menu.switch("effect", STOCK_FX[value][1]),
  "fx-channel": (menu, value) => menu.switch("channel", FX_CHANNELS[value][1]),
  "aux-select": (menu, value) => menu.switch("aux", value),
  "mic-switch": (menu, value) => menu.switch("mic", value),
  "mic-high": (menu, value) => menu.switch("micHigh", value),
  "mic-low": (menu, value) => menu.switch("micLow", value),
  "fader-1": (menu, value) => menu.switch("fader1", value),
  "fader-2": (menu, value) => menu.switch("fader2", value),
  "crossfader": (menu, value) => menu.switch("cross", value),
  "eq-high-1": (menu, value) => menu.switch("high1", value),
  "eq-mid-1": (menu, value) => menu.switch("mid1", value),
  "eq-low-1": (menu, value) => menu.switch("low1", value),
  "eq-high-2": (menu, value) => menu.switch("high2", value),
  "eq-mid-2": (menu, value) => menu.switch("mid2", value),
  "eq-low-2": (menu, value) => menu.switch("low2", value),
  "trim-1": (menu, value) => menu.switch("trim1", value),
  "trim-2": (menu, value) => menu.switch("trim2", value),
  record: (menu, value) => menu.switch("record", value),
  "phones-1": (menu, value) => menu.switch("phones1", value),
  "phones-2": (menu, value) => menu.switch("phones2", value),
  "phones-mixing": (menu, value) => menu.switch("mixing", value),
  "phones-level": (menu, value) => menu.switch("phonesLevel", value),
  "crossfader-curve": (menu, value) => menu.switch("curve", value),
};
export const PANEL_MAX = { "fx-switch": 2, "fx-channel": 2, "aux-select": 2, "mic-switch": 2, "mic-high": 1023, "mic-low": 1023,
  "fader-1": 1023, "fader-2": 1023, "crossfader": 1023, "eq-high-1": 1023, "eq-mid-1": 1023, "eq-low-1": 1023, "eq-high-2": 1023, "eq-mid-2": 1023, "eq-low-2": 1023, "trim-1": 1023, "trim-2": 1023, record: 1,
  "phones-1": 1, "phones-2": 1, "phones-mixing": 1023, "phones-level": 1023, "crossfader-curve": 2 };
