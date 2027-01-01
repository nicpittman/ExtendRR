/* Clear labels everywhere in the MODS menu (Professional look): no text is cut or touches another one, every row has a help line, and a
 * row that cannot do anything right now says why. Asked of the pictures themselves: sim/menu-host.js texts().
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { PROJECT } from "../js/project.js";
import fs from "node:fs";
import { boot, press, openMenu, menuRow, turn, shift, source, hasModule, RELEASE, SHIPPED, KEY } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const MENU_W = 400, HELP = [239, 290], FIRST = 24, LAST = 97;      /* of a long choice, 0 to 100: these ends of it */
const OFF = RELEASE.replace(/^(\w+) = on$/gm, (line, key) => (key === "menu" ? line : `${key} = off`));
const start = async (config) => { const engine = await boot("", { config: config.replace("splash = explode", "splash = off") }); engine.step(1500); return engine; };
const texts = (engine, wide = MENU_W) => engine.menu.texts().filter((text) => text.wide === wide).sort((a, b) => a.y - b.y || a.x - b.x);
const words = (engine) => texts(engine).filter((text) => text.y >= HELP[0] && text.y < HELP[1]).map((text) => text.text).join(" ");
/** What is wrong with the picture: cut texts, and pairs with less than 4 columns or 2 rows between them. */
const faults = (engine, wide) => {
  const all = texts(engine, wide), found = all.filter((text) => text.cut).map((text) => `cut: "${text.text}"`);
  all.forEach((a, i) => all.slice(i + 1).forEach((b) => {
    if (a.text + b.text !== "ExtendRR" && a.x < b.x + b.w + 4 && b.x < a.x + a.w + 4 && a.y < b.y + b.h + 2 && b.y < a.y + a.h + 2) found.push(`"${a.text}" touches "${b.text}"`);
  }));
  return found;
};
/* what each feature says about its rows: mods/<feature>/<feature>_live.c */
const MODS = new URL("../../source/src/mods/", import.meta.url), LIVE = ["mods/menu/live.c", ...fs.readdirSync(MODS).map((name) => `mods/${name}/${name}_live.c`).filter((file) => fs.existsSync(new URL(file.slice(5), MODS)))];
const HELPS = (source("mods/menu/tree_order.h") + source("mods/menu/settings.c") + LIVE.map(source).join("") + source("mods/radio/radio_rows.c")).replaceAll('" XRR_PRODUCT "', PROJECT.name);

for (const [name, config] of [["as released", RELEASE], ["every mod off", OFF], ["another set of values", `${RELEASE.replace(/^(view|set_timer|tempo_own) = .*$/gm, "")}\nview = vj view\nset_timer = 120\ntempo_own = 100\n`]]) {
  test(`${name}: every page and row reads clearly, each value too`, async (t) => {
    const engine = await start(config), menu = () => engine.snapshot().menu, bad = [];
    const look = (where, ...whole) => {
      engine.step(100); const there = texts(engine).map((text) => text.text);
      for (const fault of [...faults(engine), ...whole.filter((word) => !there.includes(word)).map((word) => `"${word}" is not there as a whole`)]) bad.push(`${where}: ${fault}`);
    };
    let rows = 0;
    openMenu(engine);
    for (const page of MENU_PAGES) {
      if (page === "info") continue;
      for (const label of engine.menu.menuRows(MENU_PAGES.indexOf(page)).filter(Boolean)) {
        if (!menu().open) { engine.step(300); openMenu(engine); }
        assert.ok(menuRow(engine, label, page, true), `${page} > ${label}`); rows += 1;
        const where = `${page} > ${label}`, value = menu().value; look(where, label.replace("...", ""), ...(value === ">" ? [] : [value]));
        const help = words(engine), bank = label === "Color FX" && value.startsWith("BANK");      /* what its four buttons do stands there */
        if (!help) bad.push(`${where}: no help`);
        else if (value === "N/A" || value === "-") { if (!/^(Off with|Off since|Copy sample1\.wav or sample1\.mp3|Copy (?:a clip|rickroll\.rrclip) to the folder CLIPS|Not on this player|Only for|For CDJ View and VJ View only)/.test(help)) bad.push(`${where} is ${value} and does not say why: ${help}`); }
        else if (!bank && !HELPS.includes(`"${help}"`) && !/^(Off since power-on|Set in ExtendRR\.txt|Autoplay (ON|OFF|\?), Load lock (ON|OFF|\?)$)/.test(help)) bad.push(`${where}: the help line is not whole: ${help}`);
        press(engine, KEY.KNOB); engine.step(100);
        if (menu().page !== page) { press(engine, KEY.BACK); continue; }
        if (!menu().open || !menu().editing) { if (menu().open && /^(ON|OFF)$/.test(value)) press(engine, KEY.KNOB); continue; }      /* a switch goes back; what a view shows closed the menu */
        for (let n = 0; n < 200 && menu().choice > 0; n += 1) turn(engine, -1);
        for (let n = 0, last = -1; menu().choice !== last && n < 120; n += 1) {
          last = menu().choice;
          if (n < FIRST || n > LAST) look(`${where} = ${menu().value}`, menu().value);
          turn(engine, 1);
        }
        press(engine, KEY.BACK);
      }
      for (let i = 0; i < 20 && menu().open && menu().page !== "main"; i += 1) press(engine, KEY.BACK);
      assert.ok(!menu().open || menu().page === "main", `20 x BACK: still on page ${menu().page}`);
    }
    if (!menu().open) openMenu(engine);
    assert.ok(menuRow(engine, "Info")); press(engine, KEY.KNOB); engine.step(1500); assert.equal(menu().page, "info");
    for (let n = 0; n < 16; n += 1) { look(`Info, ${n} turns down`); turn(engine, 1); }
    assert.ok(texts(engine).some((text) => text.text === "last until power off"));
    assert.deepEqual([...new Set(bad)], []);
    t.diagnostic(`${rows} rows`);
  });
}

