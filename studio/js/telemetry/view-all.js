/*
 * ExtendRR Studio, Telemetry, "How I mix": all sessions. The habits in one line, a row for each of them that opens to its drawing, and how one
 * of them changed over time. The songs, the pairs and the tables behind the drawings fold out at the end.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { drawBars, drawLengths, drawOver } from "./draw-all.js";
import { answer, card, fold, folds, gently, terms } from "./frame.js";
import { habitAnswer, habitsOf } from "./habits.js";
import { hardSongs, mostPlayed } from "./many.js";
import { MEASURES, TREND, keySteps, lengths, mixesOf, overTime, pairs, places } from "./numbers.js";
import { keyName } from "./session-file.js";
import { TERMS } from "./view-one.js";
import { DIGITS, plural, shortDate, trendText } from "./words.js";

const table = (head, rows, from = 1) => h("div", { class: "tele-scroll" }, h("table", {}, h("thead", {}, h("tr", {}, head.map((label, i) => h("th", { scope: "col", class: i >= from ? "r" : null, text: label })))), h("tbody", {}, rows.map((cells) => h("tr", {}, cells.map((cell, i) => h("td", { class: i >= from ? "r" : "song", title: i < from ? String(cell.title ?? cell) : null }, cell.to ? [h("span", { text: cell.name }), h("small", { class: "tele-to", text: `to ${cell.to}` })] : String(cell))))))));
const FIRST = ["length", "start", "key", "tempo", "bass"];                 // the habits that are there at once; the others are one click away
const box = () => h("div", { class: "tele-draw" }), sub = (text) => h("p", { class: "tele-sub", text }), percent = (v) => `${Math.round(v * 100)} %`;

export function viewAll(body, sessions, nameOf) {
  const l = lengths(sessions), p = places(sessions), k = keySteps(sessions), rows = habitsOf(sessions), labels = sessions.map((s) => shortDate(s.date) || nameOf(s).replace("Session", "No.")), mixes = mixesOf(sessions).length;
  const over = box(), about = h("p", { class: "tele-sub" }), numbers = h("div"), chips = h("div", { class: "tele-chips", role: "group", "aria-label": "Value to show over time" });
  let measure = "apart";
  for (const [key, m] of Object.entries(MEASURES)) chips.append(h("button", { type: "button", class: "tele-chip", "data-measure": key, onclick: () => { measure = key; time(); } }, m.name));

  function time() {
    const found = overTime(sessions, measure), words = trendText(measure, found), d = DIGITS[measure], few = found.points.some((x) => x.n && x.n < TREND.mixes);
    for (const chip of chips.children) chip.setAttribute("aria-pressed", String(chip.dataset.measure === measure));
    about.replaceChildren(h("span", { class: "said", text: words.change }), ` ${words.about}${few ? ` Hollow dot: fewer than ${TREND.mixes} mixes.` : ""}`);
    drawOver(over, found, measure, labels);
    numbers.replaceChildren(h("h3", { text: `${MEASURES[measure].name} (${MEASURES[measure].unit})` }),
      table(["Session", "Date", "Mixes", "Lower quarter", "Middle", "Upper quarter"], found.points.map((x) => [nameOf(x.session), x.session.date || "no date", x.n, ...[x.low, x.middle, x.high].map((v) => (v === null ? "" : v.toFixed(d)))]), 2),
      h("h3", { text: "Length of the mixes" }), table(["Beats", "Mixes"], l.bars.filter((b) => b.n).map((b) => [b === l.bars.at(-1) && l.longest >= b.beats + 4 ? `${b.beats - 4} and more` : `${Math.max(0, b.beats - 4)} to ${b.beats + 4}`, b.n])));
  }
  /* What a row opens to: its own drawing, where it has one. */
  const DRAW = { length: (node) => drawLengths(node, l), start: (node) => drawBars(node, p.rows), key: (node) => drawBars(node, k.rows) }, drawn = [];
  function habit(x) {
    const draw = DRAW[x.chart], node = draw ? box() : null, line = [h("span", { text: x.name }), h("b", { text: x.value })];
    if (!x.note && !draw && !x.measure) return h("div", { class: "tele-habit is-plain" }, h("p", {}, line));
    const row = h("details", { class: "tele-habit" }, h("summary", {}, line), h("div", {}, sub(x.note), node,
      x.measure ? h("button", { type: "button", class: "tele-chip", onclick: () => { measure = x.measure; time(); main.scrollIntoView({ block: "center", behavior: gently() }); chips.querySelector('[aria-pressed="true"]').focus({ preventScroll: true }); } }, "Show it over time") : null));
    if (draw) { const paint = () => { if (row.open) draw(node); }; row.addEventListener("toggle", paint); drawn.push(paint); }
    return row;
  }
  const main = card("Over time", null, chips, about, over); main.classList.add("wide");
  const rest = rows.filter((x) => !FIRST.includes(x.key)), played = mostPlayed(sessions), hard = hardSongs(sessions), two = pairs(sessions), again = played.filter((x) => x.sessions > 1).length, none = () => sub("None so far.");
  body.replaceChildren(answer(habitAnswer(rows), `From ${plural(mixes, "mix", "mixes")} in ${plural(sessions.length, "session")}.`),
    rows.length ? card("Your habits", "Click a line to see its data.", h("div", { class: "tele-habit-list" }, rows.filter((x) => FIRST.includes(x.key)).map(habit)), rest.length ? h("details", { class: "tele-more-habits" }, h("summary", { text: `${plural(rest.length, "more habit")}: ${rest.map((x) => x.name.replace("Beats, by hand", "beats by hand").replace(/^[A-Z](?=[a-z])/, (a) => a.toLowerCase())).join(", ")}` }), rest.map(habit)) : null) : "", main,
    folds(fold("Songs you play most", h("div", {}, sub(`${plural(played.length, "song")}${again ? `, ${again} of them in more than one session` : ""}. Heard for 30 seconds or more. Share: the median of all plays.`), played.length ? table(["Song", "Sessions", "Times", "How much", "Key"], played.slice(0, 10).map((x) => [x.name, x.sessions, x.times, percent(x.share), keyName(x.key)])) : none())),
      fold("Pairs you use often", h("div", {}, sub(`Mixed together in at least ${TREND.pairs} sessions.`), two.length ? table(["From and to", "Sessions", "Length", "Beats apart"], two.slice(0, 6).map((x) => [{ name: x.from, to: x.to, title: `${x.from} to ${x.to}` }, x.sessions, x.length.middle === null ? "" : plural(Math.round(x.length.middle), "beat"), x.apart.middle === null ? "" : `${Math.round(x.apart.middle)} ms`])) : none())),
      fold("Songs with a possible grid problem", hard.songs.length ? h("div", {}, sub(`The median of your mixes by hand is ${Math.round(hard.all.middle)} ms. With these songs it is clearly higher. If the mixes sound right, check the beat grid of the songs in rekordbox.`), table(["Song", "Mixes by hand", "Beats apart"], hard.songs.map((x) => [x.name, x.n, `${Math.round(x.middle)} ms`]))) : null),
      fold("Data of the charts", h("div", { class: "tele-numbers" }, numbers)),
      fold("Definitions", terms([...TERMS.slice(1, 4), ["A change over time", `a straight line through the medians of the sessions, with the 95 % range. It needs ${TREND.sessions} sessions with ${TREND.mixes} mixes each.`]]))));
  return { draw() { time(); for (const paint of drawn) paint(); }, destroy() {} };
}
