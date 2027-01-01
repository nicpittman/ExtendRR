/*
 * ExtendRR Studio, Telemetry: what the player's log knows about a session and the session file does not: when one of our tests, a
 * practice round or a game ran, and what the player itself said. A log belongs to a session when it says that it saved that
 * file with as many records; both run on the player's own clock, so every line has its place in the session. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const LINE = /^\s*(\d+) tid=\d+ (.*)$/;
const LOADED = /^(?:extendrr|rrmod[sx]) .* loaded pid=/;                                      // xrr_core.c: the player was switched on
const BEGAN = /^TELEMETRY records, \d+ KB set aside/;                         // telemetry.c
const SAVED = /^TELEMETRY saved as (\S+\.rrt), (\d+) records/;                // telemetry.c
const COUNTED = /^TELEMETRY [\d.]+ min: (\d+) records/;                       // telemetry.c, just before a session is saved: a log saved with it ends here

/** What can run in between: from one line to another. out: the changes of song in it are not mixing, so no number counts them. */
const STRETCHES = [
  { what: "Headroom test", out: true, from: /^HEADROOM run: /, to: /^HEADROOM_RESULT |^HEADROOM stopped/ },
  { what: "Deck test", out: true, from: /^DECKTEST (?:\d decks|QUICK|LONG)[^:]*: starts/i, to: /^DECKTEST_RESULT / },
  { what: "Full check", out: true, from: /^FULLCHECK_START /, to: /^FULLCHECK_END / },
  { what: "Practice", out: true, from: /^PRACTICE on, /, to: /^PRACTICE off / },
  { what: "Demo screen", out: false, from: /^CDJVIEW_SHOWN demo/, to: /^CDJVIEW_(?:HIDDEN|OFF|SHOWN)/ },
  { what: "Game", out: false, from: /^CDJVIEW_SHOWN arcade/, to: /^CDJVIEW_(?:HIDDEN|OFF|SHOWN)/ },
];
const SAID = /^WARN the player says \d+[^:]*: (.*)$/;                         // the player's own warnings
const ROUTINE = /^(?:END|(?:BPM )?SYNC O(?:N|FF))$/;                          // it says these all evening: a song nears its end, SYNC was pressed
const FELL = /^(?:CRASH signal|HANGS).*?; (?:CAUGHT: (.*?) is over|NOT CAUGHT)/; // caught: only a screen of ours ended                                                     // xrr_last.c

/**
 * A log's text -> [{ start, saved: [{ name, records, t }], counted: [{ records, t }], stretches: [{ from, to, what, out }], said: [{ t, what }], fell: [{ t, what }], crashed }], one for each
 * time the player was switched on with telemetry. Times are the player's, in ms; start is where the session's own time is 0.
 */
export function readLog(text) {
  const runs = [];
  let run = null, open = [], last = 0;
  const close = () => { for (const s of open) run.stretches.push({ from: s.from, to: Math.max(s.from, last), what: s.what, out: s.out }); open = []; };
  for (const raw of String(text).split("\n")) {
    const m = LINE.exec(raw); if (!m) continue;
    const t = Number(m[1]), line = m[2];
    if (LOADED.test(line)) { if (run) close(); run = null; }
    if (BEGAN.test(line)) { if (run) close(); run = { start: t, saved: [], counted: [], stretches: [], said: [], fell: [], crashed: null }; runs.push(run); }
    if (run) {
      const saved = SAVED.exec(line), counted = COUNTED.exec(line), said = SAID.exec(line), fell = FELL.exec(line);
      for (const s of open.filter((x) => x.to.test(line))) { run.stretches.push({ from: s.from, to: t, what: s.what, out: s.out }); open.splice(open.indexOf(s), 1); }
      for (const s of STRETCHES) if (s.from.test(line) && !open.some((x) => x.what === s.what)) open.push({ ...s, from: t });
      if (saved) run.saved.push({ name: saved[1], records: Number(saved[2]), t });
      if (counted) run.counted.push({ records: Number(counted[1]), t });
      if (said && !ROUTINE.test(said[1].trim())) run.said.push({ t, what: said[1].trim() });
      if (fell?.[1]) run.fell.push({ t, what: fell[1] }); else if (fell) run.crashed = t;
    }
    last = t;
  }
  if (run) close();
  return runs.map((r) => ({ ...r, stretches: r.stretches.sort((a, b) => a.from - b.from) }));
}

/**
 * Every save writes the whole log once more, so a folder holds the same power-on many times over, each copy a little longer. Adds a run to
 * the list, or puts it in the place of a shorter copy of itself.
 */
export function keepRun(runs, run) {
  const count = (x) => x.saved.length + x.counted.length, same = (a, b) => a.start === b.start && ["saved", "counted"].every((key) => a[key].every((x, i) => !b[key][i] || (x.t === b[key][i].t && x.records === b[key][i].records)));
  const i = runs.findIndex((x) => same(x, run)); if (i < 0) runs.push(run); else if (count(run) > count(runs[i])) runs[i] = run;
  return runs;
}

/** The run of a log that wrote this session: the same number of records, and as long as the time between the two lines. The log that is saved with a
 * session is written first and ends just before the line that names it: then its last count of records says the same. */
export function runOf(session, runs) {
  const by = (key) => runs.find((run) => run[key].some((s) => s.records === session.n && Math.abs(s.t - run.start - session.lengthMs) < 10000));
  return by("saved") ?? by("counted") ?? null;
}

/**
 * Puts what the log knows on the session (analyse()), in the session's own time: r.log (start: where the session's 0 is on the log's
 * clock; source: { name, text() } of the log, when it is still at hand), and `during` on every change inside a test. */
export function withLog(r, run) {
  const end = r.line.end, own = (t) => t - run.start, inside = (x) => own(x.to) > 0 && own(x.from) < end;
  const stretches = run.stretches.filter(inside).map((x) => ({ ...x, from: Math.max(0, own(x.from)), to: Math.min(end, own(x.to)) }));
  const changes = r.changes.map((c) => { const by = stretches.find((x) => x.out && c.at < x.to && c.end >= x.from); return by ? { ...c, during: by.what } : c; });
  const points = (list) => list.filter((x) => own(x.t) >= 0 && own(x.t) <= end).map((x) => ({ ...x, t: own(x.t) }));
  return { ...r, changes, log: { stretches, said: points(run.said), fell: points(run.fell), crashed: run.crashed !== null, start: run.start, source: run.source ?? null } };
}
