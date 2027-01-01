/*
 * ExtendRR Studio, Diagnose: a copy of the logs that can be given to others. It works the other way round from a search for names: a line
 * stays only as far as it is a text of the program itself (diagnostics-texts.js, made from the source). What the program filled in stays only
 * when it is a number or one of the program's own words; everything else becomes Song_1, File_2, Name_3, the same name the same one in
 * every file. A line that is no text of the program keeps its first word and its numbers. So a name nobody thought of is taken out too.
 * Nothing is sent anywhere, and no file is changed. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { storedZip } from "./stick-sounds.js";

/** FNV-1a, 32 bits: whether a text is one of the program's own, without the list of them. */
export function hash(text) {
  let h = 0x811c9dc5;
  for (let i = 0; i < text.length; i++) { h = Math.imul(h ^ (text.charCodeAt(i) & 255), 0x01000193); h = Math.imul(h ^ (text.charCodeAt(i) >> 8), 0x01000193); }
  return h >>> 0;
}

const PLACE = /%(%|[-+ 0#']*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:hh|h|ll|l|z|j|t|L)?([diuxXofFeEgGaAcsp]))/g;
const NUMBER = { d: /[ ]*[-+]?\d+/y, x: /[ ]*(?:0x)?[0-9a-fA-F]+/y, f: /[ ]*[-+]?(?:\d+(?:\.\d+)?(?:e[-+]?\d+)?|inf|nan)/y, p: /[ ]*(?:0x[0-9a-f]+|\(nil\))/y };
const numberOf = (letter) => "diu".includes(letter) ? "d" : "xXo".includes(letter) ? "x" : letter === "p" ? "p" : "f";

/** A printf text -> [string | { kind }], pieces that touch joined. */
export function pieces(format) {
  const found = []; let at = 0, text = "";
  const flush = () => { if (text) found.push(text); text = ""; };
  for (const m of format.matchAll(PLACE)) {
    text += format.slice(at, m.index); at = m.index + m[0].length;
    if (m[1] === "%") { text += "%"; continue; }
    flush();
    const kind = "sc".includes(m[2]) ? "s" : numberOf(m[2]);
    if (kind !== "s" || found.at(-1)?.kind !== "s") found.push({ kind });      // two words side by side are one: nobody knows where the second begins
  }
  text += format.slice(at); flush();
  return found;
}

/** Line against one text: [{ text } | { text, filled: true }], or null. One pass and no second try: what does not fit at once does not fit. */
function fit(line, parts) {
  const out = []; let at = 0;
  for (let i = 0; i < parts.length; i++) {
    const part = parts[i];
    if (typeof part === "string") { if (!line.startsWith(part, at)) return null; out.push({ text: part }); at += part.length; continue; }
    if (part.kind !== "s") { const re = NUMBER[part.kind]; re.lastIndex = at; const m = re.exec(line); if (!m) return null; out.push({ text: m[0] }); at += m[0].length; continue; }
    const next = parts[i + 1]; let end = line.length;
    if (typeof next === "string") end = i + 2 === parts.length && line.endsWith(next) ? line.length - next.length : line.indexOf(next, at);
    else if (next) { const m = /[ ]*[-+]?(?:0x)?\d/.exec(line.slice(at)); end = m ? at + m.index : -1; }
    if (end < at) return null;
    out.push({ text: line.slice(at, end), filled: true }); at = end;
  }
  return at === line.length ? out : null;
}

const PLAIN = /^(?:[-+]?(?:\d+(?:[.:]\d+)*|\.\d+)(?:%|[a-zA-Z]{1,3})?|0x[0-9a-f]+|(?=[a-f]*\d)[0-9a-f]{6,40}|v?\d+\.\d+\.\d+[a-z]?(?:-test\d+[a-z]?)?)$/;
const LINE = /^(\s*(?:=+\s+)?\d+ tid=\d+ )?(.*)$/s;
const FILE = /[/\\]|\.(mp3|wav|wave|flac|aiff?|m4a|aac|rrclip|rrmovie|rrt|txt|log|pdb|dat|ext|2ex|jpe?g|png)$/i;
const THREADS = /^(?:CPU|STEMS_THREAD|PROFILE_)/, ANY = "%s";                              // names of threads and functions, not of songs
/** These lines have names without quotes around them, or repeat what somebody typed: nothing that was filled in stays but numbers. */
const NAMES_ONLY = /^(?:SETLIST|MIXES|MINE|TERMINAL)(?:_|$)/;
/** What the player is made of (tests/fingerprint.c): from /proc and /sys, nothing in it was typed by anybody. "setup" has settings, those can be. */
const MACHINE = /^FINGERPRINT (?!setup )[\x20-\x7e]*$/, SETUP = /^FINGERPRINT setup /;
/** One of our own labels: a copy that is cleaned again stays as it is (tools/add-log.mjs can check it by that). */
const LABEL = /^(?:Song|Artist|Album|File|Name)_\d+(?:\.\w+)?$/;

/** texts: { FORMATS, WORDS } of diagnostics-texts.js. One of these for all files of a copy: the same name gets the same label. */
export function createAnonymiser(texts) {
  const bytes = Uint8Array.from(atob(texts.WORDS), (c) => c.charCodeAt(0)), view = new DataView(bytes.buffer), words = new Set();
  for (let at = 0; at < bytes.length; at += 4) words.add(view.getUint32(at, true));
  const byTag = new Map(), keys = new Set();
  const tagOf = (text) => /^[A-Za-z][A-Za-z0-9_]*/.exec(text)?.[0] ?? "";
  for (const format of texts.FORMATS) {
    const parts = pieces(format), tag = typeof parts[0] === "string" ? tagOf(parts[0]) : ANY;
    if (!tag || (parts[0] === tag && parts[1]?.kind === "s")) continue;               // "SHOW%s": its first word is not known
    if (!byTag.has(tag)) byTag.set(tag, []);
    byTag.get(tag).push({ parts, own: parts.reduce((n, p) => n + (typeof p === "string" ? p.length : 0), 0) });
    for (const [, key] of format.matchAll(/(?<![\w%])([a-z][a-z0-9_]{0,20})=%/g)) keys.add(key);
  }
  for (const list of byTag.values()) list.sort((a, b) => b.own - a.own);

  const labels = new Map(), counts = {};
  function label(kind, value) {
    const name = value.normalize("NFC").trim().toLowerCase();
    if (!labels.has(name)) { counts[kind] = (counts[kind] ?? 0) + 1; labels.set(name, `${kind}_${counts[kind]}`); }
    return labels.get(name) + (FILE.exec(name)?.[1] ? `.${FILE.exec(name)[1]}` : "");
  }
  /** One of the program's own words. "Home" and "Stay" are too, and songs: with a capital only as a whole sentence. */
  const own = (value) => words.has(hash(value)) && (!/^[A-Z][^A-Z]*$/.test(value) || value.split(" ").length > 3);
  const stays = (value) => !value.trim() || PLAIN.test(value.trim()) || own(value.trim());

  function filled(value, before, after, tag, loader) {
    const quoted = /['"]$/.test(before) && /^['"]/.test(after);
    if (LABEL.test(value.trim())) return value;
    if (!value.trim() || PLAIN.test(value.trim()) && !quoted) return value;
    if (!NAMES_ONLY.test(tag) && (!quoted || THREADS.test(tag)) && own(value.trim())) return value;
    if ((loader || THREADS.test(tag)) && !quoted && value.split(/([\s=,;:()/]+)/).every((part, i) => i % 2 || stays(part))) return value;      // "rrfx = on", "1 2 0"
    const kind = /(?:title|song)\W*$/i.test(before) ? "Song" : /artist\W*$/i.test(before) ? "Artist" : /album\W*$/i.test(before) ? "Album" : FILE.test(value) ? "File" : "Name";
    const [, space, inner, end] = /^(\s*)(.*?)(\s*)$/s.exec(value);
    return `${space}${label(kind, inner)}${end}`;
  }

  /** One word of the line with the settings: view="cdj view" stays, what somebody typed there does not. */
  function setting(all, inner) {
    const value = inner ?? all;
    if (LABEL.test(value) || own(value) || value.split(/[\s,|+]+/).every(stays)) return all;
    return inner === undefined ? label("Name", value) : `"${label("Name", value)}"`;
  }

  function line(raw) {
    const [, stamp = "", body] = LINE.exec(raw.replace(/\r$/, "")), tag = tagOf(body);
    if (!body.trim()) return stamp + body.replace(/\S/g, "");
    const known = /^[A-Z][A-Z0-9_]+$/.test(tag) && words.has(hash(tag));              // "%s tid %d": only behind a first word of the program's own
    for (const { parts } of [...byTag.get(tag) ?? [], ...known ? byTag.get(ANY) ?? [] : []]) {
      const found = fit(body, parts[0].kind === "s" ? [tag, ...parts.slice(1)] : parts);
      if (found && MACHINE.test(body)) return stamp + body;
      if (found && SETUP.test(body)) return stamp + found.map((p) => p.filled ? p.text.replace(/"([^"]*)"|[^\s"=]+/g, setting) : p.text).join("");
      if (found) return stamp + found.map((p, i) => p.filled ? filled(p.text, found[i - 1]?.text ?? "", found[i + 1]?.text ?? "", tag, !stamp) : p.text).join("");
    }
    const numbers = [...body.matchAll(/(?<=^|[\s(,])([a-z][a-z0-9_]{0,20})=(-?\d+(?:\.\d+)?|0x[0-9a-f]+)(?=$|[\s),;])/g)].filter(([, key]) => keys.has(key)).map(([all]) => all);
    return `${stamp}${byTag.has(tag) || known ? tag : "LINE"} ${numbers.length ? `${numbers.join(" ")} ` : ""}(words taken out)`;
  }
  return { line, text: (all) => String(all ?? "").split("\n").map(line).join("\n"), names: () => labels.size };
}

