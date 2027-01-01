/*
 * ExtendRR Studio, set video: the beat of a song, from the lows of the recording: its length first, then where it lies. The same way as
 * source/tools/visual_web.c (web_own_end), with the tempo of the set list as a help. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { PER_SECOND } from "./bands.js";

const MINUTE = PER_SECOND * 60;

/** bands, first and last entry of the song, its tempo as heard if it is known -> { bpm, first (seconds after `from`), sure } or null. */
export function findBeat(bands, from, to, known = 0) {
  const n = to - from; if (n < MINUTE / 4) return null;
  if (!(known >= 50 && known <= 250)) known = 0;                      // a tempo that is none would make steps without an end
  const rise = new Uint8Array(n), least = 8;
  let any = 0;
  for (let e = 3; e < n; e++) { const f = bands[3 * (from + e)] - bands[3 * (from + e - 3)]; if (f > least) { rise[e] = f; any += f; } }
  if (!any) return null;
  const a = Math.floor(n / 5), b = Math.floor((n * 4) / 5), every = 1 + Math.floor((b - a) / 20000);
  const alike = (length, beats) => {       /* rises that come again after so many beats */
    let sum = 0, count = 0;
    for (const k of beats) {
      const lag = Math.floor(length * k + 0.5); if (a + lag + 1 >= b) break;
      for (let e = a; e + lag + 1 < b; e += every) if (rise[e]) { const v = rise[e]; sum += Math.min(v, Math.max(rise[e + lag - 1], rise[e + lag], rise[e + lag + 1])); count += v; }
    }
    return count ? sum / count : 0;
  };
  const best = (low, high, step, beats, like = () => 1) => { let top = 0, at = low; for (let l = low; l <= high; l += step) { const s = alike(l, beats) * like(MINUTE / l); if (s > top) { top = s; at = l; } } return { at, top }; };
  let length = known ? MINUTE / known : best(MINUTE / 178, MINUTE / 76, 0.05, [4, 8, 16], (bpm) => (bpm > 95 && bpm < 150 ? 1.12 : 1)).at;
  const fine = best(length * (known ? 0.999 : 0.997), length * (known ? 1.001 : 1.003), length * 0.00005, [64, 128, 256, 512]);
  if (fine.top) length = fine.at;
  let phase = 0, most = 0, all = 0, places = 0;
  for (let p = 0; p < length; p++) { let s = 0; for (let e = p; e < n - 1; e += length) s += rise[Math.floor(e)]; all += s; places++; if (s > most) { most = s; phase = p; } }
  return { bpm: MINUTE / length, first: phase / PER_SECOND, sure: most > (6 * all) / places };
}
