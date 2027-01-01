/*
 * Browser check: Video > Set video. A made-up recording (a WAV of 40 seconds) and a pasted list become a film: preview, table, names
 * moved, a short piece made and opened again; a file that is no recording is refused in words; a phone. Without an H.264 or AAC encoder
 * in the browser the page has to say so, and no file is made.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import { fitsWidth, phonePage } from "./helpers.mjs";

export const title = "set video (recording and list, preview, table, a short film, refusal, phone)";

/** 40 s, stereo, 44.1 kHz: a kick at 120 and a tone that changes in the middle. */
function recording() {
  const rate = 44100, n = rate * 40, b = Buffer.alloc(44 + n * 4);
  b.write("RIFF", 0); b.writeUInt32LE(36 + n * 4, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22); b.writeUInt32LE(rate, 24); b.writeUInt32LE(rate * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(n * 4, 40);
  for (let i = 0; i < n; i++) { const s = (i / rate) % 0.5, x = 0.6 * Math.sin(2 * Math.PI * 55 * s) * Math.exp(-s * 9) + 0.12 * Math.sin((2 * Math.PI * i * (i < n / 2 ? 330 : 440)) / rate), v = Math.round(x * 32000); b.writeInt16LE(v, 44 + i * 4); b.writeInt16LE(v, 46 + i * 4); }
  return b;
}
const state = (page) => page.evaluate(() => { const { film, recording: r, beats, how } = window.extendrrSetVideo.state(); return { songs: film.songs.map((s) => [s.at, s.artist, s.title]), length: film.length, r, beats, how }; });
const ready = (page) => page.waitForFunction(() => window.extendrrSetVideo);
/** How much light the preview shows, 0 to 255. */
const light = (page) => page.evaluate(() => { const c = document.querySelector(".sv-screen"), d = c.getContext("2d").getImageData(0, 0, c.width, c.height).data; let sum = 0; for (let i = 0; i < d.length; i += 404) sum += d[i]; return sum / (d.length / 404); });

export default async function setvideo({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1400, height: 1000 } }), url = `${base}#video/set`; page.setDefaultTimeout(60000);
  await page.goto(url); await ready(page);
  await page.locator("#sv-list").setInputFiles({ name: "notes.txt", mimeType: "text/plain", buffer: Buffer.from("  \n") }); await page.getByText(/notes\.txt: No songs were found/).waitFor();
  await page.locator("#sv-recording").setInputFiles({ name: "x.mp3", mimeType: "audio/mpeg", buffer: Buffer.alloc(9000, 7) }); await page.getByText("This page reads WAV, AIFF and MP3.").waitFor();
  await page.getByText("Paste a list").click(); await page.locator("#setvideo-root").getByLabel("Set list as text").fill("00:00 Nobody - First Light [120 BPM, 9A]\n00:20 Some One - Second"); await page.getByRole("button", { name: "Use this list" }).click();
  await page.locator("#sv-recording").setInputFiles({ name: "evening.wav", mimeType: "audio/wav", buffer: recording() });
  await page.waitForFunction(() => window.extendrrSetVideo.state().recording.done && window.extendrrSetVideo.state().beats.length === 2);
  const s = await state(page); assert.deepEqual(s.songs, [[0, "Nobody", "First Light"], [20, "Some One", "Second"]]); assert.ok(Math.abs(s.length - 40) < 0.01); assert.ok(Math.abs(s.beats[0].bpm - 120) < 0.2);
  assert.match(await page.locator("#setvideo-root").getByLabel("Text for the description").inputValue(), /^00:00 Nobody - First Light\n00:20 Some One - Second$/);

  await page.getByRole("slider", { name: "Position in the set" }).fill("12"); await page.waitForFunction(() => document.querySelector(".tool-play output").textContent.startsWith("00:12")); assert.ok(await light(page) > 5, "there is a picture");
  await page.locator("#setvideo-root").getByLabel("Seconds later").fill("1.5"); await page.locator("#setvideo-root").getByLabel("Seconds later").blur(); assert.equal((await state(page)).songs[1][0], 21.5);
  await page.locator("#setvideo-root").getByLabel("Title of song 2").fill("Third"); await page.locator("#setvideo-root").getByLabel("Title of song 2").blur(); assert.equal((await state(page)).songs[1][2], "Third");
  assert.ok(await fitsWidth(page));
  await page.getByRole("button", { name: "Play" }).click(); await page.waitForFunction(() => Number(document.querySelector(".tool-play input").value) > 12.4); await page.getByRole("button", { name: "Stop" }).click();
  for (const look of ["middle", "wave", "stage"]) { await page.locator("#setvideo-root").getByLabel("Look").selectOption(look); await page.waitForTimeout(100); assert.ok(await light(page) > 5, look); }
  const dot = Buffer.from("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8DwHwAFBQIAX8jx0gAAAABJRU5ErkJggg==", "base64");
  await page.locator("#setvideo-root").getByLabel("Background").selectOption("image"); await page.locator("#sv-image").setInputFiles({ name: "red.png", mimeType: "image/png", buffer: dot }); await page.waitForTimeout(200); assert.ok(await light(page) > 5, "an own picture");
  await page.locator("#setvideo-root").getByLabel("Background").selectOption("vj");

  if (await page.getByRole("button", { name: "Make video" }).isDisabled()) assert.match(await page.locator("#setvideo-root .tool-form").innerText(), /Use Chrome or Edge/, "why it cannot is said");
  else {
    await page.locator("#setvideo-root").getByLabel("What").selectOption("wide"); await page.locator("#setvideo-root").getByLabel("Starts at").fill("00:18"); await page.locator("#setvideo-root").getByLabel("Seconds", { exact: true }).fill("5"); await page.locator("#setvideo-root").getByLabel("Seconds", { exact: true }).blur();
    const made = await page.evaluate(async () => {
      const handle = await (await navigator.storage.getDirectory()).getFileHandle("check.mp4", { create: true }), out = await window.extendrrSetVideo.make(handle), file = await handle.getFile(), video = document.createElement("video");
      video.src = URL.createObjectURL(file); await new Promise((yes, no) => { video.onloadedmetadata = yes; video.onerror = () => no(new Error("the browser cannot open its own film")); });
      return { ...out, size: file.size, seconds: video.duration, width: video.videoWidth, height: video.videoHeight };
    });
    /* without a save dialog: a download; and Cancel in the middle of one leaves nothing */
    await page.evaluate(() => { delete window.showSaveFilePicker; window.showSaveFilePicker = undefined; });
    const [saved] = await Promise.all([page.waitForEvent("download"), page.getByRole("button", { name: "Make video" }).click()]);
    assert.equal(saved.suggestedFilename(), "Set video (short).mp4"); assert.equal(fs.readFileSync(await saved.path()).subarray(4, 8).toString(), "ftyp");
    await page.locator("#setvideo-root").getByLabel("What").selectOption("whole"); await page.getByRole("button", { name: "Make video" }).click(); await page.getByRole("button", { name: "Cancel" }).click();
    await page.getByText("Stopped. No file was made.").waitFor(); assert.ok(await page.getByRole("button", { name: "Make video" }).isVisible());
    assert.equal(made.size, made.bytes); assert.deepEqual([made.pictures, made.width, made.height], [150, 1920, 1080]); assert.ok(Math.abs(made.seconds - 5) < 0.05, `${made.seconds}`);
  }
  await page.close();
  const phone = await phonePage(browser); await phone.goto(url); await ready(phone); assert.ok(await fitsWidth(phone), "a phone needs no scrolling sideways"); await phone.close();
}
