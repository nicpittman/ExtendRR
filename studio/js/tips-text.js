/*
 * ExtendRR Studio, the tips as a list: reads every text out of ExtendRR' own source (source/src/mods/tips/tips_text.c, and what SHIFT does
 * everywhere out of source/src/mods/menu/buttons.c), so the list can never say anything else than the player. No page in here:
 * js/tips-page.js draws it, tests and tools read it too.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { buttonNames } from "./button-names.js";

const STRING = /"((?:[^"\\]|\\.)*)"/g;
const text = (raw) => raw.replace(/\\(.)/g, "$1");
const body = (source, name) => {
  const at = source.search(new RegExp(`\\b${name}\\[[^\\]]*\\]\\s*=\\s*\\{`));
  if (at < 0) throw new Error(`No ${name} in the source.`);
  const from = source.indexOf("{", source.indexOf("=", at));
  return source.slice(from + 1, source.indexOf("\n};", from));
};
const uncomment = (source) => source.replace(/\/\*[\s\S]*?\*\//g, " ");
const words = (line) => [...line.matchAll(STRING)].map((found) => text(found[1]));

/** Which screens a mask of the table names: | & ~ ( ), ON(TS_X) and the short names over the table. */
function masks(source, all) {
  const named = new Map([...source.matchAll(/^#define (\w+)\s+(.+)$/gm)].map(([, name, is]) => [name, is]));
  const read = (expression) => {
    const parts = expression.match(/ON\(\w+\)|\w+|[|&~()]/g) ?? []; let i = 0;
    const one = () => {
      const part = parts[i++];
      if (part === "~") { const not = one(); return new Set(all.filter((s) => !not.has(s))); }
      if (part === "(") { const inner = or(); i += 1; return inner; }
      if (part?.startsWith("ON(")) return new Set([part.slice(3, -1)]);
      if (part === "ALL") return new Set(all);
      if (named.has(part)) return read(named.get(part));
      throw new Error(`Unknown screens: ${expression}`);
    };
    const and = () => { let left = one(); while (parts[i] === "&") { i += 1; const right = one(); left = new Set([...left].filter((s) => right.has(s))); } return left; };
    const or = () => { const left = and(); while (parts[i] === "|") { i += 1; and().forEach((s) => left.add(s)); } return left; };
    return or();
  };
  return read;
}

/** When a row is there, in words. TW_ of tips_int.h; the setting's name goes in for %. */
export const WHEN = Object.freeze({
  TW_ALWAYS: "", TW_FILLED: "", TW_SET: "when % is on", TW_ROW: "when this version has %", TW_NO_ROW: "until this version has %",
  TW_VIEWS: "when CDJ View runs", TW_OUR_LIST: "when Song list is ExtendRR", TW_NEW_LIST: "with the new song list", TW_FILTERS: "in a list that has filters", TW_GALAXY: "when the song map is on", TW_FILTERS_HELD: "when the song map is on, in a list that has filters", TW_OLD_LIST: "without the new song list",
  TW_MENU_KEY: "with the full screen menu", TW_NO_MENU_KEY: "without the full screen menu", TW_VJ_PADS: "when the pads are for the picture", TW_VJ_PICS: "when Tracks is not FULL", TW_VJ_DECKS: "when Tracks is FULL", TW_AUTOMIX: "when Radio or Automix is on", TW_NO_AUTOMIX: "when Radio and Automix are off",
  TW_HOT: "when Sample pad opens with HOT CUE", TW_SLIPLOOP: "when Sample pad opens with SLIP LOOP", TW_JUMP: "when Sample pad opens with BEAT JUMP",
  TW_EXTRA: "with 3 or 4 decks", TW_HAND3: "while the left side controls Deck 3", TW_MIC3: "the same, on MIC KNOBS", TW_SAMPLING: "while the pads play sounds", TW_STEMMING: "while the pads switch stems", TW_QUEUE: "when the library is read, and Screen buttons is STOCK",
  TW_RULE: "when Screen buttons is ExtendRR", TW_NO_RULE: "when Screen buttons is STOCK", TW_RULE_LIST: "when Screen buttons is ExtendRR and the library is read", TW_STRIP: "when Screen buttons is ExtendRR", TW_WAVES: "when CDJ View has waveforms", TW_TAGS: "when Tag list is ExtendRR", TW_NO_TAGS: "when Tag list is STOCK",
});

/** { screens: [{ id, name, more, line: [{key, what, when}], here: [...], shift: [...] }], everywhere, moments, empty } */
export function readTips(tipsText, shiftText) {
  const source = uncomment(tipsText), table = body(source, "tips_keys");
  const screens = [...body(source, "tips_screens").matchAll(/\[(TS_\w+)\]\s*=\s*\{([^}]*)\}/g)].map(([, id, rest]) => { const [name, more] = words(rest); return { id, name, more, line: [], here: [], shift: [] }; });
  const mask = masks(source, screens.map((screen) => screen.id)), named = buttonNames(shiftText);
  const button = (key) => { const is = key.startsWith("=") ? named(key.slice(1)) : key; if (is === null) throw new Error(`${key}: no button does that (menu/buttons.c)`); return is; };
  for (const [, on, part, place, rest] of table.matchAll(/^\s*\{\s*([^,]+),\s*(TK_\w+),\s*(\d+),(.*)\},\s*$/gm)) {
    const [is, what, set] = words(rest), key = button(is), kind = /\bTW_\w+/.exec(rest)[0];
    if (!(kind in WHEN)) throw new Error(`${kind}: no words for it (js/tips-text.js, WHEN)`);
    const row = { key, what, when: WHEN[kind].replace("%", set ?? ""), kind, set, place: Number(place) }, names = mask(on);
    for (const screen of screens) if (names.has(screen.id)) { if (row.place) screen.line.push(row); if (part === "TK_HERE") screen.here.push(row); if (part === "TK_SHIFT") screen.shift.push(row); }
  }
  for (const screen of screens) { screen.line.sort((a, b) => a.place - b.place); if (screen.line.length < 2) screen.line = []; }
  const everywhere = [...uncomment(shiftText).matchAll(/^\s*SH\(C_\w+,\s*(\w+),(.*),\s*(?:NULL|"[^"]*")\),\s*$/gm)].map(([, when, rest]) => { const [key, what, set] = words(rest), [, where, rule] = /\b(AT_\w+),\s*(IF_\w+)/.exec(rest) ?? []; return { key: key.replace("KNOB PUSH", "PUSH").replace("KNOB", "TURN"), what, when: set ? `when ${set} is on` : "", list: when.startsWith("L_"), set, where, rule, of: when }; }).filter((row) => row.what);
  const moments = [...body(source, "tips_moments").matchAll(/\[(TM_\w+)\]\s*=\s*\{(.*)\}/g)].map(([, id, rest]) => { const found = words(rest); return { id, key: button(found[0]), what: found[1] ?? everywhere.find((row) => row.key === "BACK" && !row.list)?.what ?? "" }; });
  const empty = [...body(source, "tips_empty").matchAll(/\[(TE_\w+)\]\s*=\s*"((?:[^"\\]|\\.)*)"/g)].map(([, id, what]) => ({ id, what: text(what) }));
  return { screens, everywhere, moments, empty };
}
/** What is not so with the settings ExtendRR comes with. tests/tips-text.test.js holds it against defaults.txt. */
const NOT_AS_SHIPPED = new Set(["TW_NO_ROW", "TW_OLD_LIST", "TW_MENU_KEY", "TW_NO_MENU_KEY", "TW_VJ_DECKS", "TW_SLIPLOOP", "TW_JUMP", "TW_MIC3", "TW_QUEUE", "TW_NO_RULE", "TW_NO_TAGS", "TW_FILTERS", "IF_STOCK", "IF_OTHER", "EQ3"]);
/** What a reader has to know beside a button. All other conditions hold as shipped. */
const NOTE = { TW_EXTRA: "with 3 or 4 decks", TW_HAND3: "while the left side controls Deck 3", TW_SAMPLING: "while the pads play sounds", TW_STEMMING: "while the pads switch stems", TW_VJ_PADS: "while the pads are for the picture", TW_AUTOMIX: "while Radio or Automix runs",
  SAMP: "while the pads play sounds", SAMP_OFF: "while the pads play sounds", GROOVE: "in the Groovebox", AT_VJ: "in VJ View", AT_CDJ: "in CDJ View" };
/** The setting that a button waits for, where the table does not name it. */
const WAITS = { TW_HOT: "sample_pad", LIZ: "instant_sample" };
const title = (name) => (name[0] + name.slice(1).toLowerCase()).replace(/^play screen$/i, "the stock screen").replace(/^(cdj|vj) view/i, (view, which) => `${which.toUpperCase()} View`).replace(/^fx/i, "FX").replace(/^up next$/i, "Up Next");

/**
 * The buttons as shipped, each said once: [{ id, ids, name, rows: [{ key, what, notes }] }]. What several screens share stands in one place, and the layouts of a
 * screen are one screen; a note names the exceptions. defaults: defaults.txt; settings: menu/settings.c, for the names of the settings in the menu.
 */
export function buttonsByScreen(tips, defaults, settings) {
  const value = (key) => new RegExp(`^${key} *= *(.*?) *(?:#.*)?$`, "m").exec(defaults)?.[1];
  const label = (key) => (new RegExp(`\\{\\s*"[^"]*",\\s*"([^"]+)",\\s*"${key}"`).exec(settings) ?? new RegExp(`\\{\\s*"[^"]*",\\s*"([^"]+)",\\s*"",\\s*"",\\s*"",\\s*"${key}"`).exec(settings))?.[1] ?? key;
  const shown = (row) => ![row.kind, row.rule, row.of].some((kind) => NOT_AS_SHIPPED.has(kind));
  const notes = (row) => { const key = WAITS[row.kind] ?? WAITS[row.of] ?? (!row.kind || row.kind === "TW_SET" ? row.set : null); return [NOTE[row.kind] ?? NOTE[row.of] ?? NOTE[row.where], key && value(key) === "off" && (label(key).toLowerCase() === row.what.toLowerCase() ? "off at first" : `off at first: ${label(key)}`)].filter(Boolean); };
  const names = [...new Set(tips.screens.map((screen) => screen.name))], rows = new Map();
  for (const screen of tips.screens) for (const [list, before] of [["here", ""], ["shift", "SHIFT + "]]) for (const row of screen[list]) {
    if (!shown(row)) continue;
    const key = before + row.key, same = `${key}|${row.what}`, one = rows.get(same) ?? { key, what: row.what, notes: new Set(), on: new Set() };
    notes(row).forEach((note) => one.notes.add(note)); one.on.add(screen); rows.set(same, one);
  }
  const everywhere = tips.everywhere.filter((row) => shown(row) && row.what).map((row) => ({ key: `SHIFT + ${row.key}`, what: row.what, list: row.list, notes: notes(row) }));
  const all = [...rows.values()], said = (row) => everywhere.some((other) => other.key === row.key && other.what === row.what);
  const isOn = (row, name) => [...row.on].some((screen) => screen.name === name);
  const deckNames = names.filter((name) => all.some((row) => isOn(row, names[0]) && isOn(row, name)));      // the screens one plays on: they have buttons in common with the first
  const many = all.filter((row) => deckNames.filter((name) => isOn(row, name)).length > 1);
  const held = (row) => ({ ...row, key: row.key.replace("SHIFT + ", "") });      // under a heading that says SHIFT
  const view = (row, missing) => ({ key: row.key, what: row.what, notes: [...missing, ...row.notes] });
  const shared = many.filter((row) => !said(row)).map((row) => view(row, deckNames.filter((name) => !isOn(row, name)).map((name) => `not in ${title(name)}`)));
  const plain = (row) => !/^SHIFT \+ /.test(row.key);
  const sections = names.map((name) => {
    const screens = tips.screens.filter((screen) => screen.name === name), called = (screen) => (screen.more ? title(screen.more) : "folders and playlists");
    return { id: screens[0].id, ids: screens.map((screen) => screen.id), name: title(name), rows: all.filter((row) => !many.includes(row) && isOn(row, name) && !said(row)).map((row) => {
      const on = screens.filter((screen) => row.on.has(screen)), off = screens.filter((screen) => !row.on.has(screen));
      return view(row, !off.length ? [] : on.length <= off.length ? [`only in ${on.map(called).join(", ")}`] : [`not in ${off.map(called).join(", ")}`]);
    }) };
  }).filter((section) => section.rows.length);
  return [
    { id: "decks", ids: tips.screens.filter((screen) => deckNames.includes(screen.name)).map((screen) => screen.id), name: "While you play", more: `the same in ${deckNames.map(title).join(", ").replace(/, ([^,]+)$/, " and $1")}`, rows: shared.filter(plain) },
    { id: "everywhere", ids: [], name: "With SHIFT", more: "hold it, then", rows: [...everywhere.filter((row) => !row.list), ...shared.filter((row) => !plain(row))].map(held) },
    ...sections.map((section) => (section.ids.includes("TS_SONGS") ? { ...section, rows: [...section.rows, ...everywhere.filter((row) => row.list && !section.rows.some((other) => other.key === row.key && other.what === row.what))] } : section)),
  ];
}
