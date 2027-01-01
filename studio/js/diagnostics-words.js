/*
 * ExtendRR Studio: how the player was doing, in plain words: sound, screen, processor and memory over the whole log (the worst
 * moment, not the newest line), and what a crash line says. Every row names the line it comes from; what the log does not
 * have is left out, never called good. Patterns match what the C source writes. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const TIME = /^\s*(\d+) tid=(\d+) /;
const MEM = /\bMEM player rss \d+ MB .*available about (\d+) MB/;                                             // xrr_core.c, mem_report
const CPU = /\bCPU (\d+(?:\.\d+)?) s: player .*?cpu0 busy (\d+(?:\.\d+)?) %.*?cpu1 busy (\d+(?:\.\d+)?) %/;    // xrr_cpu.c
const STOCK = /\bSCREEN_STAT (\d+) s: (\d+) frames = [\d.]+\/s, draw avg ([\d.]+) ms max ([\d.]+) ms, (\d+) over 50 ms/; // screen.c
const PLAY = /\bPROF_SCREEN (\d+) s: PLAY screen (\d+) frames, avg ([\d.]+) ms max ([\d.]+) ms/;              // prof.c
const VIEW = /\bCDJVIEW_STAT (\d+) s: (\d+) frames, (\d+) ms each \(most (\d+)\)/;                            // cdjview.c
const AUDIO = /\bPROF_AUDIO (\d+) s: \d+ writes, \d+ frames\/s, underruns (\d+), other errors (\d+)/;         // prof.c
const XRUN = /\bPROF_XRUN audio underruns so far (\d+)/;                                                      // prof.c
const FELL = new RegExp([                                                                                     // xrr_last.c, handler
  /^(?:CRASH signal (\d+ \([^)]*\)|\S+?)|(HANGS))(?:, sent)?, at (.*?) from .*?; /.source,
  /(?:CAUGHT: (.*?) is over until power off.*?|NOT CAUGHT, (.*?)); mods: (.*?); CALLS\b/.source,
].join(""));

const plural = (n, one, many = `${one}s`) => `${n.toLocaleString("en")} ${n === 1 ? one : many}`;
/** the player's own time since it was switched on: 12:31 */
export const since = (ms) => { const s = Math.floor(ms / 1000), h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, two = (n) => String(n).padStart(2, "0"); return `${h ? `${h}:${two(m)}` : m}:${two(s % 60)}`; };
const when = (entry) => { const m = TIME.exec(entry.raw); return m ? ` at ${since(Number(m[1]))}` : ""; };
/** Every match of one pattern: [{ v: numbers, entry }] */
const all = (entries, pattern) => (entries ?? []).flatMap((entry) => { const m = pattern.exec(entry.text); return m ? [{ v: m.slice(1).map(Number), entry }] : []; });
const worst = (rows, by) => rows.reduce((a, b) => (by(b) > by(a) ? b : a));
const evidence = ({ entry }) => entry;

/** 50 ms is 20 pictures a second, as many as the player's own playing screen makes. */
const SLOW_MS = 50;
/** So much of a core in use over 10 s leaves no room for a burst; so little memory left ends in trouble. */
const BUSY = 90, SCARCE_MB = 40;

/** entries: all lines of the log. -> [{ level, title, text, evidence }] in a fixed order. */
export function doingRows(entries) {
  const rows = [], add = (level, title, text, at) => rows.push({ level, title, text, evidence: evidence(at) });
  const audio = all(entries, AUDIO), xrun = all(entries, XRUN);
  if (audio.length || xrun.length) {
    const n = Math.max(audio.reduce((sum, x) => sum + x.v[1], 0), xrun.at(-1)?.v[0] ?? 0), minutes = Math.round(audio.reduce((sum, x) => sum + x.v[0], 0) / 60);
    add(n ? "warning" : "good", "Sound", n ? `The sound dropped out ${plural(n, "time")}: you may have heard a gap.` : `No gap${minutes ? ` in ${plural(minutes, "minute")}` : ""}.`, xrun.at(-1) ?? audio.at(-1));
  }
  const stock = all(entries, STOCK), play = stock.length ? [] : all(entries, PLAY), view = all(entries, VIEW).filter((x) => x.v[1]);
  if (stock.length || play.length) {
    const own = stock.length ? stock : play, frames = own.reduce((n, x) => n + x.v[1], 0), slow = stock.reduce((n, x) => n + x.v[4], 0), most = worst(own, (x) => x.v[3]);
    const average = own.reduce((n, x) => n + x.v[1] * x.v[2], 0) / Math.max(1, frames);
    add(slow > frames / 20 ? "warning" : "good", "Stock PLAY screen", `${average.toFixed(0)} ms per frame, the longest ${most.v[3].toFixed(0)} ms${when(most.entry)}.`
      + (stock.length ? slow ? ` ${plural(slow, "frame")} of ${frames.toLocaleString("en")} took more than ${SLOW_MS} ms: the waveform moves less smoothly.` : " None was slow." : ""), most);
  }
  if (view.length) {
    const frames = view.reduce((n, x) => n + x.v[1], 0), most = worst(view, (x) => x.v[3]);
    add("good", "ExtendRR screens", `${(view.reduce((n, x) => n + x.v[1] * x.v[2], 0) / frames).toFixed(0)} ms per frame, the longest ${most.v[3]} ms${when(most.entry)}.`, most);
  }
  const cpu = all(entries, CPU);
  if (cpu.length) {
    const most = worst(cpu, (x) => Math.max(x.v[1], x.v[2])), [seconds, a, b] = most.v, top = Math.max(a, b);
    add(top >= BUSY ? "warning" : "good", "Processor", `In the busiest ${Math.round(seconds)} seconds core 1 was ${Math.round(a)} % and core 2 ${Math.round(b)} % busy${when(most.entry)}.${top >= BUSY ? " This is close to the limit. Some of it may be ExtendRR work that uses only idle time. The headroom test shows how much is really free." : ""}`, most);
  }
  const memory = all(entries, MEM);
  if (memory.length) {
    const least = worst(memory, (x) => -x.v[0]);
    add(least.v[0] < SCARCE_MB ? "warning" : "good", "Memory", `Never less than ${least.v[0]} MB free to use${when(least.entry)}.`, least);
  }
  return rows;
}

