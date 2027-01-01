/* MENU > More > Profiles on the simulator, in both sizes of the menu: what a push changes, the second push while a deck plays, STOCK and
 * the way out of it, Lock settings, the DJ's own profiles and the way back. The rules one by one: source/tests/host_setups_test.c. In
 * Studio the files are kept in memory.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, KEY, logged as allLogged, menuRow, openMenu, press, turn, withShift, SHIPPED } from "./fixtures/sim.mjs";

const shifted = (e, key) => withShift(e, () => press(e, key));
const logged = (e, from) => allLogged(e).filter((line) => line.startsWith(from));
const push = (e) => { press(e, KEY.KNOB); e.step(200); };
const apply = (e) => {
  push(e);
  if (e.menu.texts().some(({ text }) => text.includes("PUSH again to apply"))) push(e);
};
const row = (e) => logged(e, "MENU_ROW Profiles|").at(-1)?.split("|")[1];
const at = (e, name) => { for (let i = 0; i < 20; i += 1) turn(e, -1); for (let i = 0; i < 20 && row(e) !== name; i += 1) turn(e, 1); assert.equal(row(e), name); };
const last = (e) => logged(e, "PROFILE ").at(-1) ?? "";
const settings = (e) => logged(e, "SETTING ").length;
const open = async (size, more = "") => {
  const e = await boot(`menu_size = ${size}\nmenu_rows = on\n${more}`); e.step(600);
  for (const deck of e.decks) deck.playing = false;
  e.step(200);
  if (/screen_keys = extendrr/.test(more)) { press(e, KEY.MENU); e.step(100); } else openMenu(e);
  assert.ok(menuRow(e, "Profiles", "more")); push(e); assert.equal(e.snapshot().menu.page, "profiles"); return e;
};
const page = (e) => { const { overlay } = e.screenState(); return Buffer.from(overlay.pixels.buffer, overlay.pixels.byteOffset, overlay.pixels.byteLength).toString("base64"); };

for (const size of ["full screen", "small"]) {
  test(`${size}: Song rescue and warnings need confirmation with both decks stopped`, async () => {
    const e = await open(size, "keep_songs = on\nwarnings = on\nwarn_next = on\nwarn_room = on\nwarn_red = on\nwarn_stick = on\nwarn_busy = on\n");
    e.step(2500);
    for (const label of ["Keep songs", "Other deck empty", "Recording time", "Master in the red", "Slow stick", "Player busy"]) {
      assert.ok(menuRow(e, label), label);
      push(e);
    }
    assert.ok(menuRow(e, "Profiles")); push(e);
    at(e, "Save current settings"); push(e);
    at(e, "DEFAULT"); push(e); push(e);
    at(e, "MY OWN");
    const preview = () => e.menu.texts().map(({ text }) => text).join(" ");
    assert.match(preview(), /Song rescue OFF, 5 warnings OFF/);
    const before = settings(e);
    push(e); assert.equal(settings(e), before);
    press(e, KEY.BACK); e.step(100); assert.equal(settings(e), before);
    push(e); push(e); assert.ok(settings(e) > before);
    assert.ok(logged(e, "SETTING keep_songs = off").length >= 2);
    at(e, "Undo last profile"); assert.match(preview(), /Song rescue ON, 5 warnings ON/);
  });

  test(`${size}: one push sets a profile, and one push takes it back`, async () => {
    const e = await open(size, "warnings = on\nwarn_next = on\nwarn_red = on\n"), none = settings(e);
    at(e, "CLUB"); at(e, "DEFAULT"); push(e); at(e, "MINIMAL"); e.step(3000); assert.equal(settings(e), none, "to look at them changes nothing, and DEFAULT is set at the start");
    const before = page(e); push(e); assert.match(last(e), /^PROFILE MINIMAL set: [1-9]\d* settings changed, 0 could not be$/); assert.notEqual(page(e), before, "the page shows it");
    const changed = settings(e) - none; push(e); assert.equal(settings(e), none + changed, "a second push: nothing is left to change");
    at(e, "Undo last profile"); push(e); assert.equal(last(e), `PROFILE MINIMAL taken back: ${changed} settings as before, 0 could not be`);
    push(e); assert.equal(settings(e), none + 2 * changed);
    press(e, KEY.BACK); e.step(100); assert.equal(e.snapshot().menu.page, "help");
  });

  test(`${size}: while a deck plays the first push only asks`, async () => {
    const e = await open(size), none = settings(e);
    e.decks[0].playing = true; e.step(400);
    at(e, "MINIMAL"); push(e); assert.equal(settings(e), none);
    press(e, KEY.BACK); e.step(100); assert.equal(e.snapshot().menu.page, "profiles", "BACK: no"); assert.equal(settings(e), none);
    push(e); turn(e, 1); turn(e, -1); push(e); assert.equal(settings(e), none, "the knob was turned: asked again");
    e.step(5000); assert.equal(settings(e), none, "waiting is not a push"); push(e); assert.match(last(e), /^PROFILE MINIMAL set/); assert.ok(e.decks[0].playing, "it plays on");
  });

  test(`${size}: STOCK gives the stock screens and keys, and SHIFT + MENU and DEFAULT bring everything back`, async () => {
    const e = await open(size, "view = cdj view\nscreen_keys = extendrr\nshift_help = on\nwarnings = on\nwarn_red = on\nsample_pad = on\n"), before = logged(e, "SETTING ").length;
    at(e, "STOCK"); apply(e); assert.match(last(e), /^PROFILE STOCK set: [1-9]\d* settings changed, 0 could not be$/);
    for (const line of ["view = player", "screen_keys = stock", "shift_help = off", "warnings = off", "sample_pad = off"]) assert.ok(logged(e, `SETTING ${line}`).length, line);
    assert.ok(!logged(e, "SETTING club_lock").length, "nothing is locked");
    press(e, KEY.BACK); press(e, KEY.BACK); e.step(300); for (let i = 0; i < 3 && e.snapshot().menu.open; i += 1) { shifted(e, KEY.BACK); e.step(300); }
    assert.ok(!e.snapshot().menu.open, "the menu is closed"); const set = settings(e); e.step(4000); assert.equal(settings(e), set, "it stays like that");
    press(e, KEY.MENU); e.step(500); assert.ok(!e.snapshot().menu.open, "MENU alone is the stock key now");
    shifted(e, KEY.MENU); e.step(500); assert.ok(e.snapshot().menu.open, "SHIFT + MENU opens this menu");
    if (e.snapshot().menu.page !== "profiles") { assert.ok(menuRow(e, "Profiles", "more")); push(e); }
    at(e, "DEFAULT"); apply(e); assert.match(last(e), /^PROFILE DEFAULT set: [1-9]\d* settings changed, 0 could not be$/);
    e.step(1500); const home = settings(e); push(e); assert.equal(settings(e), home, "everything is as at the start"); assert.ok(logged(e, "SETTING view = cdj view").length && logged(e, "SETTING screen_keys = extendrr").length); assert.ok(before < home);
  });

  test(`${size}: with ExtendRR.txt as delivered, STOCK and back by DEFAULT or by the last row leaves nothing behind`, async () => {
    const e = await boot("", { config: `${SHIPPED.replace("menu_size = full screen", `menu_size = ${size}`)}\nmenu_rows = on\n` }); for (const deck of e.decks) deck.playing = false; e.step(3500);
    const page = () => { for (let i = 0; i < 2 && !e.snapshot().menu.open; i += 1) { if (i) shifted(e, KEY.MENU); else press(e, KEY.MENU); e.step(300); } if (e.snapshot().menu.page !== "profiles") { assert.ok(menuRow(e, "Profiles", "more")); push(e); } };
    page(); at(e, "Save as new profile"); push(e); at(e, "BAR"); push(e); assert.equal(row(e), "BAR");
    const same = (how) => { e.step(1500); at(e, "BAR"); const n = settings(e), sets = logged(e, "PROFILE ").length; push(e); assert.deepEqual([settings(e), logged(e, "PROFILE ").length], [n, sets], how); };
    same("as saved");
    at(e, "STOCK"); apply(e); assert.match(last(e), /^PROFILE STOCK set: [1-9]\d* settings changed, 0 could not be$/); e.step(1500); at(e, "Undo last profile"); apply(e); assert.match(last(e), /^PROFILE STOCK taken back: .* 0 could not be$/); same("after the last row");
    at(e, "STOCK"); apply(e); e.step(1500); assert.ok(!logged(e, "PROFILE STOCK:").length, "nothing had to be set later"); at(e, "DEFAULT"); apply(e); assert.match(last(e), /^PROFILE DEFAULT set: [1-9]\d* settings changed, 0 could not be$/); same("after DEFAULT");
  });

  test(`${size}: CLUB locks the settings, and the last row unlocks them again`, async () => {
    const e = await open(size); at(e, "CLUB"); apply(e); assert.match(last(e), /^PROFILE CLUB set/); assert.equal(logged(e, "SETTING ").at(-1).split(" (")[0], "SETTING club_lock = locked");
    const set = settings(e);
    for (const name of ["STOCK", "MINIMAL", "MY OWN", "Save current settings", "Save as new profile", "Edit a profile"]) { at(e, name); push(e); push(e); assert.equal(row(e), name); }
    assert.equal(settings(e), set); assert.ok(!logged(e, "PROFILE saves").length); assert.ok(logged(e, "MENU_LOCKED Profiles").length);
    at(e, "Undo last profile"); push(e); assert.equal(settings(e), set, "locked: it asks first"); push(e); assert.match(last(e), /^PROFILE CLUB taken back: .* 0 could not be$/);
    at(e, "CLUB"); apply(e); const locked = settings(e); at(e, "DEFAULT"); push(e); assert.equal(settings(e), locked, "DEFAULT asks as well"); push(e);
    assert.match(last(e), /^PROFILE DEFAULT set: [1-9]\d* settings changed, 0 could not be$/); assert.ok(logged(e, "SETTING club_lock").at(-1).startsWith("SETTING club_lock = open")); const home = settings(e); push(e); assert.equal(settings(e), home, "it is set: nothing left to change");
  });

  test(`${size}: MY OWN is what is set now, and saving over another one asks`, async () => {
    const e = await open(size, "cdjview_zoom = 4 bars\n");
    at(e, "MY OWN"); push(e); assert.equal(last(e), "", "there is none yet");
    at(e, "Save current settings"); push(e); assert.match(last(e), /^PROFILE saved/); const saved = logged(e, "PROFILE saved").length;
    at(e, "MINIMAL"); apply(e); at(e, "Save current settings"); push(e); assert.equal(logged(e, "PROFILE saved").length, saved, "asked first");
    at(e, "MY OWN"); apply(e); assert.match(last(e), /^PROFILE OF YOUR OWN set: [1-9]\d* settings changed, 0 could not be$/);
    press(e, KEY.BACK); e.step(100); push(e); e.step(200); at(e, "MY OWN"); const set = settings(e); push(e); assert.equal(settings(e), set, "read again: it is set like this already");
    at(e, "Undo last profile"); apply(e); at(e, "Save current settings"); push(e); push(e); assert.equal(logged(e, "PROFILE saved").length, saved + 1);
  });

  test(`${size}: several of one's own: saved under a name, set, saved over, renamed, deleted`, async () => {
    const e = await open(size, "cdjview_zoom = 4 bars\n"), count = (line) => logged(e, line).length;
    at(e, "Edit a profile"); push(e); assert.equal(row(e), "Edit a profile", "there is none yet");
    at(e, "Save as new profile"); push(e); assert.equal(row(e), "Write a name"); at(e, "BAR"); push(e); assert.equal(count("PROFILE saved"), 1); assert.equal(row(e), "BAR", "the cursor is on it");
    at(e, "MINIMAL"); apply(e); at(e, "Save as new profile"); push(e); at(e, "RADIO"); push(e); assert.equal(row(e), "RADIO"); assert.equal(count("PROFILE saved"), 2);
    at(e, "BAR"); apply(e); assert.match(last(e), /^PROFILE OF YOUR OWN set: [1-9]\d* settings changed, 0 could not be$/);
    press(e, KEY.BACK); e.step(100); push(e); e.step(200); at(e, "BAR"); const set = settings(e); push(e); assert.equal(settings(e), set, "read again: it is set like this already");
    at(e, "Edit a profile"); push(e); turn(e, -1); turn(e, -1); assert.equal(row(e), "BAR", "only the saved ones"); at(e, "RADIO"); push(e); assert.equal(row(e), "Overwrite"); push(e); assert.equal(count("PROFILE saved over"), 0, "asked first"); push(e); assert.equal(count("PROFILE saved over"), 1); assert.equal(row(e), "RADIO");
    at(e, "Edit a profile"); push(e); at(e, "RADIO"); push(e); at(e, "Rename"); push(e); at(e, "FESTIVAL"); push(e); assert.equal(count("PROFILE renamed"), 0, "asked first"); push(e); assert.equal(count("PROFILE renamed"), 1); assert.equal(row(e), "FESTIVAL");
    at(e, "Edit a profile"); push(e); at(e, "FESTIVAL"); push(e); at(e, "Delete"); push(e); press(e, KEY.BACK); e.step(100); assert.equal(row(e), "Delete", "BACK: no"); assert.equal(count("PROFILE deleted"), 0);
    push(e); push(e); assert.equal(count("PROFILE deleted"), 1); at(e, "BAR"); for (let i = 0; i < 20; i += 1) { turn(e, -1); assert.notEqual(row(e), "FESTIVAL"); }
  });

  test(`${size}: the EQ comes back whole: OWN with its borders on deck 1, another style on deck 2; DEFAULT is as at power on`, async () => {
    const e = await open(size, "mixer = on\neqcurve2 = sub\n"), label = () => e.snapshot().menu.label, says = (words) => assert.ok(e.menu.texts().map((t) => t.text).join(" ").includes(words), words);
    const value = () => { assert.ok(menuRow(e, "EQ style")); e.step(300); return e.snapshot().menu.value; };
    const style = (name) => { for (let i = 0; i < 6; i += 1) turn(e, -1); for (let i = 0; i < 6 && label() !== name; i += 1) turn(e, 1); push(e); e.step(2500); assert.equal(label(), `${name} ON`); };
    const profile = (name) => { assert.ok(menuRow(e, "Profiles")); push(e); at(e, name); push(e); e.step(2500); };
    const sound = () => logged(e, "MIX_EQ_BUILT CUSTOM").at(-1);
    assert.equal(value(), "STOCK / SUB"); push(e); style("OWN"); for (let i = 0; i < 3; i += 1) turn(e, -1);
    e.player("eq-high-1", 0, 100); e.step(200); turn(e, 1); e.step(2500); says("180 Hz"); says("2500 Hz"); says("Until power off. Profiles can save it.");
    const curve = page(e), heard = sound(); assert.match(heard, /LOW 180 Hz.*HIGH 2500 Hz/);
    press(e, KEY.DECK_SELECT); style("PRECISE"); press(e, KEY.BACK); assert.equal(value(), "OWN / PRECISE");
    profile("Save current settings"); assert.match(last(e), /^PROFILE saved/);
    value(); push(e); press(e, KEY.DECK_SELECT); style("STOCK"); press(e, KEY.BACK); assert.equal(value(), "STOCK");
    profile("MY OWN"); assert.match(last(e), /^PROFILE (MY OWN|OF YOUR OWN) set: 1 settings changed, 0 could not be$/); assert.equal(value(), "OWN / PRECISE");
    push(e); e.step(300); assert.equal(label(), "OWN ON"); assert.equal(page(e), curve, "the same page as before"); assert.equal(sound(), heard); press(e, KEY.BACK); press(e, KEY.BACK);
    profile("DEFAULT"); assert.equal(value(), "STOCK / SUB");
  });
}

/* The knob over the letters: from the button at the left end to each letter, and back to it with SHIFT + TURN */
const SIGNS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -&+'";
const end = (e) => withShift(e, () => { for (let i = 0; i < 6; i += 1) turn(e, -1); });
const write = (e, text) => { for (const c of text) { end(e); for (let i = 0; i <= SIGNS.indexOf(c); i += 1) turn(e, 1); push(e); } };
for (const size of ["full screen", "small"]) test(`${size}: a profile gets any name, written with the knob`, async () => {
  const e = await open(size), renamed = () => logged(e, "PROFILE renamed").length, saved = () => logged(e, "PROFILE saved").length;
  at(e, "Save as new profile"); push(e); at(e, "Write a name"); push(e); write(e, "NIC + 1"); assert.equal(row(e), "NIC + 1");
  press(e, KEY.BACK); e.step(100); assert.equal(row(e), "NIC + ", "BACK takes one away"); write(e, "2"); assert.equal(saved(), 0); end(e); push(e);
  assert.equal(saved(), 1); assert.equal(row(e), "NIC + 2", "the cursor is on it");
  at(e, "Edit a profile"); push(e); at(e, "NIC + 2"); push(e); at(e, "Rename"); push(e); at(e, "Write a name"); push(e); assert.equal(row(e), "NIC + 2", "it starts with the name it has");
  push(e); assert.equal(renamed(), 0, "that is no change"); write(e, " B"); end(e); push(e); assert.equal(renamed(), 1); assert.equal(row(e), "NIC + 2 B");
  at(e, "Save as new profile"); push(e); at(e, "Write a name"); push(e); write(e, "CLUB"); end(e); push(e); assert.equal(saved(), 1, "a name that is taken is not saved"); assert.equal(row(e), "CLUB");
});
