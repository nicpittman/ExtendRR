/* One rule for every row of the MODS menu, in both looks (source/src/ask/settings.h): what PUSH, turning and BACK
 * do follows from the kind of row. A new row goes into KINDS and is then held to the rule like all others.
 *
 *   kind     PUSH                              turning, before / while it is open     BACK, before / while it is open
 *   switch   flips ON and OFF, always          one row                                one page up
 *   choose   opens the choice, takes it        one row / one value, stops at the ends one page up / as it was
 *   open     opens that page                   one row                                one page up, back on this row
 *   do       does it                           one row                                one page up
 *   shown    nothing                           one row                                one page up
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import fs from "node:fs";
import { boot, press, openMenu, menuRow, turn, logged, RELEASE, KEY } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const TWO_EACH = fs.existsSync(new URL("../../source/src/mods/riser/riser.c", import.meta.url));      /* the AUX and mic EQ knobs have two uses: a choice, else a switch */
const KINDS = {
  switch: ["Open Library", "Fast load", "Light Master Tempo", "Rescue in stock", "Quick restart", "Rescue folder", "Anonymise logs", "SHIFT + SYNC", "Instant settings", "Lock settings", "Radio", "Automix", "DECK 1/2 selects 3/4", "CUE of 3/4 off at full", "All mods", "Other deck", "Sections", "Key match", "On air", "Lizard", "Show contents", "Grid check", "Clip sound", "Clip to the beat", "Rickroll key", "Launch on bar", "Gate cue", "Hot cue protect", "Auto cue deck 1", "Auto cue deck 2", "Autoplay", "SLIP and REV", "SLIP after load", "Beat jump 3 + 4", "FLAC", "Keep songs", "FX page", "FX page: pairs", "FX page: 7 more", "Effects on the pads", "Beat FX time",
    ...(TWO_EACH ? [] : ["Parameter", "FX EQ"]), "Mixer", "Bar numbers", "Splash with SHIFT", "Remember jump page", "Splash sound", "Stock screen", "SHIFT help", "Read USB library", "Set list", "Preview", "Instant Sample", "Stems page", "Show file type", "Stream 3/4", "DJ Telemetry", "Safety net", "Sound guard", "Rest the REVERB", "Rest the screen", "VJ View by chip", "Quick waveform", "Smooth waveform", "Log to USB", "CPU log", "Debug log", "Load lock", "Hot cue colours", "On air display", "Stock screen saver", "Player messages", "Nothing loaded", "Recording room", "Master in the red", "Slow stick", "Plays, not heard", "Player busy"],
  choose: ["Stems", "Test mode", "Rescue messages", "Tips", "Cue marks", "Songs start at", "Splash", "Screen saver", "ExtendRR sleep", "Stock power off", "Splash length", "Splash in a set", "Trim helper", "Number of decks", "VINYL changes", "Stock shows 3/4", "Song art", "Groovebox", "Groovebox synth", "Volume of 3/4", "SYNC of 3/4", "Mix", "Next song", "After Up Next", "Change", "Demo", "Rickroll", "Clip", "Jog adjust", "Play", "Order", "Key", "Songs", "Screen", "Style", "Beatmatching", "Waveform", "Beat FX", "Beat FX now", "ECHO plays", "REVERB plays", "FLANGER plays", "DUB ECHO plays", "PITCH plays", "NOISE plays", "FILTER plays", "Color FX", "Song list", "Layout", "Deck look", "Phase meter", "Hide", "Section names", "Deck colours", "Deck 1 colour", "Deck 2 colour", "Deck 3 colour", "Zoom", "Picture", "Sensitivity", "Tracks", "Pads", "Tempo ranges", "Own tempo range", "Slider guard", "Tempo glide", "Brake mode",
    "Brake deck 1", "Brake deck 2", "Reverse button", "Backspin length", "An effect ends by", "Pad lights", "Replace Beat FX", "Beat FX channel", "A pad tap plays", "All screens", "Keys for screens", "CUE/LOOP CALL", "Song list foot", "Song list waveforms", "3-BAND colours", "Frame rate", "Song list middle", "Song list last", "Saver time", "Saver picture", "Saver brightness", "Tag list", "Song map", "Map knob", "Song info", "Menu screen", "Menu", "FX page size", "Fader curve", "Master level", "Power off by itself", "Menu style", "See-through", "Menu opens", "Playhead", "Stock screen", "Keys", "Quantize", "Hot cue load", "Auto cue level", "EQ curve", "Headphones", "Brightness", "Set clock", "Deck test", "Deck demo", "Performance line", ...(TWO_EACH ? ["AUX knob", "Mic EQ knobs"] : [])],
  open: ["Loading", "Extra decks", "FX page settings", "This menu", "Screen off and sleep", "Waveforms and colours", "List columns", "Songs", "Song rescue", "Screens", "Pads and cues", "Fun", "Safety", "Speed", "Start picture", "Help", "Auto", "Player settings", "Buttons", "Info", "CDJ View", "VJ View", "Tempo and practice", "Decks", "Effects", "Display", "Logs and tests", "Tests", "Sample pad", "File browser", "Terminal", "Performance", "Warnings", "EQ and knobs", "EQ style", "Credits", "Guide", "Set Preflight", "Track Memory", "Profiles"],
  do: ["Extra decks: how to", "RR Arcade", "Save log", "Screenshot", "Grid adjust", "UTILITY", "Stock song list"],      /* the tests have a page of their own: sim-testpage.test.js */
  shown: ["Color FX banks"],                       /* set in ExtendRR.txt */
};
/* the pages that are not one PUSH from the first page, and the page above each */
const UP = { "eq and knobs": "effects", "fx page settings": "effects", "start picture": "display", screens: "display", "cdj view": "display", "vj view": "display", "screen off and sleep": "display", "waveforms and colours": "display", "song rescue": "safety", warnings: "safety", "list columns": "songs",
  "extra decks": "decks", "tempo and practice": "decks", "this menu": "help", profiles: "help", speed: "logs and tests", tests: "logs and tests" };