/** One CRASH or HANGS line in words, or null. t: ms since power-on. */
export function readFall(entry) {
  const m = FELL.exec(entry.text); if (!m) return null;
  const [, signal, hangs, , screen, why, doing] = m, t = Number(TIME.exec(entry.raw)?.[1] ?? 0), what = doing === "nothing special" ? "" : ` ExtendRR was at: ${doing}.`;
  const kind = hangs ? "it stopped responding" : signal.replace(/^\d+ \((.*)\)$/, "$1");
  return screen
    ? { t, caught: true, level: "warning", title: `${screen} stopped`, text: `${since(t)} after power-on (${kind}). Only this screen closed. The player and the sound continued. The screen returns when you switch the player off and on.${what}`, evidence: entry }
    : { t, caught: false, level: "error", title: "The player stopped", text: `${since(t)} after power-on (${kind}). ExtendRR could not prevent it: ${why.replace(/, in .*$/, "")}.${what} Please report it with crash.txt.`, evidence: entry };
}

/**
 * What fell. log: lines of the log; note: lines of crash.txt, where each fall begins with "====" and the end of its log follows.
 * inLog: false = only crash.txt has it. That file is one for all starts and names none, so it can be from another one.
 */
export function readFalls(log, note = []) {
  const falls = [], seen = new Set();
  const own = log ?? [];
  for (const entry of [...own, ...note]) {
    const fall = readFall({ ...entry, text: entry.text.replace(/^=+ \s*\d+ tid=\d+ /, ""), raw: entry.raw.replace(/^=+ /, "") });
    if (!fall) continue;
    const key = `${fall.t} ${fall.title}`; if (seen.has(key)) continue;
    seen.add(key); falls.push({ ...fall, evidence: entry, inLog: own.includes(entry) });
  }
  return falls;
}

/**
 * What a chosen ExtendRR_LOG folder offers: files: [{ path }] -> [{ label, log, core }] of files, the ones after an evening first; crash: crash.txt or null.
 * The player's clock is wrong, so only the numbers in the names say what is newer.
 */
export function folderChoices(files) {
  const older = files.filter(({ path }) => /RRMOD[SX]_LOG\//.test(path)), rest = files.filter((file) => !older.includes(file));      // the whole stick was chosen, and both folders are on it
  if (older.length && rest.some(({ path }) => path.includes("ExtendRR_LOG/"))) {
    const now = folderChoices(rest), before = folderChoices(older);
    return { choices: [...now.choices, ...before.choices.map((x) => ({ ...x, label: `${x.label}, from ${/RRMODX_LOG/.test((x.log ?? x.core).path) ? "RRMODX_LOG" : "RRMODS_LOG"}` /* OLD_NAME */ }))], crash: now.crash ?? before.crash };
  }
  const at = ({ path }) => (/(?:ExtendRR|RRMOD[SX])_LOG\//.test(path) ? path.replace(/^.*?(?:ExtendRR|RRMOD[SX])_LOG\//, "") : path.replace(/^(?!attempt-\d+\/)[^/]*\//, "")), found = files.map((file) => ({ file, name: at(file) }));
  const numbered = (pattern) => found.flatMap(({ file, name }) => { const m = pattern.exec(name); return m ? [{ n: Number(m[1]), file }] : []; }).sort((a, b) => b.n - a.n);
  const attempts = new Map();
  for (const [kind, pattern] of [["log", /^attempt-(\d+)\/log\.txt$/], ["core", /^attempt-(\d+)\/(?:extendrr|rrmod[sx])_log\.txt$/]]) for (const { n, file } of numbered(pattern)) attempts.set(n, { ...attempts.get(n), [kind]: file });
  return {
    choices: [
      ...found.flatMap(({ file, name }) => { const m = /^log-(\d+)(?:-part(\d+))?\.txt$/.exec(name); return m ? [{ n: Number(m[1]), part: Number(m[2] ?? 1), file }] : []; })
        .sort((a, b) => b.n - a.n || b.part - a.part).map(({ n, part, file }) => ({ label: part > 1 ? `Log ${n}, part ${part}` : `Log ${n}`, log: null, core: file })),
      ...numbered(/^saved_log-(\d+)\.txt$/).map(({ n, file }) => ({ label: `Save log ${n}`, log: null, core: file })),
      ...numbered(/^auto_log-(\d+)\.txt$/).map(({ n, file }) => ({ label: `Saved automatically ${n}`, log: null, core: file })),
      ...[...attempts].sort((a, b) => b[0] - a[0]).map(([n, x]) => ({ label: `Load attempt ${n}`, log: x.log ?? null, core: x.core ?? null })),
    ],
    crash: found.find(({ name }) => name === "crash.txt")?.file ?? null,
  };
}
