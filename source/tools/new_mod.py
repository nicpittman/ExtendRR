#!/usr/bin/env python3
"""new_mod.py -- ExtendRR: a new mod that builds, runs and is switched in the menu, in one step. EXTENDING.md explains what comes out.

  python3 source/tools/new_mod.py <name> "<Name in the menu>" "<What it does, one line>" [--page Decks]

name     letters a to z, digits and _, 3 to 16: the folder, the setting in ExtendRR.txt and the name in the log
--page   the menu page it stands on, as settings.c names them (default: Decks). It comes last there; tree_order.h moves it

It writes src/mods/<name>/<name>.c and tests/host_<name>_test.c, and a line in each list that must know the mod. It writes nothing when a
place does not look as expected or the name is taken, and puts every file back as it was when a generator refuses. It starts OFF.
Nothing here touches the player.
Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later."""
import os, re, shutil, subprocess, sys, datetime, json
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
def stop(why): sys.exit("new_mod: " + why + ". Nothing was written.")

args = sys.argv[1:]; page = "Decks"
if "--page" in args: i = args.index("--page"); page = args[i + 1] if i + 1 < len(args) else ""; del args[i:i + 2]
if len(args) != 3: print(__doc__); sys.exit(2)
name, label, what = args[0], args[1].strip(), args[2].strip().rstrip(".")
if not re.fullmatch(r"[a-z][a-z0-9_]{2,15}", name): stop(f'"{name}" is no name: 3 to 16 of a to z, 0 to 9 and _, a letter first')
if not re.fullmatch(r"[A-Z][A-Za-z0-9 +-]{2,17}", label): stop("the name in the menu: 3 to 18 letters, a capital first, as the other rows have it")
if not 10 <= len(what) <= 80 or re.search(r'["\\|\n]|\*/|/\*', what): stop('what it does: 10 to 80 letters on one line, without " \\ | and the signs of a C comment')

TEMPLATE = '''/* @name@.c -- ExtendRR: @what@.
 *
 * Copyright (C) @year@ <your name>.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings: @name@ = on | off (default). Followed while the player runs.
 * Threads:  everything here runs on the poll thread, every 250 ms. It may read, compute and log; it must not wait.
 * Player:   it only reads through src/platform and changes nothing, so there is nothing to give back.
 * Evidence: host test only. Not yet run on a player.
 *
 * As it was made by tools/new_mod.py it says the BPM of a deck for a moment when that deck starts. Put your own idea in its place.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../ui/say.h"

static int g_played[2];                          /* poll thread: did deck 1, 2 play at the last look? */

static int @name@_init(void) { return 0; }       /* anything but 0 refuses: the mod stays out, the others carry on */
static void @name@_poll(void)                   /* it is also called while the mod is switched off (.dynamic), so it asks first */
{
    if (!xrr_cfg_on("@name@", 0)) return;
    for (int d = 0; d < 2; d++) {
        const int plays = rrp_deck_plays(d) == 1; struct rrp_tempo t; char say[16];
        if (plays && !g_played[d] && xrr_mods_on() && !rrp_deck_tempo(d, &t)) {
            snprintf(say, sizeof say, "%u BPM", (unsigned)((t.bpm + 50) / 100));
            xrr_say_deck(d, say);                /* at that deck's own place on the screen, for a moment */
            xrr_log("@NAME@ deck %d starts at %u.%02u BPM", d + 1, (unsigned)(t.bpm / 100), (unsigned)(t.bpm % 100));
        }
        g_played[d] = plays;
    }
}
static void @name@_live(int on) { if (!on) g_played[0] = g_played[1] = 0; }      /* switched off: let go of everything. On: the next look begins anew */

const xrr_module xrr_mod_@name@ = { .name = "@name@", .init = @name@_init, .poll = @name@_poll, .dynamic = 1, .live = @name@_live };
'''
TEST = '''/* host_@name@_test.c -- ExtendRR: @label@ (src/mods/@name@/@name@.c) with a made-up player.
 *   from source/: HOST_ONLY=1 HOST_TESTS="@name@" sh tools/test_host.sh
 *
 * Copyright (C) @year@ <your name>.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "host.h"
#include "../src/platform/decks.h"
static int t_plays[2], t_mods = 1, t_on = 1, t_said; static char t_text[40];
int rrp_deck_transport(int deck, struct rrp_transport *o, uint32_t *seen) { (void)seen; memset(o, 0, sizeof *o); o->playing = t_plays[deck]; return 0; }
int rrp_deck_tempo(int deck, struct rrp_tempo *o) { memset(o, 0, sizeof *o); o->bpm = deck ? 12450 : 17400; return 0; }
int xrr_mods_on(void) { return t_mods; }
int xrr_cfg_on(const char *key, int def) { return strcmp(key, "@name@") ? def : t_on; }
void xrr_say_deck(int deck, const char *text) { t_said = deck + 1; snprintf(t_text, sizeof t_text, "%s", text); }
#include "../src/mods/@name@/@name@.c"

int main(void)
{
    const xrr_module *m = &xrr_mod_@name@;
    CHECK(m->init() == 0, "it starts"); m->poll(); CHECK(!t_said, "nothing plays: nothing is said");
    t_plays[1] = 1; m->poll(); CHECK(t_said == 2 && !strcmp(t_text, "125 BPM"), "deck 2 starts: its BPM, on its side");
    t_said = 0; m->poll(); CHECK(!t_said, "once");
    t_mods = 0; t_plays[0] = 1; m->poll(); CHECK(!t_said, "all mods off: silent"); t_mods = 1;
    m->live(t_on = 0); m->poll(); CHECK(!t_said, "switched off: silent, and the core still calls it");
    m->live(t_on = 1); m->poll(); CHECK(t_said, "on again: it begins anew");
    RESULT();
}
'''
fill = lambda t: t.replace("@name@", name).replace("@NAME@", name.upper()).replace("@label@", label).replace("@what@", what).replace("@year@", str(datetime.date.today().year))
NEW = {f"source/src/mods/{name}/{name}.c": fill(TEMPLATE), f"source/tests/host_{name}_test.c": fill(TEST)}
files = {}
def read(path):
    if path not in files: files[path] = open(os.path.join(ROOT, path), encoding="utf8", newline="").read()
    return files[path]
