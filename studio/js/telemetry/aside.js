/*
 * ExtendRR Studio, Telemetry: what else had the player during the evening, for its own thin lane: tests, practice, games (from the log), and
 * what the player said. No page here. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { short } from "./words.js";

/** r -> { items: [{ id, from, to, name, label, tone }], points: [{ id, t, name, label, tone }] } for the time line. */
export function asideOf(r) {
  const items = [], points = [], log = r.log;
  for (const x of log?.stretches ?? []) items.push({ from: x.from, to: Math.max(x.to, x.from + 1), name: x.what, label: x.out ? "transitions in it are not counted" : "", tone: "quiet" });
  for (const x of log?.said ?? []) points.push({ t: x.t, name: "Player message", label: short(x.what, 90), tone: "warn" });
  for (const x of log?.fell ?? []) points.push({ t: x.t, name: "A screen stopped", label: x.what, tone: "bad" });
  return { items: items.map((x, i) => ({ id: `a${i}`, ...x })), points: points.map((x, i) => ({ id: `p${i}`, ...x })) };
}
