#!/usr/bin/env python3
"""check_public.py -- the whole repository as strangers will see it: every file that Git has or would add, and who the commits say they are from.

Copyright (C) 2026 Nic Pittman.
License: GPL-3.0-or-later (see LICENSE).

  python3 -I source/tools/check_public.py [--commits] [folder]      exit 1 = something is refused, with the reason

check_no_secrets.sh looks for keys and firmware in source/. This looks at all folders, and for what slips past it: compiled Python (it holds
the paths of the computer it was made on), packages, links to private notes also when a letter of them is written as a number, addresses of
persons. In releases/ one kind of package may be: a public ZIP as make_release_zip.sh makes it, with its checksum beside it. --commits, before a repository is published: also mail addresses in the commits other than GitHub's own no-reply ones.
"""
import hashlib, io, os, re, subprocess, sys, zipfile
from urllib.parse import unquote_to_bytes

FILES = re.compile(r"(?i)(\.(pyc|pyo|zip|tar|gz|tgz|7z|key|upd|bin|so|dylib|orig|rej)|(^|/)\.DS_Store|(^|/)\.env[^/]*)$")
RELEASE = re.compile(r"releases/ExtendRR-v\d+\.\d+\.\d+\.zip")
# what make_release_zip.sh puts in, no more and no less: a build for testing has other files, and another test_profile
INSIDE = {"autoexec.bin", "ExtendRR.txt", "START-HERE.txt", "README.md", "LICENSE", "THIRD_PARTY_NOTICES.md", "LGPL-2.1.txt", "GCC-RUNTIME-EXCEPTION-3.1.txt", "SOURCE.txt"}
PRIVATE = [(re.compile(rb"/(Users|home)/(?!runner/)[A-Za-z0-9._-]+/"), "a path of somebody's computer"),
           (re.compile(rb"(?:\.\./|\]\()_plans/"), "a link to private notes"),
           (re.compile(rb"(?i)-----BEGIN [A-Z ]*PRIVATE KEY-----"), "a private key"),
           (re.compile(rb"\b(gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{30,}|AKIA[0-9A-Z]{16})\b"), "a token")]
MAIL = re.compile(rb"[A-Za-z0-9][\w.+-]*@[A-Za-z0-9][\w-]*(?:\.[\w-]+)*\.(?:com|net|org|io|dev|de|nl|au|uk|eu|me|co)\b")
# files that hold the words this looks for, licences and code of others with their own addresses, and lists that npm makes
SPEAKS = re.compile(r"(^|/)(source/tools/(check_public|release_guard)\.py|studio/package-lock\.json)$|(^|/)third_party/|(^|/)(LICENSE|THIRD_PARTY_NOTICES\.md|LGPL-2\.1\.txt)$")
MADE_UP = re.compile(rb"@(example|test|localhost)\b|@[\w-]+\.example|noreply")
NO_REPLY = re.compile(r"^(\d+\+)?[\w-]+@users\.noreply\.github\.com$|^noreply@(github|anthropic)\.com$")

def git(root, *args):
    return subprocess.run(["git", "-C", root, *args], capture_output=True, text=True)

def names(root):
    got = git(root, "ls-files", "-z", "--cached", "--others", "--exclude-standard")
    if got.returncode == 0:
        return sorted(n for n in got.stdout.split("\0") if n and os.path.lexists(os.path.join(root, n)))
    found = []
    for at, dirs, files in os.walk(root):
        dirs[:] = [d for d in dirs if d not in (".git", "node_modules")]
        found += [os.path.relpath(os.path.join(at, f), root) for f in files]
    return sorted(found)

def why(name, data):
    if FILES.search(name):
        return "its name: a built, packed or private file"
    if SPEAKS.search(name):
        return None
    for text in {data, unquote_to_bytes(data) if b"%" in data and b"\0" not in data[:4096] else data}:
        for pattern, what in PRIVATE:
            if pattern.search(text):
                return what
    if b"\0" not in data[:4096]:
        for hit in MAIL.findall(data):
            if not MADE_UP.search(hit):
                return "an address of a person: " + hit.decode("ascii", "replace")
    return None

def package(name, data, root):
    """None = a public release, which may be there; else what is wrong with it"""
    try:
        sums = open(os.path.join(root, "releases", "SHA256SUMS.txt"), encoding="ascii").read().splitlines()
    except (OSError, UnicodeDecodeError):
        return "releases/SHA256SUMS.txt is not there"
    if [hashlib.sha256(data).hexdigest(), os.path.basename(name)] not in [line.split() for line in sums]:
        return "releases/SHA256SUMS.txt does not have this file with this checksum"
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            files = {n: z.read(n) for n in z.namelist()}
    except (zipfile.BadZipFile, RuntimeError, ValueError, NotImplementedError):
        return "a ZIP that cannot be read"
    if set(files) != INSIDE:
        return "not a public package, it has other files: " + ", ".join(sorted(set(files) ^ INSIDE))
    mode = re.findall(rb"(?m)^[ \t]*test_profile[ \t]*=[ \t]*([^#\r\n]*?)[ \t]*(?:#.*)?\r?$", files["ExtendRR.txt"])
    if mode != [b"standard"]:
        return "a package for testing: its ExtendRR.txt does not say test_profile = standard"
    for inner, content in files.items():
        reason = None if inner == "autoexec.bin" else why(inner, content)
        if reason:
            return "%s in it: %s" % (inner, reason)
    return None

def main(root, commits):
    bad = 0
    every = names(root)
    for name in every:
        path = os.path.join(root, name)
        reason = "a link to somewhere else" if os.path.islink(path) else package(name, open(path, "rb").read(), root) if RELEASE.fullmatch(name) else why(name, open(path, "rb").read())
        if reason:
            bad += 1; print("REFUSED %s: %s" % (name, reason))
    log = commits and git(root, "log", "--all", "--format=%ae%n%ce")
    mails = sorted(set(log.stdout.split())) if commits and log.returncode == 0 else []
    for mail in mails:
        if not NO_REPLY.match(mail):
            bad += 1; print("REFUSED the commits: they show the mail address %s" % mail)
    print("check_public: %d files%s, %d refused" % (len(every), ", %d mail addresses in the commits" % len(mails) if commits else "", bad))
    return 1 if bad or not every else 0

if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if a != "--commits"]
    sys.exit(main(args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."), "--commits" in sys.argv))
