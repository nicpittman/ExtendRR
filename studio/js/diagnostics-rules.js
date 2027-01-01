/*
 * ExtendRR Studio: which log lines mean trouble, in plain words. Rules are tried
 * in order and the first match wins. A line no rule knows, but whose words
 * suggest a failure, is "unrecognised": shown, never called an error, so a new
 * ExtendRR module needs no edit here. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * Levels: error (a module or the load failed), warning (it works in a reduced
 * way), note (nothing is wrong with the player), unrecognised.
 */
import { proof, UNKNOWN } from "./diagnostics-lines.js";
import { plainText } from "./markdown.js";

const ok = null;
const some = (value) => Number(value) > 0;

/** [pattern, level or function(match) -> level, meaning]. Each names the C or shell line that writes it. */
const RULES = [
  [/^(?:CRASH signal|HANGS)\b.*; CAUGHT: /, "warning", "An ExtendRR screen stopped. Only that screen closed. The player continued."], // xrr_last.c
  [/^(?:CRASH signal|HANGS)\b/, "error", "The player program stopped. Please report it, with crash.txt from ExtendRR_LOG."], // xrr_last.c
  [/^(?:SETTING|USB=|REQUESTED_TYPE)/, ok],                                        // autoexec.in.sh:132, 140, 158
  [/^RESULT=(\S+)/, (m) => (resultKind(m[1]) === "failed" ? "error" : ok), "The loader stopped."],
  [/^INJECTOR_RC=[1-9]/, "error", "The injector reported a failure."],             // autoexec.in.sh:201
  [/^MODULE \S+ REFUSED/, "error", "A module found something unexpected and did not start. That feature is stock."], // xrr_core.c:348
  [/^MODULE \S+ and later NOT STARTED/, "error", "This build has more modules than the core can start."],           // xrr_core.c:340
  [/_CPU worker: SCHED_IDLE refused/, ok],                                         // xrr_cpu.c:94, stems.c:279: the worker just keeps its normal priority
  [/^PROF_XRUN audio underruns so far (\d+)/, "warning", "The audio output had an underrun. The sound may have dropped out."], // prof.c:133
  [/^PROF_AUDIO .*?underruns (\d+), other errors (\d+)/, (m) => (some(m[1]) || some(m[2]) ? "warning" : ok),
    "The audio output had underruns or errors. The sound may have dropped out."],  // prof.c:144
  [/^SOUND_STOOD the output took no sound/, "error", "The sound output stopped and was restarted. Please report it, with the whole log."], // sound.c:84
  [/^SOUND_GUARD not there/, "warning", "Sound guard is not active: if the sound output stops, ExtendRR cannot restart it."],
  [/^BRW_LOAD .*(?:\bNOT (?:confirmed|loaded)\b|\brefused\b|\bFAILED\b)/, "warning", "A track chosen in the ExtendRR song list did not load. A playing deck does not take a load."], // decks.c:135, 175, 180, 286
  [/^MIX_FX_CHECK .*\bNOT TAKEN\b/, "warning", "The player did not take the new Beat FX channel."], // mixer.c:348
  [/\bfb1 not available\b|^MENU_FB1.*(?:\bnot shown\b|\bfailed\b)/, "warning", "An ExtendRR screen could not open."], // menu.c:758, 873, 1070; display.c:61-90
  [/^MENU_RELEASED/, "warning", "The menu stopped responding, so its controls are stock again."], // menu.c:132
  [/^BRW_FALLBACK/, "warning", "The ExtendRR song list could not open, so BROWSE opened the stock list."], // menu.c:1052
  [/^CFX_\w+_SKIPPED/, "warning", "A Color FX slot had an unexpected change, so ExtendRR did not use it."], // colorfx.c:323, 452
  [/^CFX_REFUSED .*\breboot$/, "warning", "Color FX used up its memory. Power the player off and on to change banks again."], // colorfx.c:349, 375
  [/^CFX_REFUSED invalid setting/, "warning", "A Color FX bank in ExtendRR.txt is not valid, so all Color FX are stock."], // colorfx.c:613
  [/^SLIP_KEEP .*\bgave up\b/, "warning", "SLIP was not switched on again after a song was loaded."], // slip.c:351
  [/^FLAC_LOAD failed/, "warning", "A FLAC file could not be played. Its format or sample rate may not be supported."], // flac.c:284
  [/^FLAC_STAT .*?\bfailed (\d+)/, (m) => (some(m[1]) ? "warning" : ok), "Some FLAC files could not be played."], // flac.c:440
  [/^WAVE deck=\d+ no 3-band analysis/, "note", "A song has no 3-band analysis, so it shows the stock waveform. Export it again from a recent rekordbox."], // wave.c:251
  [/^BROWSE_DB .*\bREFUSED\b/, "warning", "ExtendRR could not use this rekordbox library. It keeps using the library it read from this stick before."], // browse.c:553-562
  [/^BROWSE_DB .*(?:\bcannot read\b|\brefused\b|\bcorrupt pages [1-9]|\bio errors [1-9])/, "warning", "The rekordbox library on a stick could not be read completely."], // browse.c:292-333
  [/^BROWSE_SHOT limit/, "note", "Nine screenshots were waiting in memory for the stick, so ExtendRR took no more."], // probe.c, shot_take
  [/^SHOT_LOST/, "warning", "A screenshot could not be saved."], // shot_file.c
  [/^BROWSE_SHOT .*(?:\bWRITE FAILED\b|\bfailed\b|\bno shot\b)/, "warning", "A screenshot could not be saved."], // probe.c
  [/^STEMS_SYNC deck \d+ no match at/, "note", "One timing check of the stems did not match. ExtendRR tries again automatically."], // stemsync.c:241
  [/^STEMS_SYNC deck \d+ no match/, "warning", "The stems did not match the sound of the song, so the deck played stock sound."], // stemsync.c:246
  [/^STEMS_MIX deck \d+ (?:done|ready)/, ok],                                      // stems.c:96, 159
  [/^STEMS_CACHE deck \d+ (?:done|ready)/, (m) => (/\b[1-9]\d* failed\b/.test(m.input) ? "warning" : ok), "Some stems pages could not be read."], // stemcache.c:229, 485
  [/^STEMS_(?:CACHE|MIX) deck \d+ refused/, "warning", "Stems stayed off for one song. The deck played stock sound."], // stemcache.c:366, stems.c:138, 146
  [/^STEMS(?:_CTL)?\b.*(?:\brefused\b|\bfailed\b)/, "warning", "Stems, or their pad controls, are not available."], // stems.c:668-683, stemctl.c:187, 332, 342
  [/^JUMP\w* .*?\b(\d+) refused\b/, (m) => (some(m[1]) ? "warning" : ok), "The player refused some beat jumps."], // jump.c:117, 1098
  [/^SPLASH shown .*?\b(\d+) refused/, (m) => (some(m[1]) ? "warning" : ok), "Some modules did not start."], // menu.c:871
  [/^MENU_PUSH .*: not available/, ok],                                             // menu.c:959: a greyed-out row was pushed
  [/^FULLCHECK_RESULT (?:Mods|Memory|Stick|Sound): LOOK AT THIS/, "warning", "The Full check found something to check."], // fullcheck.c, say
  [/^TESTS_RESULT (?:Stick speed|Screen speed|Sound path|Lights|Controls): LOOK AT THIS/, "warning", "A test of the Tests page found something to check."], // tests.c, xrr_tests_said
  [/^HEADROOM_RESULT .*; dropouts [1-9]/, "warning", "The sound dropped out during the headroom test."], // headroom.c, screen
  [/^DECKTEST the hook could not be taken out/, "warning", "The test of decks 3 and 4 could not restore one change in memory. Power the player off and on."], // decktest.c, stop
  [/^(?:PROFILE(?:_(?!REFUSED)\w+)?|TESTS(?:_(?!REFUSED)\w+)?|FULLCHECK(?:_(?!REFUSED)\w+)?|HEADROOM(?:_RESULT)?|DECKTEST(?:_RESULT)?|OBS_KEY\w*)\b/, ok], // the player's own tests: diagnostics-tests.js words them
  [/^FXEQ start: engine not found/, "warning", "FX EQ stays flat until the MIC switch is moved."], // fxeq.c:322
  [/^\w+_READY\b.*\brefused\b/, "warning", "A module started without one of its functions."], // prof.c:123, mixer.c:475
  [/\b(?:worker|thread) (?:failed|not started)\b/, "warning", "A background task did not start, so one feature is missing."], // browse.c:518, menu.c:1177, wave.c:575, jump.c:1122
  [/\bnot hooked\b/, "warning", "One change to the player was not possible, so a feature works only partly or not at all."], // flac.c:461, keys.c:501, xrr_bfx.c:134
  [/^[A-Z][A-Z0-9_]*_(?:REFUSED|FAILED)\b|\bREFUSED\b|\bnot stock\b|^(?:JUMP|FXEQ|SCREEN|HOOK_PAGE|MIX_FX)\b.*\brefused\b/, "warning",
    "A part of ExtendRR found something unexpected and did not start. That function is stock."], // the refusal convention, source/AGENTS.md rule 2
];

