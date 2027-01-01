/*
 * ExtendRR Studio: Configure's Review panel (changes, raw text, what the loader
 * copies) and its small confirm dialog. Browser only.
 */
import { playerLimits } from "./player-limits.js";
import { diffConfig, getLoaderReport, serializeConfig } from "./config.js";
import { el } from "./dom.js";
import { LEAVE_OUT } from "./feature-table.js";
import { featureChanges } from "./config-features.js";

/** Changes since the start: { key, label, text? }. A feature that came or went is one change, not the line that names them. */
export function changesOf(panel) {
  const list = diffConfig(panel.baseline.state, panel.state).filter(({ wasWritten, isWritten }) => wasWritten || isWritten)
    .map((change) => (change.wasWritten ? change : { ...change, before: panel.defaultOf(change.key) ?? change.before }));      // the logs that come with Test mode Developer are no change of their own
  return panel.table ? [...featureChanges(panel), ...list.filter(({ key }) => key.toLowerCase() !== LEAVE_OUT)] : list;
}

/** The "Review changes and raw text" disclosure. Sets the panel fields it renders into. */
export function buildReview(panel) {
  panel.changes = el("ul", { class: "xrr-cp-changes" });
  panel.raw = el("textarea", { readOnly: true, rows: 12, spellcheck: false, "aria-label": "Raw ExtendRR.txt preview" });
  panel.loaderSummary = el("p", { class: "xrr-cp-note" });
  panel.loaderWarnings = el("div", { class: "xrr-cp-messages" });
  const showKeys = el("input", {
    type: "checkbox", on: { change: () => panel.root.classList.toggle("show-config-keys", showKeys.checked) },
  });
  panel.loaderButton = el("button", {
    type: "button", class: "button secondary", text: "Export loader copy",
    on: { click: () => panel.exportFile({ loaderCopy: true }) },
  });
  panel.reviewSummary = el("summary", { text: "Review changes and raw text" });
  panel.review = el("details", { class: "xrr-cp-panel" }, [
    panel.reviewSummary,
    panel.changes,
    el("label", { class: "xrr-cp-check" }, [showKeys, " Show the name each setting has in ExtendRR.txt"]),
    panel.raw,
    el("h3", { text: "What the player reads" }),
    panel.loaderSummary, panel.loaderWarnings,
    el("div", { class: "xrr-cp-row" }, [panel.loaderButton]),
  ]);
  panel.review.addEventListener("toggle", () => renderReview(panel));
  return panel.review;
}

/** Fill the Review panel while it is open. */
export function renderReview(panel) {
  if (!panel.review.open || !panel.state) return;
  const changes = changesOf(panel);
  const describe = (value, written) => `${value || "blank"}${written ? "" : " (player default)"}`;
  panel.changes.replaceChildren(...(changes.length
    ? changes.map((change) => el("li", {
      text: change.text ?? `${change.label} · ${describe(change.before, change.wasWritten)} → ${change.isWritten ? describe(change.after, true) : "removed"}`,
    }))
    : [el("li", { text: `No changes from ${panel.baseline.name}.` })]));
  panel.raw.value = serializeConfig(panel.state);
  const report = getLoaderReport(panel.raw.value);
  panel.loaderSummary.textContent = `The loader copies ${report.lineCount} of at most ${playerLimits().lines} setting lines `
    + `to the player, without comments: ${report.text.length} of at most ${playerLimits().bytes} bytes. The loader copy is that exact text.`;
  panel.loaderWarnings.replaceChildren(...report.warnings.map((warning) => el("p", { class: "notice warning", text: warning.message })));
}

/** A modal question inside root. Escape or Cancel closes it; Confirm runs action. Focus returns where it was. */
export function confirmDialog(root, message, action) {
  if (root.querySelector(".xrr-cp-dialog")) return;
  const previousFocus = document.activeElement;
  const close = () => { overlay.remove(); previousFocus?.focus?.(); };
  const confirm = el("button", { type: "button", class: "button primary", text: "Confirm", on: { click: () => { close(); action(); } } });
  const overlay = el("div", {
    class: "xrr-cp-dialog", role: "dialog", "aria-modal": "true", "aria-label": "Confirm configuration change",
    on: { keydown: (event) => { if (event.key === "Escape") close(); } },
  }, el("div", { class: "xrr-cp-dialog-box" }, [
    el("p", { text: message }),
    el("div", { class: "xrr-cp-row" }, [confirm, el("button", { type: "button", class: "button secondary", text: "Cancel", on: { click: close } })]),
  ]));
  root.append(overlay);
  confirm.focus();
}
