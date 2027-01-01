/*
 * ExtendRR Studio: a button by what it does, from the player's own table of buttons, source/src/mods/menu/buttons.c (btn_all). The tips and
 * the guide say "=Search" where they mean the button for that, as menu/btnnamed.c resolves it on the player. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const FORM = { BT_TAP: "", BT_HOLD: "HOLD ", BT_SHIFT: "SHIFT + ", BT_SHIFT_HOLD: "HOLD SHIFT + ", BT_BOTH: "Both " };

/** (what it does) => the button's name; null = the table has no such line. As delivered: the buttons of the screen are ours, TAG TRACK is for the tag list. The second key for a page (call_keys) only where there is no other. */
export function buttonNames(buttonsCode) {
  const table = [];
  for (const line of buttonsCode.replace(/\/\*[\s\S]*?\*\//g, " ").split("\n")) {
    const found = /^\s*(?:(SH)\(C_\w+,|ONE\((BT_\w+),)(.*)$/.exec(line);
    if (!found) continue;
    const [key, what] = [...found[3].matchAll(/"((?:[^"\\]|\\.)*)"/g)].map((word) => word[1]);
    table.push({ what, text: FORM[found[1] ? "BT_SHIFT" : found[2]] + key, not: /\bIF_(?:STOCK|NO_TAGS)\b|"call_keys"/.test(found[3]) });
  }
  return (does) => { const all = table.filter(({ what }) => what === does); return (all.find(({ not }) => !not) ?? all[0])?.text ?? null; };
}
