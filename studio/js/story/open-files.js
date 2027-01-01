/*
 * ExtendRR Studio, the story of a log: what somebody dropped or chose -> which logs there are. A whole folder ExtendRR_LOG, some files
 * of it, or one log with any name. The newest log of an evening comes first. Nothing leaves this computer.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { folderChoices } from "../diagnostics-words.js";
import { groupParts, joinParts } from "../log-parts.js";

/** The player stops at 512 KB; this is for logs that were put together, and still far from what a browser cannot hold. */
export const MAX_BYTES = 160 << 20;
const FALL = /^=+ (?=\d+ tid=)/;

/** [{ path, file }] -> { choices: [{ label, log, core, parts }], crash, sessions: [{ name, file }] }; log and core are { path, file } or null, parts: the files
 * of a log that was written in several, the first one is core. */
export function logsIn(files) {
  const own = files.filter(({ path }) => !/(^|\/)\./.test(path)), { choices, crash } = folderChoices(own), taken = new Set(choices.flatMap((c) => [c.log, c.core])), name = ({ path }) => path.split("/").pop();
  const rest = own.filter((f) => !taken.has(f) && f !== crash && /\.(?:txt|log)$/i.test(f.path) && !/^ExtendRR\.txt$/i.test(name(f)));
  const inFolder = choices.length > 0 && files.some(({ path }) => path.includes("/")), loader = rest.find((f) => /^log\.txt$/i.test(name(f)));
  if (!inFolder) { const cores = rest.filter((f) => f !== loader); if (cores.length) choices.push(...cores.map((core, i) => ({ label: name(core), log: i === 0 && loader ? loader : null, core }))); else if (loader) choices.push({ label: name(loader), log: loader, core: null }); }
  for (const parts of groupParts(choices.filter((c) => c.core && !c.log), (c) => c.core.path)) {
    if (parts.length < 2) continue; const first = parts[0], at = Math.min(...parts.map((c) => choices.indexOf(c)));
    choices.splice(at, 0, { ...first, label: `${first.label.replace(/, part \d+$/, "")}, in ${parts.length} parts`, parts: parts.map((c) => c.core) }); for (const c of parts) choices.splice(choices.indexOf(c), 1);
  }
  if (crash) choices.push({ label: "The last crash", log: null, core: crash, crash: true });
  return { choices, crash, sessions: own.filter(({ path }) => /\.rrt$/i.test(path)).map((f) => ({ name: name(f), file: f.file })) };
}

/** A file's text, whatever saved it: UTF-8, or UTF-16 from an editor on Windows. */
export async function textOf(file) {
  if (file.size > MAX_BYTES) throw new Error(`${file.name} is larger than ${MAX_BYTES >> 20} MB. It is not a log from the player.`);
  const bytes = new Uint8Array(await file.arrayBuffer()), wide = bytes[0] === 0xff && bytes[1] === 0xfe ? "utf-16le" : bytes[0] === 0xfe && bytes[1] === 0xff ? "utf-16be" : "utf-8";
  return new TextDecoder(wide).decode(bytes);
}

/** What a choice holds, as text: { log, core }; the parts of a long log as one. */
export async function readChoice(choice) {
  if (choice.text !== undefined) return { log: "", core: choice.text };
  const log = choice.log ? await textOf(choice.log.file) : "", own = choice.parts ?? (choice.core ? [choice.core] : []), core = joinParts(await Promise.all(own.map(({ file }) => textOf(file))));
  return { log, core: choice.crash ? crashAsLog(core) : core };
}

/** crash.txt has the line of the crash first and the end of the log behind it: put in the order in which it happened. */
export function crashAsLog(text) {
  const blocks = []; for (const line of text.split(/\r?\n/)) { if (FALL.test(line)) blocks.push({ fall: line.replace(FALL, ""), before: [] }); else if (blocks.length && line.trim()) blocks.at(-1).before.push(line); }
  const at = (line) => Number(/^\s*(\d+)/.exec(line)?.[1] ?? 0);
  return blocks.map(({ fall, before }) => [...before.filter((l) => l !== fall && at(l) <= at(fall)), fall].join("\n")).join("\n");
}
