import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { source } from "./fixtures/sim.mjs";
import { buttonsByScreen, readTips } from "../js/tips-text.js";
import { isPublicSiteFile } from "../tools/site-files.mjs";

const tips = readTips(source("mods/tips/tips_text.c"), source("mods/menu/buttons.c"));
const shipped = fs.readFileSync(new URL("../../source/config/defaults.txt", import.meta.url), "utf8"), menu = source("mods/menu/settings.c"), screens = buttonsByScreen(tips, shipped, menu);
const at = (file) => new URL(`../${file}`, import.meta.url), of = (id) => tips.screens.find((screen) => screen.id === id);
const says = (id, list, key) => of(id)[list].filter((row) => row.key === key).map((row) => row.what);

test("every row of the table is read, with its screens", () => {
  const rows = source("mods/tips/tips_text.c").split("tips_keys[] = {")[1].split("\n};")[0].split("\n").filter((line) => /^\s*\{/.test(line));
  const read = new Set(tips.screens.flatMap((screen) => [...screen.here, ...screen.shift, ...screen.line]));
  assert.equal(read.size, rows.length);
  assert.equal(tips.screens.length, 16);
  assert.deepEqual(of("TS_STACKED").line.map((row) => `${row.key} ${row.what}`), ["PUSH Settings", "HOLD SHIFT Buttons"]);
  assert.deepEqual(says("TS_SINGLE", "here", "DECK 1/2"), ["Other deck"]); assert.deepEqual(says("TS_STACKED", "here", "DECK 1/2"), []);
  assert.deepEqual(says("TS_SONGS", "here", "PUSH"), ["Load, list stays"]); assert.deepEqual(says("TS_UPNEXT", "here", "TAG TRACK"), ["Remove", "Tag or untag"]);
  assert.deepEqual(of("TS_PRACTICE").line, [], "a screen with only HOLD SHIFT has no line");
  assert.ok(tips.everywhere.some((row) => row.key === "TURN" && row.what === "Switch screen") && tips.everywhere.length > 15);
  assert.equal(tips.moments.length, 7); assert.equal(tips.moments.at(-1).what, "Stock decks", "in the words of the sheet"); assert.equal(tips.empty.length, 4);
});

test("the page says each button once for a screen, as ExtendRR is shipped", () => {
  const find = (id, key) => screens.find((screen) => screen.id === id).rows.filter((row) => row.key === key).map((row) => [row.what, ...row.notes].join(", "));
  for (const { name, rows } of screens) assert.equal(new Set(rows.map((row) => `${row.key}|${row.what}`)).size, rows.length, name);
  const count = screens.reduce((sum, screen) => sum + screen.rows.length, 0), lines = tips.screens.reduce((sum, screen) => sum + screen.here.length + screen.shift.length, 0);
  assert.ok(count < 100 && count < lines / 2, `${count} rows for ${lines}`);
  assert.deepEqual(find("decks", "MENU"), ["The menu"]); assert.deepEqual(find("TS_STACKED", "DECK 1/2"), ["Other deck, only in Single"]);
  assert.deepEqual(find("TS_PLACES", "PUSH"), ["Open, only in folders and playlists", "Load, list stays, not in folders and playlists"]);
  assert.deepEqual(find("everywhere", "PLAY"), ["Start on the bar, off at first: Launch on bar"]); assert.deepEqual(find("everywhere", "MEMORY"), ["Slip"]);
  for (const screen of tips.screens.filter((one) => one.here.length || one.line.length > 1)) assert.ok(screen.id === "TS_PLAYERS_LIST" || screens.some((one) => one.ids.includes(screen.id)), `${screen.id} has its place`);
  /* js/tips-text.js leaves out what is not so with these settings: a new default has to be looked at there */
  for (const [key, value] of Object.entries({ screen_keys: "extendrr", browser: "mods", tag_list: "extendrr", galaxy: "on", sample_key: "hot cue", vj_decks: "off", deckc_fader: "fader 1", cdjview_look: "waveforms", menu_screen: "extendrr", info_screen: "extendrr" })) assert.match(shipped, new RegExp(`^${key} = ${value}$`, "m"), key);
});

test("no long dashes, and no text is the page's own", () => {
  for (const file of ["js/tips-text.js", "js/tips-page.js", "css/tips.css"]) assert.doesNotMatch(fs.readFileSync(at(file), "utf8"), /[\u2013\u2014]/, file);
  assert.throws(() => readTips("", ""), /No tips_keys/);
  assert.throws(() => readTips(source("mods/tips/tips_text.c").replaceAll("TW_QUEUE", "TW_NEVER"), source("mods/menu/buttons.c")), /TW_NEVER: no words/);
});

test("the page goes out with the site, loads nothing from elsewhere and shows all of it", async () => {
  for (const file of ["studio/js/tips-page.js", "studio/js/tips-text.js", "studio/css/tips.css", "source/src/mods/tips/tips_text.c", "source/src/mods/menu/buttons.c"]) assert.ok(isPublicSiteFile(file), file);
  for (const file of ["js/tips-page.js", "js/tips-text.js"]) assert.doesNotMatch(fs.readFileSync(at(file), "utf8"), /https?:\/\//, file);
  assert.match(fs.readFileSync(at("index.html"), "utf8"), /href="#learn\/tips"/);
  class Element {                                             /* as much of a page as js/dom.js and the list need */
    constructor() { this.children = []; this.own = ""; }
    setAttribute() {} addEventListener() {}
    append(...nodes) { for (const node of nodes) assert.ok(typeof node === "string" || node instanceof Element, `a ${typeof node} in the page`); this.children.push(...nodes); }
    replaceChildren(...nodes) { this.children = []; this.append(...nodes); }
    set textContent(value) { this.own = value; }
    get textContent() { return this.own + this.children.map((node) => node.textContent ?? node).join(""); }
  }
  const before = globalThis.document;
  globalThis.document = { createElement: () => new Element(), getElementById: () => null };
  try {
    const { MOMENTS, mountTips } = await import("../js/tips-page.js"), root = new Element();
    mountTips(root, tips, shipped, menu);
    for (const screen of screens) for (const row of screen.rows) assert.ok(root.textContent.includes(row.key) && root.textContent.includes(row.what), `${row.key} ${row.what}`);
    for (const moment of tips.moments) { assert.ok(MOMENTS[moment.id], `${moment.id}: say in js/tips-page.js when it comes`); assert.ok(root.textContent.includes(moment.what), moment.what); }
    assert.doesNotMatch(root.textContent, /T[SWME]_[A-Z]|[a-z]_[a-z]|undefined/, "no names of the code");
  } finally { globalThis.document = before; }
});