def put(path, near, new, after=True):            # new goes behind (or before) the one place that reads like near
    s = read(path); found = [m for m in re.finditer(near, s, re.M)]
    if len(found) != 1: stop(f"{path}: {len(found)} places look like {near!r}, one was expected")
    at = found[0].end() if after else found[0].start(); files[path] = s[:at] + new + s[at:]

for path in [f"source/src/mods/{name}", *NEW]:
    if os.path.exists(os.path.join(ROOT, path)): stop(f"{path} is there already")
if re.search(rf'"{name}"', read("source/src/core/features.c") + read("source/src/mods/menu/settings.c")) or re.search(rf"^#? ?{name} *=", read("source/config/defaults.txt"), re.M): stop(f'"{name}" is taken')
if f'"{page}"' not in read("source/src/mods/menu/settings.c").split("PAGE[] = {", 1)[1].split("};", 1)[0]: stop(f'there is no menu page "{page}": PAGE[] in settings.c has them')
low = label.lower()
index = json.loads(read("source/src/core/modules.json"))
def generate(tool, *how): return subprocess.run([sys.executable, "-I", os.path.join(ROOT, "source/tools", tool), *how], capture_output=True, text=True, encoding="utf8")
for tool in ("gen_modules.py", "gen_shipped.py"):       # a tree that is not in order already is not ours to change
    is_ = generate(tool, "--check")
    if is_.returncode: stop(f"{tool} --check refuses the tree as it is: " + (is_.stderr + is_.stdout).strip().splitlines()[-1])
