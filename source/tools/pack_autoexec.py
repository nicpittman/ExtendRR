#!/usr/bin/env python3
"""Pack autoexec.sh + rbp_inject + the ExtendRR library into an XDJ-RR autoexec.bin.

Part of ExtendRR. Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
License: GPL-3.0-or-later.

The XDJ-RR (firmware 1.08) runs an autoexec.bin found on an inserted USB stick.
The file is an ISO 9660 image (Rock Ridge), encrypted with AES-256-CBC in
512-byte sectors, IV = little-endian sector index + 12 zero bytes.

THE KEY IS NOT PART OF THIS PROJECT AND MUST NEVER BE COMMITTED OR PUBLISHED.
You supply your own key file (--key). It is only read, never copied or printed.
Its first line is used as the unit's loop-device passphrase: the first 31 bytes
followed by a NUL byte form the 32-byte AES key.

Two kinds of stick, never mixed up. The normal one, three files, loads ExtendRR when it is put in. The one that waits for both SHIFT buttons
(--watcher and --asleep, five files, its own script) goes only into a folder with "asleep" in its name, and the normal one never into such a folder.
A private test stick can have one file more: --storage-look (src/loader/storage_look.c).

The library goes in packed with gzip, as <its name>.gz: half the size. The script unpacks it with the gunzip that the player has, and checks the
unpacked file. So the checksum in the script is that of the library as it was built.

Requires: python3, cryptography, pycdlib (pip install cryptography pycdlib).
"""
import argparse
import gzip
import hashlib
import os
import io
import struct
import sys

# python3 -I leaves out the user's own site-packages too, where pip often puts the two
# packages: that one folder comes back. Nothing is imported from this project's folder.
if sys.flags.isolated:
    import site
    if site.getusersitepackages() not in sys.path:
        sys.path.append(site.getusersitepackages())

SECTOR = 512
ISO_BLOCK = 2048


def load_key(path):
    raw = open(path, "rb").read()
    first = raw.split(b"\n", 1)[0]
    if len(first) < 31 or b"\0" in first[:31]:
        sys.exit("key file: unexpected format (need a first line of at least 31 bytes)")
    return first[:31] + b"\0"


def crypt_sectors(data, key, decrypt=False, first_sector=0):
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
    if len(data) % SECTOR or len(key) != 32:
        raise ValueError("need sector-aligned data and a 32-byte key")
    out = bytearray()
    for index, off in enumerate(range(0, len(data), SECTOR), first_sector):
        iv = struct.pack("<I", index) + bytes(12)
        c = Cipher(algorithms.AES(key), modes.CBC(iv))
        op = c.decryptor() if decrypt else c.encryptor()
        out += op.update(data[off:off + SECTOR]) + op.finalize()
    return bytes(out)


