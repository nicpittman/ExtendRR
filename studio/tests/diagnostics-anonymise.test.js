/* Diagnose, "All logs without names" (js/diagnostics-anonymise.js): what is not the program's own is taken out, also in lines the program knows, and what
 * helps to find a fault stays. All names are made up. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import assert from "node:assert/strict";
import fs from "node:fs";
import test from "node:test";
import { anonymisedCopy, createAnonymiser, pieces } from "../js/diagnostics-anonymise.js";
import * as texts from "../js/diagnostics-texts.js";
import { extractEntry, readEntries } from "../js/zip.js";
import { logTexts } from "../tools/log-texts.mjs";

const SECRET = "Zoë Quillfeather's Übung";                       // nothing of it is a word of the program
const holds = (text) => /quill|zoë|übung/i.test(text);
const fill = (format, word) => pieces(format).map((p) => typeof p === "string" ? p : p.kind === "s" ? word : p.kind === "f" ? "1.5" : p.kind === "p" ? "0x1f" : "7").join("");

test("AN1: every text the mods and the loader log, with a name in each place that can hold one: it comes out nowhere", () => {
  const a = createAnonymiser(texts), left = [];
  let whole = 0;
  for (const format of texts.FORMATS) {
    for (const stamp of ["1234 tid=56 ", "", "=== 1234 tid=56 "]) if (holds(a.line(stamp + fill(format, SECRET)))) left.push(format);
    const without = pieces(format).every((p) => typeof p === "string" || p.kind !== "s");
    if (without && a.line(`1234 tid=56 ${fill(format)}`) === `1234 tid=56 ${fill(format)}`) whole++;
  }
  assert.deepEqual(left, []);
  assert.ok(texts.FORMATS.length > 1200 && whole > 500, `${texts.FORMATS.length} texts, ${whole} of those without a word filled in stay as they are`);
});

test("AN2: a name behind a tag the mods know, as no text of theirs has it", () => {
  const a = createAnonymiser(texts);
  for (const line of ["MODULE wave error=PrivateSongName", 'MODULE wave error="Private Song Name"', "MODULE wave ON 'Private Song'", "MODULE Private ON", "MODULE wave REFUSED (Private Song)", "PROF_AUDIO Private Song: 10 writes", "CORE_STATE=Private Song", "RESULT=PrivateSong",
    "SETTING rrfx = Private Song", "SETTING Private = on", "BRW_LOAD deck=1 USB1 track id 42 'Private Song', reason 'Private'", "CPU_T tid 5 'Private Song' 12.3 % [Private] cpu1", "WAVE deck=1 Private Song", "Private Song", "PRIVATE SONG", "PRIVATE_SONG deck=1", "private=1984", "CRASH private@example.com"]) {
    for (const stamp of ["1000 tid=1 ", ""]) assert.doesNotMatch(a.line(stamp + line), /private|song(?!_)|1984|example/i, line);
  }
  assert.doesNotMatch(a.line("1000 tid=1 MODULE wave ON\u2028Private Song"), /private/i, "another kind of line end");
});

test("AN3: one word of the program can be a song too: in quotes and in a list of songs it goes", () => {
  const a = createAnonymiser(texts);
  assert.match(a.line("3000 tid=1 BRW_LOAD deck=1 USB1 track id 42 'Home': loaded (rc=1)"), /^3000 tid=1 BRW_LOAD deck=1 USB1 track id 42 'Name_1': .*\(rc=1\)$/);
  assert.match(a.line("3000 tid=1 BRW_LOAD deck=2 USB1 track id 42 'HOME ': loaded (rc=1)"), /'Name_1/, "the same name, the same label");
  for (const line of ["SETLIST 0:05 Home - Off [120 BPM, 9A]", "SETLIST 0:05 on - off"]) assert.doesNotMatch(a.line(`6000 tid=1 ${line}`), /home|\boff\b/i, line);
});

test("AN4: what finds a fault stays, letter for letter", () => {
  const a = createAnonymiser(texts);
  for (const line of ["EXTENDRR=1.2.0 BUILD=v1.2.0-test14", "EXTENDRR=0.9.18b BUILD=v0.9.18b", "RRMODS=1.1.0 BUILD=v1.1.0", "SETTING rrfx = on", "SETTING sample_volume = 100", "RESULT=INJECT_OK handle=00a1b2c3", "RESULT=LOADED",
    "2000 tid=1 MODULE wave ON", "1000 tid=1 OBS_KEY id=0x4101 ch=1 op=0 v12=-1 v16=2 v20=0 v24=0 v28=0 v32=0 f32=0.000",
    "=== 9000 tid=12 SCREEN_STAT no frames in 30 s", "7000 tid=1 PROF_AUDIO 60 s: 10320 writes, 44100 frames/s, underruns 0, other errors 0, gap avg 1.4 ms max 6.0 ms"]) assert.equal(a.line(line), line);
});

test("AN5: the list of texts is of about this source; an old list takes out more, never less", () => {
  const now = logTexts(), have = new Set(texts.FORMATS), known = now.formats.filter((f) => have.has(f)).length;
  assert.ok(known / now.formats.length > 0.9, `only ${known} of ${now.formats.length} log texts are known: node tools/log-texts.mjs`);
  const old = createAnonymiser({ FORMATS: [], WORDS: "" });
  assert.equal(old.line("2000 tid=1 MODULE wave ON deck=1"), "2000 tid=1 LINE (words taken out)");
});

test("AN6: the ZIP: the logs under names of ours, what was left out by number, and just what the page showed", async () => {
  const log = "1000 tid=1 MODULE wave ON\r\n2000 tid=1 BRW_LOAD deck=1 USB1 track id 42 'Paper Harbour': loaded (rc=1)\n";
  const logs = [{ path: "Nick's stick/ExtendRR_LOG/attempt-1/extendrr_log.txt", text: log }, { path: "ExtendRR_LOG/attempt-1/extendrr_log.txt", text: log }, { path: "Paper Harbour.txt", text: "Paper Harbour\nRRT1SONGPaper Harbour" }];
  const made = anonymisedCopy(logs, texts, { other: 2 });
  assert.deepEqual(made.files.map((f) => f.path), ["ExtendRR_LOG/attempt-1/extendrr_log.txt", "ExtendRR_LOG/attempt-1/extendrr_log_2.txt", "log-file-3.txt"]);
  const zip = readEntries(made.bytes), all = [];
  for (const entry of zip.entries) all.push(`--- ${entry.name} ---\n${new TextDecoder().decode(await extractEntry(zip, entry))}`);
  assert.equal(all.join("\n"), made.preview);
  assert.match(made.preview, /Left out: 2 other files/);
  assert.match(made.preview, /'(Name_\d+)'[\s\S]*'\1'/, "one label in both logs");
  assert.doesNotMatch(made.preview, /paper|harbour|nick|RRT1/i);
  assert.equal(logs[0].text, log);
});

test("AN7: nothing in it can send anything", () => {
  assert.doesNotMatch(fs.readFileSync(new URL("../js/diagnostics-anonymise.js", import.meta.url), "utf8"), /\bfetch\b|XMLHttpRequest|sendBeacon|WebSocket|EventSource|https?:/);
});

test("the first lines of a log, what the player is made of, stay; what somebody typed into a setting does not; a copy cleaned again stays as it is", () => {
  const sheet = ['0 tid=0 FINGERPRINT sheet=2: this player, when this file was begun. The log itself follows', '0 tid=0 FINGERPRINT player=~a1b2 build=v1.2.0-test18',
    '0 tid=0 FINGERPRINT processor revision="0010" part=0xc09 step=10 cores=2 board="EMMA Mobile EV2"', '0 tid=0 FINGERPRINT firmware release="1.08 (2020)" kernel="Linux version 3.0.35" kernel_code=0badcafe',
    '0 tid=0 FINGERPRINT stick=1 part=sda1 kind=vfat mb=61440 free_mb=1200 ours=1 library_kb=10240 maker="SanDisk" model="Ultra Fit"', '0 tid=0 FINGERPRINT setup mods=on test_profile="developer" view="cdj view"'].join("\n");
  assert.equal(createAnonymiser(texts).text(sheet), sheet);
  const once = createAnonymiser(texts).text(`0 tid=0 FINGERPRINT setup mods=on view="${SECRET}" menu_style=Quillfeather\n900 tid=3 BRW_LOAD deck=1 USB1 track id 42 '${SECRET}': asked (rc=0)`);
  assert.ok(!holds(once) && once.includes("mods=on") && once.includes("track id 42"), once);
  assert.equal(createAnonymiser(texts).text(once), once);
});
