/*
 * Browser check: Telemetry reads session files, one and many, answers a question on each of its three tabs, shows and replays a mix, keeps typed dates and
 * nothing else, says what is wrong with a damaged file, and works by keyboard and on a phone.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fitsWidth, fixture, phonePage } from "./helpers.mjs";
import { demoSessions } from "../../js/telemetry/demo.js";
import { MadeUpSession } from "../../js/telemetry/made-up.js";

export const title = "telemetry (session files, a folder with its logs, replay, set list, one mix beside another, dates, keyboard, phone)";
const file = (name, bytes) => ({ name, mimeType: "application/octet-stream", buffer: Buffer.from(bytes) });

/** Everything that can go wrong with the look: markup in names, very long names, no grid, no key, no phrases, no title. */
export function awkward() {
  const s = new MadeUpSession({ id: 77 }), long = "A name that goes on and on ".repeat(6);
  const a = s.song({ title: "<img src=x onerror=alert(1)>", bpm: 0 }), b = s.song({ file: `${long}.wav`, bpm: 124, phrases: [[0, 1], [16, 9], [400, 7]] }), c = s.song({ title: long, bpm: 124, key: 3, lengthMs: 130000 }), d = s.song({ file: "", bpm: 61, key: 20 });
  s.load(0, 1, a).fader(0, 1, 1).play(1000, 1, 0).load(20000, 2, b).fader(60000, 2, 1, 9000).play(55000, 2, 0).fader(90000, 1, 0).stop(91000, 1);
  s.load(100000, 1, c).play(151600, 1, 0).jog(151700, 1, -90).fader(160000, 1, 1).jog(175000, 1, 60).jog(176000, 1, 60).cross(170000, 0, 9000).fader(200000, 2, 0).stop(200500, 2).cross(203000, 0.5);
  s.load(210000, 2, d).fader(281000, 2, 1).play(282000, 2, 0);
  return s.run(330000).bytes();
}

