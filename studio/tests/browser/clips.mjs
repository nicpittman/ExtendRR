/*
 * Browser check: Video > Clip or film. A video that this browser records itself (a canvas that gets lighter, and a tone) becomes a clip, is
 * played, saved and opened again; what is no video or no clip is refused in words; a phone; a missing clip.wasm.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import { allowErrors, fitsWidth, mockReleases, phonePage, goTo } from "./helpers.mjs";

export const title = "clips (video to clip and to long film in the browser, play, save, open, refuse, phone, no WASM)";

/** 2.2 seconds of WebM from this browser, given to the page. */
const record = (page, name) => page.evaluate(async (label) => {
  const canvas = document.createElement("canvas"); canvas.width = 640; canvas.height = 360;
  const pen = canvas.getContext("2d"), audio = new AudioContext(), tone = audio.createOscillator(), to = audio.createMediaStreamDestination();
  tone.frequency.value = 500; tone.connect(to); tone.start();
  const recorder = new MediaRecorder(new MediaStream([...canvas.captureStream(25).getTracks(), ...to.stream.getTracks()]), { mimeType: "video/webm" }), parts = [];
  recorder.ondataavailable = ({ data }) => parts.push(data);
  const stopped = new Promise((resolve) => { recorder.onstop = resolve; }), began = performance.now();
  recorder.start();
  await new Promise((resolve) => { const step = () => { const t = (performance.now() - began) / 2200; pen.fillStyle = `rgb(${Math.round(60 + 120 * t)}, 40, 40)`; pen.fillRect(0, 0, 640, 360); if (t < 1) requestAnimationFrame(step); else resolve(); }; step(); });
  recorder.stop(); await stopped; audio.close();
  await window.extendrrClips.openVideo(new Blob(parts, { type: "video/webm" }), label);
}, name);
const state = (page) => page.evaluate(() => window.extendrrClips.state());
const red = (page) => page.evaluate(() => document.querySelector(".clip-screen").getContext("2d").getImageData(200, 120, 1, 1).data[0]);

