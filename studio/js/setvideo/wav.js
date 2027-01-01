/*
 * ExtendRR Studio, set video: recordings without compression, read in pieces: WAV (also over 4 GB, RF64) and AIFF. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const name = (view, at) => String.fromCharCode(view.getUint8(at), view.getUint8(at + 1), view.getUint8(at + 2), view.getUint8(at + 3));
const BAD = (why) => new Error(`This recording cannot be read: ${why}.`);

/** An 80 bit number of AIFF, for sample rates. */
function extended(view, at) {
  const power = (view.getUint16(at) & 0x7fff) - 16383 - 31;
  return view.getUint32(at + 2) * 2 ** power + view.getUint32(at + 6) * 2 ** (power - 32);
}

/**
 * read(from, to) -> bytes (or a promise of them), size of the file -> { rate, channels, bits, float, big, block (bytes a frame), from, frames }.
 * null when it is neither WAV nor AIFF. A recording that was cut off (its length says 0, or more than there is) goes to the end of the file.
 */
export async function readHead(read, size) {
  const look = async (from, n) => { const b = await read(from, Math.min(size, from + n)); return new DataView(b.buffer, b.byteOffset, b.byteLength); };
  if (size < 44) return null;
  const top = await look(0, 12), kind = name(top, 0), form = name(top, 8), aiff = kind === "FORM" && (form === "AIFF" || form === "AIFC");
  if (!aiff && !(/^(RIFF|RF64|BW64)$/.test(kind) && form === "WAVE")) return null;
  const head = { big: aiff, float: false };
  let long = 0;
  for (let at = 12, n = 0; at + 8 <= size && n < 1000; n++) {
    const part = await look(at, 64), what = name(part, 0), has = part.byteLength;
    let length = part.getUint32(4, !aiff);
    if (what === "ds64" && has >= 24) long = Number(part.getBigUint64(16, true));
    if (what === "fmt " && has >= 24) {
      let code = part.getUint16(8, true);
      if (code === 0xfffe && has >= 34) code = part.getUint16(32, true);
      if (code !== 1 && code !== 3) throw BAD("the sound in it is compressed in a way this page does not know");
      Object.assign(head, { float: code === 3, channels: part.getUint16(10, true), rate: part.getUint32(12, true), bits: part.getUint16(22, true) });
    }
    if (what === "COMM" && has >= 26) {
      const code = form === "AIFC" && has >= 30 ? name(part, 26) : "NONE";
      if (!["NONE", "twos", "sowt", "fl32", "FL32"].includes(code)) throw BAD("the sound in it is compressed in a way this page does not know");
      Object.assign(head, { channels: part.getUint16(8), bits: part.getUint16(14), rate: Math.round(extended(part, 16)), big: code !== "sowt", float: /^fl32$/i.test(code) });
    }
    if (what === "data" || what === "SSND") {
      if (!head.rate) throw BAD("the part that says how it was recorded is missing");
      const skip = what === "SSND" ? 8 + (has >= 12 ? part.getUint32(8) : 0) : 0, from = at + 8 + skip;
      if (length === 0xffffffff && long) length = long;
      if (!length || length === 0xffffffff || from + length - skip > size) length = size - at - 8;
      head.block = head.channels * (head.bits >> 3); head.from = from; head.frames = Math.floor((length - skip) / head.block);
      if (![16, 24, 32].includes(head.bits) || head.channels < 1 || head.channels > 8 || (head.float && head.bits !== 32)) throw BAD(`${head.bits} bit with ${head.channels} channels`);
      if (head.frames < 1) throw BAD("there is no sound in it");
      return head;
    }
    at += 8 + length + (length & 1);
  }
  throw BAD("there is no sound in it");
}

/** The bytes of whole frames -> [left, right] as numbers from -1 to 1. One channel is on both sides, of more than two the first two count. */
export function toPlanes(bytes, { channels, bits, float, big, block }) {
  const n = Math.floor(bytes.length / block), view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength), sides = [new Float32Array(n), new Float32Array(n)];
  if (bits === 16 && !big && channels === 2 && !(bytes.byteOffset & 1)) {        /* what the player writes */
    const all = new Int16Array(bytes.buffer, bytes.byteOffset, n * 2), [l, r] = sides;
    for (let i = 0, k = 0; i < n; i++) { l[i] = all[k++] / 32768; r[i] = all[k++] / 32768; }
    return sides;
  }
  const step = bits >> 3;
  sides.forEach((to, side) => {
    const first = Math.min(side, channels - 1) * step;
    for (let i = 0, at = first; i < n; i++, at += block) {
      if (float) to[i] = view.getFloat32(at, !big);
      else if (bits === 16) to[i] = view.getInt16(at, !big) / 32768;
      else if (bits === 24) to[i] = (big ? (view.getInt16(at) << 8) | view.getUint8(at + 2) : (view.getInt16(at + 1, true) << 8) | view.getUint8(at)) / 8388608;
      else to[i] = view.getInt32(at, !big) / 2147483648;
    }
  });
  return sides;
}
