/*
 * ExtendRR Studio, set video: writes an MP4 file while it is made. Pictures and sound go to the disk in turns of about a second; only
 * the list of what lies where stays in memory (8 bytes a picture). The list belongs at the front, so that a player and YouTube can begin
 * at once: its room is kept free there and filled at the end. The format is ISO/IEC 14496-12, -14 and -15. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const text = (s) => Uint8Array.from(s, (c) => c.charCodeAt(0));
const u8 = (...v) => Uint8Array.from(v);
const u16 = (...v) => { const b = new Uint8Array(v.length * 2), d = new DataView(b.buffer); v.forEach((x, i) => d.setUint16(i * 2, x)); return b; };
const u32 = (...v) => { const b = new Uint8Array(v.length * 4), d = new DataView(b.buffer); v.forEach((x, i) => d.setUint32(i * 4, x)); return b; };
const u64 = (...v) => { const b = new Uint8Array(v.length * 8), d = new DataView(b.buffer); v.forEach((x, i) => d.setBigUint64(i * 8, BigInt(x))); return b; };
export function join(...parts) {
  const all = parts.flat(Infinity), out = new Uint8Array(all.reduce((n, p) => n + p.length, 0));
  let at = 0;
  for (const p of all) { out.set(p, at); at += p.length; }
  return out;
}
const box = (name, ...parts) => { const body = join(...parts); return join(u32(body.length + 8), text(name), body); };
const full = (name, version, flags, ...parts) => box(name, u32(((version << 24) | flags) >>> 0), ...parts);
const MATRIX = u32(0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000);

/** Equal neighbours together: [count, value, count, value ...] */
function runs(values) {
  const out = [];
  for (const v of values) if (out.length && out.at(-1) === v) out[out.length - 2]++; else out.push(1, v);
  return out;
}

const descriptor = (tag, ...parts) => { const body = join(...parts), n = body.length; return join(u8(tag, 0x80 | ((n >> 21) & 127), 0x80 | ((n >> 14) & 127), 0x80 | ((n >> 7) & 127), n & 127), body); };
function aac({ rate, channels, facts, bits }) {
  const decoder = descriptor(4, u8(0x40, 0x15, 0, 0, 0), u32(bits, bits), descriptor(5, facts));
  return box("mp4a", u8(0, 0, 0, 0, 0, 0), u16(1), u32(0, 0), u16(channels, 16, 0, 0), u32(rate * 65536), full("esds", 0, 0, descriptor(3, u16(1), u8(0), decoder, descriptor(6, u8(2)))));
}
/* facts: as in an Ogg file (OpusHead, little endian); dOps has the same in big endian, version 0 */
function opus({ rate, channels, facts, preskip }) {
  const gain = facts?.length >= 18 ? u8(facts[17], facts[16]) : u8(0, 0);
  return box("Opus", u8(0, 0, 0, 0, 0, 0), u16(1), u32(0, 0), u16(channels, 16, 0, 0), u32(48000 * 65536), box("dOps", u8(0, channels), u16(preskip), u32(rate), gain, u8(0)));
}
/* primaries, transfer, matrix, range: numbers of ISO/IEC 23091-2. 1 = BT.709 */
function avc({ width, height, facts, colour = [1, 1, 1, false] }) {
  return box("avc1", u8(0, 0, 0, 0, 0, 0), u16(1), u32(0, 0, 0, 0), u16(width, height), u32(0x480000, 0x480000, 0), u16(1), new Uint8Array(32), u16(24, 0xffff), box("avcC", facts),
    box("colr", text("nclx"), u16(...colour.slice(0, 3)), u8(colour[3] ? 128 : 0)), box("pasp", u32(1, 1)));
}
const ENTRY = { aac, opus, avc };

