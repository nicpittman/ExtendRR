/* Look inside (More > Logs and tests > Look inside) in the browser: source/src/mods/lookinside, over the made-up player of
 * wasm/glue/li_page.c. What a file is, is tested byte by byte in source/tests/host_lookinside_test.c. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, withShift, openMenu, menuRow, logged, KEY } from "./fixtures/sim.mjs";

const start = async () => {
  const engine = await boot("menu_size = full screen\n"); engine.step(1500);
  openMenu(engine); assert.ok(menuRow(engine, "Look inside"), "there is a row"); press(engine, KEY.KNOB); engine.step(300);
  return engine;
};
const texts = (engine) => engine.menu.texts().map((text) => text.text);
const place = (engine, n) => { for (let i = 0; i < n; i += 1) turn(engine, 1); press(engine, KEY.KNOB); engine.step(300); };
const enter = (engine, steps = 0) => { for (let i = 0; i < steps; i += 1) turn(engine, 1); press(engine, KEY.KNOB); engine.step(300); };

test("Memory shows the player, ExtendRR, files, the system and what is free, and what the mods alone have", async () => {
  const engine = await start(); place(engine, 1); engine.step(1200);
  const seen = texts(engine);
  assert.ok(["In use", "Stock player", "ExtendRR", "Files in memory, also of ExtendRR", "The system", "Free"].every((text) => seen.includes(text)) && seen.includes("at least 7.1 MB, 1.4 %"), seen.join(" | "));
  assert.ok(seen.some((text) => /pictures, lists and sounds is not included/.test(text)), "and what is not in that number");
});

test("Processor keeps its last minute when the page is left, and shows ExtendRR's part", async () => {
  const engine = await start(); place(engine, 0); engine.step(9000);
  const most = () => Number(texts(engine).map((text) => /^at most \d+ % in (\d+) s$/.exec(text)?.[1]).find(Boolean));
  const before = most(); assert.ok(before >= 6, `${before}`); assert.ok(texts(engine).includes("Stock player") && texts(engine).some((text) => /^ExtendRR \d+ %$/.test(text)), texts(engine).join(" | "));
  assert.ok(texts(engine).includes("43 C") && texts(engine).includes("Temperature"), "how warm it is, with its name");
  press(engine, KEY.BACK); engine.step(4000); press(engine, KEY.KNOB); engine.step(2500);
  assert.ok(most() >= before, `${most()} after ${before}`);
});

test("a stick says how large it is, what is free and how much is used", async () => {
  const engine = await start(); place(engine, 2); engine.step(1500);
  assert.ok(texts(engine).includes("57.8 GB, 35.7 GB free, 38 % used"), texts(engine).join(" | "));
});

test("Sticks shows the two sockets by name, and no third or fourth", async () => {
  const engine = await start(); place(engine, 2);
  const seen = texts(engine);
  for (const text of ["USB 1", "USB 2", "no stick in"]) assert.ok(seen.includes(text), `${text}: ${seen.join(" | ")}`);
  assert.ok(!seen.some((text) => /^USB [34]|usb[34]/.test(text)));
});

const rest = (engine, steps) => { for (let i = 0; i < Math.abs(steps); i += 1) turn(engine, Math.sign(steps)); engine.step(500); return texts(engine); };
const push = (engine) => { press(engine, KEY.KNOB); engine.step(400); return texts(engine); };
const has = (seen, ...all) => { for (const text of all) assert.ok(seen.some((one) => text instanceof RegExp ? text.test(one) : one === text), `${text}: ${seen.join(" | ")}`); };
const onStick = async () => { const engine = await start(); place(engine, 2); push(engine); push(engine); return engine; };      /* USB 1, its only folder */

test("resting on a folder or a file shows what is in it, without a push", async () => {
  const engine = await onStick();
  has(rest(engine, 0), "1 folder, 2 files, 72.3 MB", "First sample.wav", "PUSH: open");      /* Contents */
  has(rest(engine, 1), "2 folders", "rekordbox", "USBANLZ");                              /* PIONEER */
  has(rest(engine, 3), "Set list", "2. faster");                                           /* notes.txt */
  assert.ok(!logged(engine).some((line) => /FAULT|REFUSED look/.test(line)));
});

