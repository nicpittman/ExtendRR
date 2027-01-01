/*
 * ExtendRR Studio, set video: cuts an MP3 file into its frames, piece by piece. The browser's own decoder turns them into sound. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const RATES = [44100, 48000, 32000];
const KBITS = [
  [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320],            // MPEG 1, layer 3
  [0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160],                // MPEG 2 and 2.5
];

/** The four bytes at `at` -> { bytes, samples, rate, channels, kbits }, or null when no frame begins there. */
export function frameAt(b, at) {
  if (at + 4 > b.length || b[at] !== 0xff || (b[at + 1] & 0xe0) !== 0xe0) return null;
  const version = (b[at + 1] >> 3) & 3, layer = (b[at + 1] >> 1) & 3, speed = b[at + 2] >> 4, rate = (b[at + 2] >> 2) & 3;
  if (version === 1 || layer !== 1 || speed === 0 || speed === 15 || rate === 3) return null;
  const old = version !== 3, hertz = RATES[rate] >> (version === 3 ? 0 : version === 2 ? 1 : 2), kbits = KBITS[old ? 1 : 0][speed];
  return { bytes: Math.floor(((old ? 72 : 144) * kbits * 1000) / hertz) + ((b[at + 2] >> 1) & 1), samples: old ? 576 : 1152, rate: hertz, channels: b[at + 3] >> 6 === 3 ? 1 : 2, kbits };
}

/** The first frame of many files holds no sound but facts: Xing, Info or VBRI -> how many frames follow (0 = it does not say), or -1. */
export function factsIn(b, at, frame) {
  const old = frame.samples === 576, tag = at + 4 + (old ? (frame.channels === 1 ? 9 : 17) : frame.channels === 1 ? 17 : 32), word = (p) => ((b[p] << 24) | (b[p + 1] << 16) | (b[p + 2] << 8) | b[p + 3]) >>> 0;
  const says = (p, text) => p + 4 <= b.length && [...text].every((x, i) => b[p + i] === x.charCodeAt(0));
  if (says(tag, "Xing") || says(tag, "Info")) return word(tag + 4) & 1 ? word(tag + 8) : 0;
  if (says(at + 36, "VBRI")) return word(at + 36 + 14);
  return -1;
}

/** How many bytes of tags stand in front of the sound. */
export const tagBytes = (b) => (b.length >= 10 && b[0] === 0x49 && b[1] === 0x44 && b[2] === 0x33 ? 10 + ((b[6] << 21) | (b[7] << 14) | (b[8] << 7) | b[9]) + (b[5] & 16 ? 10 : 0) : 0);

/**
 * push(piece of the file) -> the frames that are whole now: [{ at (byte in the file), data, samples }]. `from`: where in the file the first piece
 * begins. first: the first frame's facts, total: how many frames the file says it has. Bytes that are no frame are left out.
 */
export class Mp3Frames {
  constructor(from = 0) { this.left = new Uint8Array(0); this.at = from; this.first = null; this.total = 0; this.locked = false; }
  push(piece, last = false) {
    const b = new Uint8Array(this.left.length + piece.length), out = [];
    b.set(this.left); b.set(piece, this.left.length);
    let p = 0;
    for (;;) {
      const f = frameAt(b, p);
      if (f && (!this.first || f.rate === this.first.rate)) {
        const end = p + f.bytes;
        if (end + 4 > b.length && !(last && end <= b.length)) { if (last) break; if (b.length - p < 8192) break; }
        else if (this.locked || end === b.length || frameAt(b, end)) {        /* to begin with, two have to follow each other */
          const facts = this.first ? -1 : factsIn(b, p, f);
          if (facts >= 0) this.total = facts; else out.push({ at: this.at + p, data: b.slice(p, end), samples: f.samples });
          this.first ??= f; this.locked = true; p = end;
          continue;
        }
      }
      if (p + 4 > b.length) break;
      this.locked = false; p += 1;
      while (p < b.length && b[p] !== 0xff) p += 1;
    }
    this.left = b.slice(p); this.at += p;
    return out;
  }
}
