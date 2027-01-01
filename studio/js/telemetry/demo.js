/*
 * ExtendRR Studio, Telemetry: twelve made-up evenings, so that the page can be tried without a file. The page says so.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { KNOB } from "./session-file.js";
import { MadeUpSession, random } from "./made-up.js";
import { madeUpPractice } from "./practice.js";

const DATES = ["2026-10-03", "2026-10-10", "2026-10-18", "2026-10-24", "2026-11-01", "2026-11-07", "2026-11-15", "2026-11-22", "2026-11-28", "2026-12-04", "2026-12-06", "2026-12-12"];

/* Names nobody has: long ones, short ones and letters from elsewhere, as on a real stick. */
const FIRST = ["Paper", "Low", "Glass", "Slow", "Copper", "Second", "Hollow", "Quiet", "Salt", "Lantern", "Borrowed", "North", "Velvet", "Tin", "Ålesund", "Último"], LAST = ["Harbour", "Weather", "Orchard", "Signal", "Staircase", "Tide", "Engine", "Meadow", "Window", "Ferry", "Ütopie", "Letters", "Garden", "Satellites", "Kvöld"];
const AFTER = ["", "", "", "", " (Extended Mix)", " (Dub)", "", " (Made-Up Remix)", ""], WHO = ["Halden Row", "Mirelle Okt", "The Tin Ferry", "Ida Sorrel", "Quarter Past Blue", "Nobody", "Øystre Kai", "Pavel Lindgarn"];
const LONG = "The Night We Took the Wrong Bus Home and Danced in the Station until Morning (Twelve Inch Version)";
const PLANS = [[[0, 1], [64, 2], [128, 6], [192, 3], [256, 4], [320, 2], [384, 6], [512, 3], [576, 7]], [[0, 1], [64, 4], [128, 2], [160, 6], [256, 3], [320, 2], [352, 6], [480, 6], [576, 7]], [[0, 1], [32, 1], [64, 2], [128, 6], [256, 3], [384, 6], [512, 4], [576, 7]]];
const WAVES_FROM = 8;                      // the last evenings have the small waveforms, the ones before are from a player without them

