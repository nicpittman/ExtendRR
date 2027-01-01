/* One word for one thing, in plain English, in everything a person reads: the player's screens (the strings of source/src),
 * ExtendRR.txt, README.md and Studio. A failure names the file, the line and the better word. The word list is
 * below. To allow a phrase in one place, add it to ALLOWED with the reason.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = fileURLToPath(new URL("../../", import.meta.url));

/** [what is not written, what is written instead] */
const WORDS = [
  [/\b(?:by itself|by themselves)\b/i, "automatically"],
  [/\bfor good\b/i, "permanently"],
  [/\b(?:as|what) (?:it|they) (?:was|were)\b/i, "unchanged, or the earlier value by name"],
  [/\bas it is\b(?! \w)/i, "unchanged"],
  [/\b(?:goes|go|went) on\b(?! (?:the|a|deck|screen))/i, "continues"],
  [/\b(?:comes|come|came) back\b/i, "returns, or opens again"],
  [/\bthe one that\b/i, "the thing by its name"],
  [/\bthe player's own\b/i, "stock"],
  [/\b(?:press|push|hold) (?:a|the|that|this|any) key\b|\b(?:these|those|both|the player's) keys\b/i, "button (a key is the musical key)"],
  [/\b(?:broke|breaks|break) off\b|\bran dry\b/i, "the sound dropped out, or gap"],
  [/\bmiddle value\b/i, "median"],
  [/\bpictures (?:a|per) second\b/i, "frames per second"],
  [/\b(?:pull|put) (?:out |in )?(?:the|a|this|that|your) (?:USB )?stick\b/i, "remove, or insert"],
  [/\bin reserve\b/i, "to spare"],
  [/\bas delivered\b/i, "by default"],
  [/\bnothing (?:is )?loaded\b/i, "no song is loaded"],
  [/\bstands still\b|\bdeck (?:\d )?stands\b/i, "is stopped"],
  [/\bat the moment\b/i, "now"],
  [/\b(?:simply|seamless(?:ly)?|effortless(?:ly)?|powerful|supercharge|unleash|elevate your|dive into|don't worry)\b/i, "leave it out"],
  [/\u2014/, "a comma, a colon or a full stop"],
  [/[a-z]!(?=\s|$)/, "a full stop"],
  /* one name for one thing */
  [/\bdeck c\b/i, "Deck 3"],
  [/\bcross[ -]fader/i, "crossfader"],
  [/\bhot-?cues?\b/i, "hot cue"],
  [/\bjogwheels?\b|\bjog dial\b/i, "jog wheel"],
  [/\brotary selector\b/i, "browse knob"],
  [/\bbeatgrids?\b/i, "beat grid"],
  [/\bgroove box\b/i, "Groovebox"],
  [/\b(?:CDJ|VJ) view\b/, "CDJ View, VJ View"],
  [/\b(?:thumb|flash|pen|USB) drives?\b|\bUSB keys?\b/i, "stick, or USB stick"],
  [/\b(?:this|a|the|next|current|other|each|every|your) tracks?\b(?! memory)/, "song"],
];

/** [file, phrase, why it stays] */
const ALLOWED = [
  ["core/xrr_guard.c", "gave up by itself", "a log line, which Studio reads"],
  ["core/xrr_last.c", "gave up by itself", "a log line, which Studio reads"],
  ["core/xrr_last.c", "all else goes on", "a log line, which Studio reads"],
  ["automix/mix_run.c", "goes on", "a log line"],
  ["cdjview/cdjview.c", "the player's own screen is on", "a log line, which Studio reads"],
  ["headroom/headroom.c", "pictures a second", "a log line, which Studio reads"],
  ["tempo/tempo.c", "the player's own", "a log line"],
  ["jump/jump_far.c", "the track's", "a log line"],
  ["menu/menu_says.c", "cursor left the track", "a log line"],
  ["phrases/phrases.c", "for this track", "a log line"],
  ["profile/profile.c", "nobody came back", "a log line"],
  ["menu/settings.c", "Power off by itself", "an id; the row is called Auto power off (tree_order.h)"],
  ["menu/tree_order.h", "Power off by itself", "an id"],
  ["guide/guide_text.c", "Power off by itself", "ids"],
  ["menu/settings.c", "Nothing loaded", "an id; the row is called Other deck empty (tree_order.h)"],
  ["guide/guide_text.c", "Nothing loaded", "ids"],
  ["sim/controller.js", "CROSS FADER CURVE", "printed on the player"],
];

const LOG = /^(?:\w*log\w*|str\w+|fopen\w*|mem\w+|puts|printf|perror|xrr_cfg\w*|dlsym|XRR_LOG|MCHECK|CHECK)$/i;
/** The strings of a C file that a person reads: no comments, no log lines, no names of one word. */
function ofC(text) {
  const out = [], calls = [];
  for (const m of text.matchAll(/\/\*[^]*?\*\/|\/\/.*|'(?:\\.|[^'\\\n])+'|"(?:\\[^]|[^"\\])*"(?:\s*"(?:\\[^]|[^"\\])*")*|(\w+)\s*\(|[()]/g)) {
    if (m[0] === ")") calls.pop(); else if (m[0].endsWith("(") && m[0][0] !== '"') calls.push(m[1] ?? "");
    else if (m[0][0] === '"' && !calls.some((name) => LOG.test(name))) for (const part of m[0].matchAll(/"((?:\\[^]|[^"\\])*)"/g)) out.push([m.index + part.index, part[1]]);
  }
  return out;
}
/** The strings of a page of Studio: no comments, no patterns that read the log. */
function ofJs(text) {
  const out = [];
  for (const m of text.matchAll(/\/\*[^]*?\*\/|(?<=^|[\s;,{}()])\/\/.*|(?<=[(,=:[!&|?{};+]\s*)\/(?![/*])(?:\\.|\[(?:\\.|[^\]\\\n])*\]|[^/\\\n[])+\/\w*|"((?:\\.|[^"\\\n])*)"|'((?:\\.|[^'\\\n])*)'|`((?:\\[^]|\$\{(?:[^{}]|\{[^{}]*\})*\}|[^`\\])*)`/g)) {
    const words = m[1] ?? m[2] ?? m[3]; if (words) out.push([m.index, words]);
  }
  return out;
}
/** Text files: line by line, without code and links. */
const ofText = (text) => [...text.replace(/^```[^]*?^```/gm, (code) => code.replace(/[^\n]/g, " ")).replace(/`[^`\n]*`|\]\([^)]*\)|<!--[^]*?-->/g, (code) => code.replace(/[^\n]/g, " ")).matchAll(/.+/g)].map((m) => [m.index, m[0]]);
const ofHtml = (text) => [...text.matchAll(/>([^<>]+)</g), ...text.matchAll(/(?:title|alt|data-text|data-title|aria-label|placeholder|content)="([^"]+)"/g)].map((m) => [m.index, m[1]]);

function files(folder, end, skip = /$^/) {
  return fs.readdirSync(path.join(ROOT, folder), { recursive: true }).map((name) => `${folder}/${name}`).filter((name) => end.test(name) && !skip.test(name)).sort();
}
/** Not read: the arcade (jokes), licence texts, invented logs and the list of log lines. */
const SOURCES = [
  [files("source/src", /\.[ch]$/, /\/arcade\/|\/licence_text\.c$/), ofC],
  [[...files("studio/js", /\.js$/, /made-up\.js|demo\.js|diagnostics-texts\.js|\/stems\/dist\/|\/stems\/vendor\//), ...files("studio/sim", /\.js$/)], ofJs],
  [files("studio", /^studio\/[^/]+\.html$/), ofHtml],
  [["README.md", "FEATURES.md", "docs/README.md", "docs/QUICKSTART.md", "source/config/ExtendRR.txt", "source/config/defaults.txt"], ofText],
];

test("every text a person reads keeps to the word list", { skip: fs.existsSync(path.join(ROOT, "source/src/core/features.c")) ? false : "this checkout has no source" }, () => {
  const found = [], used = new Set();
  for (const [names, read] of SOURCES) for (const name of names) {
    const text = fs.readFileSync(path.join(ROOT, name), "utf8");
    for (const [at, words] of read(text)) {
      if (!/\w\W* \W*\w/.test(words)) continue;
      for (const [pattern, better] of WORDS) {
        const hit = pattern.exec(words); if (!hit) continue;
        const allowed = ALLOWED.find(([file, phrase]) => name.endsWith(file) && words.includes(phrase));
        if (allowed) used.add(allowed); else found.push(`${name}:${text.slice(0, at + hit.index).split("\n").length}: "${hit[0]}" -> ${better}   in: ${words.slice(Math.max(0, hit.index - 40), hit.index + 60).replace(/\s+/g, " ")}`);
      }
    }
  }
  assert.equal(found.length, 0, `${found.length} to reword (the list is in this file):\n  ${found.join("\n  ")}`);
  assert.deepEqual(ALLOWED.filter((item) => !used.has(item)).map(([file, phrase]) => `${file}: ${phrase}`), [], "exceptions that nothing needs any more");
});
