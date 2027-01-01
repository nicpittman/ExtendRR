/*
 * ExtendRR Studio, set video: what the player's session file (ExtendRR_LOG/session-N.rrt) says about a set: the songs with the moment each
 * was first heard and the one where it took over, the mixes, what both decks did, and when REC was pressed. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { setList } from "../telemetry/evening.js";
import { readLog, runOf } from "../telemetry/from-log.js";
import { analyse } from "../telemetry/mixes.js";
import { songName } from "../telemetry/numbers.js";
import { KIND, keyName, kindOf, readSession, valueOf } from "../telemetry/session-file.js";

const REC = 0x0401;                        // the key's number (source/tools/telemetry/read_session.py)

export const isSession = (bytes) => bytes.length > 4 && String.fromCharCode(...bytes.subarray(0, 4)) === "RRT1";

/** Every press of REC, in seconds of the session. */
export function recPresses(session) {
  const out = [];
  for (let i = 0; i < session.n; i++) { const v = session.v[i], x = valueOf(v); if (kindOf(v) === KIND.KEY && (x & 0xffff) === REC && (x >> 16 & 15) === 0) out.push(session.ms[i] / 1000); }
  return out;
}

/** Recordings the mod's log speaks of, in seconds of this session: [{ from, to (null = open), file }]. */
export function recordings(session, log) {
  const run = log ? runOf(session, readLog(log)) : null, out = [];
  if (!run) return out;
  for (const raw of log.split("\n")) {
    const m = /^\s*(\d+) tid=\d+ SETLIST (recording|end of) (.*?)(?:: \d+ tracks?)?\s*$/.exec(raw); if (!m) continue;
    const t = (Number(m[1]) - run.start) / 1000, file = m[3].split(/[\\/]/).at(-1);
    if (t < 0 || t > session.lengthMs / 1000 + 10) continue;
    if (m[2] === "recording") { if (out.length && out.at(-1).to === null) out.at(-1).file = file; else out.push({ from: t, to: null, file }); } else if (out.length && out.at(-1).to === null) out.at(-1).to = t;
  }
  return out;
}

/** bytes of the file, text of the log if there is one -> { kind, songs, mixes, line, presses, recordings, seconds }. Times are seconds of the session. */
export function fromSession(bytes, log = "") {
  const session = readSession(bytes), r = analyse(session), s = (ms) => ms / 1000;
  const songs = setList(r).map((x) => {
    const song = r.line.songs.get(x.song), by = r.changes.find((c) => c.to.song === x.song && Math.abs(c.at - x.t) < 1500);
    const over = !by || by.kind !== "mix" ? x.t : by.bass?.swapped ? Math.min(by.end, Math.max(by.at, by.bass.at)) : (by.at + by.end) / 2;
    return { t: s(x.t), over: s(over), title: songName(song, x.song), artist: song?.title ? song.artist : "", bpm: Math.round((x.bpm ?? 0) * 10) / 10, key: x.key || (song?.key ? keyName(song.key) : ""), deck: x.deck, song: x.song };
  });
  if (!songs.length) throw new Error("No song in this session was heard for 30 seconds or longer.");
  const mixes = r.changes.filter((c) => c.kind === "mix").map((c) => ({ from: s(c.at), to: s(c.end), a: c.from.song, b: c.to.song }));
  return { kind: "session", songs, mixes, line: r.line, presses: recPresses(session), recordings: recordings(session, log), seconds: s(r.line.end), damage: session.damage };
}

/** What the film needs of the decks, small enough to hand to a worker: names, and the steps of fader, sound and bass. */
export function deckLines(line) {
  const names = new Map([...line.songs].map(([n, song]) => [n, { title: songName(song, n), artist: song.title ? song.artist : "" }]));
  return { songs: names, decks: [1, 2].map((d) => { const k = line.decks[d]; return { loads: k.loads.map(({ from, to, song }) => ({ from, to, song })), level: k.level, hand: k.hand, bass: k.bass, play: k.play }; }) };
}
