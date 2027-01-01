/*
 * ExtendRR Studio: a description for a setting config.js does not know, derived
 * from ExtendRR.txt's comments and the C source (config-source.js). A new or
 * experimental ExtendRR setting gets a row with the right control, choices,
 * default and help with no Studio edit. Derived facts can be wrong, so they
 * only ever warn; they never stop an export or an install. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { SETTINGS_SCHEMA } from "./config.js";
import { MENU_NAMES, SOURCE_ONLY_KEYS, SOURCE_ONLY_MODULES, groupForSection, isOnOffValue } from "./config-groups.js";

const LABEL_MAX = 44;
const SWITCH_WORDS = new Set(["on", "off"]);

/** "1-100" as single choices, no more than 20 of them. */
function steps(range) {
  const [low, high] = range.split("-").map(Number);
  const step = [1, 2, 5, 10, 25, 50].find((size) => (high - low) / size <= 20) ?? 100;
  return [...new Set([low, ...Array.from({ length: Math.floor(high / step) }, (_, i) => (i + 1) * step).filter((n) => n >= low), high])].map(String);
}

/** "looper_size" -> "Looper size". */
const humanize = (key) => key.replace(/_+/g, " ").trim().replace(/^./, (c) => c.toUpperCase());

/**
 * Values a comment offers for a key: "key = a / b" when it names the key, else
 * the list of plain words that holds the current value, else "on / off".
 */
export function offeredValues(comment, key, value = "") {
  const lists = [...String(comment || "").matchAll(/(?:\b([A-Za-z0-9_]+)\s*=\s*)?(?<![\w/+-])([a-z0-9_-]+(?: [a-z0-9_-]+)*(?: \/ [a-z0-9_-]+(?: [a-z0-9_-]+)*)+)(?![\w/])/g)]
    .map((match) => {
      const values = match[2].split(" / ");
      // "8 bars" and "page turn" are one value. Words in front of a list are its sentence, unless a colon or a full stop ends them.
      if (!match[1] && !/(?:^|[:.]\s*)$/.test(comment.slice(0, match.index))) values[0] = values[0].split(" ").at(-1);
      return { key: match[1]?.toLowerCase(), values: [...new Set(values)] };
    });
  const current = String(value ?? "").trim().toLowerCase();
  const open = lists.filter((list) => !list.key);
  return (lists.find((list) => list.key === key) ?? open.find((list) => current && list.values.includes(current))
    ?? open.find((list) => list.values.includes("on") && list.values.includes("off")))?.values ?? [];
}

/** "0-255" or "40 to 2000" in a comment, when the current value is a number inside it. */
function offeredRange(comment, value) {
  if (!/^\d+$/.test(String(value ?? "").trim())) return null;
  for (const [, low, high] of String(comment || "").matchAll(/(?<![\w.+-])(\d+)\s*(?:-|–|\.\.|to)\s*(\d+)(?![\w.]*\w)/g)) {
    const [min, max] = [Number(low), Number(high)];
    if (min < max && Number(value) >= min && Number(value) <= max) return { min, max };
  }
  return null;
}

/* Where the player's menu shows another word than ExtendRR.txt has (set_text in source/src/mods/menu/settings.c): by setting, then by value. */
const PLAYER_WORDS = {
  view: { player: "Stock", "cdj view": "CDJ View", "vj view": "VJ View" }, vj_tracks: { on: "Mini" }, club_lock: { locked: "On", open: "Off" }, deckc: { headphones: "Phones" },
  deckc_fader: { "fader 1": "Channel", "mic knobs": "Mic knobs", left: "Crossfader left", right: "Crossfader right", empty: "Empty fader" },
};
const ANYWHERE = { extendrr: "ExtendRR", mods: "ExtendRR", julia: "Fractal", rekordbox: "rekordbox", deck1: "Deck 1", deck2: "Deck 2" };
const CAPITALS = /\b(cdj|vj|fx|eq|bpm|usb|led|cpu|flac)\b/g;
/** The word for a value as the player's menu has it, in small letters where the menu has only capitals. */
export function choiceWord(key, value) {
  const word = PLAYER_WORDS[key]?.[value] ?? ANYWHERE[value];
  return word ?? String(value).replace(CAPITALS, (name) => name.toUpperCase()).replace(/^[a-z]/, (letter) => letter.toUpperCase());
}

/**
 * A setting's description: { key, label, type, values, min, max, fallback, description,
 * group, section, module, inSource, onlyInSource }. note is its fileNotes()
 * entry, source its parseSource() entry, menu its row in the MODS menu
 * (parseMenuRows()), value what a file sets it to, shipped its value in source/config/defaults.txt. The menu's words go first, so
 * a setting has one name on the player and here.
 */
