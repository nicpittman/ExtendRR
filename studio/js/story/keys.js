/*
 * ExtendRR Studio, the story of a log: the player's keys, knobs and faders in words. The numbers and names are those of
 * source/src/platform/input.h; a number that is not in it is shown as it stands, never guessed. The log has a line for a
 * press and one for letting go, and one a second for something that is turned, so a turn's steps are "about", and where a
 * fader came to rest is only known when the log says it. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const DECK = "deck", ONE = "one";              // a key of each deck, or one there is once

/** number -> [name on the player, deck or one, what it is when it is not a button] */
const KEYS = {
  0x0201: ["MIDI", ONE], 0x0202: ["rekordbox", ONE], 0x0203: ["USB 1", ONE], 0x0204: ["USB 2", ONE], 0x0205: ["INFO", ONE], 0x0208: ["BROWSE", ONE], 0x0209: ["TAG LIST", ONE], 0x020a: ["MENU", ONE],
  0x0401: ["REC", ONE], 0x0409: ["TRACK MARK", ONE], 0x048c: ["Beat FX QUANTIZE", ONE], 0x0813: ["MIC", ONE, "switch"], 0x0814: ["MIC HI", ONE, "knob"], 0x0815: ["MIC LOW", ONE, "knob"],
  0x4101: ["PLAY", DECK], 0x4102: ["CUE", DECK], 0x4103: ["SHIFT", DECK], 0x4104: ["VINYL", DECK], 0x4107: ["TEMPO RANGE", DECK], 0x4108: ["MASTER TEMPO", DECK], 0x4109: ["tempo slider", DECK, "slider"], 0x410a: ["SYNC", DECK],
  0x410d: ["LOOP IN", DECK], 0x410e: ["LOOP OUT", DECK], 0x410f: ["RELOOP", DECK], 0x4110: ["REV", DECK], 0x4111: ["MASTER", DECK], 0x4112: ["HOT CUE", DECK], 0x4113: ["BEAT LOOP", DECK], 0x4114: ["BEAT JUMP", DECK], 0x4115: ["SLIP LOOP", DECK],
  0x4117: ["pad 1", DECK], 0x4118: ["pad 2", DECK], 0x4119: ["pad 3", DECK], 0x411a: ["pad 4", DECK], 0x411b: ["pad 5", DECK], 0x411c: ["pad 6", DECK], 0x411d: ["pad 7", DECK], 0x411e: ["pad 8", DECK],
  0x411f: ["SEARCH forward", DECK], 0x4120: ["SEARCH back", DECK], 0x4124: ["DELETE", DECK], 0x4125: ["MEMORY", DECK], 0x4206: ["browse knob", ONE, "endless"], 0x4207: ["BACK", ONE], 0x420b: ["TAG TRACK", ONE], 0x420e: ["DECK 1/2", ONE],
  0x4211: ["TRACK SEARCH forward", DECK], 0x4212: ["TRACK SEARCH back", DECK], 0x4305: ["wheel", DECK, "wheel"], 0x4306: ["top of the wheel", DECK, "touch"], 0x430b: ["TIME MODE", DECK], 0x430c: ["QUANTIZE", DECK], 0x4310: ["LOAD", DECK],
  0x4322: ["CUE/LOOP CALL forward", DECK], 0x4323: ["CUE/LOOP CALL back", DECK], 0x4402: ["headphones MIX", ONE, "knob"], 0x4403: ["headphones LEVEL", ONE, "knob"], 0x4405: ["MASTER LEVEL", ONE, "knob"], 0x4408: ["AUX", ONE, "knob"],
  0x448b: ["Beat FX ON/OFF", ONE], 0x448e: ["LEVEL/DEPTH", ONE, "knob"], 0x448f: ["Beat FX select", ONE, "switch"], 0x4490: ["Beat FX channel", ONE, "switch"], 0x4491: ["BEAT back", ONE], 0x4492: ["BEAT forward", ONE],
  0x5018: ["TRIM", DECK, "knob"], 0x5019: ["HI", DECK, "knob"], 0x501a: ["MID", DECK, "knob"], 0x501b: ["LOW", DECK, "knob"], 0x501d: ["channel fader", DECK, "fader"], 0x5020: ["headphones CUE", DECK], 0x509c: ["COLOR", DECK, "knob"],
  0x50a3: ["FILTER", ONE], 0x50a4: ["PITCH", ONE], 0x50a5: ["DUB ECHO", ONE], 0x50a6: ["NOISE", ONE], 0x6016: ["crossfader", ONE, "fader"], 0x6017: ["fader curve", ONE, "switch"], 0x8002: ["USB STOP", ONE],
};
export const SHIFT = 0x4103, PLAY = 0x4101, CUE = 0x4102, KNOB = 0x4206, LOAD = 0x4310, BEAT_FX = 0x448b;
/** What the finger does: the last figure of `op` in the log. */
export const OP = { DOWN: 0, HOLD: 1, UP: 2, CANCEL: 3, TURN: 4, PLACE: 5 };
const MOVED = new Set(["slider", "knob", "fader", "switch"]);

