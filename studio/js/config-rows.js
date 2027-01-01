/*
 * ExtendRR Studio: one Configure row per setting. Builds the row (name, one
 * sentence, a control, a Details toggle), keeps it in step with the panel's
 * state, and fills Details from config-details.js. The control alone is
 * shared with the short list at the top (config-quick.js). Rows for keys Studio does
 * not know are built from what config-derived.js finds. Browser only.
 */
import { SETTINGS_SCHEMA, valueProblem } from "./config.js";
import { HELP, TIMING, isOn, isOnOffValue, searchText } from "./config-groups.js";
import { settingDetails } from "./config-details.js";
import { el } from "./dom.js";
import { splashPreview } from "./splash-preview.js";

const own = (object, key) => Object.prototype.hasOwnProperty.call(object, key);
const isSwitch = (kind) => kind === "boolean" || kind === "colorfx";

/** An on/off switch button; its text says On or Off. */
function switchButton(id, onClick) {
  return el("button", { id, type: "button", class: "xrr-cp-switch", role: "switch", on: { click: onClick } }, [
    el("span", { class: "xrr-cp-knob", "aria-hidden": "true" }),
    el("span", { class: "xrr-cp-switch-text", "aria-hidden": "true" }),
  ]);
}

/** A select for spec.values; a number box with a slider when the range is known; else a text box. */
function valueInput(panel, key, id, spec) {
  const set = (value) => panel._set(key, value);
  if (spec.type === "select") {
    const input = el("select", { id, on: { change: () => set(input.value) } },
      spec.values.map((value) => el("option", { value, text: spec.labels?.[value] || value })));
    return { input, body: input };
  }
  if (spec.type === "integer") {
    const ranged = spec.min != null && spec.max != null;
    const input = el("input", {
      id, type: "number", min: ranged ? spec.min : 0, max: ranged ? spec.max : null, step: 1, inputMode: "numeric", class: "xrr-cp-number",
      on: { change: () => set(input.value) },
    });
    if (!ranged) return { input, body: input };
    const range = el("input", {
      type: "range", min: spec.min, max: spec.max, step: 1, class: "xrr-cp-range", "aria-label": `${spec.label} slider`,
      on: { input: () => set(range.value) },
    });
    input.range = range;
    return { input, body: [input, range] };
  }
  // A value the file cannot hold is refused, and the old one comes back, so nothing changes meaning silently.
  const input = el("input", {
    id, type: "text", class: "xrr-cp-text", spellcheck: false, placeholder: spec.productionRisk ? "Blank: use /dev/fb0" : "",
    on: {
      change: () => {
        const problem = valueProblem(input.value);
        panel.status.textContent = problem ? `${spec.label}: ${problem} The old value was kept.` : "";
        if (problem) input.value = panel.valueOf(key);
        else set(input.value.trim());
      },
    },
  });
  return { input, body: input };
}

/**
 * The control of a setting, and its kind. known: the key is in SETTINGS_SCHEMA. For another one, a value that the
 * derived control cannot show gets a text box. Used by the rows here and by the short list (config-quick.js).
 */
export function settingInput(panel, key, id, spec, known) {
  const value = panel.state ? panel.valueOf(key) : "";
  const fits = known || ({ boolean: !value || isOnOffValue(value), select: true, integer: !value || /^[0-9]+$/.test(value) }[spec.type] ?? false);
  const kind = fits ? spec.type : "text";
  if (kind !== "boolean") return { kind, ...valueInput(panel, key, id, { ...spec, type: kind }) };
  const input = switchButton(id, () => panel._set(key, (known ? panel._switchOn(key) : isOn(panel.valueOf(key))) ? "off" : "on"));
  return { kind, input, body: input };
}

