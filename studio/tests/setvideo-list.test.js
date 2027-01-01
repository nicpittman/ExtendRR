/* Set video: set lists in every form the page takes, songs without times, and what stands on the picture when. All names are made up. */
import assert from "node:assert/strict";
import test from "node:test";
import { clock, description, lay, planAt, share, songAt } from "../js/setvideo/plan.js";
import { readList, recordingsInLog, seconds, splitName, spread, textOf } from "../js/setvideo/setlist-text.js";

const short = ({ songs }) => songs.map((s) => [s.t, s.artist, s.title]);
const WANT = [[0, "Nobody", "First Light"], [275, "Some One", "Long - Way"], [3723, "", "No Artist"]];

test("lines with a time, as people write them", () => {
  for (const text of ["00:00 Nobody - First Light\n04:35 Some One - Long - Way\n1:02:03 No Artist", "[00:00] Nobody - First Light\r\n[04:35] Some One – Long - Way\r\n[1:02:03] No Artist\r\n", "1. 0:00 Nobody - First Light\n2. 4:35 Some One - Long - Way\n3. 62:03 No Artist",
    "01. Nobody - First Light 00:00\n02. Some One - Long - Way (4:35)\n03. No Artist [1:02:03]", "00:00 - 04:35 Nobody - First Light\n04:35 - 1:02:03 Some One - Long - Way\n1:02:03 No Artist", "00:00 | Nobody - First Light\n04:35 | Some One — Long - Way\n1:02:03 | No Artist"])
    assert.deepEqual(short(readList(text)), WANT, text);
  const some = readList("My set\n\n00:00 Nobody - First Light\nw/ Other - Beside\n04:35 Some One - Long - Way");
  assert.equal(some.songs.length, 2); assert.equal(some.left, 2, "lines without a time are counted");
  assert.deepEqual(short(readList("5:00 A - B\n1:00 C - D")).map((s) => s[0]), [60, 300], "in the order of time");
  assert.equal(readList("0:00 99 Balloons - 7 Seconds").songs[0].artist, "99 Balloons");
});

test("what the mod writes beside a recording, and its log", () => {
  const file = "REC001.WAV, 1:10:00, 2 tracks\n\n0:00 Nobody - First Light [125.5 BPM, 9A]\n4:35 Some One - Long Way (Edit) [124 BPM]\n";
  assert.deepEqual(readList(file).songs, [{ t: 0, artist: "Nobody", title: "First Light", bpm: 125.5, key: "9A" }, { t: 275, artist: "Some One", title: "Long Way (Edit)", bpm: 124, key: "" }]);
  const at = (t, line) => `${t} tid=4 ${line}`, log = [at(10, "extendrr v0 loaded pid=1"), at(20, "SETLIST recording REC001.WAV"), at(900, "SETLIST 0:00 A - One [120 BPM]"), at(901, "SETLIST end of /media/usb2/REC001.WAV: 1 tracks"),
    at(1000, "SETLIST recording (name not known)"), at(1010, "SETLIST recording REC002.WAV"), at(2000, "SETLIST 0:00 B - Two"), at(2001, "SETLIST 3:00 C - Three"), at(2002, "SETLIST end of REC002.WAV: 2 tracks")].join("\n");
  assert.deepEqual(recordingsInLog(log).map((r) => [r.file, r.songs.length]), [["REC001.WAV", 1], ["REC002.WAV", 2]]);
  assert.equal(readList(log, "rec001.wav").songs[0].title, "One", "the recording with this name"); assert.equal(readList(log, "other.wav").songs[0].title, "Two", "else the last one");
  assert.throws(() => readList(at(10, "extendrr v0 loaded pid=1")), /session file/);
});

test("cue sheet", () => {
  const cue = 'PERFORMER "DJ Nobody"\nTITLE "One evening"\nFILE "x.wav" WAVE\n  TRACK 01 AUDIO\n    TITLE "First Light"\n    PERFORMER "Nobody"\n    INDEX 01 00:00:00\n  TRACK 02 AUDIO\n    TITLE "Way"\n    PERFORMER "Some One"\n    INDEX 00 04:30:00\n    INDEX 01 04:35:37\n';
  const list = readList(cue);
  assert.deepEqual([list.name, list.dj], ["One evening", "DJ Nobody"]); assert.deepEqual(short(list).map((s) => [Math.round(s[0]), s[2]]), [[0, "First Light"], [275, "Way"]]);
});

