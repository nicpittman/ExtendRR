/* Browser check: Diagnose opens a player's folder, one log or a drop as a story on a time line: the first look, a crash, the keys, the
 * list with its filters and the raw lines, two runs side by side. It says when two files are from different starts, never keeps a result
 * next to files it was not made from, and its report names no song. */
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { demoLog } from "../../js/story/made-up.js";
import { fitsWidth, phonePage, goTo } from "./helpers.mjs";

export const title = "diagnose (a log as a story: the whole folder, one file, a drop, a crash, compare, phone)";

const LOG = ["RRMODS=1.1.0 BUILD=v1.1.0", "UPTIME=412.08", "SETTING wave = on", "RBP_IDENTITY=OK", "RBP_PID=812", "RBP_INJECT=attaching pid=812",
  "RESULT=INJECT_OK handle=00a1b2c3", "INJECTOR_RC=0", "CORE=NOT_CONFIRMED_SEE_rrmods_log", "RESULT=LOADED", ""].join("\n");
const core = (ms) => `${ms} tid=812 extendrr v1.1.0 (v1.1.0) loaded pid=812 is_msg_thread=0\n${ms + 1} tid=812 MODULE wave ON\n${ms + 9} tid=812 CORE_READY\n`;
const text = (name, content) => ({ name, mimeType: "text/plain", buffer: Buffer.from(content) });

