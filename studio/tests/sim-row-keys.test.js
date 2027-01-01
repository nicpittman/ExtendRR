/* A row of the menu whose thing has a button on the player says that button, in both sizes of the menu.
 *
 * The button comes from the one table (source/src/mods/menu/buttons.c); it stands small on the row itself. Where a long name and a long value leave
 * no room for it there, the sentence under the list has to say it. And a sentence that names a button has to belong to a row that has one:
 * so nobody can add a feature with a button and forget the row. What names a button for another reason is in SAYS_ONLY, with the reason.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, menuRow, source, SHIPPED, KEY } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const cell = (text) => (text === "NULL" ? null : text.slice(1, -1));
const HOW = { TAP: "", HOLD: "HOLD ", SHIFT: "SHIFT + ", SHIFT_HOLD: "HOLD SHIFT + ", BOTH: "Both " };
const BUTTONS = [...source("mods/menu/buttons.c").matchAll(/^\s*(?:SH\(C_\w+,\s*\w+|ONE\(BT_(\w+)),\s*AT_\w+,\s*IF_(\w+),\s*"([^"]*)",\s*"[^"]*",\s*(NULL|"[^"]*"),\s*(NULL|"[^"]*")\)/gm)]
  .map(([, how = "SHIFT", holds, key, set, row]) => ({ holds, text: HOW[how] + key, set: cell(set), row: cell(row) ?? cell(set) })).filter((one) => one.row && ["ALWAYS", "RULE", "TAGS"].includes(one.holds));
const ROWS = [...source("mods/menu/settings.c").matchAll(/^\s*\{ "([^"]*)",\s*"([^"]*)",\s*"([^"]*)",.*$/gm)].map(([line, page, label, key]) => ({ page, label, key, says: [...line.matchAll(/"((?:[^"\\]|\\.)*)"/g)].map((it) => it[1]).filter((it) => it.length > 24).at(-1) ?? "" }));

/* The sentence names a button, but the row has none of its own: why */
const SAYS_ONLY = {
  "All screens": "the way back to our menu, not its button", "Lock settings": "", "RR Arcade": "how it ends", "Movie list": "how it ends", "Beatmatching": "how it ends", "Deck demo": "how it ends", "Extra decks: how to": "how it ends", "Number of decks": "what it is good for; the row of the button is Extra decks",
  "Layout": "DECK 1/2 swaps the deck of one of its layouts", "UTILITY": "the way back", "Stock song list": "the way back", "Keys for screens": "it is about those buttons", "CUE/LOOP CALL": "its name is the button", "SHIFT + SYNC": "its name is the button",
  "Song list foot": "", "Song list waveforms": "", "Splash with SHIFT": "", "Saver time": "", "Saver picture": "", "Saver brightness": "", "Tips": "HOLD SHIFT is the sheet, its row is SHIFT help", "Menu screen": "it is about that button", "A pad tap plays": "its name is the button", "FX page size": "", "Grid check": "HOLD PUSH mends what it found", "Map knob": "it is about that knob",
};
const NAMED = /\b(?:SHIFT \+ (?:a )?[A-Zp][A-Z/ ]*[A-Za-z]|H(?:OLD|old) (?:SHIFT|HOT CUE|BEAT LOOP|SLIP LOOP|PUSH|MENU|CUE\/LOOP CALL [<>]|DUB ECHO|a pad))/;

for (const size of ["full screen", "small"]) test(`menu, ${size}: every row that has a button on the player says it`, async (t) => {
  const engine = await boot("", { config: `${SHIPPED.replace(/^(splash|tips|menu_size|deckc|rickroll_key|automix_key|colorfx|colorfx_bank2|slip|mixer) = .*$/gm, "")}\nsplash = off\ntips = off\nmenu_size = ${size}\ndeckc = mix\nrickroll_key = on\nautomix_key = on\ncolorfx = on\ncolorfx_bank2 = on\nslip = on\nmixer = on\n`, asIs: true });
  engine.decks[0].playing = true; engine.step(3000);
  const bad = [], done = new Set(), words = [];
  for (const page of MENU_PAGES) for (const label of engine.menu.menuRows(MENU_PAGES.indexOf(page)).filter(Boolean)) {
    const setting = ROWS.find((row) => row.label === label); if (!setting) continue;
    const button = BUTTONS.find((one) => one.row === label || (setting.key && one.row === setting.key));
    if (!button) { if (NAMED.test(setting.says) && !(label in SAYS_ONLY)) bad.push(`${page} > ${label}: no button in the table, but it says "${setting.says}"`); continue; }
    if (!engine.menu.api) throw new Error("no menu");
    if (!engine.snapshot().menu.open) { press(engine, KEY.MENU); engine.step(400); }
    if (!menuRow(engine, label, page)) continue;       /* not in this build, or behind another row */
    if (engine.snapshot().menu.value === "N/A") continue;      /* the simulator has no part for it: its button does nothing either */
    engine.step(200); const texts = engine.menu.texts().map((one) => one.text), on = texts.includes(button.text), said = texts.filter((one) => one !== button.text).join(" ").toUpperCase().includes(button.text.toUpperCase());
    done.add(label); if (!on && !said) bad.push(`${page} > ${label}: "${button.text}" is nowhere on the screen`); else if (!on) words.push(label);
  }
  t.diagnostic(`${done.size} rows with a button; only in words: ${words.join(", ") || "none"}`);
  assert.deepEqual(bad, []); assert.ok(done.size > 25, [...done].join(", "));
});