const kindOf = (label, page) => (page === "main" && KINDS.open.includes(label) ? "open" : page === "cdj view" && label === "Bar numbers" ? "choose" : Object.keys(KINDS).find((kind) => KINDS[kind].includes(label)));      /* "Songs" is a group there, and a row of Radio and Automix */

for (const look of ["professional", "original"]) test(`${look}: every row does on PUSH, turning and BACK what its kind says`, async (t) => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^menu_style = .*$/m, `menu_style = ${look}`).replace(/^stock_power_off = .*$/m, "")}\nmenu_rows = on\nmenu_opens = last place\nstock_power_off = allow\n${look === "original" ? "radio = on\n" : ""}` });
  engine.step(1500);
  const menu = () => engine.snapshot().menu, place = () => { const { page, id: label, value } = menu(); return { page, label, value }; };      /* by the names of settings.c */
  const kind = () => logged(engine).filter((line) => line.startsWith("MENU_ROW ")).at(-1).split("|").at(-1);
  const go = (page, label) => {                              /* opened again if a choice closed it: then it is on that row by itself */
    if (!menu().open) { engine.step(500); openMenu(engine); engine.step(100); return; }
    if (menu().page !== page || menu().id !== label) assert.ok(menuRow(engine, label, page), `${page} > ${label} is reached`);
  };
  const push = () => { press(engine, KEY.KNOB); engine.step(300); };
  const table = [];
  if (look === "original") { openMenu(engine); go("main", "Color FX"); push(); for (let i = 0; i < 8; i += 1) turn(engine, 1); push(); }      /* MY BANK and RADIO: the rows that come with them */
  for (const page of MENU_PAGES.filter((name) => name !== "info")) {
    openMenu(engine); if (!menu().open) openMenu(engine);
    const now = () => engine.menu.menuIds(MENU_PAGES.indexOf(page)).filter(Boolean), done = new Set();      /* some rows are there only with another one: looked at anew each time */
    for (let i = 0; i < now().length; i += 1) {
      const rows = now(), label = rows[i]; if (done.has(label)) continue; done.add(label);
      go(page, label);
      const was = place(), what = kind();
      assert.equal(was.label, label);
      assert.ok(kindOf(label, page), `${label} is a new row: write in KINDS what it is`);
      assert.equal(what, ["N/A", "-", ""].includes(was.value) ? "shown" : kindOf(label, page), `${label} (${was.value})`);
      if (i && i < rows.length - 1) {                          /* a quick turn counts as 20: still one row */
        turn(engine, 20); assert.equal(menu().id, rows[i + 1]); turn(engine, -20); assert.equal(menu().id, label);
      }
      table.push(`${page} > ${label}: ${what}, ${was.value}`);
      if (what === "switch" && label !== "All mods") {
        assert.match(was.value, /^(ON|OFF)$/);
        push(); go(page, label); assert.deepEqual([menu().editing, place()], [false, { ...was, value: was.value === "ON" ? "OFF" : "ON" }], `${label}: one push flips it`);
        push(); go(page, label); assert.deepEqual([menu().editing, place()], [false, was], `${label}: and back`);
      }
      if (what === "choose") {
        push(); assert.deepEqual([menu().editing, menu().open, place()], [true, true, was], `${label}: PUSH opens the choice on what counts now`);
        const first = menu().choice; turn(engine, 20); if (menu().choice === first) turn(engine, -20);
        assert.equal(Math.abs(menu().choice - first), 1, `${label}: one value at a time, also in a quick turn`);
        press(engine, KEY.BACK); assert.deepEqual([menu().editing, menu().open, place()], [false, true, was], `${label}: BACK leaves it as it was`);
        push();
        for (const way of [1, -1]) { for (let last = -1; menu().choice !== last;) { last = menu().choice; turn(engine, way); } const end = menu().choice;   /* no fixed 110 turns: each is a line in the log, and that has an end */ turn(engine, way); assert.equal(menu().choice, end, `${label}: stops at the end`); }
        assert.equal(menu().choice, 0);
        for (let n = 0; n < first; n += 1) turn(engine, 1);
        turn(engine, 1); if (menu().choice === first) turn(engine, -1);
        const offered = menu().value; push(); go(page, label);      /* the demo: opening the menu has ended it */
        assert.deepEqual([menu().editing, place()], [false, { ...was, value: label === "Demo" ? "OFF" : offered }], `${label}: the second push takes it, the cursor stays`);
        push(); for (let i = 0; i < 20 && menu().choice !== first; i += 1) turn(engine, menu().choice > first ? -1 : 1);
        assert.equal(menu().choice, first, `20 turns on page ${menu().page}, ${label}: not back at its first choice`);
        push(); go(page, label); assert.deepEqual(place(), was, `${label}: back again`);
      }
      if (what === "open") { push(); assert.notEqual(menu().page, page); if (label === "Terminal") { press(engine, KEY.BACK); engine.step(100); } /* its picture of the keys, the first time: a step of its own */ press(engine, KEY.BACK); engine.step(100); assert.deepEqual(place(), was, `${label}: BACK, and on this row again`); }
      if (what === "shown") { push(); assert.deepEqual([menu().editing, menu().open, place()], [false, true, was], `${label}: PUSH does nothing`); }
      if (page !== "main") { press(engine, KEY.BACK); assert.equal(menu().page, UP[page] ?? "main", `${label}: BACK is one page up`); press(engine, KEY.KNOB); }
    }
    for (let i = 0; i < 20 && menu().page !== "main"; i += 1) press(engine, KEY.BACK);
    assert.equal(menu().page, "main", `20 x BACK: open ${menu().open}, still on page ${menu().page}`);
    press(engine, KEY.BACK); assert.equal(menu().open, false, "BACK on the first page closes the menu"); engine.step(400);
  }
  t.diagnostic(`${table.length} rows\n${table.join("\n")}`);
});

for (const look of ["professional", "original"]) test(`${look}: Info: turning goes down the modules and stops at the ends, PUSH shows the splash, BACK goes back`, async () => {
  const engine = await boot("", { config: RELEASE.replace("splash = explode", "splash = off").replace(/^menu_style = .*$/m, `menu_style = ${look}`) });
  engine.step(1500); openMenu(engine); menuRow(engine, "Info"); press(engine, KEY.KNOB);
  const menu = () => engine.snapshot().menu, modules = look === "original" ? [98, 118] : [160, 286];                      /* these lines of the picture: the CPU above them changes by itself */
  const picture = () => { const { pixels, w } = engine.screenState().overlay; return createHash("sha1").update(Uint16Array.from(pixels.slice(modules[0] * w, modules[1] * w))).digest("hex"); };
  const down = [picture()];
  for (let n = 0; n < 40; n += 1) { turn(engine, 1); assert.equal(menu().page, "info"); if (picture() !== down.at(-1)) down.push(picture()); }
  assert.ok(down.length > 1, "there are more modules than fit at once");
  for (const was of down.slice(0, -1).reverse()) { turn(engine, -1); assert.equal(picture(), was, "and the same way back"); }
  turn(engine, -1); assert.equal(picture(), down[0], "it stops at the first");
  press(engine, KEY.BACK); assert.deepEqual([menu().page, menu().label], ["help", "Info"]);
  press(engine, KEY.KNOB); press(engine, KEY.KNOB); engine.step(400);
  assert.equal(menu().open, false); assert.ok(logged(engine).some((line) => line.startsWith("SPLASH again from MODS menu > Info")));
});
