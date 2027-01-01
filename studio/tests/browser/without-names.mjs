/*
 * Browser check: Diagnose makes a copy of all open logs without names. What it shows is what the ZIP has, no name of a song or of the
 * computer is in either, a Telemetry session is only counted, and the copy goes when other files are opened. The runner fails on any
 * request to another host. All names are made up. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { extractEntry, readEntries } from "../../js/zip.js";

export const title = "without names (all logs as a copy to send to others)";
const NAMES = /Paper Harbour|Quillfeather|paper-harbour|sally/i;

export default async function withoutNames({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 800 } }), temp = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-names-")), stick = path.join(temp, "ExtendRR_LOG");
  page.setDefaultTimeout(15000);
  const put = (name, content) => { fs.mkdirSync(path.dirname(path.join(stick, name)), { recursive: true }); fs.writeFileSync(path.join(stick, name), content); };
  put("attempt-1/log.txt", "EXTENDRR=1.2.0 BUILD=v1.2.0\nUSB=/media/sally\nRESULT=LOADED\n");
  put("attempt-1/extendrr_log.txt", "30000 tid=8 extendrr v1.2.0 (v1.2.0) loaded pid=8 is_msg_thread=0\n30001 tid=8 MODULE wave ON\n30009 tid=8 CORE_READY\n"
    + "40000 tid=8 BRW_LOAD deck=1 USB1 track id 42 'Paper Harbour': loaded (rc=1)\n40001 tid=8 MODULE wave error=Quillfeather\n");
  put("saved_log-1.txt", "30000 tid=8 extendrr v1.2.0 (v1.2.0) loaded pid=8 is_msg_thread=0\n40000 tid=8 BRW_LOAD deck=2 USB1 track id 7 'Paper Harbour': loaded (rc=1)\n");
  put("telemetry-1.rrt", "RRT1 Paper Harbour");
  try {
    await page.goto(`${base}#diagnose`, { waitUntil: "domcontentloaded" });
    const root = page.locator("[data-extendrr-diagnostics]"), fold = root.locator("[data-anonymise-logs]"), shown = fold.locator("[data-anonymised-preview]");
    await root.locator("label", { hasText: "Choose the folder" }).locator("input").setInputFiles(stick);
    await root.locator(".st-story").waitFor();
    await fold.locator("summary").press("Enter");
    assert.equal(await shown.isVisible(), false, "nothing is made before it is asked for");
    await fold.getByRole("button", { name: "Make the copy" }).press("Enter");
    await shown.waitFor();
    const text = await shown.textContent();
    assert.doesNotMatch(text, NAMES);
    assert.match(text, /track id 7 '(Name_\d+)'[\s\S]*40000 tid=8 BRW_LOAD deck=1 USB1 track id 42 '\1'/, "both logs, one label for one song");
    assert.match(text, /30001 tid=8 MODULE wave ON/); assert.match(text, /RESULT=LOADED/); assert.match(text, /Left out: 1 other file /);
    const [download] = await Promise.all([page.waitForEvent("download"), fold.getByRole("button", { name: /Save the copy/ }).click()]);
    const zip = readEntries(new Uint8Array(fs.readFileSync(await download.path()))), all = [];
    for (const entry of zip.entries) all.push(`--- ${entry.name} ---\n${new TextDecoder().decode(await extractEntry(zip, entry))}`);
    assert.equal(all.join("\n"), text, "the page shows just what is in the ZIP");
    assert.equal(zip.entries.length, 4);
    await root.locator("label", { hasText: "Choose files" }).locator("input").setInputFiles(path.join(stick, "saved_log-1.txt"));
    await page.waitForFunction(() => document.querySelector("[data-anonymised-preview]").textContent === "");
  } finally { fs.rmSync(temp, { recursive: true, force: true }); await page.close(); }
}