export function deriveSetting(key, { note = null, source = null, menu = null, shipped = null, value } = {}) {
  const lower = key.toLowerCase();
  const sample = String(value ?? shipped ?? note?.value ?? source?.fallback ?? menu?.fallback ?? "").trim().toLowerCase();
  const isRange = (choice) => /^\d+-\d+$/.test(choice);
  const listed = (menu?.choices ?? []).flatMap((choice) => (isRange(choice) ? steps(choice) : [choice]));
  const offered = listed.length ? listed : offeredValues(note?.help, lower, sample);
  const range = offeredRange(note?.help, sample);
  /* its comment speaks of the switch above it ("on / off"), but the value is a word the source compares with */
  const words = !listed.length && sample && !isOnOffValue(sample) && source?.values.includes(sample) ? source.values : [];
  const spec = { type: "text", values: [], min: null, max: null };
  if (words.length) Object.assign(spec, { type: "select", values: words });
  else if (offered.length && !offered.every((item) => SWITCH_WORDS.has(item))) Object.assign(spec, { type: "select", values: offered });
  else if (source?.type === "integer") Object.assign(spec, { type: "integer", min: source.min, max: source.max });
  else if (offered.length || (source?.type === "boolean" && (!source.readAsText || isOnOffValue(sample)))) spec.type = "boolean";
  else if (range) Object.assign(spec, { type: "integer", ...range });
  else if (/^\d+$/.test(sample)) spec.type = "integer";
  else if (isOnOffValue(sample)) spec.type = "boolean";
  if (spec.type === "select") spec.labels = Object.fromEntries(spec.values.map((choice) => [choice, choiceWord(lower, choice)]));
  const lead = note?.first ? note.help.split(/[.:]/)[0].replace(/[\s,(]*\b\d+\s*(?:-|–|to)\s*\d+\)?\s*$/, "").trim() : "";
  const comment = source?.comment ? `${source.comment.replace(/^./, (c) => c.toUpperCase()).replace(/[.]?$/, ".")} ` : "";
  const onlyInSource = !note && Boolean(source);
  const known = source?.values.length && spec.type === "text" ? `Values in the source: ${source.values.join(", ")}. ` : "";
  if (menu) {
    return {
      key, ...spec, open: menu.choices.some((choice) => isRange(choice) || choice.includes(",")),     // the menu shows examples: other values are fine too
      fallback: shipped ?? menu.fallback ?? source?.fallback ?? null, section: note?.section ?? "", module: Boolean(source?.module), inSource: true, onlyInSource: false,
      label: menu.label, group: groupForSection(note?.section), description: /[.!?]$/.test(menu.help) ? menu.help : `${menu.help}.`,
    };
  }
  return {
    key, ...spec, fallback: shipped ?? source?.fallback ?? null, section: note?.section ?? "", module: Boolean(source?.module), inSource: Boolean(source), onlyInSource,
    label: MENU_NAMES[lower] ?? (lead.length > 1 && lead.length <= LABEL_MAX && !/^optional$/i.test(lead) ? lead : humanize(key)),
    group: onlyInSource ? "advanced" : groupForSection(note?.section),
    description: note?.help || (onlyInSource ? `${comment}${known}Found in the ExtendRR source, not in the release ExtendRR.txt, so it may be experimental.`
      : `${comment}${known}Studio has no description for this setting. Studio keeps it unchanged.`),
  };
}

const HIDDEN = new Set([...SOURCE_ONLY_KEYS, ...SOURCE_ONLY_MODULES]);

/**
 * Keys to show besides the schema's: in ExtendRR.txt's lines or commented examples, and in the MODS menu's table; for a source
 * without that table, those in the C source that are not a listed bench switch.
 */
export function extraKeys({ notes = new Map(), source = new Map(), menuRows = null } = {}) {
  const known = (key) => Object.hasOwn(SETTINGS_SCHEMA, key);
  return [...new Set([...[...notes.keys()].filter((key) => !known(key)), ...[...(menuRows ?? source).keys()].filter((key) => !known(key) && !HIDDEN.has(key)),
    ...[...source.keys()].filter((key) => !known(key) && !HIDDEN.has(key) && (!menuRows || source.get(key)?.module))])];
}

/** Warnings for derived settings whose value is not one the comments or the source name: [{ key, message }]. */
export function derivedWarnings(state, specs) {
  const out = [];
  for (const [key, spec] of specs) {
    const value = String(state[key] ?? "").trim().toLowerCase();
    if (!Object.hasOwn(state, key) || !value) continue;
    const expected = spec.type === "boolean" && !isOnOffValue(value) ? "on or off"
      : spec.type === "select" && !spec.open && !spec.values.includes(value) ? spec.values.join(", ")
        : spec.type === "integer" && (!/^\d+$/.test(value) || (spec.min !== null && (Number(value) < spec.min || Number(value) > spec.max)))
          ? spec.min === null ? "a whole number" : `${spec.min} to ${spec.max}` : "";
    if (expected) out.push({ key, message: `ExtendRR seems to expect ${expected}; this is "${value}". Studio keeps it unchanged.` });
  }
  return out;
}
