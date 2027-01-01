/* The set list (src/mods/setlist) in Studio: REC on the panel, the faders, and the text file beside the recording.
 * Which track counts is source/tests/host_setlist_test.c's job. Skipped without the module. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, openMenu, menuRow, press, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("setlist") ? false : "this version of ExtendRR has no set list";
const start = async (lines = "") => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^set_list = .*$/m, "")}\n${lines}` });
  for (const deck of engine.decks) deck.playing = true;
  engine.step(1000);
  return engine;
};
const files = (engine) => engine.seen.filter((event) => event.type === "text-file");
const steps = (engine, seconds) => { for (let i = 0; i < seconds; i += 1) { for (const deck of engine.decks) if (deck.positionMs > 60000) deck.positionMs = 1000; engine.step(1000); } };

test("a recording of two tracks becomes REC001.txt", { skip }, async () => {
  const engine = await start("set_list = on\n");
  engine.player("fader-2", 1, 0);
  engine.player("record", 0); steps(engine, 25);
  assert.ok(engine.snapshot().panel.record);
  engine.player("fader-2", 1, 1023); engine.player("fader-1", 0, 0); steps(engine, 25);
  engine.player("record", 0); engine.step(1000);
  assert.equal(files(engine).length, 1, logged(engine).filter((line) => /SETLIST/.test(line)).join("\n"));
  const [{ name, text }] = files(engine), lines = text.split("\n"), [one, two] = engine.decks.map((deck) => deck.track.title);
  assert.equal(name, "REC001.txt");
  assert.match(lines[0], /^REC001\.WAV, 0:(49|50|51), 2 tracks$/);
  assert.ok(lines[2].startsWith("0:00 ") && lines[2].includes(one) && / BPM/.test(lines[2]), text);
  assert.ok(/^0:2\d /.test(lines[3]) && lines[3].includes(two), text);
  engine.player("record", 0); steps(engine, 3); engine.player("record", 0); engine.step(1000);
  assert.equal(files(engine)[1].name, "REC002.txt", "the next recording has the next number");
});

test("off: no file, and the crossfader counts like a fader", { skip }, async () => {
  const engine = await start("set_list = off\n");
  engine.player("record", 0); steps(engine, 22); engine.player("record", 0); engine.step(1000);
  assert.equal(files(engine).length, 0);
  openMenu(engine); assert.ok(menuRow(engine, "Set list"));
  press(engine, KEY.KNOB); openMenu(engine); engine.step(500);
  engine.player("crossfader", 0, 0); engine.player("record", 0); steps(engine, 25); engine.player("record", 0); engine.step(1000);
  assert.equal(files(engine).length, 1, `switched on in the menu\n${logged(engine).filter((line) => /SETTING|SETLIST/.test(line)).join("\n")}`);
  assert.ok(files(engine)[0].text.includes(engine.decks[0].track.title) && !files(engine)[0].text.includes(engine.decks[1].track.title));
});