export function demoSessions() {
  const rnd = random(20261212), int = (a, b) => a + Math.floor(rnd() * (b - a + 1)), some = () => (rnd() + rnd() + rnd() - 1.5) / 0.5;
  const tick = (t) => Math.ceil(t / 50) * 50;      // the made-up player moves in steps of 50 ms
  const pick = (list) => { let r = rnd() * list.reduce((n, x) => n + x[1], 0); for (const [v, w] of list) if ((r -= w) < 0) return v; return list[0][0]; };
  /* a shelf of 60 songs: phrases of 32 beats or so, a few without phrases or key */
  const shelf = Array.from({ length: 60 }, (_, i) => {
    const bpm = 121 + Math.round(rnd() * 14) / 2, plan = PLANS[i % 7 < 4 ? 0 : i % 7 < 6 ? 1 : 2];
    return { title: i === 22 ? LONG : i === 40 ? "夜のフェリー" : `${FIRST[(i * 7) % FIRST.length]} ${LAST[(i * 4 + (i >> 4)) % LAST.length]}${AFTER[i % AFTER.length]}`, artist: WHO[(i * 5) % WHO.length], file: `${i + 1}.mp3`, bpm, key: rnd() < 0.96 ? int(1, 24) : 0, lengthMs: Math.round(((640 + (i * 37) % 90) * 60000) / bpm), phrases: rnd() < 0.85 ? plan : [] };
  });
  const favourites = [[30, 7], [11, 46], [4, 21]];
  return DATES.map((date, e) => {
    const more = random(77 + e * 31);      // its own dice: SYNC, jumps, loops and songs that were only listened to
    const s = new MadeUpSession({ id: 0x5e550000 + e }), evening = some() * 3, songs = int(12, 21), nr = new Map();
    const song = (i) => { if (!nr.has(i)) nr.set(i, s.song({ ...shelf[i], wave: e >= WAVES_FROM })); return nr.get(i); };
    const nearby = (i) => { let best = int(0, 59); for (let k = 0; k < 9; k++) { const j = int(0, 59), a = shelf[i].key, b = shelf[j].key; if (j !== i && a && b && a > 12 === b > 12 && Math.min(Math.abs(a - b), 12 - Math.abs(a - b)) < 2) best = j; } return best === i ? (i + 1) % 60 : best; };
    let i = int(0, 59), d = 1, rate = 0, since = 2000, from = 0;      // the song that plays: at `since` it was at the place `from`, and it runs at `rate`
    s.load(500, 1, song(i)).fader(500, 1, 1).play(since, 1, 0);
    for (let k = 1; k < songs; k++) {
      const pair = favourites.find((f) => f[0] === i), j = pair && rnd() < 0.7 ? pair[1] : rnd() < 0.1 ? pick(favourites.map((f) => [f[0], 1])) : nearby(i);
      if (j === i) continue;
      const next = 3 - d, own = 60000 / shelf[i].bpm, beat = own / (1 + rate), when = (n) => since + (n * own - from) / (1 + rate), fresh = (shelf[i].bpm * (1 + rate)) / shelf[j].bpm - 1;
      const start = pick([[576, 9], [512, 5], [384, 3.4], [256, 1.6], [320, 0.8], [192, 0.4]]), by = Math.max(2, 11 + evening + some() * 5) * (rnd() < 0.5 ? 1 : -1), sync = more() < 0.32, apart = sync ? Math.sign(by) * (1 + more() * 2) : by;
      if (start >= 384 && more() < 0.3) {  // a hot cue over 64 beats in the middle
        const t = tick(when(256)), was = from + (t - since) * (1 + rate);
        if (t > since + 60000) { s.key(t, d, 0x4117).jump(t, d, was + 64 * own); from += 64 * own; }
      }
      const at = tick(when(start));
      if (more() < 0.14) { const other = (j + 17) % 60; s.load(at - 100000, next, song(other)).fader(at - 101000, next, 0).play(at - 96000, next, 64 * (60000 / shelf[other].bpm)).stop(at - 70000, next); }      // listened to, and not taken
      if (rnd() < 0.14) {                  // a cut
        s.load(at - 30000, next, song(j)).rate(at - 29000, next, fresh * 100).low(at - 29000, next, 0.5).fader(at - 100, next, 1).play(at, next, 0).fader(at + beat, d, 0).stop(at + beat * 2, d);
        since = at; from = 0; rate = fresh;
      } else {
        const beats = Math.max(12, pick([[32, 3], [48, 1.2], [64, 5], [96, 2], [128, 0.8]]) + Math.round(some() * 3)), over = beats * beat, swap = at + Math.round((beats * 0.5) / 8) * 8 * beat, turn = pick([[0.6, 4], [2, 2], [8, 1]]) * beat, exact = when(start - (more() < 0.75 ? 32 : 16)), first = tick(exact), late = (first - exact) * (1 + fresh);
        const drift = some() * (sync ? 0 : 0.0002), real = fresh + drift, nudges = sync ? 0 : int(0, 2);
        s.load(at - 40000, next, song(j)).rate(at - 39000, next, real * 100).low(at - 38000, next, 0).play(first, next, late + Math.max(0, apart));
        if (sync) { s.sync(at - 36000, next, true); if (more() < 0.6) s.sync(at + over * (0.5 + more() * 0.8), next, false); }
        if (more() < 0.2) s.loop(tick(at + over * 0.55), d, Math.round(8 * own)).loop(tick(at + over * 0.8), d, 0);
        if (apart < 0) s.jog(first + 500, next, apart);      // a hand lets it go a little early or late
        s.fader(at, next, 0.5, 4 * beat).fader(at + 8 * beat, next, 1, 6 * beat);
        if (rnd() < 0.85) s.low(swap, d, 0, turn).low(swap, next, 0.5, turn); else s.low(at + 2 * beat, next, 0.5, 2000);
        from = late + apart; since = first; rate = real;
        for (let n = 0; n < nudges; n++) { const t = at + ((n + 0.3 + 0.5 * rnd()) / nudges) * over, by = -apart * (n ? 0.3 : 0.6) - drift * (t - first); s.jog(t, next, by); from += by; }
        if (rnd() < 0.3) s.turn(at + over * 0.6, d, KNOB.COLOR, 0.2 + 0.3 * rnd(), over * 0.2).turn(at + over + 9000, d, KNOB.COLOR, 0.5);
        s.fader(at + over - 6 * beat, d, 0.5, 3 * beat).fader(at + over - 3 * beat, d, 0, 3.4 * beat).stop(at + over + 8 * beat, d);
        if (rnd() < 0.6) { const t = tick(at + over + 20 * beat), back = rate * 0.4; from += (t - since) * (1 + rate); since = t; rate = back; s.rate(t, next, back * 100); }      // part of the way back to the song's own tempo
      }
      d = next; i = j;
    }
    const end = Math.round(since + 200000);
    const name = `session-${e + 3}.rrt`, bytes = s.run(end).bytes();
    return { name, date, bytes, log: e === DATES.length - 1 ? demoLog(name, end, s.records.length) : null };
  });
}
/** The log that goes with the last evening: a game before the first mix, our headroom test, and one word of the player. */
function demoLog(name, end, records) {
  const min = 60000, on = 41000, lines = [[-1000, "extendrr v0 (made up) loaded pid=1 is_msg_thread=0"], [0, "TELEMETRY records, 3213 KB set aside; Save in the menu writes it to the stick"],
    [0.4 * min, "CDJVIEW_SHOWN arcade"], [2.6 * min, "CDJVIEW_HIDDEN the other picture takes its place; shown 1 times so far"],
    [21 * min, "HEADROOM run: All mods on"], [26 * min, "HEADROOM_RESULT left at the busiest second: cpu0 31 % (Stock), cpu1 24 % (CDJ View); memory 61 MB left (20 MB free, the rest is file cache); dropouts 0"],
    ...madeUpPractice(end - 170000),
    [34 * min, "WARN the player says 1 on deck 2: THIS TRACK HAS NO BEAT GRID"], [end + 400, `TELEMETRY saved as ${name}, ${records} records, 30 KB`]].sort((a, b) => a[0] - b[0]);
  return lines.map(([t, line]) => `${Math.round(on + t)} tid=1 ${line}`).join("\n");
}
