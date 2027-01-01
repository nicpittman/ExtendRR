#!/usr/bin/env python3
"""profile_read.py -- the performance profile (More > Tests > Performance profile) out of a log, as tables.

    python3 tools/profile_read.py extendrr_log.txt              the newest run in it
    python3 tools/profile_read.py extendrr_log.txt --list       every run in it
    python3 tools/profile_read.py extendrr_log.txt --run 1      that one
    python3 tools/profile_read.py old.txt new.txt             two runs side by side, and what became slower or faster

It takes a whole extendrr_log.txt or a profile-N.txt from the stick. Only the standard library, nothing is written.
The lines are PROFILE_<WHAT> name=value name="a value with blanks" ... (src/mods/profile/pf_run.c).

The pieces are bits of our own code whose number of instructions is known (src/mods/profile/pf_pieces.h). A piece's
time says how long this processor needs for one instruction of it: with that, a count made in the emulator
becomes a time on the player. A count of 0 means nobody counted it.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import re, sys

LINE = re.compile(r"^(?:\s*-?\d+\s+tid=-?\d+\s+)?PROFILE_([A-Z]+)\s+(?=[a-z_0-9]+=)(.*)$")
WORD = re.compile(r'([a-z_0-9]+)=(?:"([^"]*)"|(\S+))')
NUMBER = re.compile(r"^-?\d+(\.\d+)?$")
MORE = 0.10                                    # a difference under a tenth is not called one: two runs never are the same


def fact(line):
    """One line -> (what, {name: value}), or None. A number becomes a number, in quotes it stays text."""
    m = LINE.match(line.rstrip("\r\n"))
    if not m:
        return None
    return m[1], {k: re.sub(r"^rrm[-_]", "xrr-", q) if k == "name" and q else q if p == "" else float(p) if "." in p and NUMBER.match(p) else int(p) if NUMBER.match(p) else p
                  for k, q, p in WORD.findall(m[2])}


def runs(text):
    """Every profile in a log: {what: [facts]}. Lines before the first PROFILE_BEGIN belong to no run, and those of "Find savings" are another test's."""
    out, ours = [], True
    for line in text.splitlines():
        f = fact(line)
        if not f:
            continue
        if f[0] == "BEGIN":
            ours = f[1].get("kind") != "savings"
            if ours:
                out.append({})
        if out and ours:
            out[-1].setdefault(f[0], []).append(f[1])
    return out


def load(path):
    with open(path, "rb") as f:
        return runs(f.read().decode("utf-8", "replace"))


def num(v, unit=""):
    return "-" if not isinstance(v, (int, float)) else f"{v:.1f}{unit}" if isinstance(v, float) else f"{v}{unit}"


def core(v):
    """The log counts cores from 0, people (and the player's screen) from 1."""
    return num(v + 1) if isinstance(v, int) else "-"


def table(title, head, rows):
    if not rows:
        return []
    rows = [[str(c) for c in r] for r in rows]
    wide = [max(len(r[i]) for r in [head] + rows) for i in range(len(head))]
    line = lambda r: ("  " + r[0].ljust(wide[0]) + "".join("  " + c.rjust(w) for c, w in zip(r[1:], wide[1:]))).rstrip()
    return ["", title, line(head)] + [line(r) for r in rows]


def by(run, what, key="nr"):
    return {f.get(key): f for f in run.get(what, [])}


def end_of(run):
    e = (run.get("END") or [None])[0]
    return f"{e.get('how')}, {num(e.get('steps'))} of {num(e.get('of'))} steps, {num(e.get('seconds'))} s" if e else "no end in this log"


def ns_each(piece):
    """How many nanoseconds one instruction of a piece takes, or None."""
    n, t = piece.get("instructions"), piece.get("least_ns")
    return t / n if isinstance(n, int) and n > 0 and isinstance(t, (int, float)) and t > 0 else None


