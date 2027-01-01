/*
 * ExtendRR Studio: the player's own tests in extendrr_log.txt: Full check, the
 * headroom test, the test of decks 3 and 4, and the keys that watch mode saw.
 * Each reader returns the newest result with the line it came from, in plain
 * words; a test that was not run is absent, never "good". Every pattern matches
 * a format the C source writes. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { proof } from "./diagnostics-lines.js";
import { profileRows, readProfile, readSavings, savingsRows } from "./diagnostics-profile.js";

const CHECK_START = /^FULLCHECK_START (?:ExtendRR|RRMODS) (.+?), All mods on$/ /* OLD_NAME */;                                        // fullcheck.c, begin
const CHECK_RESULT = /^FULLCHECK_RESULT ([^:]+): (GOOD|LOOK AT THIS|NOT TESTED)\. (.*)$/;                 // fullcheck.c, say
const CHECK_END = /^FULLCHECK_END ([^:]+(?:: [^:]+)?): (\d+) good, (\d+) to look at, (\d+) not tested$/;  // fullcheck.c, count
const CHECK_OPEN = /^FULLCHECK_KEYS_OPEN (\d+) skipped, (\d+) not reached: (.*)$/;                        // fullcheck.c, keys_done
const CHECK_SEEN = /^FULLCHECK_SEEN ([^,]+), numbers not seen before on a player \(key\/channel\/op\): (.*)$/; // fc_keys.c, fk_log
const CHECK_NEW = /^FULLCHECK_NEW a key nobody knows: id=(0x[0-9a-f]+) ch=(\d+) op=(\d+)$/;               // fc_keys.c, fk_log
const HEADROOM = new RegExp([                                                                             // headroom.c, screen
  /^HEADROOM_RESULT left at the busiest second: cpu0 (\d+) % \((.*?)\), cpu1 (\d+) % \((.*?)\); /.source,
  /memory (\d+) MB left \((\d+) MB free, the rest is file cache\); dropouts (-?\d+)$/.source,
].join(""));
const DECKS = /^DECKTEST_RESULT (3|4) DECKS(?:, LONG)?: (YES|ONLY JUST|NO|NOT KNOWN)\. ?(.*)$/;             // dt_log.c, dt_log_results
const KEY = /^OBS_KEY id=(0x[0-9a-f]+) ch=(\d+) op=(\d+)\b/;                                              // observe.c

/** What each word of a result asks for: a level as in "Lines to check", or "good". */
const LEVEL = { GOOD: "good", "LOOK AT THIS": "warning", "NOT TESTED": "note", YES: "good", "ONLY JUST": "warning", NO: "warning", "NOT KNOWN": "note" };
/** Under this much of a core left in the busiest second, a big screen has no room (source/src/mods/fullcheck/fullcheck.c). */
const TIGHT_PERCENT = 10;

/** The newest Full check: { build, end, rows: [{ name, word, level, text, evidence }], open, seen, unknown, evidence }, or null. */
function fullCheck(entries) {
  let check = null;
  for (const entry of entries) {
    const s = entry.text;
    const start = CHECK_START.exec(s);
    if (start) { check = { build: start[1], end: null, rows: [], open: null, seen: [], unknown: [], evidence: proof(entry) }; continue; }
    if (!check) continue;
    const row = CHECK_RESULT.exec(s);
    const end = CHECK_END.exec(s);
    const open = CHECK_OPEN.exec(s);
    const seen = CHECK_SEEN.exec(s);
    const unknown = CHECK_NEW.exec(s);
    if (row) {
      const item = { name: row[1], word: row[2], level: LEVEL[row[2]], text: row[3], evidence: proof(entry) };
      const at = check.rows.findIndex(({ name }) => name === item.name);
      if (at < 0) check.rows.push(item); else check.rows[at] = item; // a part is said once more when it was cut short
    }
    if (end) Object.assign(check, { end: end[1], good: +end[2], look: +end[3], untested: +end[4], evidence: proof(entry) });
    if (open) check.open = { skipped: +open[1], notReached: +open[2], keys: open[3], evidence: proof(entry) };
    if (seen) check.seen.push({ page: seen[1], keys: seen[2], evidence: proof(entry) });
    if (unknown) check.unknown.push({ id: unknown[1], channel: +unknown[2], op: +unknown[3], evidence: proof(entry) });
  }
  return check;
}

function headroom(entries) {
  let result = null;
  for (const entry of entries) {
    const m = HEADROOM.exec(entry.text);
    if (!m) continue;
    const cores = [{ core: 0, leftPercent: +m[1], screen: m[2] }, { core: 1, leftPercent: +m[3], screen: m[4] }];
    const dropouts = +m[7] < 0 ? null : +m[7]; // null: the audio writes could not be counted
    result = { cores, memoryLeftMB: +m[5], memoryFreeMB: +m[6], dropouts, level: dropouts || cores.some((c) => c.leftPercent < TIGHT_PERCENT) ? "warning" : "good", evidence: proof(entry) };
  }
  return result;
}

