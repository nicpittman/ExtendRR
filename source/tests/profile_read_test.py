#!/usr/bin/env python3
"""profile_read_test.py -- tools/profile_read.py on made-up logs: one run, several, cut off, damaged, two compared.

    python3 tests/profile_read_test.py

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).
"""
import os, random, subprocess, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "tools", "profile_read.py")
sys.dont_write_bytecode = True                 # nothing is left behind in tools/
sys.path.insert(0, os.path.dirname(TOOL))
import profile_read as pr

RUN = """PROFILE_BEGIN form=1 build="v1" mods=on
PROFILE_SYSTEM kernel="3.0.101" cpu="ARMv7 rev 10" realtime_limit_us=950000 counters="not used" memory_left_mb=245 threads=61
PROFILE_STEP nr=1 name="THE PLAYER ALONE" s=8.0 busy0=60.0 user0=50.0 busy1=30.0 mhz=996 switches=5210 interrupts=3022 wants=1.2 stuck=0.1
PROFILE_SOUND nr=1 blocks=5512 mean_us=600 longest_us=1000 longest_at_ms=3100 gap_us=1580 per_100us=0,0,0,5512
PROFILE_SCREEN nr=1 a_second=19.9 ms=17.4 own_ms=14.1 longest_ms=41.0 own_longest_ms=33.2 to_screen_ms=3.1
PROFILE_THREAD nr=1 name="UI" core=1 share=58.0 user=50.0 system=8.0 slept=100 forced=20 place=60
PROFILE_HOOK nr=1 name="our view, drawing" a_second=19.8 mean_us=1332 longest_us=16506
PROFILE_INTERRUPT id="29" what="GIC twd" core0=1000 core1=1000
PROFILE_PIECE name="clock turn" least_ns=66.0 mean_ns=70.0 runs=30 instructions=66
PROFILE_PIECE name="empty system call" least_ns=358.7 mean_ns=666.1 runs=30 instructions=0
PROFILE_PIECE name="place up and down" refused=1
PROFILE_EFFECT kind=color name="JET" mean_us=33.3 longest_us=98 blocks=200
PROFILE_EFFECT kind=page name="JET" mean_us=64.7 longest_us=106 blocks=200
PROFILE_MEMORY kb=16 read_ns=4.0 mean_ns=4.4
PROFILE_COPY what=copy mb_s=400
PROFILE_STICK usb=1 mb_s=21.4 longest_ms=9 kb=1500
PROFILE_CLOCK mhz=996 low=792 high=994 how="measured" heat="not measured"
PROFILE_SUMMARY look=1 text="Tightest: core 1, 40 % free. THE PLAYER ALONE"
PROFILE_END how="done" steps=1 of=1 seconds=26
"""
LOG = "".join(f"{1000 + i} tid=40 {line}\n" for i, line in enumerate(RUN.splitlines()))


def tool(*texts, more=()):
    with tempfile.TemporaryDirectory() as d:
        paths = []
        for i, t in enumerate(texts):
            paths.append(os.path.join(d, f"{i}.txt"))
            with open(paths[-1], "wb") as f:
                f.write(t if isinstance(t, bytes) else t.encode())
        r = subprocess.run([sys.executable, TOOL, *paths, *more], capture_output=True, text=True)
        return r.returncode, r.stdout, r.stderr