const KNOWN_FILE = /^(?:(?:extendrr|rrmods|rrmodx)_log|log|crash|(?:saved_log|auto_log|log|profile|savings)-\d+(?:-part\d+)?)\.(?:txt|log)$/i;      // OLD_NAME
const KNOWN_FOLDER = /^(?:ExtendRR_LOG|RRMODS_LOG|RRMODX_LOG|(?:attempt|old)-\d+)$/;                                                       // OLD_NAME

/**
 * The whole copy. logs: [{ path, text }], other: how many files of the folder are not in it (sessions, pictures).
 * Returns { files: [{ path, text }], preview, bytes }; bytes is a ZIP with README.txt and the logs.
 */
export function anonymisedCopy(logs, texts, { other = 0 } = {}) {
  const anonymiser = createAnonymiser(texts), used = new Set(), files = [];
  for (const { path, text } of logs) {
    const parts = path.split("/"), name = parts.pop();
    let to = [...parts.filter((p) => KNOWN_FOLDER.test(p)), KNOWN_FILE.test(name) ? name : `log-file-${files.length + 1}.txt`].join("/");
    for (let n = 2; used.has(to.toLowerCase()); n++) to = to.replace(/(?:_\d+)?\.(\w+)$/, `_${n}.$1`);
    used.add(to.toLowerCase());
    files.push({ path: to, text: anonymiser.text(text) });
  }
  const about = ["ExtendRR logs, a copy to share", "",
    "Kept: the texts that ExtendRR writes, times, numbers, versions, keys, modules, errors.",
    `Removed: names of songs, artists, lists and files, and all text that ExtendRR does not write (${anonymiser.names()} different). The same name has the same label everywhere.`,
    `Left out: ${other} other file${other === 1 ? "" : "s"} (Telemetry sessions, pictures, settings).`,
    "Read the copy before you share it. ExtendRR Studio made it on this computer and sent nothing.", ""].join("\n");
  const all = [{ path: "README.txt", text: about }, ...files], encoder = new TextEncoder();
  return { files, preview: all.map((f) => `--- ${f.path} ---\n${f.text}`).join("\n"), bytes: storedZip(all.map((f) => ({ path: f.path, bytes: encoder.encode(f.text) }))) };
}