/** A zero count is not a failure: "0 refused", "failed 0", "io errors 0". */
const ZERO_COUNT = /\b0 (?:refused|failed|errors?|missing)\b|\b(?:refused|failed|errors?|missing) 0\b/gi;
/** Track titles in quotes and file paths are the user's words, not the log's. */
const USER_TEXT = /(?<=^|[\s(=])'[^']*'(?=$|[\s:,;.)])|(?<=\s)\/\S.*$/g;
const FAILURE_WORDS = new RegExp(`\\b(?:${[
  "refused", "failed", "failure", "fault", "crash(?:ed)?", "errors?", "aborted", "gave up", "could not", "cannot", "missing", "unexpected",
  "not (?:loaded|started|confirmed|available|shown|taken|hooked|stock|found)",
].join("|")})\\b|_(?:REFUSED|FAILED|ERROR)\\b`, "i");

const UNRECOGNISED = "Studio does not recognise this line. It may or may not matter.";

/** { level, meaning } for one normalized line, or null when it needs no attention. */
export function classifyLine(text) {
  for (const [pattern, level, meaning] of RULES) {
    const match = pattern.exec(text);
    if (!match) continue;
    const value = typeof level === "function" ? level(match) : level;
    return value ? { level: value, meaning } : null;
  }
  const words = text.replace(USER_TEXT, " ").replace(ZERO_COUNT, " ");
  return FAILURE_WORDS.test(words) ? { level: "unrecognised", meaning: UNRECOGNISED } : null;
}