export default async function clips({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 800 }, acceptDownloads: true });
  page.setDefaultTimeout(30000); await mockReleases(page);
  await page.goto(`${base}#install`);
  await page.getByRole("link", { name: "make a clip from your own video" }).click();
  await page.waitForFunction(() => window.extendrrClips);
  assert.equal(await page.getByRole("button", { name: "Make the clip" }).isVisible(), false, "no video yet: nothing to make");
  assert.equal(await page.locator("#clip-root fieldset").count(), 2, "wishes, finished");

  await record(page, "My video: 1.webm");
  const { video } = await state(page);
  assert.ok(video.seconds > 1.9 && video.seconds < 3 && video.width === 640, `the video is read: ${JSON.stringify(video)}`);
  assert.equal(await page.locator("#clip-root").getByLabel("Name in the menu of the player").inputValue(), "My video 1");
  for (const [label, value] of [["Start (seconds)", "0.2"], ["Length (seconds)", "1.5"]]) { await page.locator("#clip-root").getByLabel(label).fill(value); await page.locator("#clip-root").getByLabel(label).blur(); }
  const nameField = page.locator("#clip-root").getByLabel("Name in the menu of the player"), lengthField = page.locator("#clip-root").getByLabel("Length (seconds)");
  await nameField.fill("rickroll"); await nameField.blur(); assert.equal(await lengthField.inputValue(), "1.5", "a length that was typed stays"); await nameField.fill("My video 1"); await nameField.blur();
  await page.getByRole("button", { name: "Make the clip" }).click();
  await page.waitForFunction(() => window.extendrrClips.state().clip);
  const { clip } = await state(page);
  assert.deepEqual([clip.name, clip.pictures, clip.rate, clip.channels], ["My video 1", 30, 20, 2]);
  assert.ok(clip.frames > 1.3 * 44100, "with its sound");
  const slider = page.getByRole("slider", { name: "Position in the clip" }), first = await red(page);
  await slider.fill("29"); await page.waitForFunction((was) => document.querySelector(".clip-screen").getContext("2d").getImageData(200, 120, 1, 1).data[0] > was + 40, first);
  await page.getByRole("button", { name: "Play" }).click();
  await page.waitForFunction(() => { const n = Number(document.querySelector(".tool-play input").value); return n > 3 && n < 25; });
  await page.getByRole("button", { name: "Stop" }).click();
  if (process.env.STUDIO_CLIP_SCREENSHOT) await page.screenshot({ path: process.env.STUDIO_CLIP_SCREENSHOT, fullPage: true });

  const [saved] = await Promise.all([page.waitForEvent("download"), page.getByRole("button", { name: "Save the clip" }).click()]);
  assert.equal(saved.suggestedFilename(), "My video 1.rrclip");
  const file = fs.readFileSync(await saved.path());
  assert.equal(file.length, clip.bytes); assert.equal(file.subarray(0, 8).toString(), "RRCLIP1\n");
  await page.locator("#clip-done").setInputFiles({ name: "again.rrclip", mimeType: "application/octet-stream", buffer: file });
  await page.getByText("This clip is complete.").waitFor(); assert.equal((await state(page)).clip.pictures, 30);
  await page.locator("#clip-done").setInputFiles({ name: "half.rrclip", mimeType: "application/octet-stream", buffer: file.subarray(0, file.length >> 1) });
  await page.getByText(/half\.rrclip cannot be used: it is incomplete/).waitFor(); assert.equal((await state(page)).clip, null);
  await page.locator("#clip-video").setInputFiles({ name: "notes.mp4", mimeType: "video/mp4", buffer: Buffer.from("not a video at all") });
  await page.getByText(/This browser cannot play this video/).waitFor();

  await record(page, "stopped.webm");
  await page.getByRole("button", { name: "Make the clip" }).click(); await page.getByRole("button", { name: "Cancel" }).click();
  await page.getByText("Stopped. No file was made.").waitFor(); assert.equal((await state(page)).clip, null);
  assert.equal(await page.getByRole("button", { name: "Make the clip" }).isEnabled(), true, "and it can be made again");

  /* the same video as a long film: the size is said first, then it is made in pieces, saved, and read again */
  await page.locator("#clip-root").getByLabel("Use").selectOption("film");
  await page.getByText(/2 seconds of film: about 1 MB\. Making it takes about \d+ seconds/).waitFor();
  await page.getByRole("button", { name: "Make the film" }).click();
  await page.waitForFunction(() => window.extendrrClips.state().film);
  const { film } = await state(page);
  assert.ok(film.name === "stopped" && film.channels === 2 && film.pieces === Math.ceil(film.pictures / 40) && film.pictures >= 40, JSON.stringify(film));
  assert.equal(await page.getByRole("button", { name: "Save the clip" }).isVisible(), false); assert.ok(await page.locator("#clip-root").getByText("MOVIES", { exact: true }).isVisible());
  const [long] = await Promise.all([page.waitForEvent("download"), page.getByRole("button", { name: "Save the film" }).click()]), made = fs.readFileSync(await long.path());
  assert.equal(long.suggestedFilename(), "stopped.rrmovie"); assert.equal(made.length, film.bytes); assert.equal(made.subarray(0, 8).toString(), "RRMOVIE1");
  await page.locator("#clip-done").setInputFiles({ name: "again.rrmovie", mimeType: "application/octet-stream", buffer: made });
  await page.getByText("This film is complete.").waitFor(); assert.equal((await state(page)).film.pictures, film.pictures);
  await page.locator("#clip-done").setInputFiles({ name: "half.rrmovie", mimeType: "application/octet-stream", buffer: made.subarray(0, made.length >> 1) });
  await page.getByText(/half\.rrmovie cannot be used/).waitFor(); assert.equal((await state(page)).film, null);

  /* a job goes on while another page is shown, the menu says so, and the browser asks before Studio is closed; sound stops when the page is left */
  const asks = () => page.evaluate(() => !window.dispatchEvent(new Event("beforeunload", { cancelable: true })));
  assert.equal(await asks(), false, "nothing is running: nothing to ask");
  await record(page, "away.webm"); await page.locator("#clip-root").getByLabel("Use").selectOption("clip"); await page.getByRole("button", { name: "Make the clip" }).click();
  await page.locator(".nav-more > button.working").waitFor(); assert.equal(await page.locator('#primary-nav a.working[data-route="video"]').count(), 1); assert.equal(await asks(), true, "a clip is being made");
  await page.locator('#primary-nav [data-route="learn"]').click(); await page.locator("#manual-root").waitFor();
  await page.waitForFunction(() => window.extendrrClips.state().clip); assert.equal(await page.locator(".working").count(), 0); assert.equal(await asks(), false);
  await goTo(page, "video"); await page.getByRole("link", { name: "Clip or film" }).click();
  await page.getByRole("button", { name: "Play" }).click(); assert.equal((await state(page)).playing, true);
  await page.getByRole("link", { name: "Set video", exact: true }).click(); assert.equal((await state(page)).playing, false, "left: it is silent");
  await page.close();

  const phone = await phonePage(browser);
  await phone.goto(`${base}#video/clip`); await phone.waitForFunction(() => window.extendrrClips);
  assert.ok(await fitsWidth(phone), "a phone: nothing sticks out"); await record(phone, "phone.webm"); assert.ok(await fitsWidth(phone), "with a video too");
  await phone.close();

  const bare = await browser.newPage(); allowErrors(bare, /clip\.wasm|404/);
  await bare.route("**/clip.wasm", (route) => route.fulfill({ status: 404, body: "" }));
  await bare.goto(`${base}#video/clip`); await bare.getByText("This page needs WebAssembly").waitFor(); await bare.close();
}