test("EQ and knobs: the words and numbers in the picture touch nothing, in both sizes and with any knobs", async () => {
  for (const size of ["small", "full screen"]) {
    const engine = await start(RELEASE.replace(/^menu_size = .*$/m, `menu_size = ${size}`)), bad = [], wide = size === "small" ? MENU_W : 800;
    openMenu(engine); assert.ok(menuRow(engine, "EQ style"));
    for (const curve of [0, 1]) {
      for (const style of [0, 1, 1]) for (const [at, low, mid, high] of [[0, 0, 0, 0], [1, 512, 512, 512], [2, 1023, 1023, 1023], [3, 0, 512, 1023], [4, 300, 700, 90]]) {
        for (const deck of [1, 2]) { engine.player(`eq-low-${deck}`, 0, low); engine.player(`eq-mid-${deck}`, 0, mid); engine.player(`eq-high-${deck}`, 0, high); }
        engine.step(300); bad.push(...faults(engine, wide)); assert.ok(texts(engine, wide).some((text) => text.text === "DECK 2"), `the picture is there (${at})`);
        if (at === 4 && style) { press(engine, KEY.KNOB); turn(engine, 1); engine.step(100); bad.push(...faults(engine, wide)); press(engine, KEY.KNOB); engine.step(2000); }
      }
      if (!curve) { assert.ok(menuRow(engine, "EQ curve", "eq and knobs")); press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); engine.step(300); assert.equal(engine.snapshot().menu.value, "ISOLATOR"); assert.ok(menuRow(engine, "EQ style")); }
    }
    assert.deepEqual([...new Set(bad)], []);
  }
});

test("the SHIFT sheet and the small start card", async () => {      /* the whole screen's three lines: sim-splash.test.js */
  const engine = await boot("", { config: RELEASE.replace("splash = explode", "splash = simple") }), sizes = new Set(), bad = [];
  const look = () => { for (const wide of new Set(engine.menu.texts().map((text) => text.wide))) { sizes.add(wide); bad.push(...faults(engine, wide).map((fault) => `${wide} wide: ${fault}`)); } };
  for (let n = 0; n < 40; n += 1) { engine.step(100); look(); }
  const before = sizes.size;
  shift(engine, true); engine.step(1500); look(); shift(engine, false); engine.step(300);
  assert.ok(before > 0 && sizes.size > before, `both were there: ${[...sizes]}`);
  assert.deepEqual([...new Set(bad)], []);
});

test("a part that is switched off in the menu: its rows say with what", async () => {
  const engine = await start(RELEASE);
  openMenu(engine); assert.ok(menuRow(engine, "SLIP and REV")); press(engine, KEY.KNOB); engine.step(400);
  assert.ok(menuRow(engine, "Brake mode")); engine.step(100);
  assert.deepEqual([engine.snapshot().menu.value, words(engine)], ["N/A", "Off with Slip and reverse: switch that on first"]);
  menuRow(engine, "SLIP and REV"); press(engine, KEY.KNOB); engine.step(400); menuRow(engine, "Brake mode"); engine.step(100);
  assert.equal(engine.snapshot().menu.value, "TOUCH & RELEASE");
});

/* The name after BACK is the one at the top of that page, and what TRACK MARK says in VJ View has room in its small box */
test("BACK names the page as its heading does, and FULL SIZE fits its box", { skip: hasModule("menu") && hasModule("visualiser") ? false : "no menu or VJ View" }, async () => {
  const engine = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off"), asIs: true }); engine.step(3000);
  const has = (text) => engine.menu.texts().some((t) => t.text === text);
  press(engine, KEY.MENU); engine.step(400); assert.ok(menuRow(engine, "EQ style")); engine.step(400);
  assert.ok(has("BACK: FX and EQ"), engine.menu.texts().map((t) => t.text).filter((t) => t.startsWith("BACK")).join(", "));
  const vj = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off").replace("view = cdj view", "view = vj view"), asIs: true }); vj.decks[0].playing = true; vj.step(3000);
  let seen = 0;
  for (let i = 0; i < 3; i += 1) { press(vj, 0x0409); vj.step(400); const box = vj.menu.texts().filter((t) => t.wide === 104); seen += box.length; for (const t of box) assert.ok(t.x >= 3 && t.x + t.w <= 101, `${t.text} at ${t.x}, ${t.w} wide`); }
  assert.ok(seen, "TRACK MARK says what the tracks are now");
  press(engine, KEY.MENU); engine.step(300); press(engine, KEY.BROWSE); engine.step(600);
  assert.ok(has("SONGS") && !has("TRACKS"), "the column over \"10 songs\" says SONGS");
});