slug = lambda t: re.sub(r"[ _-]", "", t.lower())     # features.c, same(): what stands between the letters does not count
features = read("source/src/core/features.c"); rows = re.findall(r'^    \{ "([^"]*)", "([^"]*)", ', features, re.M)
room = int(re.search(r"^static unsigned char g_out\[(\d+)\];", features, re.M)[1])
common = re.findall(r'"([^"]*)"', re.search(r"WORDS\[\] = \{(.*?)\};", read("source/tests/host_features_test.c"), re.S)[1])       # also said of the player's own
other = next((l for _, l in rows if l not in common and re.search(re.escape(l) + "(?![a-z])", what, re.I)), None)
if other: stop(f'what it does names "{other}", which can be left out, and the tests refuse that: say it in other words')
slots = int(re.search(r"^#define XRR_MAX_MODULES (\d+)", read("source/src/core/xrr.h"), re.M)[1])
if len(rows) + 2 > room: stop(f"features.c has room for {room} lines with its last one, and all are taken: g_out[] there, want[] and a[] in host_features_test.c")
if len(index["modules"]) + 1 >= slots: stop(f"all {slots} places for modules are taken: XRR_MAX_MODULES in xrr.h")
if slug(label) in {slug(w) for row in rows for w in row} | {"none", "off", "lizard", "listen", "lizardassistant", "morph"}: stop(f'"{label}" is a feature already, or a word that leave_out keeps')
texts = lambda path: [w for line in re.findall(r'^ +(?:\{ )?".*$', read(path), re.M) for w in re.findall(r'"([^"]*)"', line)]
said = next((w for path in ("source/src/mods/menu/settings.c", "source/src/mods/guide/guide_text.c") for w in texts(path) if re.search(re.escape(label) + "(?![a-z])", w, re.I)), None)
if said: stop(f'the menu or the guide says "{label}" already ("{said[:60]}"), and the tests take that for your mod: two words of your own are better')      # host_features_test.c, has()
if name in re.search(r'^pres="([^"]*)"', read("source/tools/test_host.sh"), re.M)[1].split() or name.startswith("arcade_"): stop(f'"{name}" is the name of another test in test_host.sh')
last = next(module["order"] for module in index["modules"] if module["id"] == "log_usb"); used = {module["order"] for module in index["modules"]}
order = next((n for n in range(max(o for o in used if o <= last - 10) + 1, last) if n not in used), 0)      # behind all others, before the log
if not order: stop("no order is free before log_usb: give the orders in the module.json files more room")
source = f"src/mods/{name}/{name}.c"
position = index["sources"].index("src/mods/menu/logusb.c") + 1
NEW[f"source/src/mods/{name}/module.json"] = json.dumps({"version": 1, "modules": [{"id": name, "key": name, "default": 0, "description": f"src/mods/{name}: {what}", "order": order, "note": ""}], "sources": [source], "source_positions": {source: position}}, indent=2) + "\n"
put("source/src/core/features.c", r'^    \{ "probes", ', f'    {{ "{low}", "{label}", "{name}", "", "", "{what}" }},\n', after=False)
rows = [m for m in re.finditer(rf'^    \{{ "{re.escape(page)}", .*\n', read("source/src/mods/menu/settings.c"), re.M)]
if not rows: stop(f"settings.c has no row on the page {page}")
s = read("source/src/mods/menu/settings.c"); at = rows[-1].end()
files["source/src/mods/menu/settings.c"] = s[:at] + f'    {{ "{page}", "{label}", "{name}", "off|on", "off", "{name}", "{what}", NULL }},\n' + s[at:]
s = read("source/config/defaults.txt"); files["source/config/defaults.txt"] = s.rstrip("\n") + f"\n# {label}: {what}. Not yet tested on a player. on / off\n{name} = off\n"
put("source/config/defaults.txt", r"^#   groovebox, .*probes", f", {low}")
put("source/tools/test_host.sh", r"\$\{HOST_TESTS:-\$net moving", f" {name}")
put("FEATURES.md", r"^\| `launch_bar` \|.*\n", f"| `{name}` | `on` / `off` (default): {what} |\n")
put("ARCHITECTURE.md", r"^\| `songstart/`, `launch/` \|.*\n", f"| `{name}/` | {what}. |\n")
s = read("source/src/mods/guide/guide_text.c"); chapter = page if f'    {{ "{page}", "' in s else "Decks"
last = [m.start() for m in re.finditer(rf'^    \{{ "{re.escape(chapter)}", "', s, re.M)][-1]           # before the last entry of that chapter
files["source/src/mods/guide/guide_text.c"] = s[:last] + f'    {{ "{chapter}", "{label}", "{low}", "{page}/{label}",\n      "{what}.",\n      "", "" }},\n' + s[last:]
put("studio/tests/sim-menu-rule.test.js", r"^  switch: \[", f'"{label}", ')
s = read("source/tests/look_original.txt"); files["source/tests/look_original.txt"] = re.sub(r"\A(\d+) rows", lambda m: f"{int(m[1]) + 1} rows", s)      # its first line counts them
put("studio/js/starting-points.js", r'"gfxtest", "inject_audit",', f' "{name}",')
MADE = ["source/build.sh", "source/src/generated_sources.sh", "source/src/core/modules.c", "source/src/core/modules.json", "source/src/core/shipped.h"]       # what the two generators write
before = {path: open(os.path.join(ROOT, path), "rb").read() for path in {*files, *MADE}}
def write(path, data):
    full = os.path.join(ROOT, path); os.makedirs(os.path.dirname(full), exist_ok=True); mode = os.stat(full).st_mode if os.path.exists(full) else 0o644
    with open(full + ".new", "wb") as f: f.write(data)
    os.chmod(full + ".new", mode); os.replace(full + ".new", full)
try:
    for path, text in {**files, **NEW}.items(): write(path, text.encode("utf8"))
    for tool in ("gen_modules.py", "gen_shipped.py"):
        is_ = generate(tool)
        if is_.returncode: raise RuntimeError(f"{tool}: " + (is_.stderr + is_.stdout).strip().splitlines()[-1])
except BaseException as why:                     # also Ctrl-C and a full disk: all of it or nothing
    for path, data in before.items(): write(path, data)
    shutil.rmtree(os.path.join(ROOT, f"source/src/mods/{name}"), ignore_errors=True)
    test = os.path.join(ROOT, f"source/tests/host_{name}_test.c"); os.path.exists(test) and os.remove(test)
    sys.exit(f"new_mod: {why or type(why).__name__}. Every file is as it was before.")
print(f"""{label} is there, switched off.
  your code     source/src/mods/{name}/{name}.c
  its test      source/tests/host_{name}_test.c
  try it        cd source && HOST_ONLY=1 HOST_TESTS="{name}" sh tools/test_host.sh
  in the menu   cd studio && sh wasm/build-menu.sh && npm start      then Emulator, Menu, {page}, {label}
  what is next  EXTENDING.md""")
