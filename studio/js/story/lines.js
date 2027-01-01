/*
 * ExtendRR Studio, the story of a log: a log's text -> its lines, one after the other, with the time each really belongs to. Made
 * for logs of a million lines: the text stays one string, only the places of the lines are kept, and the raw line is cut out
 * when somebody wants to see it. Odd logs are normal: cut off at the end, two power-ons in one file, a time with a wrong figure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * A line is "<ms since power-on> tid=<thread> <text>" (xrr_core.c, xrr_log). The time is read under the log's lock, so it
 * never goes back while the player runs: going back by more than a second is another power-on.
 */
const PREFIX = /[ \t]*(-?\d{1,18})[ \t]+tid=-?\d+[ \t]+/y;
const BEGINS = /^(?:extendrr|rrmod[sx]) v\S+ \([^)]*\) loaded\b/;                       // xrr_core.c: the first line of the core
const BACK_MS = 1000;
/** Nobody waits longer than this between two lines; a time further ahead is only believed when the next line agrees. */
const FAR_MS = 2 * 3600 * 1000;
const OMITTED = /^#\s*studio:\s*(\d+)\s+lines?\s+omitted\s*$/i;

/**
 * createLines(text) -> { next(), raw(nr), count(), share(), runs }. next() -> { nr, t, text, run, first, odd, timed } or null.
 * nr counts from 1. t: ms, never smaller than the line before in the same run. first: a new run begins with this line.
 */
export function createLines(text) {
  const mark = text.includes("\n") ? "\n" : "\r", ends = [0];           // ends[nr] = where line nr+1 begins
  let at = text.charCodeAt(0) === 0xfeff ? 1 : 0, held = null, run = 0, before = null;
  ends[0] = at;
  function read() {
    while (at < text.length) {
      let end = text.indexOf(mark, at); const whole = end >= 0; if (!whole) end = text.length;
      const from = at; at = whole ? end + 1 : end; ends.push(at);
      PREFIX.lastIndex = from; const m = PREFIX.exec(text), fits = m && PREFIX.lastIndex <= end, body = text.slice(fits ? PREFIX.lastIndex : from, end).trim();
      if (!body) continue;
      return { nr: ends.length - 1, ms: fits ? Number(m[1]) : null, text: body, whole };
    }
    return null;
  }
  const queue = [];
  const peek = () => { let i = 0; for (; i < 40; i++) { if (i >= queue.length) { const l = read(); if (!l) return null; queue.push(l); } if (queue[i].ms !== null) return queue[i].ms; } return null; };
  const agrees = (ms, with_) => ms >= with_ - BACK_MS && ms <= with_ + FAR_MS;
  function next() {
    const line = queue.shift() ?? read(); if (!line) return null;
    const { nr, ms, whole } = line, begins = BEGINS.test(line.text);
    let t = before ?? 0, first = false, odd = false;
    if (ms !== null) {
      if (before === null || begins) { first = begins || run === 0; t = Math.max(0, ms); }
      else if (agrees(ms, before)) t = Math.max(before, ms);
      else {
        const after = peek();
        if (after !== null && agrees(after, before) && !agrees(after, ms)) odd = true;      // one wrong figure: the next line goes on as before
        else if (ms < before && after === null) odd = true;                                // the last line of all: no reason to begin again
        else if (ms < before) { first = true; t = Math.max(0, ms); }
        else t = ms;
      }
      before = t;
    }
    if (first || run === 0) { run++; first = true; }
    held = { nr, t, text: line.text, run, first, begins, odd, timed: ms !== null, whole, omitted: ms === null ? Number(OMITTED.exec(line.text)?.[1] ?? 0) : 0 };
    return held;
  }
  return {
    next,
    /** The exact line as it stands in the file. */
    raw: (nr) => text.slice(ends[nr - 1], ends[nr] ?? text.length).replace(/[\r\n]+$/, ""),
    count: () => ends.length - 1,
    /** How much of the text is read: 0 to 1. */
    share: () => (text.length ? at / text.length : 1),
  };
}
