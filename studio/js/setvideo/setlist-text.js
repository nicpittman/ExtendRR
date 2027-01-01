/*
 * ExtendRR Studio, set video: a list of songs in any of the forms people have it in -> songs with their times. Known: lines with a time
 * ("00:00 Artist - Title", also with the time at the end), what the mod writes beside a recording (REC001.txt) and into its log,
 * cue sheets, tables with headings (rekordbox, Serato and others) and plain lines without a time. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * A song: { t (seconds into the recording, null = the list does not say), title, artist, bpm (0 = not known), key ("" = not known), length? }
 */
const TIME = String.raw`(?:\d{1,2}:)?\d{1,3}:[0-5]\d(?:[.,]\d+)?`;
const FRONT = new RegExp(String.raw`^[\[(]?(${TIME})[\])]?(?:\s*(?:-|\u2013|to)\s*[\[(]?${TIME}[\])]?)?\s*[-\u2013\u2014:|.]?\s+(.+)$`);
const BACK = new RegExp(String.raw`^(.+?)\s*[-\u2013\u2014|@]?\s+[\[(]?(${TIME})[\])]?$`);
const NUMBER = /^#?\d{1,3}(?:[.)\]]|\s*[-|])\s+/;

/** "1:02:03", "62:03" or "3:20.5" -> seconds, or null. */
export function seconds(text) {
  if (!new RegExp(`^${TIME}$`).test(String(text).trim())) return null;
  return String(text).trim().replace(",", ".").split(":").reduce((sum, part) => sum * 60 + Number(part), 0);
}
const clean = (text) => String(text ?? "").replace(/[\u0000-\u001f\u007f]+/g, " ").replace(/\s+/g, " ").trim().slice(0, 200);
const tempo = (text) => { const v = Number(String(text ?? "").replace(",", ".")); return v >= 30 && v <= 400 ? v : 0; };
const keyText = (text) => { const k = clean(text); return /^(?:\d{1,2}[ABdm]|[A-G](?:#|b|\u266f|\u266d)?\s?(?:m|min|maj|minor|major)?)$/i.test(k) ? k : ""; };

/** "Artist - Title [125.5 BPM, 9A]" -> its parts. Without a dash all of it is the title. */
export function splitName(text) {
  let line = clean(text), bpm = 0, key = "";
  const more = /\s*[[(]([^\])]*)[\])]$/.exec(line);
  if (more) {
    const parts = more[1].split(/[,|]/).map((x) => x.trim()), speed = parts.map((x) => /^([\d.]+)\s*bpm$/i.exec(x)?.[1]).find(Boolean), tone = parts.map(keyText).find(Boolean);
    if (parts.every((x) => /bpm$/i.test(x) || keyText(x))) { bpm = tempo(speed); key = tone ?? ""; line = line.slice(0, more.index); }
  }
  const dash = /\s+[-\u2013\u2014]\s+/.exec(line);
  return { artist: dash ? line.slice(0, dash.index).trim() : "", title: dash ? line.slice(dash.index + dash[0].length).trim() : line, bpm, key };
}

function fromCue(text) {
  const out = { kind: "cue sheet", songs: [], name: "", dj: "", left: 0 };
  let song = null;
  for (const raw of text.split(/\r?\n/)) {
    const m = /^\s*(TRACK|TITLE|PERFORMER|INDEX)\s+(.*)$/i.exec(raw); if (!m) continue;
    const what = m[1].toUpperCase(), value = clean(/^"(.*)"\s*$/.exec(m[2].trim())?.[1] ?? m[2]);
    if (what === "TRACK") { song = { t: null, title: "", artist: "", bpm: 0, key: "" }; out.songs.push(song); }
    else if (what === "TITLE") { if (song) song.title = value; else out.name = value; }
    else if (what === "PERFORMER") { if (song) song.artist = value; else out.dj = value; }
    else { const at = /^01\s+(\d+):(\d+):(\d+)$/.exec(value); if (song && at) song.t = Number(at[1]) * 60 + Number(at[2]) + Number(at[3]) / 75; }
  }
  return out;
}

function cells(line, by) {
  if (by === "\t") return line.split("\t").map(clean);
  const out = []; let cell = "", quoted = false;
  for (let i = 0; i < line.length; i++) {
    const c = line[i];
    if (c === '"') { if (quoted && line[i + 1] === '"') { cell += c; i++; } else quoted = !quoted; } else if (c === by && !quoted) { out.push(clean(cell)); cell = ""; } else cell += c;
  }
  return [...out, clean(cell)];
}
const HEADS = { title: /^(?:track title|title|name|song|track)$/i, artist: /^(?:artist|performer)$/i, bpm: /^(?:bpm|tempo)$/i, key: /^key$/i, t: /^(?:start|start ?time|position|at)$/i, length: /^(?:time|length|duration|playtime)$/i };
function fromTable(lines) {
  const by = lines[0].includes("\t") ? "\t" : lines[0].includes(";") ? ";" : ",", heads = cells(lines[0], by), where = {};
  for (const [what, words] of Object.entries(HEADS)) where[what] = heads.findIndex((x) => words.test(x));
  if (where.title < 0 || heads.length < 2) return null;
  const songs = [], cell = (row, what) => (where[what] < 0 ? "" : row[where[what]] ?? "");
  for (const line of lines.slice(1)) {
    const row = cells(line, by); if (!cell(row, "title")) continue;
    songs.push({ t: seconds(cell(row, "t")), title: cell(row, "title"), artist: cell(row, "artist"), bpm: tempo(cell(row, "bpm")), key: keyText(cell(row, "key")), length: seconds(cell(row, "length")) ?? 0 });
  }
  const first = songs.find((s) => s.t !== null)?.t;                 /* Serato writes the time of day: the first song is the beginning */
  if (first > 3 * 3600) for (const s of songs) if (s.t !== null) s.t = s.t >= first ? s.t - first : s.t + 86400 - first;
  return { kind: "table", songs, name: "", dj: "", left: 0 };
}

/** The mod's log: every recording it speaks of -> [{ file, songs }]. */
export function recordingsInLog(text) {
  const out = []; let open = [];
  for (const raw of String(text).split("\n")) {
    const m = /^\s*(?:\d+ tid=\d+ )?SETLIST (.*)$/.exec(raw.trimEnd()); if (!m) continue;
    const end = /^end of (.*): \d+ tracks?$/.exec(m[1]), line = FRONT.exec(m[1]);
    if (/^recording /.test(m[1])) open = [];
    else if (end) { if (open.length) out.push({ file: end[1].split(/[\\/]/).at(-1), songs: open }); open = []; } else if (line && !/^~[0-9a-f]{6}(?: \[|$)/.test(line[2])) open.push({ t: seconds(line[1]), ...splitName(line[2]) });      /* ~a1b2c3: the player left the names out (core/logname.c) */
  }
  return out;
}

function fromLines(lines) {
  const timed = [], plain = [];
  for (const raw of lines) {
    const line = raw.trim(), bare = line.replace(NUMBER, ""), m = FRONT.exec(line) ?? FRONT.exec(bare), end = m ? null : BACK.exec(bare);
    if (m) timed.push({ t: seconds(m[1]), ...splitName(m[2]) });
    else if (end && !/^.*\.(?:wav|mp3)\b/i.test(line)) timed.push({ t: seconds(end[2]), ...splitName(end[1]) });
    else plain.push(bare);
  }
  if (timed.length) return { kind: "list with times", songs: timed, name: "", dj: "", left: plain.length };
  return { kind: "list without times", songs: plain.map((x) => ({ t: null, ...splitName(x) })), name: "", dj: "", left: 0 };
}

/** Bytes of a text file -> text: UTF-8, or UTF-16 as rekordbox writes it. */
export function textOf(bytes) {
  const code = bytes[0] === 0xff && bytes[1] === 0xfe ? "utf-16le" : bytes[0] === 0xfe && bytes[1] === 0xff ? "utf-16be" : "utf-8";
  return new TextDecoder(code).decode(bytes);
}

/**
 * text -> { kind, songs, name, dj, left (lines without a time that were left out) }. recording: the name of the sound file, to find the right
 * one in a log that has several. Throws a sentence for people when there are no songs in it.
 */
export function readList(text, recording = "") {
  const plain = String(text).replace(/^\ufeff/, ""), lines = plain.split(/\r?\n/).filter((x) => x.trim());
  let found = null;
  if (/^\s*TRACK\s+\d+\s+AUDIO/im.test(plain)) found = fromCue(plain);
  else if (/^\s*(?:\d+ tid=\d+ )SETLIST /m.test(plain) || / tid=\d+ /.test(lines[0] ?? "")) {
    const all = recordingsInLog(plain), one = all.findLast((x) => x.file.toLowerCase() === recording.toLowerCase()) ?? all.at(-1);
    if (!one) throw new Error("This log has no song names for the recording. Choose the session file (session-N.rrt) from the same folder.");
    found = { kind: `log, ${one.file}`, songs: one.songs, name: "", dj: "", left: 0 };
  } else if (lines.length) found = (/[\t;,]/.test(lines[0]) && fromTable(lines)) || fromLines(lines);
  if (!found?.songs.length) throw new Error("No songs were found in this text. Write one line for each song: 00:00 Artist - Title");
  if (found.songs.length > 500) throw new Error("There are more than 500 lines in this text. Is it a set list?");
  if (found.songs.every((s) => s.t !== null)) found.songs.sort((a, b) => a.t - b.t);
  return found;
}

/** Songs without a time get one, evenly between those that have one, longer songs more. length: of the recording in seconds. Changes nothing in `songs`. */
export function spread(songs, length) {
  const out = songs.map((s) => ({ ...s, guessed: s.t === null }));
  if (out.length && out[0].t === null) out[0].t = 0;
  for (let a = 0; a < out.length;) {
    let b = a + 1;
    while (b < out.length && out[b].t === null) b++;
    const from = out[a].t, to = b < out.length ? out[b].t : Math.max(length, from + (b - a)), some = out.slice(a, b), known = some.every((s) => s.length > 0), whole = some.reduce((n, s) => n + (known ? s.length : 1), 0);
    let at = from;
    for (const s of some) { if (s.t === null) s.t = Math.round(at); at += ((to - from) * (known ? s.length : 1)) / whole; }
    a = b;
  }
  return out;
}
