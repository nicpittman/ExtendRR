/*
 * ExtendRR Studio, set video: opens a recording and gives its sound in pieces, from any place on. WAV and AIFF are read here, MP3 goes
 * through the browser's own decoder (WebCodecs). Never more than a few seconds are in memory.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { Mp3Frames, tagBytes } from "./mp3.js";
import { readHead, toPlanes } from "./wav.js";

const PIECE = 1 << 20, MARK = 10;          // seconds between two marks in an MP3
const RUN_UP = 12;                         // MP3 frames before a place: a frame can lean on the ones before it

/** blob -> { kind, rate, channels, frames, exact (the length is known, not estimated), pieces(from) }. Throws in words for people. */
export async function openSound(blob) {
  const read = async (from, to) => new Uint8Array(await blob.slice(from, to).arrayBuffer());
  const head = await readHead(read, blob.size);
  if (head) return { kind: head.big ? "AIFF" : "WAV", rate: head.rate, channels: head.channels, frames: head.frames, exact: true, pieces: (from = 0) => wavPieces(read, head, from) };
  const mp3 = await openMp3(blob, read);
  if (mp3) return mp3;
  throw new Error("This page reads WAV, AIFF and MP3. Convert other files first.");
}

async function* wavPieces(read, head, from) {
  const many = Math.floor(PIECE / head.block);
  for (let at = Math.max(0, Math.floor(from)); at < head.frames; at += many) {
    const bytes = await read(head.from + at * head.block, head.from + Math.min(head.frames, at + many) * head.block);
    if (!bytes.length) return;
    yield { at, planes: toPlanes(bytes, head) };
  }
}

async function openMp3(blob, read) {
  const start = tagBytes(await read(0, 10)), probe = new Mp3Frames(start), found = probe.push(await read(start, start + (1 << 17)));
  if (!probe.first || found.length < 2) return null;
  const { rate, channels } = probe.first, config = { codec: "mp3", sampleRate: rate, numberOfChannels: channels };
  if (typeof AudioDecoder === "undefined") throw new Error("This browser cannot read MP3 recordings. Use Chrome or Edge, or a WAV recording.");
  if (!(await AudioDecoder.isConfigSupported(config).catch(() => ({}))).supported) throw new Error("This browser cannot decode MP3. Use Chrome or Edge, or a WAV recording.");
  const size = found.reduce((n, f) => n + f.data.length, 0) / found.length, each = found[0].samples;
  const sound = { kind: "MP3", rate, channels, frames: (probe.total || Math.round((blob.size - start) / size)) * each, exact: false, marks: [{ byte: found[0].at, frame: 0 }] };
  sound.pieces = (from = 0) => mp3Pieces(blob, sound, config, each, Math.max(0, Math.floor(from)));
  return sound;
}

/** Decodes from the last mark before `from`. The first time through it sets the marks and learns the true length. */
async function* mp3Pieces(blob, sound, config, each, from) {
  const early = Math.max(0, from - RUN_UP * each), mark = sound.marks.findLast((m) => m.frame <= early), cutter = new Mp3Frames(mark.byte), ready = [];
  cutter.first = { rate: config.sampleRate };
  let fault = null, nr = mark.frame, wake = null;
  const decoder = new AudioDecoder({ output: (data) => { ready.push(data); wake?.(); }, error: (e) => { fault = e; wake?.(); } });
  decoder.configure(config);
  let at = mark.frame;
  const take = () => {                     /* what is decoded, in one piece */
    const some = ready.splice(0), n = some.reduce((sum, d) => sum + d.numberOfFrames, 0), planes = [new Float32Array(n), new Float32Array(n)];
    let to = 0;
    for (const data of some) {
      for (const side of [0, 1]) data.copyTo(planes[side].subarray(to, to + data.numberOfFrames), { planeIndex: Math.min(side, data.numberOfChannels - 1), format: "f32-planar" });
      to += data.numberOfFrames; data.close();
    }
    const first = at, drop = Math.min(n, Math.max(0, from - first));
    at += n;
    return drop < n ? { at: first + drop, planes: drop ? planes.map((p) => p.subarray(drop)) : planes } : null;
  };
  try {
    for (let byte = mark.byte; byte < blob.size; byte += PIECE / 4) {
      const piece = new Uint8Array(await blob.slice(byte, byte + PIECE / 4).arrayBuffer()), last = byte + PIECE / 4 >= blob.size;
      for (const f of cutter.push(piece, last)) {
        if (nr - sound.marks.at(-1).frame >= MARK * config.sampleRate) sound.marks.push({ byte: f.at, frame: nr });
        decoder.decode(new EncodedAudioChunk({ type: "key", timestamp: Math.round((nr * 1e6) / config.sampleRate), data: f.data }));
        nr += f.samples;
      }
      if (last) await decoder.flush();
      while (!fault && decoder.decodeQueueSize > 200) await new Promise((resolve) => { wake = resolve; decoder.addEventListener("dequeue", resolve, { once: true }); });
      if (fault) throw new Error(`The MP3 cannot be decoded: ${fault.message}`);
      const got = ready.length && take();
      if (got) yield got;
    }
    if (!sound.exact) { sound.frames = at; sound.exact = true; }
  } finally { for (const data of ready) data.close(); if (decoder.state !== "closed") decoder.close(); }
}
