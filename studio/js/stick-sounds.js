/*
 * ExtendRR Studio: sounds for the stick, for the sample pad (folder SAMPLES) and Instant Sample (sample1.wav). What the
 * player takes: source/src/mods/samples/smp_load.c and mods/lizard/lizard_wav.h. Every sound is written as the one kind that
 * needs no decoder there: WAV, 44.1 kHz, 16 bit, at most 10 seconds. Pure; the page is stick-sounds-panel.js.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { crc32 } from "./zip.js";

export const PADS = 8;
export const RATE = 44100;
export const MOST_SECONDS = 10;
/** The player shows 23 bytes of a name (SMP_NAME). */
export const NAME_BYTES = 23;
export const MAX_SOUND_BYTES = 200 * 1024 * 1024;
const FADE = 132;                                              // frames, 3 ms: the end of a sound that was cut

const encoder = new TextEncoder();
const text = (bytes, at, n) => String.fromCharCode(...bytes.subarray(at, at + n));

/** What kind of file this is by what is in it, not by its name: "WAV", "MP3", ... or "" when it is no sound Studio knows. */
export function soundKind(bytes) {
  if (bytes.length < 12) return "";
  if (text(bytes, 0, 4) === "RIFF" && text(bytes, 8, 4) === "WAVE") return "WAV";
  if (text(bytes, 0, 4) === "FORM" && /^AIF[FC]$/.test(text(bytes, 8, 4))) return "AIFF";
  if (text(bytes, 0, 4) === "fLaC") return "FLAC";
  if (text(bytes, 0, 4) === "OggS") return "OGG";
  if (text(bytes, 4, 4) === "ftyp") return "M4A";
  if (text(bytes, 0, 3) === "ID3" || (bytes[0] === 0xff && (bytes[1] & 0xe6) === 0xe2)) return "MP3";
  return "";
}

/** A name the stick and the player's screen can take: no path signs, no number in front (the pad gives it), 23 bytes. */
export function soundName(name) {
  let out = String(name ?? "").replace(/\.(?:wav|mp3|flac|aiff?|ogg|m4a)$/i, "").replace(/[\u0000-\u001f\\/:*?"<>|]/g, " ")
    .replace(/_/g, " ").replace(/^\s*\d{1,2}[ .-]+(?=\S)/, "").replace(/\s+/g, " ").trim().replace(/[. ]+$/, "");
  while (encoder.encode(out).length > NAME_BYTES) out = [...out].slice(0, -1).join("").trimEnd();
  return out || "sound";
}
/** Its file: the number of the pad in front puts it in order. */
export const soundFile = (pad, name) => `SAMPLES/${pad + 1} ${soundName(name)}.wav`;
/** Where pad 0 to 7 is. */
export const padPlace = (pad) => `Deck ${pad < 4 ? 1 : 2}, pad ${pad % 4 + 1}`;

/**
 * Samples at 44.1 kHz (one or two Float32Array, -1 to 1) as a WAV file: from `from` seconds on, 10 seconds at most.
 * Louder than full scale is turned down as a whole, not cut off.
 */
export function wavFile(channels, { from = 0 } = {}) {
  const start = Math.max(0, Math.round(from * RATE)), length = channels[0].length;
  const frames = Math.min(length - start, MOST_SECONDS * RATE), two = channels.length > 1 ? 2 : 1, cut = start + frames < length;
  if (frames < 4 * FADE) throw new Error("There is no sound at this position.");
  let peak = 0;
  for (let c = 0; c < two; c += 1) for (let i = start; i < start + frames; i += 1) peak = Math.max(peak, Math.abs(channels[c][i]));
  const gain = peak > 1 ? 1 / peak : 1, out = new Uint8Array(44 + frames * 2 * two), view = new DataView(out.buffer);
  out.set(encoder.encode("RIFF"), 0); view.setUint32(4, out.length - 8, true); out.set(encoder.encode("WAVEfmt "), 8);
  view.setUint32(16, 16, true); view.setUint16(20, 1, true); view.setUint16(22, two, true); view.setUint32(24, RATE, true);
  view.setUint32(28, RATE * 2 * two, true); view.setUint16(32, 2 * two, true); view.setUint16(34, 16, true);
  out.set(encoder.encode("data"), 36); view.setUint32(40, frames * 2 * two, true);
  for (let i = 0; i < frames; i += 1) for (let c = 0; c < two; c += 1) {
    const edge = cut ? Math.min(1, (frames - 1 - i) / FADE) : 1;
    view.setInt16(44 + (i * two + c) * 2, Math.round(channels[c][start + i] * gain * edge * 32767), true);
  }
  return out;
}

/** What the player will say about a WAV file as wavFile() makes it: "" = it can play it. The check before anything is saved. */
export function wavProblem(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  if (soundKind(bytes) !== "WAV" || text(bytes, 12, 4) !== "fmt " || text(bytes, 36, 4) !== "data") return "it is not a WAV file";
  if (view.getUint16(20, true) !== 1 || view.getUint16(34, true) !== 16) return "it is not 16 bit";
  if (view.getUint32(24, true) !== RATE) return "it is not 44.1 kHz";
  if (![1, 2].includes(view.getUint16(22, true))) return "it is neither mono nor stereo";
  if (view.getUint32(40, true) !== bytes.length - 44 || bytes.length - 44 < 4 * FADE * view.getUint16(32, true)) return "there is no sound in it";
  return bytes.length - 44 > MOST_SECONDS * RATE * view.getUint16(32, true) ? "it is longer than 10 seconds" : "";
}

/** A ZIP of [{ path, bytes }], stored as they are: every computer unpacks it into the folder. */
export function storedZip(files) {
  const local = [], central = [];
  let offset = 0;
  for (const { path, bytes } of files) {
    const name = encoder.encode(path), crc = crc32(bytes), head = new DataView(new ArrayBuffer(30)), entry = new DataView(new ArrayBuffer(46));
    for (const [view, at] of [[head, 4], [entry, 6]]) {
      view.setUint16(at, 20, true); view.setUint16(at + 2, 0x0800, true);          // names in UTF-8
      view.setUint16(at + 8, 0x21, true);                                          // 1 January 1980: no date of this computer
      view.setUint32(at + 10, crc, true); view.setUint32(at + 14, bytes.length, true); view.setUint32(at + 18, bytes.length, true); view.setUint16(at + 22, name.length, true);
    }
    head.setUint32(0, 0x04034b50, true);
    entry.setUint32(0, 0x02014b50, true); entry.setUint16(4, 20, true); entry.setUint32(42, offset, true);
    local.push(new Uint8Array(head.buffer), name, bytes);
    central.push(new Uint8Array(entry.buffer), name);
    offset += 30 + name.length + bytes.length;
  }
  const size = central.reduce((n, part) => n + part.length, 0), end = new DataView(new ArrayBuffer(22));
  end.setUint32(0, 0x06054b50, true); end.setUint16(8, files.length, true); end.setUint16(10, files.length, true);
  end.setUint32(12, size, true); end.setUint32(16, offset, true);
  const parts = [...local, ...central, new Uint8Array(end.buffer)], out = new Uint8Array(offset + size + 22);
  let at = 0;
  for (const part of parts) { out.set(part, at); at += part.length; }
  return out;
}