export const keyKnown = (id) => id in KEYS;
export const keyName = (id) => KEYS[id]?.[0] ?? `key 0x${id.toString(16).padStart(4, "0")}`;
/** knob, fader, slider, wheel, endless ... or button */
export const keyKind = (id) => KEYS[id]?.[2] ?? "button";
/** Which deck a key belongs to, or 0. A number nobody knows has none. */
export const keyDeck = (id, channel) => (KEYS[id]?.[1] === DECK && (channel === 1 || channel === 2) ? channel : 0);
/** Where the hand is: a deck, the browse part, the mixer. Colours the key's mark. */
export const keyPlace = (id, channel) => { const deck = keyDeck(id, channel); return deck ? `d${deck}` : (id >> 8) === 0x02 || (id >> 8) === 0x42 ? "browse" : "mixer"; };

const float = (() => { const view = new DataView(new ArrayBuffer(4)); return (bits) => { view.setInt32(0, bits); return view.getFloat32(0); }; })();
/** Where a knob or fader came to rest, in words. "" when the numbers do not say it. */
export function placeText(id, raw, bits) {
  const kind = keyKind(id), f = float(bits), about = (part) => `about ${Math.round(part * 100)} %`;
  if (kind === "slider") return !Number.isFinite(f) || Math.abs(f) > 1 ? "" : Math.abs(f) < 0.02 ? "the middle" : Math.abs(f) > 0.97 ? "one end" : `${about(Math.abs(f))} away from the middle`;
  if (kind === "switch") return `position ${raw}`;
  if (!(raw >= 0 && raw <= 1023)) return "";
  const part = raw / 1023;
  if (id === 0x6016) return Math.abs(part - 0.5) < 0.03 ? "the middle" : part < 0.03 ? "deck 1's end" : part > 0.97 ? "deck 2's end" : `${about(Math.abs(part - 0.5) * 2)} towards deck ${part < 0.5 ? 1 : 2}`;
  if (kind === "fader") return part < 0.03 ? "closed" : part > 0.97 ? "open" : about(part);
  return part < 0.03 ? "the left end" : part > 0.97 ? "the right end" : Math.abs(part - 0.5) < 0.03 ? "the middle" : about(part);
}

const LINE = /^OBS_KEY id=0x([0-9a-f]{1,8}) ch=(\d+) op=(\d+) v12=(-?\d+)(?: v16=(-?\d+))?/;          // observe.c
const REPEATS = /^OBS_KEY_REPEATS id=0x([0-9a-f]{1,8}) ch=(\d+) op=(\d+) count=(\d+)(?: in the last burst, ended at v12=(-?\d+) v16=(-?\d+))?/;   // observe.c; where it ended: from test10 on
const DEBUG = /^KEYLOG id=0x([0-9a-f]{1,8}) b10=([0-9a-f]+) b11=([0-9a-f]+) v12=(-?\d+)/;            // xrr_core.c: only what the mixer part leaves over
/** A key line -> { id, channel, op, value, bits, repeats, ended, debug }, or null. */
export function readKey(text) {
  let m = LINE.exec(text);
  if (m) return { id: parseInt(m[1], 16), channel: +m[2], op: +m[3] & 15, value: +m[4], bits: +(m[5] ?? 0), repeats: 0, debug: false };
  m = REPEATS.exec(text);
  if (m) return { id: parseInt(m[1], 16), channel: +m[2], op: +m[3] & 15, value: +(m[5] ?? 0), bits: +(m[6] ?? 0), repeats: +m[4], ended: m[5] !== undefined, debug: false };
  m = DEBUG.exec(text);
  return m ? { id: parseInt(m[1], 16), channel: parseInt(m[2], 16), op: parseInt(m[3], 16) & 15, value: +m[4], bits: 0, repeats: 0, debug: true } : null;
}

/** So long between two things a hand does with the same knob: still one movement. */
const PAUSE_MS = 2500;
/** A press this long was held on purpose: the player's own long presses begin at 0.33 to 1 s. */
export const HELD_MS = 450;
/** COLOR FX buttons send each press for both channels, at the same moment. */
const TWICE_MS = 30;

/**
 * Follows the fingers. feed(t, key, line) -> an action that has just begun, or null when the line belongs to one that is
 * there already. An action: { t, to, id, deck, place, name, kind, shift, n, steps, held, up, at, lines }: n = presses or
 * movements, steps = of the browse knob, held = ms, up = let go, at = where a fader came to rest, if known.
 */
