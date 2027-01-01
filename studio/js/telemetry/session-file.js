/*
 * ExtendRR Studio, Telemetry: reads one session file (ExtendRR_LOG/session-N.rrt). The format is described in
 * source/src/mods/telemetry/FORMAT.md; source/tools/telemetry/read_session.py reads the same in Python. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
export const KIND = { KEY: 1, KNOB: 2, LOAD: 3, STATE: 4, PLACE: 5, JUMP: 6, TEMPO: 7, BEAT: 8, LOOP: 9, TURN: 10, COLOR_FX: 11, BEAT_FX: 12, CURVES: 13, NOTE: 14, RATE: 15 };
export const KNOB = { FADER: 1, TRIM: 2, HI: 3, MID: 4, LOW: 5, COLOR: 6, CROSS: 7 };
export const NOTE = { THINNED: 1, FULL: 2, LOST: 3, SAVED: 4, OFF: 5, ON: 6 };
export const STATE = { PLAY: 1, LOOP: 2, SLIP: 4, SYNC: 8, MASTER: 16 };
export const PHRASES = ["", "Intro", "Up", "Down", "Verse", "Bridge", "Chorus", "Outro", "Full", "Break", "Build"];      // the last three: by the song's sound (sections = key)
export const MAX_FILE = 8 << 20;           // the recorder's memory is 3.2 MB: more is not one of its files
const MAX_CHUNK = 1 << 20;
const NAMES = ["RRT1", "SONG", "WAVE", "EVTS", "DONE"];

const TABLE = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n; });
export function crc32(bytes) {
  let c = 0xffffffff;
  for (let i = 0; i < bytes.length; i++) c = TABLE[(c ^ bytes[i]) & 255] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

/** 0 = not known, 1..12 = 1A..12A, 13..24 = 1B..12B. */
export const keyName = (n) => (n >= 1 && n <= 24 ? `${((n - 1) % 12) + 1}${n > 12 ? "B" : "A"}` : "");
export const signed16 = (v) => ((v & 0xffff) << 16) >> 16;

const isName = (bytes, at) => NAMES.some((name) => [...name].every((letter, i) => bytes[at + i] === letter.charCodeAt(0)));

/** Every part whose checksum is right. After damage it goes on at the next place that looks like a part. */
function* parts(bytes, damage) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  for (let at = 0; at < bytes.length;) {
    if (at + 12 <= bytes.length) {
      const n = view.getUint32(at + 4, true), end = at + 8 + n;
      if (n <= MAX_CHUNK && end + 4 <= bytes.length && crc32(bytes.subarray(at, end)) === view.getUint32(end, true)) {
        yield { name: String.fromCharCode(...bytes.subarray(at, at + 4)), body: bytes.subarray(at + 8, end) };
        at = end + 4;
        continue;
      }
    }
    let to = at + 1;
    while (to < bytes.length && !isName(bytes, to)) to++;
    damage.push(`${to - at} bytes from ${at} on cannot be read`);
    at = to;
  }
}

function readSong(body) {
  const view = new DataView(body.buffer, body.byteOffset, body.byteLength), n = view.getUint16(6, true), texts = [];
  let at = 20 + 4 * n;
  if (at > body.length) throw new RangeError("more phrases than there is room for");
  const phrases = Array.from({ length: n }, (_, i) => { const v = view.getUint32(20 + 4 * i, true); return { ms: v & 0xffffff, kind: v >>> 24 }; });
  for (let i = 0; i < 3; i++) {
    const size = view.getUint8(at);
    if (at + 1 + size > body.length) throw new RangeError("a text is cut short");
    texts.push(new TextDecoder().decode(body.subarray(at + 1, at + 1 + size)));
    at += 1 + size;
  }
  return { number: view.getUint16(0, true), key: view.getUint8(3), bpm: view.getUint16(4, true) / 100, lengthMs: view.getUint32(8, true), phrases,
    title: texts[0], artist: texts[1], file: texts[2] };
}

/** The small waveform of a song: number, columns, then low, mid and high of each column. */
function readWave(body) {
  const view = new DataView(body.buffer, body.byteOffset, body.byteLength), n = view.getUint16(2, true), band = (b) => Uint8Array.from({ length: n }, (_, i) => body[4 + 3 * i + b]);
  if (!n || body.length < 4 + 3 * n) throw new RangeError("a waveform is cut short");
  return { number: view.getUint16(0, true), wave: { n, low: band(0), mid: band(1), high: band(2) } };
}

/**
 * bytes -> { id, lengthMs, versions, complete, endedFull, keysLost, thinned, songs: Map number -> song, damage: [sentence], n, ms, v }.
 * Record i is ms[i] and v[i] (kindOf, deckOf, valueOf). Throws an Error with a sentence for people when it is not such a file.
 */
export function readSession(bytes) {
  const damage = [], songs = new Map(), waves = new Map(), blocks = [];
  let head = null, complete = false, n = 0;
  if (bytes.length > MAX_FILE) throw new Error("This file is too large for a DJ Telemetry session.");
  for (const { name, body } of parts(bytes, damage)) {
    const view = new DataView(body.buffer, body.byteOffset, body.byteLength);
    if (name === "RRT1" && !head) {
      if (body.length < 28) break;
      if (view.getUint16(0, true) !== 1 || view.getUint16(2, true) !== 8) throw new Error(`This session has version ${view.getUint16(0, true)} of the format. This version of Studio reads version 1.`);
      head = { id: view.getUint32(4, true), lengthMs: view.getUint32(8, true), records: view.getUint32(12, true), keysLost: view.getUint32(20, true),
        thinned: view.getUint16(24, true), endedFull: view.getUint16(26, true) !== 0, versions: new TextDecoder().decode(body.subarray(28)) };
    } else if (name === "SONG") {
      try { const song = readSong(body); songs.set(song.number, song); } catch { damage.push("a song cannot be read"); }
    } else if (name === "WAVE") {
      try { const w = readWave(body); waves.set(w.number, w.wave); } catch { damage.push("a waveform cannot be read"); }
    } else if (name === "EVTS") { blocks.push(view); n += body.length >> 3; } else if (name === "DONE") complete = true;
  }
  if (!head) throw new Error("This is not a DJ Telemetry session, or its start is damaged.");
  const ms = new Uint32Array(n), v = new Uint32Array(n);
  let i = 0;
  for (const view of blocks) for (let at = 0; at + 8 <= view.byteLength; at += 8, i++) { ms[i] = view.getUint32(at, true); v[i] = view.getUint32(at + 4, true); }
  for (const [number, wave] of waves) if (songs.has(number)) songs.get(number).wave = wave;
  if (!complete) damage.push("the end is missing: the file is incomplete");
  if (n !== head.records) damage.push(`${n} of ${head.records} records were read`);
  return { ...head, complete, songs, damage, n, ms, v };
}

export const kindOf = (v) => v & 31;
export const deckOf = (v) => (v >>> 5) & 7;
export const valueOf = (v) => v >>> 8;
