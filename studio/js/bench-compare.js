// bench-compare.js -- ExtendRR: the numbers of the player's own tests, side by side for several players. Only reads logs.
// Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
// Each row: its group, its name, its unit, where it stands in the log, which one counts if there are several, and the test that writes it.
const mid = (v) => { const s = [...v].sort((a, b) => a - b), n = s.length >> 1; return s.length % 2 ? s[n] : (s[n - 1] + s[n]) / 2; };
const most = (v) => Math.max(...v), least = (v) => Math.min(...v);
const HARD = "Hardware check", ALL = "Full check", PROF = "Performance profile";
const step = (name, what) => new RegExp(`GFXTEST_STEP .*name="${name}".* ${what}=(\\d+)`);
const ROWS = [
  ["Machine", "Chip revision", "", /(?:GFXTEST_CHIP|FINGERPRINT processor) revision="(\w+)"/, null, HARD],
  ["Machine", "Firmware", "", /IA_SYSTEM release (\S+)|FINGERPRINT firmware release="([^" ]+)/, null, HARD],
  ["Machine", "Clock, highest", "MHz", /PROFILE_CLOCK .*high=(\d+)/, most, PROF],
  ["Machine", "Heat, highest seen", "C", /FINGERPRINT heat when="[^"]*" c=(\d+)/, most, "Quick check"],
  ["Machine", "Kernel, a code", "", /FINGERPRINT firmware .*kernel_code=([0-9a-f]+)/, null, "Quick check"],
  ["Machine", "Graphics driver", "", /FINGERPRINT graphics driver.* version=(\S+)/, null, "Quick check"],
  ["Memory", "Copying", "MB/s", /PROFILE_COPY what=copy mb_s=(\d+)/, mid, PROF],
  ["Memory", "Clearing", "MB/s", /PROFILE_COPY what=clear mb_s=(\d+)/, mid, PROF],
  ["Memory", "One read, first cache", "ns", /PROFILE_MEMORY kb=16 read_ns=([\d.]+)/, mid, PROF],
  ["Memory", "One read, second cache", "ns", /PROFILE_MEMORY kb=128 read_ns=([\d.]+)/, mid, PROF],
  ["Memory", "One read, memory", "ns", /PROFILE_MEMORY kb=4096 read_ns=([\d.]+)/, mid, PROF],
  ["Memory", "Free, least seen", "MB", /IA_MEMORY total=\d+ free=(\d+)/, (v) => least(v) / 1024, HARD],
  ["Sticks", "USB 1 (the stick counts)", "MB/s", /PROFILE_STICK usb=1 mb_s=([\d.]+)|FULLCHECK_STICK usb1 ([\d.]+)/, mid, "Quick check"],
  ["Sticks", "USB 2 (the stick counts)", "MB/s", /PROFILE_STICK usb=2 mb_s=([\d.]+)|FULLCHECK_STICK usb2 ([\d.]+)/, mid, "Quick check"],
  ["Screen", "Frames a second", "", /Screen speed: .*?([\d.]+) frames per second/, mid, "Quick check"],
  ["Sound", "One block, mean", "us", /PROFILE_SOUND nr=1 .*mean_us=(\d+)/, mid, PROF],
  ["Sound", "One block, longest", "us", /PROFILE_SOUND nr=1 .*longest_us=(\d+)/, most, PROF],
  ["Sound", "Longest time between two", "us", /PROFILE_SOUND nr=1 .*gap_us=(\d+)/, most, PROF],
  ["Player alone", "Core 0 busy", "%", /PROFILE_STEP nr=1 .*busy0=([\d.]+)/, mid, PROF],
  ["Player alone", "Core 1 busy", "%", /PROFILE_STEP nr=1 .*busy1=([\d.]+)/, mid, PROF],
  ["Before and after", "Stock screen, savings off: core 0", "%", /PROFILE_STEP .*name="THE PLAYER ALONE, OUR SAVINGS OFF" .*busy0=([\d.]+)/, mid, PROF],
  ["Before and after", "Stock screen, savings on: core 0", "%", /PROFILE_STEP .*name="THE PLAYER ALONE" .*busy0=([\d.]+)/, mid, PROF],
  ["Before and after", "Stock screen, savings off: core 1", "%", /PROFILE_STEP .*name="THE PLAYER ALONE, OUR SAVINGS OFF" .*busy1=([\d.]+)/, mid, PROF],
  ["Before and after", "Stock screen, savings on: core 1", "%", /PROFILE_STEP .*name="THE PLAYER ALONE" .*busy1=([\d.]+)/, mid, PROF],
  ["Before and after", "CDJ View, stock screen drawn under it: core 0", "%", /PROFILE_STEP .*name="CDJ VIEW, PLAYER'S SCREEN DRAWS ON" .*busy0=([\d.]+)/, mid, PROF],
  ["Before and after", "CDJ View, stock screen at rest: core 0", "%", /PROFILE_STEP .*name="CDJ VIEW, PLAYER'S SCREEN RESTS" .*busy0=([\d.]+)/, mid, PROF],
  ["Headroom", "Core 0 left, busiest second", "%", /HEADROOM_RESULT .*cpu0 (\d+) %/, least, ALL],
  ["Headroom", "Core 1 left, busiest second", "%", /HEADROOM_RESULT .*cpu1 (\d+) %/, least, ALL],
  ["Graphics chip", "Copy a picture, chip", "us", step("Copy, one by one", "chip_us"), mid, HARD],
  ["Graphics chip", "Copy a picture, processor", "us", step("Copy, one by one", "processor_us"), mid, HARD],
  ["Graphics chip", "Fill, chip", "us", step("Fill", "chip_us"), mid, HARD],
  ["Graphics chip", "Twice as large, chip", "us", step("Twice as large", "chip_us"), mid, HARD],
  ["Live stems", "Processor to spare, cache", "M sums/s", /STEMS_SPEED songs=\d+ near=(\d+)/, mid, HARD],
  ["Live stems", "Processor to spare, memory", "M sums/s", /STEMS_SPEED songs=\d+ near=\d+ far=(\d+)/, mid, HARD],
  ["Live stems", "3D chip", "M sums/s", /CHIP_SUM speed .*million_s=(\d+)/, most, "Chip arithmetic"],
  ["Kernel", "Empty system call", "ns", /PROFILE_PIECE name="empty system call" least_ns=[\d.]+ mean_ns=([\d.]+)/, mid, PROF],
  ["Kernel", "Signals with a wrong register", "", /STORAGE_KERNEL rounds .*registers wrong (\d+)/, most, "at every start of a private test stick"],
  ["Kernel", "Main thread, longest without a wait", "ms", /IA_MAIN scene=.*longest without a wait (\d+) ms/, most, HARD],
];
export const benchRead = (text) => {
  const lines = text.split("\n"), code = (text.match(/FINGERPRINT player=(~[0-9a-f]{6})/) || [])[1] || "";
  return { code, values: ROWS.map(([, , , where, take]) => {
    const all = [];
    for (const line of lines) { const m = line.match(where); if (m) all.push(m.slice(1).find((x) => x !== undefined)); }
    return !all.length ? null : take ? take(all.map(Number)) : all[all.length - 1];
  }) };
};
const shown = (v) => v === null ? "-" : typeof v === "string" ? v : v >= 100 ? String(Math.round(v)) : String(Math.round(v * 10) / 10);
// players: [{ name, text }] -> { heads, rows: [{ group, name, unit, values, apart }], missing: [test] }. apart: how far the largest is over the smallest, in %
export const benchCompare = (players) => {
  const read = players.map((p) => benchRead(p.text)), missing = new Set();
  const rows = ROWS.map(([group, name, unit, , , test], i) => {
    const v = read.map((r) => r.values[i]), n = v.filter((x) => typeof x === "number");
    if (v.some((x) => x === null) && !["Heat, highest seen", "Graphics driver"].includes(name)) missing.add(test);
    return { group, name, unit, values: v.map(shown), apart: n.length > 1 && least(n) > 0 ? Math.round((most(n) / least(n) - 1) * 100) : null };
  });
  return { heads: players.map((p, i) => read[i].code || p.name), rows, missing: [...missing] };
};
export const benchTable = ({ heads, rows, missing }) => {
  const all = [["", "", ...heads, heads.length > 1 ? "apart" : ""], ...rows.map((r) => [r.name, r.unit, ...r.values, r.apart === null ? "" : `${r.apart} %`])];
  const wide = all[0].map((_, i) => most(all.map((r) => r[i].length))), out = []; let group = "";
  const line = (r) => r.map((c, i) => i < 2 ? c.padEnd(wide[i]) : c.padStart(wide[i])).join("  ").trimEnd();
  out.push(line(all[0]));
  rows.forEach((r, i) => { if (r.group !== group) { group = r.group; out.push("", group.toUpperCase()); } out.push(line(all[i + 1])); });
  if (missing.length) out.push("", `- = not in that log. Run on the player: ${missing.join(", ")}.`);
  return out.join("\n");
};