export default async function diagnose({ page, browser, base }) {
  await goTo(page, "diagnose");
  const root = page.locator("[data-extendrr-diagnostics]"), summary = page.locator("[data-extendrr-summary]"), story = root.locator(".st-story"); await root.waitFor();
  const one = root.locator("label", { hasText: "Choose files" }).locator("input"), folder = root.locator("label", { hasText: "Choose the folder" }).locator("input"), loading = root.locator(".st-fold").first();

  // Two files of one load attempt: the part for support says how it was loaded.
  await one.setInputFiles([text("log.txt", LOG), text("extendrr_log.txt", core(414200))]);
  await page.waitForFunction(() => document.querySelector("[data-extendrr-summary]")?.textContent.includes("CORE_READY: found"));
  assert.equal(await summary.getAttribute("data-origin"), "player"); assert.equal(await summary.getAttribute("data-severity"), "ok"); assert.match(await summary.textContent(), /Settings the player received \(1 lines?\)/);
  await story.waitFor(); assert.equal(await loading.evaluate((n) => n.open), false, "nothing is wrong, so it stays folded");
  // A core log from another start does not confirm this attempt, and that is open at once.
  await one.setInputFiles([text("log.txt", LOG), text("extendrr_log.txt", core(90000))]);
  await summary.getByText("Core startup not confirmed", { exact: true }).waitFor(); await summary.getByText(/These two files are not from the same attempt/).waitFor(); assert.equal(await summary.getAttribute("data-severity"), "error"); assert.equal(await loading.evaluate((n) => n.open), true);
  // No log: the old result goes, and it says what to choose.
  await one.setInputFiles([text("notes.log", "")]); await root.locator(".st-support").waitFor({ state: "visible" });
  await one.setInputFiles([text("ExtendRR.txt", "wave = on")]); await root.getByText(/No ExtendRR log found/).waitFor(); assert.equal(await summary.isVisible(), false); assert.equal(await story.count(), 0);

  // The whole folder: the log of the evening comes first, others can be chosen, and what fell is said in words.
  const fall = "731000 tid=9 CRASH signal 11 (no memory there), at extendrr.so+0x1a2 from extendrr.so+0x3b0, address 0x0; CAUGHT: ARCADE is over until power off, all else goes on; mods: kart, 1 player; CALLS";
  const evening = `${core(30000)}90000 tid=5 PROF_AUDIO 60 s: 10320 writes, 44100 frames/s, underruns 0, other errors 0\n100000 tid=5 SCREEN_STAT 30 s: 600 frames = 20.0/s, draw avg 31.0 ms max 48.0 ms, 0 over 50 ms; playhead LEFT; columns on the GUI thread 1, other 0\n${fall}\n`;
  const long = `${core(30000)}0 tid=0 LOGUSB_PART 2\n800000 tid=5 WARN the player says 1 on deck 2: THIS TRACK HAS NO BEAT GRID\n`;
  const temp = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-diag-")), stick = path.join(temp, "ExtendRR_LOG");
  try {
    for (const [name, content] of [["attempt-1/log.txt", LOG], ["attempt-1/extendrr_log.txt", core(414200)], ["saved_log-1.txt", core(20000)], ["saved_log-2.txt", evening], ["log-3.txt", evening], ["log-3-part2.txt", long], ["crash.txt", `\n==== ${fall}\n${evening}`]]) {
      fs.mkdirSync(path.dirname(path.join(stick, name)), { recursive: true }); fs.writeFileSync(path.join(stick, name), content);
    }
    await folder.setInputFiles(stick);
    const which = page.getByLabel("Log file"); await story.waitFor();
    assert.deepEqual(await which.locator("option").allTextContents(), ["Log 3, in 2 parts", "Save log 2", "Save log 1", "Load attempt 1", "The last crash"]);
    await root.getByText("THIS TRACK HAS NO BEAT GRID").first().waitFor(); assert.equal(await page.getByLabel("Power-on", { exact: true }).isVisible(), false, "two parts are one evening");
    await which.selectOption({ label: "Save log 2" }); await root.locator(".st-here").getByText("ARCADE stopped at 12:11").waitFor(); assert.equal(await root.locator(".st-notice").count(), 0, "crash.txt and the log say the same: once is enough");
    assert.match(await root.locator("[data-story-verdict]").textContent(), /^Ran 12 minutes\. Sound: no gap in the measured time\. One ExtendRR screen stopped at 12:11/);
    // From the place worth a look to the time line, the moment under it and the line in the list, with its raw line.
    await root.locator(".st-go").first().click(); assert.equal(await root.locator(".st-when").textContent(), "12:11"); await story.locator(".st-raw pre").getByText(/CRASH signal 11/).waitFor();
    await which.selectOption({ label: "Load attempt 1" }); await root.locator(".st-notice").getByText(/crash\.txt: ARCADE stopped at 12:11\. It is not in this log/).waitFor(); assert.match(await summary.textContent(), /RESULT=LOADED/);
    await root.locator(".st-notice button").click(); await root.locator(".st-here").getByText("ARCADE stopped at 12:11").waitFor(); assert.equal(await which.inputValue(), "4");
    // Two logs side by side.
    await which.selectOption({ label: "Save log 2" }); await root.locator(".st-here").waitFor(); await page.getByLabel("Compare with another log").selectOption({ label: "Save log 1" });
    await root.locator(".st-compare").getByRole("rowheader", { name: "Crashes" }).waitFor(); assert.match(await root.locator(".st-compare .st-better").first().textContent(), /None/);
  } finally { fs.rmSync(temp, { recursive: true, force: true }); }

  // The example: a whole made-up evening. Everything on it can be reached without a mouse.
  await one.setInputFiles([text("extendrr_log.txt", demoLog())]); await root.locator(".st-deck .tl-item").first().waitFor();
  assert.ok(await root.locator(".tl-lane").count() >= 10); const line = root.locator(".tl"); await line.locator('[tabindex="0"]').first().focus(); await page.keyboard.press("ArrowDown"); assert.match(await page.evaluate(() => document.activeElement.getAttribute("aria-label")), /Paper Harbour/, "Tab enters at the beginning, one down is the first song"); await page.keyboard.press("Enter");
  assert.equal(await root.locator(".st-deck .tl-on").count(), 1); await story.getByText("Paper Harbour").first().waitFor(); const wide = () => root.locator(".tl-wide").evaluate((n) => n.clientWidth), was = await wide(); await page.keyboard.press("+"); assert.ok(await wide() > was * 1.4, "zoom"); await page.keyboard.press("0"); assert.equal(await wide(), was);
  const count = story.locator(".st-count"); await story.getByRole("button", { name: /^Songs/ }).click(); assert.match(await count.textContent(), /^\d+ of [\d,]+$/); await story.getByRole("button", { name: /^Songs/ }).click();
  await story.getByRole("searchbox").fill("lantern"); await page.waitForFunction(() => /^[1-9]\d* of/.test(document.querySelector(".st-count").textContent)); await story.getByRole("searchbox").fill("zebra"); await story.getByText("No entry contains these words.").waitFor(); await story.getByRole("searchbox").fill("");
  await page.waitForFunction(() => document.querySelector(".st-count").textContent === ""); await story.locator(".st-line").first().focus(); await page.keyboard.press("ArrowDown"); await page.keyboard.press("Enter"); await story.locator(".st-raw").waitFor();
  await story.getByText("A_NEW_PART says something that Studio has no words for yet").waitFor({ state: "attached" }); assert.ok(!/undefined|NaN/.test(await root.textContent()));
  const report = await page.locator("[data-extendrr-bug-report-preview]").textContent(); assert.match(report, /## What happened/); for (const name of ["Paper Harbour", "Mirelle", "Made up evening"]) assert.ok(!report.includes(name), `the report names ${name}`);

  // A drop anywhere on the page, with markup in a name: it is only ever text.
  const drop = await page.evaluateHandle((content) => { const data = new DataTransfer(); data.items.add(new File([content], "evening.txt", { type: "text/plain" })); return data; }, `${core(1000)}5000 tid=5 WARN the player says 1: <img src=x onerror=alert(1)>\n`);
  await root.dispatchEvent("dragenter", { dataTransfer: drop }); assert.equal(await root.locator(".drop-zone").evaluate((n) => n.classList.contains("is-over")), true); await root.dispatchEvent("drop", { dataTransfer: drop });
  await story.getByText("Player message: <img src=x onerror=alert(1)>.").waitFor(); assert.equal(await root.locator("img").count(), 0); assert.equal(await root.locator(".drop-zone").evaluate((n) => n.classList.contains("is-over")), false);

  const phone = await phonePage(browser); await phone.setViewportSize({ width: 360, height: 800 }); await phone.goto(`${base}#diagnose`, { waitUntil: "domcontentloaded" });
  await phone.getByRole("button", { name: "See an example" }).click(); await phone.locator(".st-story").waitFor(); assert.ok(await fitsWidth(phone), "the story fits 360 px"); await phone.locator(".st-go").first().tap(); assert.equal(await phone.locator(".st-when").textContent(), "12:11"); assert.ok(await fitsWidth(phone)); await phone.close();
}