test("nothing is asked for while the knob turns", async () => {
  const engine = await onStick();
  rest(engine, 0); for (let i = 0; i < 4; i += 1) { turn(engine, 1); assert.ok(!texts(engine).some((text) => /^2 folders$|^1 file, |^Set list$/.test(text)), "passing by"); }
  engine.step(500); has(texts(engine), "Set list");
});

test("a file says what it is; PUSH shows every byte of it, what can be read in it, and what it is again", async () => {
  const engine = await onStick(); push(engine); has(rest(engine, 1), "WAV", "3:35 long", "data: the sound");
  has(push(engine), "WAV", "44.1 kHz, 16 bit, stereo", "3:35 long", "PUSH: its bytes");
  has(push(engine), "TURN: page", "PUSH: as text", "52", "R", "RIFF: the head", /^0+ of 242B49C, 0 %$/);
  has(rest(engine, 1), /^0000100 of 242B49C, 0 %$/, "data: the sound");       /* a page on */
  withShift(engine, () => { for (let i = 0; i < 6; i += 1) turn(engine, 1); }); engine.step(500);
  has(texts(engine), /^242B[0-9A-F]+ of 242B49C, 100 %$/, "data: the sound");               /* its end, and it stays there */
  has(push(engine), "PUSH: what it is", "TURN: scroll"); has(push(engine), "WAV", "PUSH: its bytes");
  assert.ok(!logged(engine).some((line) => /FAULT|REFUSED look/.test(line)));
});

test("a text has its bytes too, and SHIFT + TURN goes from part to part of a file of rekordbox", async () => {
  const engine = await onStick(); rest(engine, 4);
  has(push(engine), "Set list", "PUSH: its bytes"); has(push(engine), "53", "S", /^0+ of 27, 100 %$/, "PUSH: the text"); has(push(engine), "Set list");
  press(engine, KEY.BACK); engine.step(300); rest(engine, -3); push(engine); rest(engine, 1); push(engine);      /* PIONEER, USBANLZ */
  for (let i = 0; i < 4 && !texts(engine).some((text) => /^ANLZ0000/.test(text)); i += 1) push(engine);
  has(push(engine), /PMAI/); if (!texts(engine).includes("PUSH: as text")) push(engine);
  const first = texts(engine).find((text) => / of [0-9A-F]+, \d+ %$/.test(text));
  withShift(engine, () => { turn(engine, 1); turn(engine, 1); }); engine.step(500);
  const later = texts(engine).find((text) => / of [0-9A-F]+, \d+ %$/.test(text));
  assert.ok(first && later && first !== later, `${first} -> ${later}`); has(texts(engine), /^PQTZ/);
});

test("a screenshot in the file browser: its name, its size, and that it is a picture, not its bytes as text", async () => {
  const engine = await onStick(); rest(engine, 2); has(texts(engine), "ExtendRR_LOG"); push(engine); push(engine);      /* screenshots, the only folder in it */
  has(rest(engine, 0), "shot-1.png"); const seen = push(engine);
  has(seen, /shot-1\.png/, "a picture, PNG", "800 x 480 pixels", /^80 KB, /, "PUSH: its bytes");
  assert.ok(!seen.some((text) => /IHDR|^line \d/.test(text)), seen.join(" | "));
});

test("a script of the player's own system is text at once, line by line, with its bytes one push away", async () => {
  const engine = await start(); place(engine, 3);                                        /* The player */
  const open = (name, nr) => { rest(engine, -40); rest(engine, nr); const seen = push(engine); assert.ok(seen.some((text) => text === name || (name.startsWith("/") && text.startsWith("/") && text.endsWith(name))), `${name}: ${seen.join(" | ")}`); return seen; };      /* nr: rows under ".." */
  has(open("/etc", 3), "..", "-> hotplug.d/default"); open("/hotplug.d", 1); open("/default", 1);
  const seen = open("default.hotplug", 1); has(seen, "#!/bin/sh", "PUSH: its bytes", /^line 1 of \d+, \d+ %$/, "1", "2");
  if (seen.includes("TURN: scroll")) has(rest(engine, 1), /^line 2 of \d+/);
  has(push(engine), "PUSH: the text", / of [0-9A-F]+, \d+ %$/); has(push(engine), "PUSH: its bytes", /^line \d of \d+/);
  assert.ok(!logged(engine).some((line) => /FAULT|REFUSED look/.test(line)));
});