test("tables: rekordbox in UTF-16, Serato with the time of day, a CSV with quotes", () => {
  const table = "#\tArtwork\tTrack Title\tArtist\tBPM\tTime\tKey\r\n1\t\tFirst Light\tNobody\t125.00\t05:00\t9A\r\n2\t\tWay\tSome One\t126.50\t10:00\tF#m\r\n", bytes = new Uint8Array(2 + table.length * 2);
  bytes.set([0xff, 0xfe]); [...table].forEach((c, i) => { bytes[2 + 2 * i] = c.charCodeAt(0); });
  const { songs } = readList(textOf(bytes));
  assert.deepEqual(songs.map((s) => [s.t, s.title, s.bpm, s.key, s.length]), [[null, "First Light", 125, "9A", 300], [null, "Way", 126.5, "F#m", 600]]);
  assert.deepEqual(spread(songs, 1800).map((s) => [s.t, s.guessed]), [[0, true], [600, true]], "longer songs get more of the recording");
  assert.deepEqual(short(readList('name,artist,start time\n"First, Light",Nobody,22:00:10\nWay,"Some ""One""",22:05:10')), [[0, "Nobody", "First, Light"], [300, 'Some "One"', "Way"]]);
});

test("plain lines get times between those that have one; nonsense is refused in words", () => {
  const list = readList("1. A - One\n2. B - Two\nC - Three");
  assert.deepEqual(short(list), [[null, "A", "One"], [null, "B", "Two"], [null, "C", "Three"]]);
  assert.deepEqual(spread(list.songs, 90).map((s) => s.t), [0, 30, 60]); assert.equal(list.songs[0].t, null, "the list itself stays");
  assert.deepEqual(spread([{ t: 0 }, { t: null }, { t: 100 }, { t: null }], 200).map((s) => s.t), [0, 50, 100, 150]);
  assert.throws(() => readList("  \n "), /No songs/); assert.throws(() => readList("a - b\n".repeat(501)), /500/);
  assert.equal(seconds("1:02:03"), 3723); assert.equal(seconds("99:59.5"), 5999.5); assert.equal(seconds("4:75"), null); assert.equal(seconds("x"), null);
  assert.deepEqual(splitName("Nobody - Title [Label]"), { artist: "Nobody", title: "Title [Label]", bpm: 0, key: "" });
});

const song = (t, title, more = {}) => ({ t, title, artist: "Nobody", bpm: 0, key: "", ...more });
test("where songs stand in the recording, and what is on the picture", () => {
  const songs = [song(-400, "Before"), song(100, "One"), song(400, "Two", { over: 430 }), song(900, "Late")], placed = lay(songs, [{ from: 400, to: 460 }], 100, 700);
  assert.deepEqual(placed.songs.map((s) => [s.title, s.at, s.over]), [["One", 0, 0], ["Two", 300, 330]], "what is over before the recording, or begins after it, is not in the film");
  assert.deepEqual(placed.mixes, [{ from: 300, to: 360 }]);
  const film = { ...placed, length: 700, name: "Evening", dj: "DJ Nobody", lines: null, offset: 100 };
  assert.deepEqual([songAt(film.songs, 0), songAt(film.songs, 329), songAt(film.songs, 330)], [0, 0, 1]);
  assert.equal(planAt(film, 0).first, 1); assert.equal(planAt(film, 100).first, 0); assert.equal(planAt(film, 100).last, 0); assert.equal(planAt(film, 699).last, 1);
  assert.equal(planAt(film, 250).next, null); const mix = planAt(film, 320); assert.equal(mix.next.title, "Two"); assert.equal(mix.nextCome, 1); assert.equal(mix.song.title, "One");
  assert.equal(planAt(film, 330).nextCome, 0, "the next song has become the song"); assert.equal(planAt(film, 340).song.title, "Two"); assert.equal(planAt(film, 340).come, 1);
  for (const t of [0, 100, 299, 315, 330, 345, 500]) assert.ok(Math.abs(share(film, 0, t) + share(film, 1, t) - 1) < 1e-9, `both songs together are one at ${t}`);
  assert.equal(planAt({ ...film, songs: [] }, 50).song, null, "a set without a list");
});

test("the text for the description", () => {
  const film = { name: "Evening", dj: "DJ Nobody", length: 3700, songs: [{ at: 2, title: "One", artist: "A" }, { at: 300.9, title: "Two", artist: "" }, { at: 305, title: "Three", artist: "C" }, { at: 3601, title: "Four", artist: "D" }] };
  assert.equal(description(film), "Evening, mixed by DJ Nobody\n\n0:00:00 A - One\n0:05:00 Two / C - Three\n1:00:01 D - Four");
  assert.equal(description({ ...film, name: "", dj: "", length: 500, songs: film.songs.slice(0, 2) }), "00:00 A - One\n05:00 Two"); assert.equal(clock(61), "01:01");
});