class Reader(unittest.TestCase):
    def test_line(self):
        self.assertEqual(pr.fact('12 tid=3 PROFILE_HOOK nr=3 name="our view, copying" mean_us=8 mb_s=30.5'), ("HOOK", {"nr": 3, "name": "our view, copying", "mean_us": 8, "mb_s": 30.5}))
        for odd in ("", "PROFILE", "PROFILE_STOPPED 9000 us between two blocks", "TESTS_RESULT x: OK. a=1", "PROFILE_STEP"):
            self.assertIsNone(pr.fact(odd), odd)

    def test_one_run(self):
        for text in (LOG, RUN, LOG.replace("\n", "\r\n")):                 # the log, the stick's own file, a file from another system
            rc, out, err = tool(text)
            self.assertEqual((rc, err), (0, ""))
            for want in ("PROFILE of v1, mods on: done, 1 of 1 steps, 26 s", "996 MHz, screen by screen 792 to 994; heat not measured",
                         "! Tightest: core 1", "THE PLAYER ALONE    60.0    30.0", "UI         2   58.0", "our view, drawing", "clock turn", "1.000", "refused", "stick, USB 1", "21.4 MB/s"):
                self.assertIn(want, out)

    def test_several(self):
        two = LOG + LOG.replace('"v1"', '"v2"').replace('PROFILE_END how="done"', 'PROFILE_END how="stopped"')
        self.assertIn("PROFILE of v2, mods on: stopped", tool(two)[1])
        self.assertIn("PROFILE of v1, mods on: done", tool(two, more=("--run", "1"))[1])
        self.assertEqual(tool(two, more=("--list",))[1].splitlines(), ["1: v1, done, 1 of 1 steps, 26 s", "2: v2, stopped, 1 of 1 steps, 26 s"])
        self.assertIn("it has 2 runs", tool(two, more=("--run", "3"))[2])

    def test_compare(self):
        rc, out, _ = tool(LOG, LOG.replace("busy0=60.0", "busy0=75.0").replace("mean_us=600", "mean_us=610").replace("least_ns=66.0", "least_ns=33.0").replace("mb_s=21.4", "mb_s=30.0"))
        self.assertEqual(rc, 0)
        line = lambda start, after: next(l for l in out[out.index(after):].splitlines()[1:] if l.strip().startswith(start))
        self.assertRegex(line("THE PLAYER", "STEP, % core 1"), r"60\.0\s+75\.0\s+\+25 %\s+WORSE$")
        self.assertRegex(line("THE PLAYER", "SOUND, us a block"), r"600\s+610\s+\+2 %$")
        self.assertRegex(line("1 ", "STICK"), r"\+40 %\s+better$")            # more is better here
        self.assertRegex(line("clock turn", "CALIBRATION"), r"1\.000\s+0\.500\s+0\.50$")
        self.assertRegex(line("page JET", "EFFECT"), r"64\.7\s+64\.7\s+\+0 %$")  # the same name in two places stays two rows
        self.assertIn("1 worse and 2 better", out)
        self.assertIn("only in one", tool(LOG, LOG.replace("THE PLAYER ALONE", "OTHER"))[1])

    def test_nothing(self):
        for text in ("", "hello\n", "5 tid=1 PROFILE_STEP nr=1 name=\"x\" busy0=1.0\n"):
            rc, out, err = tool(text)
            self.assertEqual((rc, out), (1, "")); self.assertIn("no profile in this log", err)
        self.assertEqual(subprocess.run([sys.executable, TOOL, "/nowhere/at/all"], capture_output=True).returncode, 1)
        self.assertEqual(subprocess.run([sys.executable, TOOL], capture_output=True).returncode, 1)

    def test_find_savings_is_another_test(self):
        other = 'PROFILE_BEGIN form=1 kind=savings build="x" mods=on parts=facts\nPROFILE_STEP nr=9 name="not ours" busy0=1.0\nPROFILE_END how="done" steps=1 of=1 seconds=9\n'
        for text in (other + LOG, LOG + other):
            self.assertEqual(pr.runs(text), pr.runs(LOG))
        self.assertEqual(pr.runs(other), [])

    def test_cut_and_damaged(self):
        lines = LOG.splitlines(True)
        for n in range(1, len(lines) + 1):                                  # the power went off after any line
            self.assertEqual(tool("".join(lines[:n]))[0], 0, n)
        self.assertIn("no end in this log", tool("".join(lines[:5]))[1])
        dice = random.Random(5)
        for _ in range(3000):
            b = bytearray(LOG.encode())
            for _ in range(dice.randint(1, 60)):
                b[dice.randrange(60, len(b))] = dice.randrange(256)         # the first line stays: a run has begun
            for r in pr.runs(bytes(b).decode("utf-8", "replace")):
                pr.show(r); pr.compare(r, pr.runs(LOG)[0]); pr.compare(pr.runs(LOG)[0], r)


if __name__ == "__main__":
    unittest.main()