def steps(run):
    sound, screen, out = by(run, "SOUND"), by(run, "SCREEN"), []
    for s in run.get("STEP", []):
        a, p = sound.get(s.get("nr"), {}), screen.get(s.get("nr"), {})
        out.append([s.get("name", "?"), num(s.get("busy0")), num(s.get("busy1")), num(s.get("mhz") or None), num(a.get("mean_us")), num(a.get("longest_us")),
                    num(a.get("gap_us")), num(p.get("a_second")), num(p.get("ms")), num(p.get("own_ms")), num(s.get("wants")), num(s.get("stuck"))])
    return out


def most(run, what, key, count):
    """The facts with the most of `key`, one a name: where it was at its highest."""
    top, name = {}, {s.get("nr"): s.get("name", "?") for s in run.get("STEP", [])}
    for f in run.get(what, []):
        v = f.get(key)
        if isinstance(v, (int, float)) and (f.get("name") not in top or v > top[f.get("name")][0]):
            top[f.get("name")] = (v, f, name.get(f.get("nr"), "?"))
    return sorted(top.values(), key=lambda t: -t[0])[:count]


def show(run):
    b, s = run["BEGIN"][0], (run.get("SYSTEM") or [{}])[0]
    out = [f"PROFILE of {b.get('build') or 'an unnamed build'}, mods {b.get('mods', '?')}: {end_of(run)}"]
    if s:
        out.append(f"  {s.get('cpu', '?')}, kernel {s.get('kernel', '?')}, {num(s.get('threads'))} threads, {num(s.get('memory_left_mb'))} MB of memory left")
    for c in run.get("CLOCK", []):
        out.append(f"  clock, measured with work of a known length: {num(c.get('mhz') or None)} MHz, screen by screen {num(c.get('low'))} to {num(c.get('high'))}; heat {c.get('heat', '?')}")
    out += ["", "IN SHORT"] + [f"  {'!' if f.get('look') else ' '} {f.get('text', '')}" for f in run.get("SUMMARY", [])] if run.get("SUMMARY") else []
    out += table("STEP BY STEP (busy in %, sound in us a block, pictures in ms; wants = threads that want to run, stuck = that wait for a stick)",
                 ["screen", "core 1", "core 2", "MHz", "block", "longest", "gap", "pics/s", "picture", "its own", "wants", "stuck"], steps(run))
    out += table("THREADS, each at its highest (% of its core)", ["thread", "core", "share", "in the system", "forced off", "on the screen"],
                 [[f.get("name"), core(f.get("core")), num(v), num(f.get("system")), num(f.get("forced")), at] for v, f, at in most(run, "THREAD", "share", 14)])
    out += table("OUR HOOKS, each at its slowest (us)", ["hook", "a second", "mean", "longest", "on the screen"],
                 [[f.get("name"), num(f.get("a_second")), num(v), num(f.get("longest_us")), at] for v, f, at in most(run, "HOOK", "mean_us", 20)])
    out += table("INTERRUPTS a second", ["from", "core 1", "core 2"], [[f"{f.get('id')} {f.get('what', '')}".strip(), num(f.get("core0")), num(f.get("core1"))] for f in run.get("INTERRUPT", [])])
    out += table("PIECES of known length (calibration)", ["piece", "least ns", "mean ns", "instructions", "ns each"],
                 [[f.get("name"), "refused" if f.get("refused") else num(f.get("least_ns")), num(f.get("mean_ns")), num(f.get("instructions") or None), f"{ns_each(f):.3f}" if ns_each(f) else "-"] for f in run.get("PIECE", [])])
    out += table("EFFECTS (us of a block)", ["effect", "where", "mean", "longest"], [[f.get("name"), f.get("kind"), num(f.get("mean_us")), num(f.get("longest_us"))] for f in run.get("EFFECT", []) if "name" in f])
    out += table("MEMORY", ["what", "speed"], [[f"reading in {f['kb']} KB", num(f.get("read_ns"), " ns")] for f in run.get("MEMORY", []) if "kb" in f]
                 + [[f.get("what"), num(f.get("mb_s"), " MB/s")] for f in run.get("COPY", [])] + [[f"stick, USB {f.get('usb')}", num(f.get("mb_s"), " MB/s")] for f in run.get("STICK", [])])
    return out