/** Every line that needs attention: { level, meaning, ...proof }. */
export const findIssues = (entries) => entries.flatMap((entry) => {
  const found = classifyLine(entry.text);
  return found ? [{ ...found, ...proof(entry) }] : [];
});

const ORDER = ["error", "warning", "unrecognised", "note"];

/** Issues with the same meaning as one row: { level, meaning, count, last }, worst first. */
export function groupIssues(issues) {
  const groups = new Map();
  for (const issue of issues) {
    const group = groups.get(issue.meaning) ?? { level: issue.level, meaning: issue.meaning, count: 0, last: null };
    groups.set(issue.meaning, Object.assign(group, { count: group.count + 1, last: issue }));
  }
  return [...groups.values()].sort((a, b) => ORDER.indexOf(a.level) - ORDER.indexOf(b.level));
}

/**
 * loaded: the loader reached its end. choice: the Beat FX request was sent
 * but its confirmation is missing. request: the loader could not make the
 * local request at all. failed: the loader stopped. unrecognised: a code
 * whose name says none of these, so Studio claims nothing. none: no final
 * RESULT.
 */
export function resultKind(code) {
  if (!code || code === UNKNOWN) return "none";
  if (code === "LOADED" || code === "INJECT_OK" || /^SELECT_OK_/.test(code)) return "loaded";
  if (code === "ALREADY_LOADED" || /^ALREADY_LOADED_SELECT_OK_/.test(code)) return "loaded";
  if (/^INJECTED_CORE_(?:UNKNOWN|NOT_CONFIRMED)$/.test(code)) return "loaded";
  if (/^ALREADY_LOADED_CORE_(?:UNKNOWN|NOT_CONFIRMED)$/.test(code)) return "loaded";
  if (code === "REQUEST_WRITE_FAILED") return "request";
  if (/^(?:RRFX_SELECT_|REQUEST_|SELECT_|ALREADY_LOADED_SELECT_)/.test(code)) return "choice";
  if (/REFUSED|FAILED|INVALID|UNEXPECTED|NOT_FOUND|RETURNED_NULL|TOO_LONG|REBOOT_FIRST|CHECK_LOG|MISMATCH|UNAVAILABLE|TIMEOUT|DOES_NOT_STOP|TARGET_(?:ENDED|LOST)|AT_WORK/.test(code)) return "failed";
  return "unrecognised";
}

