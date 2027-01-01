/*
 * ExtendRR Studio, Telemetry: small helpers for its drawings: SVG elements, axis steps and the readout beside the pointer.
 * Names of songs come from files: they are only ever set as text.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";

export function s(tag, attributes = {}, ...children) {
  const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [name, value] of Object.entries(attributes)) if (value != null) node.setAttribute(name, typeof value === "number" ? Math.round(value * 10) / 10 : value);
  node.append(...children.flat().filter((child) => child != null));
  return node;
}
export const chart = (width, height, label, ...children) => s("svg", { width, height, viewBox: `0 0 ${Math.round(width)} ${height}`, role: "img", "aria-label": label }, ...children);
export const text = (x, y, value, attributes = {}) => s("text", { x, y, ...attributes }, String(value));

/** Shortens a text to about so many pixels. */
export function fit(value, px, size = 12) {
  const n = Math.floor(px / (size * 0.56));
  return value.length <= n ? value : n < 3 ? "" : `${value.slice(0, n - 1).trimEnd()}…`;
}
/** The smallest of the steps that leaves at least `gap` pixels between two marks. */
export const stepFor = (steps, pixelsPerUnit, gap) => steps.find((x) => x * pixelsPerUnit >= gap) ?? steps.at(-1);
/** 0, 10, 20, 30 for 27: 2 to 4 even steps up to at least max */
export function ticks(max) {
  const power = 10 ** Math.floor(Math.log10(max || 1)), step = [0.2, 0.5, 1, 2, 5, 10].map((x) => x * power).find((x) => max / x <= 4) ?? max;
  return Array.from({ length: Math.max(1, Math.ceil(max / step - 1e-9)) + 1 }, (_, i) => Math.round(i * step * 1e6) / 1e6);
}
/** A bar with round corners at its data end only. */
export const barRight = (x, y, w, height) => { const r = Math.min(4, w / 2); return `M${x} ${y}h${w - r}q${r} 0 ${r} ${r}v${height - 2 * r}q0 ${r} ${-r} ${r}h${r - w}z`; };
export const barUp = (x, base, w, height) => { const r = Math.min(4, height / 2, w / 2); return `M${x} ${base}v${r - height}q0 ${-r} ${r} ${-r}h${w - 2 * r}q${r} 0 ${r} ${r}v${height - r}z`; };

/** The readout of a drawing. rows: [{ deck, value, label }]. x in pixels of the box, which has to be position: relative. */
export function readout(box) {
  const node = h("div", { class: "tele-tip", hidden: true });
  box.append(node);
  return {
    show(x, y, rows) {
      node.replaceChildren(...rows.map((r) => h("div", {}, r.deck ? h("i", { class: `d${r.deck}` }) : null, r.value ? h("b", { text: r.value }) : null, r.label ? h("span", { text: r.label }) : null)));
      node.hidden = false;
      const w = node.offsetWidth, room = box.clientWidth;
      node.style.left = `${Math.max(0, Math.min(room - w, x + 14 + w > room ? x - 14 - w : x + 14))}px`;
      node.style.top = `${y}px`;
    },
    hide() { node.hidden = true; },
  };
}
/** The same readout for pointer and keyboard: every mark can be reached with Tab. */
export function describe(mark, tip, place, rows) {
  mark.setAttribute("tabindex", "0"); mark.setAttribute("role", "img"); mark.setAttribute("aria-label", rows.map((r) => [r.value, r.label].filter(Boolean).join(" ")).join(", "));
  const show = () => tip.show(...place(), rows);
  for (const type of ["pointerenter", "focus"]) mark.addEventListener(type, show);
  for (const type of ["pointerleave", "blur"]) mark.addEventListener(type, () => tip.hide());
  return mark;
}
