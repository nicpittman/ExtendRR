/* ExtendRR Studio: a larger stick of made-up songs, the same ones every time: for GALAXY and whatever else needs more than the sample
 * library's twelve. Titles are plain words put together; no such songs exist.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
const GENRES = [      /* tag, slowest, fastest BPM, bright and driving 0..255, of 100 songs */
  ["Tech House", 124, 129, 120, 190, 20], ["Techno (Peak Time)", 134, 142, 70, 220, 17], ["Deep House", 118, 123, 70, 90, 13], ["Drum & Bass", 172, 176, 170, 200, 11],
  ["UK Garage", 130, 135, 190, 130, 9], ["Melodic House", 120, 125, 110, 120, 9], ["Trance", 136, 141, 210, 190, 7], ["Downtempo", 88, 104, 60, 40, 6], ["Disco", 112, 122, 200, 150, 5], ["Breaks", 128, 136, 150, 160, 3]];
const A = "Silver Paper Night Glass Copper Low Electric Hidden Slow Second Velvet Concrete Northern Salt Blue Hollow Warm Distant Neon Quiet Broken Golden Static Little Heavy Open Last Early Magnetic Soft".split(" ");
const B = "Harbour Signal Garden Machine Window River Motion Letters Circuit Station Shadow Avenue Mirror Weather Engine Horizon Pattern Season Lantern Corridor Satellite Echo Ladder Orbit Current Island Thunder Compass Parade Ritual".split(" ");
const C = ["Norr", "Kaya Venn", "Oda", "The Lanes", "M. Aster", "Tilde", "Ruben Ode", "Hexa", "Marlow", "Sora Lin", "Dovetail", "Pilot Two", "Vera Kast", "Lumen", "Ostra", "Field Day", "Ivo Brandt", "Cassia", "Drei", "Parallel", "Nim", "Greta Moor", "Alder", "Kinet", "Yuma"];
const LISTS = ["Warm Up", "Peak Time", "Late and Low", "Garage Party", "Rollers", "Sunrise", "Friends' Night", "Terrace", "Opening Set", "After Hours"];

/** count songs on USB1 and a few of them on USB2, as SAMPLE_LIBRARY in library.js. */
export function madeUpLibrary(count = 600, seed = 7) {
  let r = seed;
  const pick = (n) => { r = (Math.imul(r, 1664525) + 1013904223) >>> 0; return (r >>> 8) % n; };
  const track = (id, source) => {
    let x = pick(100), k = 0; while (x >= GENRES[k][5]) x -= GENRES[k++][5];
    const [genre, lo, hi, bright, drive] = GENRES[k], clamp = (v) => Math.max(0, Math.min(255, v));
    const title = `${A[pick(A.length)]} ${B[pick(B.length)]}${pick(5) ? "" : " (Original Mix)"}`, artist = C[(k * 5 + pick(9)) % C.length];
    const bpm = pick(60) ? lo + pick((hi - lo) * 4 + 1) / 4 : 0, exportedKey = pick(40) ? `${1 + pick(12)}${pick(4) ? "A" : "B"}` : "";
    const playlists = [...(pick(3) ? [LISTS[k]] : []), ...(pick(9) ? [] : [LISTS[(k + 3) % LISTS.length]])];
    return { id, source, title, artist, bpm, exportedKey, seconds: 240 + pick(200), stems: false, playlists, genre: pick(14) ? genre : "", rating: pick(6), color: 0, year: 2015 + pick(11), plays: 0, path: `/Contents/${id}.mp3`,
      wave: { bright: clamp(bright + pick(90) - 45), drive: clamp(drive + pick(90) - 45) } };
  };
  const tracks = [];
  for (let i = 0; i < count; i += 1) tracks.push(track(1000 + i, 2));
  for (let i = 0; i < Math.min(40, count); i += 1) tracks.push(track(9000 + i, 3));
  return Object.freeze({ sources: [{ source: 2, title: "USB1 (MADE-UP SONGS)" }, { source: 3, title: "USB2 (MADE-UP SONGS)" }], playlists: LISTS, tracks });
}
