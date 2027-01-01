"""public_zip_test.py -- tools/check_public.py: a public ZIP may be in releases/, and nothing else that is packed.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 -I source/tests/public_zip_test.py
"""
import hashlib, importlib.util, io, os, sys, tempfile, zipfile

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("check_public", os.path.join(HERE, "..", "tools", "check_public.py"))
cp = importlib.util.module_from_spec(spec); spec.loader.exec_module(cp)
NAME = "releases/ExtendRR-v0.9.2.zip"
checks = bad = 0

def made(**change):
    files = {n: b"text\n" for n in cp.INSIDE}
    files["ExtendRR.txt"] = b"rrfx = on\ntest_profile = standard   # standard / full\n"
    files.update({k.replace("__", "."): v for k, v in change.items()})
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w") as z:
        for n, data in files.items():
            if data is not None: z.writestr(n, data)
    return out.getvalue()

def look(data, name=NAME, sums=True, want=None, what=""):
    """want None = it may be there, else a word of the reason"""
    global checks, bad
    with tempfile.TemporaryDirectory() as root:
        os.makedirs(os.path.join(root, os.path.dirname(name)), exist_ok=True); os.makedirs(os.path.join(root, "releases"), exist_ok=True)
        open(os.path.join(root, name), "wb").write(data)
        if sums: open(os.path.join(root, "releases", "SHA256SUMS.txt"), "w").write("%s  %s\n" % (hashlib.sha256(data if sums is True else sums).hexdigest(), os.path.basename(name)))
        out, sys.stdout = sys.stdout, io.StringIO()
        try: code = cp.main(root, False); said = sys.stdout.getvalue()
        finally: sys.stdout = out
    checks += 1
    if code != (want is not None) or (want and want not in said):
        bad += 1; print("FAIL %s: exit %d, %s" % (what, code, said.strip()))

look(made(), what="a public ZIP with its checksum")
look(made(), sums=False, want="is not there", what="no list of checksums")
look(made(), sums=b"another", want="this checksum", what="another checksum")
look(b"no zip", want="cannot be read", what="not a ZIP")
look(made(CHECKS__txt=b"x"), want="CHECKS.txt", what="a private build: one file more")
look(made(LICENSE=None), want="LICENSE", what="the licence is missing")
look(made(ExtendRR__txt=b"test_profile = full\n"), want="for testing", what="a build for testing")
look(made(ExtendRR__txt=b"rrfx = on\n"), want="for testing", what="no test_profile")
look(made(README__md=b"/Users/" + b"somebody/x\n"), want="computer", what="a path in a file of it")
look(made(), name="releases/ExtendRR-v0.9.18i.zip", want="its name", what="the name of a private build")
look(made(), name="ExtendRR-v0.9.2.zip", want="its name", what="outside releases/")
look(made(), name="source/releases/ExtendRR-v0.9.2.zip", want="its name", what="another folder called releases")
look(b"x", name="releases/autoexec.bin", want="its name", what="the program without its ZIP")
print("public_zip: %s (%d checks, %d failures)" % ("FAIL" if bad else "ALL PASS", checks, bad))
sys.exit(1 if bad else 0)
