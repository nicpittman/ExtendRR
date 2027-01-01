/*
 * ExtendRR Studio, Telemetry: what every tab is made of, so that they all look the same: an answer in one line, cards, and folds for
 * everything that is only wanted now and then. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";

/** The first line of a tab: the answer to its question, and one quiet sentence on what it rests on. */
export const answer = (words, sub, ...more) => h("header", { class: "tele-answer" }, h("h2", { text: `${words}.` }), sub ? h("p", { class: "tele-sub", text: sub }) : null, ...more);
export const card = (title, sub, ...rest) => h("section", { class: "tele-card" }, h("h2", { text: title }), sub ? h("p", { class: "tele-sub", text: sub }) : null, ...rest);
/** One line that opens. onOpen: draws what is in it, which has no width before. */
export function fold(title, node, onOpen = null) {
  if (!node) return null;
  const box = h("details", { class: "tele-fold" }, h("summary", { text: title }), node);
  if (onOpen) box.addEventListener("toggle", () => { if (box.open) onOpen(); });
  return box;
}
export const folds = (...list) => { const some = list.flat().filter(Boolean); return some.length ? h("div", { class: "tele-folds" }, some) : null; };
/** Short words with what they mean: [[name, words]]. */
export const terms = (list) => h("div", { class: "tele-foot" }, list.map(([name, words]) => h("p", {}, h("b", { text: `${name}: ` }), words)));
export const gently = () => (matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth");
