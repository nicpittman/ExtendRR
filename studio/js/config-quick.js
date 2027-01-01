/*
 * ExtendRR Studio: the short list at the top of Configure: the settings most people change, one row each. The full row of the same
 * setting stays in its feature below (js/config-features.js); both write the same line and follow each other. FIRST_SETTINGS is a
 * decision, so it is written by hand; a name this version does not have is skipped. Browser only.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { el } from "./dom.js";
import { HELP } from "./config-groups.js";
import { settingInput, syncInput } from "./config-rows.js";
import { outNow } from "./config-features.js";

/** In the order of the page: what the screen shows, the song list, the start and the screen saver, help. */
export const FIRST_SETTINGS = Object.freeze(["view", "cdjview_layout", "wave_look", "keys", "browser", "splash", "screen_off", "tips"]);

export function buildQuick(panel) {
  panel.quick = new Map();      // key -> { row, input, note, ... }: what syncInput() needs
  panel.quickRows = el("div", { class: "xrr-cp-rows" });
  panel.quickBox = el("section", { class: "xrr-cp-group xrr-cq", "aria-labelledby": "xrr-cq-title" }, [
    el("h2", { id: "xrr-cq-title", text: "Settings to start with" }),
    panel.quickRows,
  ]);
  return panel.quickBox;
}

/** The rows, made again when a file is opened: a setting without a schema gets its choices from the source and the file. */
export function fillQuick(panel) {
  panel.quick.clear();
  for (const key of FIRST_SETTINGS) {
    const full = panel.rows.get(key);
    if (!full) continue;
    const { spec, known } = full, id = `xrr-cq-${key}`, labelId = `${id}-label`, helpId = `${id}-help`;
    const { input, body, kind } = settingInput(panel, key, id, spec, known);
    if (kind === "boolean") input.setAttribute("aria-labelledby", labelId);
    input.setAttribute("aria-describedby", helpId);
    const note = el("p", { class: "xrr-cp-timing", hidden: true });
    const row = el("div", { class: `xrr-cq-row${kind === "boolean" ? "" : " has-wide-control"}`, dataset: { quick: key } }, [
      el("div", {}, [el("label", { id: labelId, htmlFor: id, text: spec.label }), el("p", { id: helpId, class: "xrr-cp-help", text: HELP[key] || spec.description }), note]),
      el("div", { class: "xrr-cp-control" }, body),
    ]);
    panel.quick.set(key, { row, input, note, kind, known, spec });
  }
  panel.quickRows.replaceChildren(...[...panel.quick.values()].map(({ row }) => row));
}

/** Show the values, and which of them have no effect because their feature is not included. */
export function syncQuick(panel, changed, invalid) {
  const out = panel.table ? outNow(panel) : new Map();
  for (const [key, entry] of panel.quick) {
    syncInput(panel, key, entry, invalid.has(key));
    entry.row.classList.toggle("is-changed", changed.has(key));
    const feature = panel.table && panel.owner(key), gone = Boolean(feature) && out.has(feature.name);
    entry.input.disabled = gone;
    entry.note.hidden = !gone;
    entry.note.textContent = gone ? `${feature.label} is not included, so this has no effect. You can include it below.` : "";
  }
}
