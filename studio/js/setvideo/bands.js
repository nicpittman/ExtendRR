/*
 * ExtendRR Studio, set video: what the pictures move with: how much low, middle and high there is, 150 times a second, as the player's own
 * waveforms have it (source/tools/visual_demo.h, dm_bands, does the same in C). An hour is 1.6 MB, the sound itself is let go. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
export const PER_SECOND = 150;
const SCALE = [150, 130, 190];

export class Bands {
  /** onPart(first entry, bytes): called with every entry that is new. */
  constructor(rate) {
    const pole = (hertz) => 1 - Math.exp((-2 * Math.PI * hertz) / rate);
    this.step = rate / PER_SECOND; this.low = pole(200); this.high = pole(2400);
    this.s = new Float64Array(7); this.n = 0; this.made = 0; this.next = this.step;
  }
  /** [left, right] -> Uint8Array with three bytes for each new entry. */
  push([l, r]) {
    const out = new Uint8Array(3 * (Math.ceil(l.length / this.step) + 1)), { low, high } = this;
    let [l1, l2, h1, h2, a, b, c] = this.s, made = 0, n = this.n, next = this.next;
    for (let i = 0; i < l.length; i++) {
      const x = (l[i] + r[i]) * 0.5;
      l1 += (x - l1) * low; l2 += (l1 - l2) * low; h1 += (x - h1) * high; h2 += (h1 - h2) * high;
      const v = l2 < 0 ? -l2 : l2, m = h2 - l2, w = m < 0 ? -m : m, t = x - h2, u = t < 0 ? -t : t;
      if (v > a) a = v; if (w > b) b = w; if (u > c) c = u;
      if (++n < next) continue;
      next += this.step;
      out[made++] = Math.min(127, a * SCALE[0]); out[made++] = Math.min(127, b * SCALE[1]); out[made++] = Math.min(127, c * SCALE[2]);
      a *= 0.55; b *= 0.55; c *= 0.55;
    }
    this.s.set([l1, l2, h1, h2, a, b, c]); this.n = n; this.next = next; this.made += made / 3;
    return out.subarray(0, made);
  }
}

/** The loudest of each of `columns` equal parts, 0 to 1 of the loudest of all: [{ low, all }] as two arrays. */
export function overview(bands, columns, entries = Math.floor(bands.length / 3)) {
  const low = new Float32Array(columns), all = new Float32Array(columns);
  let most = 1;
  for (let c = 0; c < columns; c++) {
    const from = Math.floor((c * entries) / columns), to = Math.max(from + 1, Math.floor(((c + 1) * entries) / columns)), every = Math.max(1, Math.floor((to - from) / 400));
    let sumLow = 0, sum = 0, n = 0;
    for (let e = from; e < to && e < entries; e += every, n++) { sumLow += bands[3 * e]; sum += bands[3 * e] * 0.55 + bands[3 * e + 1] * 0.8 + bands[3 * e + 2] * 0.45; }
    if (n) { low[c] = sumLow / n; all[c] = sum / n; }
    most = Math.max(most, all[c]);
  }
  for (let c = 0; c < columns; c++) { low[c] /= most; all[c] /= most; }
  return { low, all };
}