class Track {
  constructor(id, facts) { Object.assign(this, facts); this.id = id; this.sizes = []; this.steps = []; this.keys = []; this.chunks = []; this.counts = []; this.parts = []; this.open = 0; }
  get ticks() { return this.steps.reduce((n, x) => n + x, 0); }
  /** scale: of the whole film. skip: ticks at the beginning that are not to be heard (a sound coder needs a run-up). */
  moov(scale) {
    const { id, video, timescale } = this, skip = this.skip ?? 0, ticks = this.ticks, seconds = Math.min(ticks - skip, this.play ?? Infinity) / timescale, length = Math.round(seconds * scale);
    const chunkRuns = []; this.counts.forEach((n, i) => { if (!i || n !== this.counts[i - 1]) chunkRuns.push(i + 1, n, 1); });
    const steps = runs(this.steps);
    return box("trak",
      full("tkhd", 1, 3, u64(0, 0), u32(id, 0), u64(length), u32(0, 0), u16(0, 0, video ? 0 : 0x100, 0), MATRIX, u32((video ? this.width : 0) * 65536, (video ? this.height : 0) * 65536)),
      box("edts", full("elst", 1, 0, u32(1), u64(length, skip), u16(1, 0))),
      box("mdia", full("mdhd", 1, 0, u64(0, 0), u32(timescale), u64(ticks), u16(0x55c4, 0)),
        full("hdlr", 0, 0, u32(0), text(video ? "vide" : "soun"), u32(0, 0, 0), text(video ? "Video\0" : "Sound\0")),
        box("minf", video ? full("vmhd", 0, 1, u16(0, 0, 0, 0)) : full("smhd", 0, 0, u16(0, 0)), box("dinf", full("dref", 0, 0, u32(1), full("url ", 0, 1))),
          box("stbl", full("stsd", 0, 0, u32(1), ENTRY[this.codec](this)), full("stts", 0, 0, u32(steps.length / 2, ...steps)), this.keys.length && this.keys.length < this.sizes.length ? full("stss", 0, 0, u32(this.keys.length), numbers(this.keys)) : [],
            full("stsc", 0, 0, u32(chunkRuns.length / 3), numbers(chunkRuns)), full("stsz", 0, 0, u32(0, this.sizes.length), numbers(this.sizes)), full("co64", 0, 0, u32(this.chunks.length), u64(...this.chunks))))));
  }
}
const numbers = (list) => { const b = new Uint8Array(list.length * 4), d = new DataView(b.buffer); for (let i = 0; i < list.length; i++) d.setUint32(i * 4, list[i]); return b; };

/** How much room the list can take at most: pictures, pieces of sound and seconds that will come. */
export const roomFor = ({ pictures, sounds, seconds }) => 4096 + 4 * (pictures + sounds) + 48 * (Math.ceil(seconds) + 8) + 8 * Math.ceil(pictures / 10);

/**
 * write(position, bytes) puts bytes into the file and may be slow. begin(), then add(track, bytes, { key, ticks }) for every piece in the order
 * of time, `await flush()` whenever some megabytes are held, and end(). video and audio: { codec: "avc" | "aac" | "opus", timescale, facts (what the coder says about itself), ... }; facts,
 * colour and skip may still be filled in until end(): video and audio are open for that.
 */
export class Mp4Writer {
  constructor(write, { video, audio, room, title = "" }) {
    this.write = write; this.title = title; this.room = room;
    this.video = new Track(1, { ...video, video: true }); this.audio = audio ? new Track(2, { ...audio, video: false }) : null;
    this.top = box("ftyp", text("isom"), u32(0x200), text("isomiso2avc1mp41"));
    this.start = this.top.length + room; this.at = this.start + 16; this.parts = []; this.held = 0; this.size = 0;
  }
  async begin() { await this.write(0, join(this.top, u32(this.room), text("free"), new Uint8Array(this.room - 8), u32(1), text("mdat"), u64(16))); }
  /** Which one this belongs to: "video" or "audio". A second of each is collected and gets its place in the file in one piece. */
  add(which, bytes, { key = false, ticks }) {
    const track = this[which];
    track.sizes.push(bytes.length); track.steps.push(ticks); if (key) track.keys.push(track.sizes.length);
    track.parts.push(bytes); track.open += ticks;
    if (track.open >= track.timescale) this.#place(track);
  }
  #place(track) {
    if (!track.parts.length) return;
    track.chunks.push(this.at); track.counts.push(track.parts.length);
    for (const bytes of track.parts) { this.parts.push(bytes); this.held += bytes.length; this.at += bytes.length; }
    track.parts = []; track.open = 0;
  }
  async flush() {
    if (!this.held) return;
    const all = join(this.parts), at = this.at - all.length;
    this.parts = []; this.held = 0;
    await this.write(at, all);
  }
  /** The rest, the list and the length -> bytes of the file. */
  async end() {
    for (const track of [this.video, this.audio]) if (track) this.#place(track);
    await this.flush();
    const scale = 1000, tracks = [this.video, this.audio].filter((t) => t?.sizes.length), length = Math.max(...tracks.map((t) => Math.round((Math.min(t.ticks - (t.skip ?? 0), t.play ?? Infinity) / t.timescale) * scale)));
    const name = new TextEncoder().encode(this.title);
    const said = name.length ? box("udta", full("meta", 0, 0, full("hdlr", 0, 0, u32(0), text("mdirappl"), u32(0, 0), u8(0)), box("ilst", box("\u00a9nam", box("data", u32(1, 0), name))))) : [];
    const list = box("moov", full("mvhd", 1, 0, u64(0, 0), u32(scale), u64(length), u32(0x10000), u16(0x100, 0), u32(0, 0), MATRIX, new Uint8Array(24), u32(3)), tracks.map((t) => t.moov(scale)), said);
    const spare = this.room - list.length;
    if (spare === 0 || spare >= 8) await this.write(this.top.length, spare ? join(list, u32(spare), text("free")) : list);
    else { await this.write(this.at, list); }                /* more than was thought: it goes to the end, which is as valid */
    await this.write(this.start + 8, u64(this.at - this.start));
    this.size = spare === 0 || spare >= 8 ? this.at : this.at + list.length;
    return this.size;
  }
}
