/*
 * ExtendRR Studio, the story of a log: what was in front on the player's screen at each moment. The player's own playing screen or
 * a view of ExtendRR lies below; a list, a menu or the splash screen lies over it. Old logs do not write every change of a view
 * (only the first five and every 50th), so what comes back is taken from what was switched on. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { viewOf } from "./words-screens.js";

const STOCK = { what: "stock", name: "Player's screen", detail: "" };
const OVER = { menu: { what: "menu", name: "Menu" }, list: { what: "list", name: "ExtendRR song list" }, splash: { what: "splash", name: "Splash screen" } };

const BLINK_MS = 700;

export function createScreens(from) {
  const spans = [], over = new Map();
  let base = STOCK, chosen = STOCK, ui = null, picture = "", game = null, page = "", open = { from, to: from, ...STOCK };
  const front = () => {
    for (const id of ["splash", "menu", "list"]) if (over.has(id)) return { ...OVER[id], detail: id === "menu" ? page : "" };
    if (ui) return { what: "stocklist", name: `Player's ${ui}`, detail: "" };
    if (game !== null) return { what: "arcade", name: game || "RR Arcade", detail: game ? "RR Arcade" : "" };
    return base.what === "vj" ? { ...base, detail: picture } : base;
  };
  function change(t) {
    const now = front();
    if (now.what === open.what && now.name === open.name && now.detail === open.detail) return;
    if (t > open.from) { open.to = t; spans.push(open); } else if (spans.length && same(spans.at(-1), now)) { open = spans.pop(); return; }
    open = { from: t, to: t, ...now };
  }
  const same = (a, b) => a.what === b.what && a.name === b.name && a.detail === b.detail;
  /** guests (arcade, demo, tests) come and go; what was chosen comes back after them. */
  const GUEST = new Set(["arcade", "demo", "tests", "other"]);
  const view = (word) => { const [what, name, detail] = viewOf(word); base = what === "stock" ? STOCK : { what, name, detail }; if (!GUEST.has(what)) chosen = base; if (what === "arcade") game ??= ""; else game = null; };
  return {
    /** go: what a line says about the screen, see words-screens.js. */
    go(t, go) {
      if (go.view) view(go.view);
      if (go.shown && !(go.shown === "arcade" && game !== null)) view(go.shown);
      if (go.picture !== undefined) picture = go.picture;
      if (go.page !== undefined) page = go.page;
      if (go.game !== undefined) { game = go.game; if (game === null && GUEST.has(base.what)) base = chosen; }
      if (go.guest === false && GUEST.has(base.what)) base = chosen;
      if (go.ui) ui = go.ui.name || null;
      if (go.over) { if (go.off) { over.delete(go.over); if (go.over === "menu") page = ""; } else { if (go.over === "menu") over.delete("list"); over.set(go.over, t); } }
      change(t);
    },
    /** The splash screen stands a few seconds; when its end is not in the log it must not stay for ever. */
    tick(t) { if (over.has("splash") && t - over.get("splash") > 20000) { over.delete("splash"); change(t); } },
    front,
    finish(t) {
      open.to = Math.max(t, open.from); spans.push(open);
      const calm = [];                                                 // what stood for a blink only (a view between two menus) is not worth a box
      for (const s of spans) { const before = calm.at(-1); if (before && s.to - s.from < BLINK_MS && s !== spans.at(-1)) before.to = s.to; else if (before && same(before, s)) before.to = s.to; else calm.push(before && s.from > before.to ? { ...s, from: before.to } : { ...s }); }
      return calm;
    },
  };
}