const escapeRegExp = (text) => text.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");

/** Rows of the README table headed "RESULT": [{ code, pattern, meaning }]. The catch-all row is left out. */
export function readmeResults(readme) {
  const rows = [];
  let inside = false;
  for (const line of String(readme ?? "").split(/\r?\n/)) {
    if (!line.trim().startsWith("|")) { inside = false; continue; }
    const cells = line.trim().replace(/^\||\|$/g, "").split("|").map((cell) => cell.trim());
    if (/^RESULT$/i.test(cells[0])) { inside = true; continue; }
    const code = /^`([^`]+)`$/.exec(cells[0])?.[1];
    if (!inside || !code || !cells[1]) continue;
    const pattern = new RegExp(`^${code.split(/(\.{3}|<[^>]+>)/).map((part) => (/^(?:\.{3}|<)/.test(part) ? ".+" : escapeRegExp(part))).join("")}$`);
    rows.push({ code, pattern, meaning: plainText(cells[1]).replace(/\s+/g, " ").trim() });
  }
  return rows;
}

/* What the loader (autoexec.in.sh) and the injector (rbp_inject.c, inject_call.h) say when nothing, or only a part, was loaded. */
const NOT_TOUCHED = "Nothing was changed. Switch the player off and on, then try again.";
const PART_IN = "ExtendRR may be partly loaded. Switch the player off and on before you play, and please report it.";
const LOADER_WORDS = Object.freeze({
  SETTINGS_EMPTY_REFUSED: "ExtendRR.txt contains no settings, so ExtendRR did not load. Nothing was changed. Save your settings to the stick again.",
  SETTINGS_TOO_LARGE_REFUSED: "ExtendRR.txt is too large for a settings file, so ExtendRR did not load. Nothing was changed. Save your settings to the stick again.",
  SETTINGS_READ_FAILED: "ExtendRR.txt could not be read from the stick. Check the stick on a computer.",
  OTHER_LOADER_AT_WORK: "Another stick was loading ExtendRR at the same time, so this stick did not load it.",
  RBP_PID_COUNT_REFUSED_0: "The stick was inserted before the player was ready, so ExtendRR did not load. Remove the stick, wait until the player is ready, and insert it again.",
  PID_START_MISMATCH: `The player program restarted during loading. ${NOT_TOUCHED}`,
  PID_EXE_MISMATCH: `The program found was not the player program. ${NOT_TOUCHED}`,
  PID_STAT_UNAVAILABLE: `The player program could not be checked. ${NOT_TOUCHED}`,
  PID_EXE_UNAVAILABLE: `The player program could not be checked. ${NOT_TOUCHED}`,
  PLAYER_PROGRAM_REFUSED: "The player does not run firmware 1.08. Nothing was changed.",
  LIBDL_IDENTITY_REFUSED: "The player does not run firmware 1.08. Nothing was changed.",
  ATTACH_TIMEOUT: `The player did not respond in time. ${NOT_TOUCHED}`,
  CALL_TIMEOUT: `ExtendRR did not finish loading in time and was stopped. ${PART_IN}`,
  CALL_CRASH_CHECK_LOG: `ExtendRR failed while it was loading and was stopped. ${PART_IN}`,
  CALL_HANGS_AND_DOES_NOT_STOP: `ExtendRR did not finish loading and could not be stopped. ${PART_IN}`,
  INJECTOR_TIMEOUT: `Loading took too long. ${PART_IN}`,
  TARGET_ENDED: "The player program ended while ExtendRR was loading. Switch the player off and on, and please report it.",
  TARGET_LOST: "The player program ended while ExtendRR was loading. Switch the player off and on, and please report it.",
});

/** One or two plain sentences for a RESULT code. attempt: the parsed loader attempt it ended. */
export function describeResult(code, { attempt = null, rows = [] } = {}) {
  const kind = resultKind(code);
  if (kind === "none") return "log.txt has no final RESULT line. The stick may have been removed, or the player switched off, before the loader finished.";
  const row = rows.find(({ pattern }) => pattern.test(code));
  if (row) return row.meaning;
  if (code === "LOADED") return "The loader reached its end.";
  if (code === "ALREADY_LOADED") return "ExtendRR was already loaded since power-on, and the loader copied the settings.";
  if (code === "INJECTED_CORE_NOT_CONFIRMED") return "The injector returned, but the core did not report ready.";
  if (code === "INJECTED_CORE_UNKNOWN") return "The injector returned, but the core log did not show whether it became ready.";
  if (code === "ALREADY_LOADED_CORE_NOT_CONFIRMED") return "ExtendRR was already loaded, but the core did not report ready.";
  if (code === "ALREADY_LOADED_CORE_UNKNOWN") return "ExtendRR was already loaded, but the core log did not show whether it became ready.";
  if (code === "REQUEST_WRITE_FAILED") {
    return "ExtendRR was loaded, but the loader could not write or replace its local Beat FX request file in RAM, so the choice was not sent. The value of rrfx_select itself is valid.";
  }
  if (Object.hasOwn(LOADER_WORDS, code)) return LOADER_WORDS[code];
  if (code === "INJECT_FAILED_CHECK_LOG" && Object.hasOwn(LOADER_WORDS, attempt?.injection.code)) return LOADER_WORDS[attempt.injection.code];
  if (kind === "loaded") return "The loader reached its end and the Beat FX choice was applied.";
  if (/^RRFX_SELECT_/.test(code)) return "The rrfx_select value in ExtendRR.txt is not valid, so the loader stopped there. On the first insert, ExtendRR was not loaded.";
  if (kind === "request") return "The loader could not write the Beat FX request, so the choice was not sent. The value in ExtendRR.txt may still be valid.";
  if (kind === "choice") return "The loader asked for the Beat FX in rrfx_select but saw no confirmation. This concerns only that choice, not the other features.";
  const ran = attempt?.injection.attempted;
  if (kind === "unrecognised") return "Studio and the manual do not list this result, so Studio cannot say if ExtendRR loaded. Please report it.";
  return ran
    ? "The loader stopped after it began loading ExtendRR. Power the player off and on before you try again, and please report it."
    : "The loader stopped before it loaded anything in this attempt. Please report it.";
}