def check_key_against_updater(key, updater_path):
    """Optional: prove the key is right by decoding the official XDJRR.UPD's
    ISO volume descriptor (sector 16 of the image)."""
    upd = open(updater_path, "rb").read()
    start = 16 * ISO_BLOCK
    pvd = crypt_sectors(upd[start:start + ISO_BLOCK], key, decrypt=True,
                        first_sector=start // SECTOR)
    if pvd[:7] != b"\x01CD001\x01" or pvd[40:72].rstrip(b" ") != b"UsbAuto":
        sys.exit("key check FAILED: this key does not decode the official 1.08 updater")
    print("key check: OK (decodes the official updater)")


def contents(script, injector, library, watcher=None, asleep=None, look=None):
    """What goes into the image: name on the disc, name on the player, mode, file here."""
    files = [("/AUTOEXEC.SH;1", "autoexec.sh", 0o100555, script),
             ("/RBPINJ.BIN;1", "rbp_inject", 0o100555, injector),
             ("/EXTENDRR.BIN;1", os.path.basename(library) + ".gz", 0o100644, library)]
    if watcher:
        files += [("/WATCHER.BIN;1", "extendrr_asleep.so", 0o100644, watcher), ("/ASLEEP.BIN;1", "asleep", 0o100555, asleep)]
    if look:
        files += [("/LOOK.BIN;1", "storage_look", 0o100555, look)]
    return files


def packed(name, data):
    """The bytes as they lie in the image: the same library always gives the same ones, so no time goes in."""
    return gzip.compress(data, 9, mtime=0) if name.endswith(".gz") else data


def unpacked(name, data):
    return gzip.decompress(data) if name.endswith(".gz") else data


def check_kind(script, out, library, injector, watcher, asleep, look):
    """The script, the files and the folder have to be of one kind."""
    text = open(script, encoding="utf-8", errors="replace").read()
    waits = "\nWATCHER_SRC=" in text
    if bool(watcher) != bool(asleep):
        sys.exit("--watcher and --asleep belong together")
    if waits != bool(watcher):
        sys.exit("this script waits for both SHIFT buttons: it needs --watcher and --asleep" if waits else "this script does not wait: no --watcher, no --asleep")
    if waits and look:
        sys.exit("--storage-look goes with the normal stick only")
    if ("asleep" in os.path.basename(os.path.dirname(os.path.realpath(out)))) != waits:
        sys.exit("the stick that waits goes into a folder with asleep in its name, and no other stick does: %s" % out)
    if waits or look:                                   # the script refuses a file it does not know: better here than on the player
        for path in (injector, library, watcher, asleep, look):
            if path and hashlib.sha1(open(path, "rb").read()).hexdigest() not in text:
                sys.exit("the script does not have the checksum of %s" % os.path.basename(path))


def is_input(out, path):
    """Is it the same file, also by a link or by another name?"""
    try:
        return os.path.samefile(out, path)
    except OSError:
        return os.path.realpath(out) == os.path.realpath(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--key", required=True, help="your own XDJ-RR 1.08 key file (never published)")
    ap.add_argument("--script", required=True, help="autoexec.sh")
    ap.add_argument("--injector", required=True, help="rbp_inject")
    ap.add_argument("--library", required=True, help="extendrr_<build>.so (stored as <its name>.gz)")
    ap.add_argument("--watcher", help="only for the stick that waits: extendrr_asleep.so")
    ap.add_argument("--asleep", help="only for the stick that waits: asleep")
    ap.add_argument("--storage-look", help="only for a private test stick: storage_look")
    ap.add_argument("--out", required=True, help="output autoexec.bin")
    ap.add_argument("--check-updater", help="optional: official XDJRR.UPD 1.08 to verify the key")
    a = ap.parse_args()
    for path in (a.key, a.script, a.injector, a.library, a.watcher, a.asleep, a.storage_look, a.check_updater):
        if path and is_input(a.out, path):             # a slip in the command must not cost anybody the key
            sys.exit("--out is one of the files that go in: %s" % a.out)

    check_kind(a.script, a.out, a.library, a.injector, a.watcher, a.asleep, a.storage_look)

    import pycdlib
    key = load_key(a.key)
    if a.check_updater:
        check_key_against_updater(key, a.check_updater)

    files = contents(a.script, a.injector, a.library, a.watcher, a.asleep, a.storage_look)
    iso = pycdlib.PyCdlib()
    iso.new(interchange_level=1, vol_ident="UsbAuto", rock_ridge="1.09", sys_ident="LINUX")
    blobs = {}
    for iso_path, rr_name, mode, path in files:
        data = packed(rr_name, open(path, "rb").read())
        blobs[rr_name] = data
        iso.add_fp(io.BytesIO(data), len(data), iso_path=iso_path, rr_name=rr_name, file_mode=mode)
    buf = io.BytesIO()
    iso.write_fp(buf)
    iso.close()
    enc = crypt_sectors(buf.getvalue(), key)

    # Round trip: decrypt, reopen, compare every file and its mode.
    chk = pycdlib.PyCdlib()
    chk.open_fp(io.BytesIO(crypt_sectors(enc, key, decrypt=True)))
    for _, rr_name, mode, path in files:
        got = io.BytesIO()
        chk.get_file_from_iso_fp(got, rr_path="/" + rr_name)
        if got.getvalue() != blobs[rr_name] or unpacked(rr_name, got.getvalue()) != open(path, "rb").read() or chk.get_record(rr_path="/" + rr_name).rock_ridge.get_file_mode() != mode:
            sys.exit("round trip FAILED: %s did not come out as it went in" % rr_name)      # no assert: python3 -O leaves those out
    chk.close()
    open(a.out, "wb").write(enc)
    print("autoexec.bin: %d bytes, round trip verified" % len(enc))


if __name__ == "__main__":
    main()
