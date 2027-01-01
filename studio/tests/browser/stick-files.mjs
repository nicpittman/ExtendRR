/*
 * Browser check: Install's sounds for the stick. Tones made here go in, the ZIP that comes out holds WAVs the player takes,
 * in the order of the pads. A checkout without the sample pad is given its line in ExtendRR.txt.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import { extractEntry, readEntries } from "../../js/zip.js";
import { MOST_SECONDS, RATE, wavFile, wavProblem } from "../../js/stick-sounds.js";
import { fitsWidth } from "./helpers.mjs";

export const title = "stick files (sounds for the pads, order, cut, ZIP)";

const tone = (seconds, hz, rate = RATE) => Float32Array.from({ length: seconds * rate }, (_, i) => .5 * Math.sin(2 * Math.PI * hz * i / rate));
/** The same tone as 48 kHz, 24 bit, which the player would have to convert. */
function studioWav(seconds) {
  const samples = tone(seconds, 220, 48000), out = Buffer.alloc(44 + samples.length * 3);
  out.write("RIFF", 0); out.writeUInt32LE(out.length - 8, 4); out.write("WAVEfmt ", 8); out.writeUInt32LE(16, 16); out.writeUInt16LE(1, 20); out.writeUInt16LE(1, 22);
  out.writeUInt32LE(48000, 24); out.writeUInt32LE(144000, 28); out.writeUInt16LE(3, 32); out.writeUInt16LE(24, 34); out.write("data", 36); out.writeUInt32LE(samples.length * 3, 40);
  samples.forEach((value, i) => out.writeIntLE(Math.round(value * 8388607), 44 + i * 3, 3));
  return out;
}

export default async function stickFiles({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  page.setDefaultTimeout(10000);
  await page.route("https://api.github.com/**", (route) => route.fulfill({ status: 200, contentType: "application/json", body: "[]" }));
  await page.route("**/source/config/defaults.txt", async (route) => {
    const response = await route.fetch(), text = await response.text();
    await route.fulfill({ response, body: /^sample_pad/m.test(text) ? text : `${text}\nsample_pad = off\n` });
  });
  await page.goto(`${base}#install`);
  const part = page.locator(".stick-files");
  await part.getByRole("heading", { name: "Sounds for the sample pad" }).waitFor();
  const wav = (name, buffer) => ({ name, mimeType: "audio/wav", buffer: Buffer.from(buffer) });
  await part.getByLabel("Sounds for the sample pad").setInputFiles([
    wav("air horn.wav", wavFile([tone(2, 300)])), wav("02_vocal stab.wav", wavFile([tone(1, 500)])), wav("long rise.wav", studioWav(14)), wav("notes.wav", Buffer.from("only text, no sound at all")),
  ]);
  await part.getByText(/Not used\. notes\.wav: not a sound file/).waitFor();
  const names = () => part.locator('.stick-pads input[type="text"]').evaluateAll((nodes) => nodes.map((node) => node.value));
  assert.deepEqual(await names(), ["air horn", "vocal stab", "long rise"]);
  await part.getByText("WAV, 14 s: 10 s from 0.0 s on").waitFor();
  // The third to the front, under another name, from its third second on.
  await part.getByRole("button", { name: "Move up long rise" }).click();
  await part.getByRole("button", { name: "Move up long rise" }).click();
  await part.getByLabel("Name of the sound on Deck 1, pad 1").fill("rise/up");
  await part.getByLabel("Name of the sound on Deck 1, pad 1").blur();
  await part.getByLabel("Start of long rise in seconds").fill("3");
  await part.getByLabel("Start of long rise in seconds").blur();
  assert.deepEqual(await names(), ["rise up", "air horn", "vocal stab"]);
  const saving = page.waitForEvent("download");
  await part.getByRole("button", { name: "Save SAMPLES.zip" }).click();
  const zip = readEntries(fs.readFileSync(await (await saving).path()));
  assert.deepEqual(zip.entries.map((entry) => entry.name), ["SAMPLES/1 rise up.wav", "SAMPLES/2 air horn.wav", "SAMPLES/3 vocal stab.wav"]);
  for (const [i, seconds] of [MOST_SECONDS, 2, 1].entries()) {
    const bytes = await extractEntry(zip, zip.entries[i]);
    assert.equal(wavProblem(bytes), "", zip.entries[i].name);
    const is = (bytes.length - 44) / (RATE * new DataView(bytes.buffer, bytes.byteOffset).getUint16(32, true));
    assert.ok(Math.abs(is - seconds) < .01, `${zip.entries[i].name} is ${is} s long, not ${seconds}`);
  }
  await part.getByRole("button", { name: "Remove vocal stab" }).click();
  assert.equal((await names()).length, 2);
  await page.setViewportSize({ width: 390, height: 844 });
  assert.ok(await fitsWidth(page), "the sounds fit 390 px");
  await page.close();
}