function moreDecks(entries) {
  const result = {};
  for (const entry of entries) {
    const m = DECKS.exec(entry.text);
    if (m) result[m[1]] = { decks: +m[1], answer: m[2], level: LEVEL[m[2]], text: m[3], evidence: proof(entry) };
  }
  return Object.values(result);
}

/** Keys that watch mode saw: each number with its channel once, and how often it came. */
function watchedKeys(entries) {
  const seen = new Map();
  let last = null;
  for (const entry of entries) {
    const m = KEY.exec(entry.text);
    if (!m) continue;
    const name = `${m[1]}/${m[2]}`;
    seen.set(name, { id: m[1], channel: +m[2], count: (seen.get(name)?.count ?? 0) + 1 });
    last = entry;
  }
  return last ? { keys: [...seen.values()], evidence: proof(last) } : null;
}

const SMALL = /^TESTS_RESULT (Stick speed|Screen speed|Sound path|Lights|Controls): (OK|LOOK AT THIS|not tested)\. (.*)$/;      // tests.c, xrr_tests_said
/** The small tests of Tools > Tests: the newest result of each. */
function smallTests(entries) {
  const result = new Map();
  for (const entry of entries) {
    const m = SMALL.exec(entry.text);
    if (m) result.set(m[1], { name: m[1], level: { OK: "good", "LOOK AT THIS": "warning", "not tested": "note" }[m[2]], text: `${m[2][0].toUpperCase()}${m[2].slice(1)}. ${m[3]}`, evidence: proof(entry) });
  }
  return [...result.values()];
}

export const readTests = (entries) => ({
  fullCheck: fullCheck(entries), headroom: headroom(entries), moreDecks: moreDecks(entries), watchedKeys: watchedKeys(entries), profile: readProfile(entries), savings: readSavings(entries), small: smallTests(entries),
});

const plural = (n, word) => `${n} ${word}${n === 1 ? "" : "s"}`;

/**
 * The tests as rows for the page and the report: { level, title, text, evidence }.
 * Empty when no test was run.
 */
export function testRows(tests) {
  const rows = [];
  const { fullCheck: check, headroom: room, moreDecks: decks, watchedKeys: watched } = tests;
  if (check) {
    const whole = check.end !== null;
    rows.push({
      level: !whole ? "note" : check.look ? "warning" : check.untested ? "note" : "good", title: "Full check", evidence: check.evidence,
      text: whole ? `${check.end}: ${check.good} good, ${check.look} to check, ${check.untested} not tested.` : "It started, but its end is not in this log.",
    });
    for (const row of check.rows) rows.push({ level: row.level, title: `Full check, ${row.name}`, text: `${row.word}. ${row.text}`, evidence: row.evidence });
    if (check.open) rows.push({ level: "note", title: "Buttons without a response", text: `${check.open.skipped} skipped, ${check.open.notReached} not reached: ${check.open.keys}`, evidence: check.open.evidence });
    for (const { page, keys, evidence } of check.seen) rows.push({ level: "note", title: `New button numbers, ${page}`, text: `Not seen before on a player: ${keys}`, evidence });
    if (check.unknown.length) {
      rows.push({ level: "note", title: "Unknown buttons", text: check.unknown.map(({ id, channel, op }) => `${id} channel ${channel} op ${op}`).join(", "), evidence: check.unknown.at(-1).evidence });
    }
  }
  if (room) {
    const cores = room.cores.map(({ core, leftPercent, screen }) => `core ${core + 1} had ${leftPercent} % left (${screen})`).join(", ");
    const sound = room.dropouts === null ? "dropouts were not counted" : room.dropouts ? plural(room.dropouts, "dropout") : "no dropouts";
    rows.push({ level: room.level, title: "Headroom test", text: `In the busiest second ${cores}; ${room.memoryLeftMB} MB of memory left; ${sound}.`, evidence: room.evidence });
  }
  for (const { decks: n, answer, level, text, evidence } of decks) rows.push({ level, title: `Test of ${n} decks`, text: `${answer}.${text ? ` ${text}` : ""}`, evidence });
  for (const { name, level, text, evidence } of tests.small ?? []) rows.push({ level, title: name, text, evidence });
  rows.push(...profileRows(tests.profile ?? null));
  rows.push(...savingsRows(tests.savings ?? null));
  if (watched) {
    rows.push({
      level: "note", title: "Buttons in watch mode", evidence: watched.evidence,
      text: `${plural(watched.keys.length, "different key")}: ${watched.keys.map(({ id, channel, count }) => `${id} channel ${channel} (${count})`).join(", ")}`,
    });
  }
  return rows;
}