/** One compact row for a key in SETTINGS_SCHEMA: name, one sentence, a control. */
export function knownRow(panel, key, groupTitle) {
  const spec = SETTINGS_SCHEMA[key];
  const id = `xrr-cp-${key}`;
  const kind = key === "colorfx" ? "colorfx" : spec.type;
  let input;
  let body;
  if (kind === "colorfx") input = body = switchButton(id, () => panel._toggleColorFx());
  else ({ input, body } = settingInput(panel, key, id, spec, true));
  const help = HELP[key] || panel.notes.get(key)?.help || spec.description;
  const label = key === "colorfx" ? "Color FX banks" : spec.label;
  const row = assembleRow(panel, key, { id, label, help, input, kind, body, known: true, groupTitle });
  if (key === "splash") row.append(splashPreview(() => panel.serialize()));
  return row;
}

/**
 * A row for a key Studio's overlay does not know, from its derived spec
 * (config-derived.js). A value the derived control cannot show gets a text box.
 */
export function unknownRow(panel, key, spec) {
  const id = `xrr-cp-x-${key}`;
  const { input, body, kind } = settingInput(panel, key, id, spec, false);
  const group = panel.groupFor(spec);
  const row = assembleRow(panel, key, { id, label: spec.label, help: spec.description, input, kind, body, known: false, spec, groupTitle: group.title });
  row.classList.add("is-unknown");
  group.extra.append(row);
}

function assembleRow(panel, key, { id, label, help, input, kind, body, known, groupTitle, spec = SETTINGS_SCHEMA[key] }) {
  const labelId = `${id}-label`;
  const helpId = `${id}-help`;
  if (isSwitch(kind)) input.setAttribute("aria-labelledby", labelId);
  input.setAttribute("aria-describedby", helpId);
  const changedEl = el("span", { class: "xrr-cp-changed", hidden: true, text: "Changed" });
  const keyEl = el("code", { class: "xrr-cp-key" });
  const timingEl = el("p", { class: "xrr-cp-timing", hidden: true });
  const defaultText = el("span");
  const defaultButton = el("button", {
    type: "button", class: "xrr-cp-back", text: "Back to default", hidden: true, "aria-label": `Back to default: ${label}`, on: { click: () => panel._restore(key) },
  });
  const defaultEl = el("p", { class: "xrr-cp-default", hidden: true }, [defaultText, " ", defaultButton]);
  const detailsId = `${id}-details`;
  const details = el("div", { id: detailsId, class: "xrr-cp-details", hidden: true });
  const toggle = el("button", {
    type: "button", class: "xrr-cp-details-toggle", text: "Details", "aria-expanded": "false",
    "aria-controls": detailsId, "aria-label": `Details about ${label}`,
    on: { click: () => toggleDetails(panel, key) },
  });
  const row = el("div", { class: `xrr-cp-field${isSwitch(kind) ? "" : " has-wide-control"}`, dataset: { key } }, [
    el("div", { class: "xrr-cp-text-col" }, [
      el("div", { class: "xrr-cp-field-head" }, [
        el("label", { id: labelId, htmlFor: id, text: label }), changedEl, keyEl,
      ]),
      el("p", { class: "xrr-cp-help" }, [el("span", { id: helpId, text: help }), " ", toggle]),
      defaultEl, timingEl,
    ]),
    el("div", { class: "xrr-cp-control" }, body),
    details,
  ]);
  panel.rows.set(key, {
    row, input, kind, changedEl, timingEl, defaultEl, defaultText, defaultButton, keyEl, known, spec, details, toggle,
    search: `${searchText(key, groupTitle)} ${label} ${help}`.toLowerCase(),
  });
  return row;
}

function toggleDetails(panel, key) {
  const entry = panel.rows.get(key);
  const open = entry.details.hidden;
  entry.details.hidden = !open;
  entry.toggle.setAttribute("aria-expanded", String(open));
  renderDetails(panel, key);
}

