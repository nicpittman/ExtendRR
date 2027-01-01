/* Set video: the MP4 writer. A small reader of boxes takes the file apart again: every piece has to lie where the list says. */
import assert from "node:assert/strict";
import test from "node:test";
import { Mp4Writer, roomFor } from "../js/setvideo/mp4.js";

const INSIDE = new Set(["moov", "trak", "mdia", "minf", "stbl", "edts", "dinf", "udta"]);
/** bytes -> [{ name, from, body, inside }] */
export function boxes(b, from = 0, to = b.length) {
  const out = [], v = new DataView(b.buffer, b.byteOffset, b.byteLength);
  for (let at = from; at < to;) {
    let size = v.getUint32(at), head = 8; const name = String.fromCharCode(...b.subarray(at + 4, at + 8));
    if (size === 1) { size = Number(v.getBigUint64(at + 8)); head = 16; }
    assert.ok(size >= head && at + size <= to, `${name} at ${at} is as long as it says`);
    out.push({ name, from: at, size, body: b.subarray(at + head, at + size), inside: INSIDE.has(name) ? boxes(b, at + head, at + size) : [] });
    at += size;
  }
  return out;
}
const find = (list, ...path) => path.reduce((at, name) => at.inside.find((x) => x.name === name), { inside: list }), view = (b) => new DataView(b.buffer, b.byteOffset, b.byteLength);
const list32 = (b, from, n) => Array.from({ length: n }, (_, i) => view(b).getUint32(from + 4 * i));
/** A track -> where each piece lies: [{ at, size }] */
function pieces(track) {
  const at = (name) => find(track.inside, "mdia", "minf", "stbl", name).body, sizes = list32(at("stsz"), 12, view(at("stsz")).getUint32(8)), n = view(at("co64")).getUint32(4), out = [];
  const starts = Array.from({ length: n }, (_, i) => Number(view(at("co64")).getBigUint64(8 + 8 * i))), runs = list32(at("stsc"), 8, 3 * view(at("stsc")).getUint32(4));
  let k = 0;
  for (let c = 0; c < n; c++) { let many = 0; for (let r = 0; r < runs.length; r += 3) if (runs[r] <= c + 1) many = runs[r + 1]; let p = starts[c]; while (many--) { out.push({ at: p, size: sizes[k] }); p += sizes[k++]; } }
  assert.equal(k, sizes.length, "every piece is in a chunk");
  return out;
}

async function film({ seconds, room, late = false }) {
  let disk = new Uint8Array(0); const order = [];
  const write = async (at, bytes) => { order.push(at); if (at + bytes.length > disk.length) { const more = new Uint8Array(at + bytes.length); more.set(disk); disk = more; } disk.set(bytes, at); };
  const pictures = seconds * 30, sounds = Math.ceil((seconds * 44100) / 1024) + 1, facts = Uint8Array.of(1, 100, 0, 40, 255, 225, 0, 0, 1, 0, 0);
  const w = new Mp4Writer(write, { title: "DJ Nobody - Evening", room: room ?? roomFor({ pictures, sounds, seconds }), video: { codec: "avc", timescale: 30000, width: 1920, height: 1080, facts: late ? null : facts },
    audio: { codec: "aac", timescale: 44100, rate: 44100, channels: 2, bits: 256000, facts: Uint8Array.of(18, 16), play: seconds * 44100 } });
  const want = { video: [], audio: [] }, piece = (n, size, mark) => { const b = new Uint8Array(size).fill(mark); b[0] = n & 255; return b; };
  await w.begin();
  for (let n = 0, a = 0; n < pictures; n++) {
    const p = piece(n, 400 + ((n * 37) % 5000), 7); want.video.push(p); w.add("video", p, { key: n % 60 === 0, ticks: 1000 });
    while (a < sounds && a * 1024 < ((n + 1) * 44100) / 30 + 20000) { const s = piece(a++, 300 + (a % 50), 9); want.audio.push(s); w.add("audio", s, { ticks: 1024 }); }
    if (w.held > 1e6) await w.flush();
  }
  if (late) w.video.facts = facts;
  const size = await w.end(); assert.equal(size, disk.length);
  return { disk, want, order, pictures };
}

test("every picture and every piece of sound lies where the list says, and the list is at the front", async () => {
  for (const more of [{ seconds: 1 }, { seconds: 75, late: true }]) {
    const { disk, want, pictures } = await film(more), top = boxes(disk), [video, audio] = find(top, "moov").inside.filter((x) => x.name === "trak");
    assert.deepEqual(top.map((x) => x.name).filter((x) => x !== "free"), ["ftyp", "moov", "mdat"], "it can begin before all of it is there");
    for (const [track, list] of [[video, want.video], [audio, want.audio]]) { const got = pieces(track); assert.equal(got.length, list.length); got.forEach((g, i) => assert.ok(g.size === list[i].length && disk[g.at] === list[i][0] && disk[g.at + g.size - 1] === list[i].at(-1), `piece ${i}`)); }
    const stbl = (t, name) => find(t.inside, "mdia", "minf", "stbl", name)?.body;
    assert.deepEqual(list32(stbl(video, "stts"), 4, 3), [1, pictures, 1000]); if (more.seconds > 2) assert.deepEqual(list32(stbl(video, "stss"), 4, 4), [Math.ceil(pictures / 60), 1, 61, 121]);
    assert.equal(Number(view(find(top, "moov", "mvhd").body).getBigUint64(24)), more.seconds * 1000, "as long as the set, not as the last piece of sound");
    assert.ok(Buffer.from(disk).includes("avcC") && Buffer.from(disk).includes("DJ Nobody - Evening"));
  }
});

test("when the list needs more room than was kept it goes to the end", async () => {
  const { disk } = await film({ seconds: 10, room: 600 }); assert.deepEqual(boxes(disk).map((x) => x.name), ["ftyp", "free", "mdat", "moov"]);
});

test("an hour has room enough, and the list of it is small", async () => {
  assert.ok(roomFor({ pictures: 4 * 3600 * 30, sounds: 4 * 3600 * 44, seconds: 4 * 3600 }) < 6e6);
});