# what two runs are compared by: line, what makes a row, value, unit, is less better
COMPARED = [("STEP", "name", "busy0", "% core 1", True), ("STEP", "name", "busy1", "% core 2", True), ("SOUND", "nr", "mean_us", "us a block", True), ("SOUND", "nr", "longest_us", "us, longest block", True),
            ("SCREEN", "nr", "ms", "ms a picture", True), ("SCREEN", "nr", "a_second", "pictures a second", False), ("PIECE", "name", "least_ns", "ns", True), ("MEMORY", "kb", "read_ns", "ns, reading", True),
            ("COPY", "what", "mb_s", "MB/s", False), ("EFFECT", "name", "mean_us", "us of a block", True), ("STICK", "usb", "mb_s", "MB/s", False)]


def rows_of(run, what, key, value):
    """{name of the row: value}. A step is known by its name, not by its number: another build has other screens."""
    name, out = {s.get("nr"): s.get("name", "?") for s in run.get("STEP", [])}, {}
    for f in run.get(what, []):
        if isinstance(f.get(value), (int, float)):
            k = name.get(f.get("nr"), "?") if key == "nr" else f"{f.get('kind', '')} {f.get(key)}".strip() if what == "EFFECT" else f.get(key)
            out.setdefault(k, f[value])
    return out


def compare(old, new):
    out = [f"OLD: {old['BEGIN'][0].get('build') or '?'}, {end_of(old)}", f"NEW: {new['BEGIN'][0].get('build') or '?'}, {end_of(new)}"]
    worse = better = 0
    for what, key, value, unit, less in COMPARED:
        a, b, rows = rows_of(old, what, key, value), rows_of(new, what, key, value), []
        for k in list(a) + [k for k in b if k not in a]:
            if k not in a or k not in b:
                rows.append([k, num(a.get(k)), num(b.get(k)), "-", "only in one"])
                continue
            part = (b[k] - a[k]) / a[k] if a[k] else None
            word = "" if part is None or abs(part) < MORE else "better" if (part < 0) == less else "WORSE"
            worse, better = worse + (word == "WORSE"), better + (word == "better")
            rows.append([k, num(a[k]), num(b[k]), "-" if part is None else f"{part * 100:+.0f} %", word])
        out += table(f"{what}, {unit}", ["", "old", "new", "change", ""], rows)
    pieces = [(f, ns_each(f)) for f in old.get("PIECE", [])]
    other = {f.get("name"): ns_each(f) for f in new.get("PIECE", [])}
    out += table("CALIBRATION: one instruction (old and new; the factor turns a time of old into one of new)", ["piece", "old ns", "new ns", "factor"],
                 [[f.get("name"), f"{e:.3f}", f"{other[f.get('name')]:.3f}", f"{other[f.get('name')] / e:.2f}"] for f, e in pieces if e and other.get(f.get("name"))])
    return out + ["", f"{worse} worse and {better} better by a tenth or more. One run is one evening: compare three before you believe a small one."]


def main(args):
    pick, listed, files = None, False, []
    while args:
        a = args.pop(0)
        if a == "--list":
            listed = True
        elif a == "--run" and args and args[0].isdigit():
            pick = int(args.pop(0))
        elif a.startswith("-"):
            sys.exit(__doc__)
        else:
            files.append(a)
    if len(files) not in (1, 2) or (len(files) == 2 and (listed or pick)):
        sys.exit(__doc__)
    found = []
    for path in files:
        try:
            r = load(path)
        except OSError as e:
            sys.exit(f"{path}: {e.strerror}")
        if not r:
            sys.exit(f"{path}: no profile in this log (More > Tests > Performance profile makes one)")
        found.append(r)
    if listed:
        out = [f"{i}: {r['BEGIN'][0].get('build') or '?'}, {end_of(r)}" for i, r in enumerate(found[0], 1)]
    elif len(files) == 2:
        out = compare(found[0][-1], found[1][-1])
    else:
        if pick is not None and not 1 <= pick <= len(found[0]):
            sys.exit(f"{files[0]}: it has {len(found[0])} runs")
        out = show(found[0][pick - 1 if pick else -1])
    print("\n".join(out))


if __name__ == "__main__":
    main(sys.argv[1:])