export function createFingers() {
  const down = new Map(), moves = new Map(), shift = { 1: null, 2: null };
  const action = (t, k, line, more) => ({ t, to: t, id: k.id, deck: keyDeck(k.id, k.channel), place: keyPlace(k.id, k.channel), name: keyName(k.id), kind: keyKind(k.id), shift: Boolean(shift[1] || shift[2]), n: 1, steps: 0, held: 0, at: "", lines: [line], ...more });
  const usesShift = () => { for (const s of [shift[1], shift[2]]) if (s) s.used = true; };
  return {
    /** -> a new action; null: the line belongs to one that is there; undefined: to none. */
    feed(t, k, line) {
      const name = `${k.id} ${keyDeck(k.id, k.channel) || (k.id === SHIFT ? k.channel : 0)}`;
      if (k.op === OP.DOWN || k.op === OP.HOLD || k.op === OP.UP || k.op === OP.CANCEL) {
        const open = down.get(name);
        if (k.repeats) { if (!open) return undefined; open.lines.push(line); if (k.op === OP.DOWN) open.n += k.repeats; return null; }
        if (k.op !== OP.DOWN) {
          if (!open) return undefined;                                   // it went down before the log began, or that line is lost
          open.lines.push(line); open.to = Math.max(open.t, t); open.held = open.to - open.t;
          if (k.op !== OP.HOLD) { open.up = true; down.delete(name); if (k.id === SHIFT) shift[k.channel] = null; }
          return null;
        }
        if (open && t - open.t < TWICE_MS) { open.lines.push(line); return null; }
        const a = action(t, k, line, k.id === SHIFT ? { shift: false } : null);
        if (k.id === SHIFT) shift[k.channel] = a; else usesShift();
        down.set(name, a);
        return a;
      }
      /* turned or moved: one line a second at most; the next movement's second line says how many there were before and where they ended */
      const last = moves.get(name), steps = k.id === KNOB ? k.repeats || Math.abs(k.value) || 1 : 0, held = Boolean(shift[1] || shift[2]);
      if (k.repeats) {
        const of = last && last.lines.length === 1 && last.before ? last.before : last; if (!of) return undefined;
        last.lines.push(line); of.steps += steps; if (k.ended && of !== last) of.at = placeText(k.id, k.value, k.bits);
        return null;
      }
      usesShift();
      if (last && t - last.to < PAUSE_MS && last.shift === held) { last.to = Math.max(last.to, t); last.lines.push(line); last.steps += steps; last.n++; return null; }
      if (last) last.before = null;
      const a = action(t, k, line, { steps, before: last ?? null });
      moves.set(name, a);
      return a;
    },
  };
}

const on = (a) => (a.deck ? ` on deck ${a.deck}` : ""), of = (a) => (a.deck ? ` of deck ${a.deck}` : ""), times = (n) => (n === 2 ? "twice" : `${["", "", "", "three", "four", "five", "six", "seven", "eight", "nine"][n] ?? n} times`);
/** "SHIFT + PLAY on deck 1": what stands beside a mark on the time line. */
export const actionName = (a) => `${a.shift ? "SHIFT + " : ""}${a.name}${on(a)}`;
/** One action, or n of the same one after another, as a sentence without "You". */
export function actionText(a, n = a.n, steps = a.steps) {
  const shift = a.shift ? "SHIFT + " : "";
  if (a.id === KNOB && a.kind === "endless" && steps) return `turned the browse knob ${steps === 1 ? "1 step" : `about ${steps} steps`}${shift ? " with SHIFT held" : ""}`;
  if (a.kind === "wheel") return `turned the wheel of deck ${a.deck}${shift ? " with SHIFT held" : ""}`;
  if (a.kind === "touch") return `touched the top of the wheel of deck ${a.deck}${n > 1 ? ` ${times(n)}` : ""}`;
  if (MOVED.has(a.kind)) return `moved ${a.kind === "switch" ? "the switch " : a.kind === "knob" ? "the knob " : "the "}${a.name}${of(a)}${a.at ? (a.at === "closed" || a.at === "open" ? ` until it was ${a.at}` : ` to ${a.at}`) : ""}${shift ? " with SHIFT held" : ""}`;
  if (a.id === KNOB) return `pushed ${shift ? "SHIFT + " : ""}the browse knob${n > 1 ? ` ${times(n)}` : ""}`;
  return `${a.held >= HELD_MS && n === 1 ? "held" : "pressed"} ${shift}${a.name}${on(a)}${n > 1 ? ` ${times(n)}` : a.held >= HELD_MS ? ` for ${(a.held / 1000).toFixed(1)} s` : ""}`;
}
/** Several actions as one sentence: "Turned the browse knob about 14 steps, pushed the browse knob twice". */
export function handsText(actions) {
  const kinds = new Map();
  for (const a of actions) {
    if (a.id === SHIFT) continue;                                       // SHIFT is named with the key it went with
    const key = `${a.id} ${a.deck} ${a.shift} ${a.steps > 0} ${a.kind === "button" && a.held >= HELD_MS}`, k = kinds.get(key);
    if (k) { k.n += a.kind === "button" || a.id === KNOB || a.kind === "touch" ? a.n : 1; k.steps += a.steps; k.a = { ...a, held: Math.max(k.a.held, a.held) }; } else kinds.set(key, { a, n: a.kind === "button" || a.kind === "touch" || a.id === KNOB ? a.n : 1, steps: a.steps });
  }
  const parts = [...kinds.values()].map(({ a, n, steps }) => actionText(a, n, steps)), most = 4;
  const text = !parts.length ? "pressed SHIFT alone" : parts.length > most ? `${parts.slice(0, most).join(", ")} and ${parts.length - most} more` : parts.join(", ");
  return `You ${text}.`;
}