export default async function telemetry({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } }); page.setDefaultTimeout(10000);
  await page.goto(`${base}#telemetry`, { waitUntil: "networkidle" });
  const root = page.locator("#telemetry-root"), tab = (name) => root.getByRole("button", { name, exact: true }), answer = root.locator(".tele-answer h2"), files = root.locator("label", { hasText: /^(Choose|Add) files$/ }).locator("input");
  await root.getByText("Review your mixes").waitFor(); assert.match(await page.title(), /^DJ Telemetry/);

  // One file, written by the recorder itself.
  await files.first().setInputFiles(file("session-7.rrt", fixture("telemetry-recorder.rrt")));
  await root.locator(".tele-set .tele-one").first().waitFor(); assert.equal(await root.locator(".tele-set .tele-one").count(), 2, "a strip for each song");
  assert.equal(await root.locator(".tele-tag").count(), 0, "real data is not called made up");
  assert.match(await root.locator(".tele-pick > summary").textContent(), /^Session 7 {2}· {2}no date {2}· {2}0:0\d h$/);
  assert.equal(await answer.textContent(), "The one mix that was measured is worth another try.", "the answer comes first");
  assert.match(await root.locator(".tele-figs").textContent(), /1 mix/); assert.equal(await root.locator(".tele-figs").isVisible(), false, "folded away"); assert.match(await root.locator(".tele-table .tele-sub").textContent(), /^1 transition: 1 mix\./, "the numbers are there, folded away");
  // The band between two strips is the mix: it opens there, by keyboard too, and closes again.
  const link = root.locator(".tele-link").first(); assert.match(await link.textContent(), /^Beats apart {2}50 ms · {2}80 beats$/); await link.focus(); await page.keyboard.press("Enter"); assert.equal(await link.getAttribute("aria-expanded"), "true");
  assert.match(await root.locator(".tele-facts dl").textContent(), /80 beats/); assert.match(await root.locator(".tele-why").textContent(), /^Beats apart\. The beats were 50 ms apart\. From about 25 ms you hear/, "the number behind the verdict");

  // Replay: the line moves, stops with the button, and the keyboard moves it too, with the readout.
  const chart = root.locator(".tele-mix svg"), at = async () => Number(await chart.getAttribute("aria-valuenow")), play = root.locator(".tele-play");
  await chart.focus(); await page.keyboard.press("Home"); assert.equal(await at(), 0);
  await play.click(); await page.waitForFunction(() => Number(document.querySelector(".tele-mix svg").getAttribute("aria-valuenow")) > 2); await play.click();
  const stopped = await at(); await page.waitForTimeout(400); assert.equal(await at(), stopped, "pause holds it");
  await chart.focus(); await page.keyboard.press("ArrowRight"); assert.equal(await at(), stopped + 1); assert.equal(await root.locator(".tele-mix .tele-tip").isVisible(), true);
  assert.match(await chart.getAttribute("aria-valuetext"), /fader \d+ %.*HI 0/s);
  await root.getByRole("button", { name: "EQ and FX" }).click(); assert.ok(await root.locator(".tele-mix .line.thin").count() >= 8);

  // The other eleven of a whole autumn, one of them twice, one no session at all, one cut short, one with awkward names.
  const demo = demoSessions(), cut = demo[4].bytes.slice(0, demo[4].bytes.length - 3000);
  await root.locator(".tele-pick > summary").click();
  await files.last().setInputFiles([...demo.map((x) => file(x.name, x.bytes)), file("session-40.rrt", demo[2].bytes), file("holiday.rrt", Buffer.from("not a session")), file("session-41.rrt", awkward())]);
  await root.getByText(/holiday\.rrt: This is not a DJ Telemetry session/).waitFor(); await root.getByText(/1 file is an earlier save of an open session/).waitFor();
  await tab("How I mix").click(); assert.match(await answer.textContent(), /^You usually mix for \d+ beats/);
  assert.match(await root.locator(".tele-pick > summary").textContent(), /^14 sessions/); assert.equal(await root.locator(".wide .hit").count(), 14, "one dot for each session");
  const habit = root.locator(".tele-habit", { hasText: "Length of a mix" }); assert.equal(await habit.locator("svg").count(), 0); await habit.locator("summary").click(); await habit.locator("svg .hit").first().waitFor(); await habit.getByRole("button", { name: "Show it over time" }).click(); assert.equal(await tab("Length").getAttribute("aria-pressed"), "true");
  await root.getByRole("button", { name: "Tempo step" }).click(); await root.getByText(/Difference between the original tempos of the songs/).waitFor();
  await root.getByText("Data of the charts").click(); assert.equal(await root.locator(".tele-numbers table").first().locator("tbody tr").count(), 14);
  const dot = root.locator(".wide .hit").first(); await dot.focus(); assert.equal(await root.locator(".wide .tele-tip").isVisible(), true, "the readout comes by keyboard");

  // One mix, step by step: from the mix itself, a beat at a time by keyboard, another mix on the same beats, and back to the session.
  await root.locator(".tele-pick > summary").click(); await root.getByRole("button", { name: "Session 14", exact: true }).click(); const door = root.locator(".tele-link").nth(1); await door.click(); await root.getByRole("button", { name: "Step by step" }).click();
  const review = root.locator(".rev"), cards = review.locator(".rev-card"); await cards.first().waitFor(); assert.equal(await cards.count(), 1); assert.equal(await tab("Review").getAttribute("aria-pressed"), "true", "it is one level below the set"); await root.getByText("The mix in numbers").click(); await root.getByText("Timeline of the mix").click(); await root.getByText("Another mix, or two mixes side by side").click();
  const chosen = await review.getByLabel("Mix", { exact: true }).inputValue(), beat = review.getByLabel("Beat of the mix"); await beat.focus(); await page.keyboard.press("ArrowRight"); await page.keyboard.press("ArrowRight"); assert.equal(await review.locator(".rev-now").textContent(), "Beat 2"); assert.equal(await beat.getAttribute("aria-valuetext"), "Beat 2"); assert.match(await review.locator(".rev-cell").first().textContent(), /Deck [12].*fader \d+ %/);
  await review.locator(".rev-steps button", { hasText: "has the bass from here" }).click(); assert.notEqual(await review.locator(".rev-now").textContent(), "Beat 2", "a line of the list shows its beat");
  await review.locator(".rev-near").getByRole("button").first().click(); assert.equal(await cards.count(), 2); assert.equal(await review.locator(".rev-both-steps ol").count(), 2); assert.ok(await review.locator(".rev-by").filter({ hasText: /longer|shorter|the same/ }).count() >= 3);
  const chips = await review.locator(".tl-head span").allTextContents(); assert.equal(chips.length, 2); assert.equal(chips[0], chips[1], "one beat, both mixes"); assert.ok(!/undefined|NaN|null/.test(await review.innerText())); assert.ok(await fitsWidth(page));
  const wide = () => review.locator(".tl-wide").evaluateAll((all) => all.map((n) => Math.round(n.clientWidth))); const was = await wide(); await review.getByRole("button", { name: "Zoom in" }).first().click(); await page.waitForFunction((w) => [...document.querySelectorAll(".rev .tl-wide")].every((n) => n.clientWidth > w * 1.3), was[0]); const now = await wide(); assert.ok(Math.abs(now[0] - now[1]) <= 2, "both zoom together");
  await review.getByRole("button", { name: "Next", exact: true }).click(); assert.notEqual(await review.getByLabel("Mix", { exact: true }).inputValue(), chosen); await review.getByLabel("Compare with").selectOption(""); assert.equal(await cards.count(), 1);
  await review.getByRole("button", { name: "Back to the set" }).click(); assert.equal(await root.locator('.tele-link[aria-expanded="true"]').count(), 1);

  // A song's name is text, whatever is in it; every change of the awkward session can be drawn.
  await root.locator(".tele-pick > summary").click(); await root.getByRole("button", { name: "Session 41" }).click();
  assert.equal(await root.locator("img").count(), 0); await root.locator(".tele-song").getByText("<img src=x onerror=alert(1)>").first().waitFor();
  const links = root.locator(".tele-link"), changes = await links.count(); assert.ok(changes >= 2, `${changes} changes`);
  for (let i = 0; i < changes; i++) { if (await links.nth(i).getAttribute("aria-expanded") !== "true") { await links.nth(i).focus(); await page.keyboard.press("Enter"); } assert.equal(await links.nth(i).getAttribute("aria-expanded"), "true"); await root.locator(".tele-mix").first().waitFor(); assert.ok(!/NaN|undefined/.test(await root.innerHTML()), `change ${i + 1}`); }
  for (const song of await root.locator(".tele-song").all()) { await song.click(); assert.equal(await song.getAttribute("aria-expanded"), "true"); } assert.ok(!/NaN|undefined/.test(await root.innerHTML()), "songs, opened");
  await links.first().click(); await root.getByRole("button", { name: "Step by step" }).click(); await review.waitFor(); for (let i = 0; i < 6 && await review.getByRole("button", { name: "Next", exact: true }).isEnabled(); i++) { assert.ok(!/NaN|undefined/.test(await review.innerText()), "awkward mixes"); await review.getByRole("button", { name: "Next", exact: true }).click(); } assert.equal(await root.locator("img").count(), 0); assert.ok(await fitsWidth(page));
  await tab("How to improve").click(); await answer.waitFor(); assert.ok(!/NaN|undefined|null/.test(await root.innerText()), "awkward names in the points"); assert.ok(await fitsWidth(page)); await tab("Review").click();
  assert.ok(await fitsWidth(page), "long names do not widen the page");

  // Dates stay in this browser; songs do not.
  await root.locator(".tele-pick > summary").click(); await root.getByLabel("Date of Session 41").fill("2026-12-20");
  await root.locator(".tele-pick > summary").getByText(/20 December/).waitFor();
  const kept = await page.evaluate(() => Object.entries(localStorage)); assert.deepEqual(kept, [["extendrr-studio-telemetry-dates", '{"77":"2026-12-20"}']]);
  await root.getByRole("button", { name: "Close all" }).click(); await root.getByText("Review your mixes").waitFor();
  await files.first().setInputFiles([file("session-5.rrt", cut)]); await root.getByText(/Parts of this file are damaged or missing/).waitFor();
  await root.locator(".tele-pick > summary").click(); await root.getByRole("button", { name: "Close all" }).click();

  // The whole folder: the log beside the session says what ran in between, and what is in a test counts nowhere.
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-tele-")), log = path.join(folder, "ExtendRR_LOG"), last = demo.at(-1);
  try {
    fs.mkdirSync(path.join(log, "attempt-1"), { recursive: true });
    fs.writeFileSync(path.join(log, last.name), last.bytes); fs.writeFileSync(path.join(log, "saved_log-1.txt"), last.log); fs.writeFileSync(path.join(log, "attempt-1", "log.txt"), "nothing of ours");
    await root.locator("label", { hasText: "Choose the folder ExtendRR_LOG" }).locator("input").setInputFiles(log);
    await root.getByText("Tests, games and practice").click(); await root.getByText(/^Game 0:00:24 to 0:02:36; Headroom test 0:21:00 to 0:26:00 \(not counted\); Practice .+ \(not counted\); player message "THIS TRACK HAS NO BEAT GRID" at 0:34:00\.$/).waitFor();
    assert.match(await root.locator(".tele-table .tele-sub").textContent(), /Not counted: .*during a test or practice/);
    assert.ok(await root.locator(".tele-over .tl-item").filter({ hasText: "Headroom test" }).count() >= 1, "on the time line as well");
    // From a mix to the same moment in the log, and back.
    const mixes = root.locator(".tele-link"); await mixes.nth(3).click(); await root.locator(".tele-mix").first().waitFor(); await root.getByRole("button", { name: "In the log" }).first().click();
    await page.waitForURL(/#diagnose$/); const story = page.locator("[data-extendrr-diagnostics]"); await story.locator(".st-story").waitFor(); await story.getByText("saved_log-1.txt, opened from DJ Telemetry.").waitFor();
    await page.goBack(); assert.equal(await root.locator(".tele-set").isVisible(), true);
  } finally { fs.rmSync(folder, { recursive: true, force: true }); }

  // The songs to copy, and what to work on: at most three points, and pressing the mix of one shows that mix in the set.
  await page.context().grantPermissions(["clipboard-read", "clipboard-write"]);
  await root.getByText("Set list to copy").click();
  const songs = await root.locator(".tele-songlist tbody tr").count(); assert.ok(songs > 8, `${songs} songs`);
  await root.getByRole("button", { name: "Copy as text" }).click(); await root.getByText("Copied").waitFor();
  const text = await page.evaluate(() => navigator.clipboard.readText()); assert.equal(text.split("\n").length, songs); assert.match(text, /^0:00:00 Mirelle Okt - North Garden\n0:02:35 /);
  await tab("How to improve").click(); assert.match(await answer.textContent(), /^(One|Two|Three) things? to practise/); const points = root.locator(".tele-points > li"); assert.ok(await points.count() <= 3); assert.match(await points.first().textContent(), /In \d+ of \d+ mix.*Try: /);
  await points.first().locator(".tele-spot").first().click(); assert.equal(await tab("Review").getAttribute("aria-pressed"), "true"); assert.ok(await root.locator(".tele-mix").first().isVisible()); assert.ok(await root.locator('.tele-link[aria-expanded="true"]').count() >= 1);
  await page.close();

  const phone = await phonePage(browser);
  await phone.goto(`${base}#telemetry`, { waitUntil: "domcontentloaded" }); await phone.getByRole("button", { name: "See an example" }).click();
  await phone.locator("#telemetry-root .tele-tag").waitFor(); assert.ok(await fitsWidth(phone), "one session fits 390 px"); await phone.locator(".tele-pick > summary").click(); assert.ok(await fitsWidth(phone), "the list fits 390 px"); await phone.keyboard.press("Escape");
  await phone.getByRole("button", { name: "How I mix" }).click(); assert.ok(await fitsWidth(phone), "all sessions fit 390 px"); await phone.getByRole("button", { name: "How to improve" }).click(); assert.ok(await fitsWidth(phone), "the points fit 390 px"); await phone.getByRole("button", { name: "Review" }).click();
  await phone.setViewportSize({ width: 360, height: 800 }); await phone.locator(".tele-link").first().click(); await phone.getByRole("button", { name: "Step by step" }).click(); await phone.getByText("Another mix, or two mixes side by side").click(); await phone.locator(".rev-near").getByRole("button").first().tap(); assert.equal(await phone.locator(".rev-card").count(), 2); assert.ok(await fitsWidth(phone), "two mixes fit 360 px");
  await phone.close();
}
