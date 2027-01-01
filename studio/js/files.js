/*
 * ExtendRR Studio: how a page takes files, the same on Stems, Video, Diagnose and DJ Telemetry: a dashed box that says what to drop, the
 * buttons in it, and a drop anywhere on the page. The styles are in css/tools.css. Nothing leaves this computer.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "./dom.js";

/** A button for a file dialog; take(files) gets what was chosen. The input inside it stays reachable by keyboard. */
export function fileButton(label, take, { id, accept, kind = "secondary", multiple = false, folder = false } = {}) {
  const input = h("input", { type: "file", id, accept, multiple: multiple || folder, webkitdirectory: folder, onchange: () => { const files = [...input.files]; input.value = ""; if (files.length) take(files); } });
  return h("label", { class: `button ${kind} file-button` }, label, input);
}

/** The box: title and text say what goes in, buttons do the same by hand. */
export const dropZone = (title, text, ...buttons) => h("div", { class: "drop-zone" }, h("div", { class: "drop-words" }, h("strong", {}, title), h("p", {}, text)), h("div", { class: "button-row" }, ...buttons));

/** Files dropped anywhere on the page that zone is in go to take(transfer), the event's DataTransfer. Returns a function that ends it. */
export function takeDrops(zone, target, take) {
  const has = (event) => [...(event.dataTransfer?.types ?? [])].includes("Files"), light = (on) => zone.classList.toggle("is-over", on);
  let over = 0;
  const drags = {
    dragenter(event) { if (has(event)) { over += 1; light(true); event.preventDefault(); } },
    dragover(event) { if (has(event)) event.preventDefault(); },
    dragleave(event) { if (has(event) && --over <= 0) { over = 0; light(false); } },
    drop(event) { if (!has(event)) return; event.preventDefault(); over = 0; light(false); take(event.dataTransfer); },
  };
  for (const [name, run] of Object.entries(drags)) target.addEventListener(name, run);
  return () => { for (const [name, run] of Object.entries(drags)) target.removeEventListener(name, run); };
}

/** A drop -> [{ path, file }], folders with all that is in them. */
export async function droppedFiles(transfer, { most = 5000, deep = 6 } = {}) {
  const entries = [...(transfer.items ?? [])].map((item) => item.webkitGetAsEntry?.()).filter(Boolean);
  if (!entries.length) return [...(transfer.files ?? [])].map((file) => ({ path: file.name, file }));
  const found = [], read = (reader) => new Promise((go, no) => reader.readEntries(go, no));
  async function walk(entry, path, depth) {
    if (found.length > most || depth > deep) return;
    if (entry.isFile) { found.push({ path: path + entry.name, file: await new Promise((go, no) => entry.file(go, no)) }); return; }
    const reader = entry.createReader(); for (let some = await read(reader); some.length; some = await read(reader)) for (const e of some) await walk(e, `${path}${entry.name}/`, depth + 1);
  }
  for (const entry of entries) await walk(entry, "", 0);
  return found;
}
