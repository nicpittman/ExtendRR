/*
 * ExtendRR Studio, the story of a log: the player's own tests as cards: when, what came out, one row for each thing it looked at.
 * Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const left = (n) => (n < 10 ? "warning" : undefined);

export function createTrials() {
  const cards = [], open = new Map();
  let last = null;
  const card = (t, name) => { let c = open.get(name); if (!c) { c = { id: cards.length, from: t, to: t, name, title: name, rows: [], result: "", level: undefined, seen: false, stopped: false }; cards.push(c); open.set(name, c); } c.to = t; last = c; return c; };
  const row = (c, what, word, text, level) => { const old = c.rows.find((r) => r.what === what && what); if (old) Object.assign(old, { word, text, level }); else c.rows.push({ what, word, text, level }); if (level && c.level !== "error") c.level = level; };
  return {
    go(t, go, level) {
      const end = go.test && !go.test.on ? go.test : null;
      if (go.test?.on) { const old = open.get(go.test.name); if (old?.seen) open.delete(go.test.name); const c = card(t, go.test.name); if (go.test.what) c.title = go.test.what; }
      if (go.room) { const c = card(t, "Headroom test"); row(c, go.room.what, "", `core 1 ${go.room.a} % left, core 2 ${go.room.b} %, ${go.room.mb} MB`, go.sound?.gaps ? "warning" : undefined); }
      if (go.blocks && last) row(last, `Sound, step ${last.rows.filter((r) => r.what.startsWith("Sound")).length + 1}`, go.blocks.near ? `${go.blocks.near} close` : "in time", `${go.blocks.left} ms to spare in the slowest of ${go.blocks.all.toLocaleString("en")} blocks`, go.blocks.near ? "warning" : undefined);
      if (go.row) { const c = card(t, go.row.name); row(c, go.row.what, go.row.word, go.row.text, level); if (go.row.name === "Tests") { c.title = go.row.what; c.seen = true; } }
      if (go.result) {
        const r = go.result, c = card(t, r.name); c.seen = true; if (level) c.level = level;
        if (r.name === "Headroom test") { c.result = `Free in the busiest second: core 1 ${r.a} %, core 2 ${r.b} %, ${r.mb} MB of memory. ${r.gaps > 0 ? `${r.gaps} gaps in the sound.` : r.gaps === 0 ? "No gap in the sound." : ""}`.trim(); c.level ??= left(r.a); }
        else if (r.name === "Deck test") { c.result = `${r.decks} decks: ${r.word}. ${r.text.charAt(0).toUpperCase()}${r.text.slice(1)}`.trim(); c.word = r.word; }
        else if (r.name === "Full check") c.result = `${r.good} good, ${r.look} to check, ${r.none} not tested.`;
        else if (r.name === "Beatmatching practice") c.result = r.rounds ? `${r.rounds} ${r.rounds === 1 ? "round" : "rounds"}, best result ${r.best} of 100 points.` : "No round was finished.";
        else c.result = [r.how, r.steps === undefined ? "" : `${r.steps} of ${r.of} steps`].filter(Boolean).join(", ") + ".";
      }
      const c = end && open.get(end.name); if (c) { c.to = t; c.stopped = Boolean(end.stopped); open.delete(end.name); }
    },
    /** Something was asked and answered with "no": nothing to show. */
    finish() { return cards.filter((c) => c.rows.length || c.result); },
    running: (t) => [...open.values()].some((c) => t - c.to < 90000),
  };
}