/** Fill an open Details panel. Everything comes from settingDetails(): README, ExtendRR.txt and the schema. */
export function renderDetails(panel, key) {
  const entry = panel.rows.get(key);
  if (!entry || entry.details.hidden || !panel.state) return;
  const items = settingDetails(key, {
    readme: panel.readme, note: panel.notes.get(key.toLowerCase()), value: panel.valueOf(key), derived: entry.known ? null : entry.spec,
  });
  const list = el("dl");
  for (const item of items) {
    const parts = [];
    if (item.code) parts.push(el("code", { text: item.code }));
    if (item.text) parts.push(item.code ? el("p", { text: item.text }) : item.text);
    for (const line of item.lines || []) parts.push(el("p", { text: line }));
    if (item.link) {
      parts.push(el("a", { class: "text-link", href: item.link.href, dataset: { route: item.link.route }, text: `${item.link.text} →` }));
    }
    list.append(el("dt", { text: item.label }), el("dd", {}, parts));
  }
  entry.details.replaceChildren(list, panel.readme ? "" : el("p", { class: "xrr-cp-note", text: "Loading the manual…" }));
}

/** A value in the words of its control. */
function sayValue({ kind, spec }, value) {
  if (kind === "colorfx") return value === "off" ? "Off" : "On";
  if (kind === "boolean" && isOnOffValue(value)) return isOn(value) ? "On" : "Off";
  return spec.labels?.[value] || value || "none";
}

/** Show the value of a setting in its control. entry: { input, kind, known, spec }. */
export function syncInput(panel, key, entry, isInvalid) {
  const { input, spec } = entry;
  const value = panel.valueOf(key);
  if (isSwitch(entry.kind)) {
    const on = entry.kind === "colorfx" ? value !== "off" : entry.known ? value === "on" : isOn(value);
    const valid = entry.kind === "colorfx" || (entry.known ? value === "on" || value === "off" : isOnOffValue(value));
    input.setAttribute("aria-checked", String(on));
    input.lastChild.textContent = valid ? (on ? "On" : "Off") : "?";
    if (entry.kind === "colorfx" && value !== "off") panel.previousColorFx = value;
  } else if (entry.kind === "integer") {
    if (document.activeElement !== input) input.value = value;
    if (input.range && /^[0-9]+$/.test(value)) input.range.value = value;
  } else if (entry.kind === "select") {
    // Keep an invalid imported value visible instead of showing a valid option.
    input.querySelector("option[data-invalid]")?.remove();
    if (!spec.values.includes(value)) {
      input.append(el("option", { value, text: entry.known ? `Invalid: ${value}` : value || "Not set", dataset: { invalid: "" } }));
    }
    input.value = value;
  } else if (input.value !== value && document.activeElement !== input) {
    input.value = value;
  }
  input.setAttribute("aria-invalid", String(isInvalid));
}

/** Show one row's value, validity, Changed marker, timing note and file key. */
export function syncRow(panel, key, entry, isChanged, isInvalid) {
  const { spec } = entry, value = panel.valueOf(key);
  syncInput(panel, key, entry, isInvalid);
  entry.row.classList.toggle("is-changed", isChanged);
  entry.changedEl.hidden = !isChanged;
  const timing = entry.known ? TIMING[spec.reload] : "";
  entry.timingEl.textContent = isChanged ? timing : "";
  entry.timingEl.hidden = !isChanged || !timing;
  const fallback = panel.table ? panel.defaultOf(key) : null;
  entry.defaultEl.hidden = fallback === null;
  if (fallback !== null) {
    entry.defaultText.textContent = `Default: ${sayValue(entry, fallback)}`;
    entry.defaultButton.hidden = fallback === value;
  }
  const written = own(panel.state, key);
  entry.keyEl.textContent = written || panel.hasDefault(key) ? key : `${key} (not in file)`;      // most settings need no line
  entry.row.title = [timing, written ? "" : "Not in the file, so ExtendRR uses its default."].filter(Boolean).join(" ");
  renderDetails(panel, key);
}
