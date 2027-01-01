/*
 * ExtendRR Studio, the buttons of each screen (Learn > Buttons, #learn/tips): what each one does as ExtendRR is shipped, said once, and the messages that come at
 * the right moment. The texts come from ExtendRR's source next to this site (js/tips-text.js).
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "./dom.js";
import { SOURCE_URL, allSettingsText, fetchText } from "./repo-files.js";
import { buttonsByScreen, readTips } from "./tips-text.js";

const cap = (key) => h("kbd", {}, key);
/** One button a row; what else the same button does stands beside it, not in a row of its own. */
function list(rows) {
  const keys = new Map();
  for (const row of rows) keys.set(row.key, [...(keys.get(row.key) ?? []), row]);
  return h("dl", { class: "tips-keys" }, [...keys].map(([key, does]) => h("div", {}, h("dt", {}, cap(key)), h("dd", {}, does.map(({ what, notes }) => h("p", {}, what, notes.length ? h("small", {}, notes.join(", ")) : null))))));
}
/** When a message comes. */
export const MOMENTS = {
  TM_NO_STEMS: "You hold BEAT LOOP on a song without stems", TM_SLIDER: "You move the tempo slider while TEMPO slider lock has locked it", TM_NO_PHRASES: "Sections is on, and the song has no phrases",
  TM_STOCK_LIST: "The stock song list opens", TM_BACK_CDJ: "You left CDJ View with SHIFT + BACK: the way back", TM_BACK_VJ: "You left VJ View with SHIFT + BACK: the way back", TM_WAY_OUT: "You press BACK alone in CDJ View or VJ View",
};
const FEW = 5;      // a screen with fewer buttons stands beside another one

export function mountTips(root, tips, defaults, settings) {
  const block = ({ id, name, more }, inside) => h("section", { class: "tips-screen", id }, h("h2", {}, name, more ? h("span", {}, more) : null), inside);
  const screens = buttonsByScreen(tips, defaults, settings), small = screens.filter((screen) => screen.rows.length < FEW);
  root.replaceChildren(
    ...screens.filter((screen) => !small.includes(screen)).map((screen) => block(screen, list(screen.rows))),
    h("div", { class: "tips-small" }, small.map((screen) => block(screen, list(screen.rows)))),
    block({ id: "moments", name: "Messages", more: "one line, at the right moment" }, h("dl", { class: "tips-moments" }, tips.moments.map(({ id, key, what }) => h("div", {}, h("dt", {}, MOMENTS[id] ?? "At the right moment"), h("dd", {}, key ? cap(key) : null, what))))));
  return screens;
}

/** The part Buttons of Learn. show(id): a section, or a screen by its name in the source. */
export async function openTips(root) {
  const read = (path) => fetchText(new URL(`src/mods/${path}`, SOURCE_URL), { name: path });
  let screens = [];
  try {
    const [texts, buttons, settings, defaults] = await Promise.all([read("tips/tips_text.c"), read("menu/buttons.c"), read("menu/settings.c"), allSettingsText()]);
    screens = mountTips(root, readTips(texts, buttons), defaults, settings);
  } catch (error) { root.replaceChildren(h("div", { class: "notice warning" }, h("strong", {}, "The buttons did not load."), h("p", {}, error.message))); }
  return { show: (id) => (id ? root.querySelector(`#${CSS.escape((screens.find((screen) => screen.id === id) ?? screens.findLast((screen) => screen.ids.includes(id)))?.id ?? id)}`) : null) };
}
