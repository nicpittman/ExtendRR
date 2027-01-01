/* Small stored ZIP writer for local stem downloads. No compression: the audio
 * is already FLAC or raw WAV, and avoiding a second full copy keeps memory down. */
const encoder = new TextEncoder();
const CRC = (() => {
  const table = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    table[n] = c >>> 0;
  }
  return table;
})();

export function crc32(bytes) {
  let c = 0xffffffff;
  for (const b of bytes) c = CRC[(c ^ b) & 255] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

function u16(n) { return new Uint8Array([n & 255, (n >>> 8) & 255]); }
function u32(n) {
  return new Uint8Array([n & 255, (n >>> 8) & 255, (n >>> 16) & 255, (n >>> 24) & 255]);
}
function join(parts) {
  const out = new Uint8Array(parts.reduce((n, part) => n + part.length, 0));
  let at = 0;
  for (const part of parts) { out.set(part, at); at += part.length; }
  return out;
}

/** entries: [{ path, bytes }]. Returns one application/zip Blob. */
export function zipEntries(entries) {
  if (!Array.isArray(entries) || !entries.length) throw new Error("No files to put in the ZIP.");
  const body = [], central = [];
  let offset = 0;
  const date = 0x21; // 1980-01-01, the earliest ZIP date
  for (const entry of entries) {
    const name = encoder.encode(entry.path);
    const data = entry.bytes;
    if (!name.length || name.length > 0xffff) throw new Error("A ZIP file name is empty or too long.");
    if (data.length > 0xffffffff || offset > 0xffffffff) throw new Error("This ZIP is too large.");
    const crc = crc32(data);
    const local = join([
      u32(0x04034b50), u16(20), u16(0x0800), u16(0), u16(0), u16(date),
      u32(crc), u32(data.length), u32(data.length), u16(name.length), u16(0),
    ]);
    body.push(local, name, data);
    central.push(join([
      u32(0x02014b50), u16(20), u16(20), u16(0x0800), u16(0), u16(0), u16(date),
      u32(crc), u32(data.length), u32(data.length), u16(name.length), u16(0), u16(0),
      u16(0), u16(0), u32(0), u32(offset), name,
    ]));
    offset += local.length + name.length + data.length;
  }
  const directory = join(central);
  if (entries.length > 0xffff) throw new Error("This ZIP has too many files.");
  if (offset > 0xffffffff || directory.length > 0xffffffff) throw new Error("This ZIP is too large.");
  const end = join([
    u32(0x06054b50), u16(0), u16(0), u16(entries.length), u16(entries.length),
    u32(directory.length), u32(offset), u16(0),
  ]);
  return new Blob([...body, directory, end], { type: "application/zip" });
}