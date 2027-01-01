/* The terminal (More > Logs and tests > Terminal) as somebody uses it in the browser: source/src/mods/terminal, over the made-up
 * player of wasm/glue/li_page.c. What it says is read as a person would keep it: SHIFT + PUSH saves the text, here as a download. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, shift, openMenu, menuRow, logged, KEY } from "./fixtures/sim.mjs";

const COMMANDS = ["help", "files", "tour", "top", "log", "mods", "hooks", "profile", "cpu", "ls", "ll", "cd", "cat", "head", "tail", "grep", "free", "ps", "df", "usb", "mount", "dmesg", "uptime", "temp", "version", "history", "save", "clear", "sudo", "duck"];
const start = async (lines = "") => {
  const engine = await boot(lines); engine.step(1500);
  openMenu(engine); assert.ok(menuRow(engine, "Terminal"), "there is a row"); press(engine, KEY.KNOB); engine.step(600);
  turn(engine, 1); engine.step(200);      /* the picture of the keys is there the first time: any key takes it away, and only that */
  engine.at = 0;
  return engine;
};
const page = (engine) => engine.snapshot().menu.page;
const files = (engine) => engine.seen.filter((event) => event.type === "text-file");
const saved = (engine) => { const had = files(engine).length; shift(engine, true); press(engine, KEY.KNOB); shift(engine, false); engine.step(200); return files(engine).slice(had)[0]?.text ?? ""; };
/* A command by its place in the list; the list stands on the last one used. */
const choose = (engine, name) => { const to = COMMANDS.indexOf(name), way = Math.sign(to - engine.at); assert.ok(to >= 0, `no such command: ${name}`); for (let i = 0; i < COMMANDS.length && engine.at !== to; i += 1) { turn(engine, way); engine.step(150); engine.at += way; } assert.equal(engine.at, to, name); press(engine, KEY.KNOB); engine.step(400); };
const pad = (engine, n, deck) => { shift(engine, true, deck); press(engine, KEY.PAD1 + n - 1, deck); shift(engine, false, deck); engine.step(1500); };

test("it opens over the whole screen, says what it is, and BACK leads back to the menu", async () => {
  const engine = await start();
  assert.equal(page(engine), "terminal");
  assert.match(saved(engine), /^ExtendRR .*The terminal is read-only/s);
  press(engine, KEY.BACK); engine.step(100); assert.deepEqual([page(engine), engine.snapshot().menu.label], ["logs and tests", "Terminal"]);
});

test("commands run with TURN and PUSH only: what is there, and what is not", async () => {
  const engine = await start();
  choose(engine, "mods"); choose(engine, "free"); choose(engine, "df"); choose(engine, "dmesg"); choose(engine, "version"); choose(engine, "ps"); choose(engine, "mount");
  const text = saved(engine);
  for (const words of [/\$ mods\n[^$]*\bon +menu/, /\$ free\n.*left for more.*the mods alone.*2\.1 MB of program/s, /\$ df\n.*vfat/s, /\$ dmesg\n.*this line is a warning/s, /\$ version\nExtendRR/, /\$ ps\n.*rbp/s, /\$ mount\n.*read only/s]) assert.match(text, words);
  assert.doesNotMatch(text, /undefined|NaN|cannot be read/);
});

test("top shows the made-up threads with their shares, and BACK stops it, not the page", async () => {
  const engine = await start();
  choose(engine, "top"); engine.step(2500); press(engine, KEY.BACK); engine.step(100);
  assert.equal(page(engine), "terminal");
  const text = saved(engine), share = Number(text.match(/655 +0 +([\d.]+) %/)?.[1]);
  assert.ok(Math.abs(share - 52) < 2, `gui_task has ${share} %, made up as 52`);
  assert.match(text, /\^C/);
});

test("the log is this simulation's own, and it goes on while one looks", async () => {
  const engine = await start("cpulog = off\n");
  pad(engine, 3, 1);
  const text = saved(engine);
  assert.match(text, /\$ log\n/); assert.match(text, /MODULE menu ON|MENU_OPEN/);
});

test("the tour has nine stops, PUSH goes on, and it names the Performance page and the way to files", async () => {
  const engine = await start(); choose(engine, "tour"); engine.step(500);
  for (let i = 0; i < 9; i += 1) { press(engine, KEY.KNOB); engine.step(500); }
  const text = saved(engine);
  assert.match(text, /in 9 steps/); assert.match(text, /5 of 9 +Is the player too busy\?.*8 of 9 +Folders and files.*SHIFT \+ pad 1 on deck 1.*9 of 9 +The log.*End of the tour/s);
});

test("it changes nothing: no setting, no deck, no file", async () => {
  const engine = await start(), before = engine.decks.map((deck) => [deck.playing, deck.tempo]);
  for (const name of ["ls", "history", "sudo", "duck", "hooks", "uptime", "temp", "usb"]) { choose(engine, name); engine.step(200); if (["ls", "history", "hooks"].includes(name)) { press(engine, KEY.KNOB); engine.step(300); }      /* [Enter]: without what it could still take */ }
  assert.deepEqual(engine.decks.map((deck) => [deck.playing, deck.tempo]), before);
  assert.equal(files(engine).length, 0, "nothing is written unasked");
  assert.match(saved(engine), /ls\n.*ExtendRR\.txt.*history\n.*sudoers file.*hooks\n.*uptime\n.*temp\n.*usb\n.*vfat/s, "and every one had its say");
  assert.ok(!logged(engine).some((line) => /SETTING|FAULT|REFUSED terminal/.test(line)));
});

test("left out with `terminal = off`: no row, the File browser above it stays", async () => {
  const engine = await boot("terminal = off\n"); engine.step(1500); openMenu(engine);
  assert.ok(menuRow(engine, "File browser")); turn(engine, 1); assert.notEqual(engine.snapshot().menu.label, "Terminal");
});

test("files: from a place down to a file, its text on the prompt, back again, and out into that folder", async () => {
  const engine = await start();
  const knob = (n) => { for (let i = 0; i < n; i++) { turn(engine, 1); engine.step(150); } press(engine, KEY.KNOB); engine.step(400); };
  pad(engine, 1, 1); pad(engine, 1, 1);      /* files; in it the same pad is stick 1. The cursor is on its first folder, Contents */
  knob(0); knob(0); knob(0);                 /* Contents, Deeper, And deeper */
  knob(0); knob(0); knob(3);                 /* found.txt; PUSH: its actions; the fourth is cat */
  assert.match(saved(engine), /\$ cat .*found\.txt\nYou found it/s);
  press(engine, KEY.BACK); engine.step(300); press(engine, KEY.BACK); engine.step(300);      /* the file, its folder */
  assert.equal(page(engine), "terminal"); assert.equal(saved(engine), "", "in files there is no text to save");
  press(engine, KEY.BACK, 0, 900); engine.step(200);
  choose(engine, "ls"); press(engine, KEY.KNOB); engine.step(400);
  assert.match(saved(engine), /And deeper\$ ls\n[^$]*found\.txt/, "the prompt is in the folder where files was left");
});
