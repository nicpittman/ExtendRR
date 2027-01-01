#!/usr/bin/env python3
"""verify_autoexec.py -- opens autoexec.bin with the key and checks its files and modes against the build.

Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).

  python3 -I tools/verify_autoexec.py --key KEY --image build/autoexec.bin --script build/autoexec.sh \
      --injector build/rbp_inject --library build/extendrr_v1.2.3.so [--check-updater XDJRR.UPD]
  A private test image may also have --storage-look build/kernel_chip.

make_release_zip.sh runs it: the image is encrypted, so nothing else can tell whether an old one was left in build/.
Exit 0 = exactly these, 1 = not. Nothing of the key is printed. It is a check for whoever makes a release, not a signature.
"""
import argparse
import importlib.util
import io
import os
import sys


def packer():
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("pack_autoexec", os.path.join(os.path.dirname(os.path.abspath(__file__)), "pack_autoexec.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def members(image):
    """Name -> (name on the disc, mode, bytes) of all that the opened image holds."""
    import pycdlib
    iso = pycdlib.PyCdlib()
    iso.open_fp(io.BytesIO(image))
    found = {}
    for record in iso.list_children(iso_path="/"):
        if record.is_dot() or record.is_dotdot():
            continue
        name = record.rock_ridge.name().decode("ascii", "replace")
        if name in found or record.is_dir():
            raise ValueError("%s is in it twice, or is a folder" % name)
        short = "/" + record.file_identifier().decode("ascii", "replace")
        data = io.BytesIO()
        iso.get_file_from_iso_fp(data, iso_path=short)
        found[name] = (short, record.rock_ridge.get_file_mode(), data.getvalue())
    iso.close()
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    for name in ("key", "image", "script", "injector", "library"):
        ap.add_argument("--" + name, required=True)
    ap.add_argument("--storage-look", help="a private test image's storage_look or kernel_chip")
    ap.add_argument("--check-updater", help="the official XDJRR.UPD 1.08: is the key the player's?")
    a = ap.parse_args()
    pack = packer()
    key = pack.load_key(a.key)
    if a.check_updater:
        pack.check_key_against_updater(key, a.check_updater)
    try:
        found = {name: (short, mode, pack.unpacked(name, data)) for name, (short, mode, data) in members(pack.crypt_sectors(open(a.image, "rb").read(), key, decrypt=True)).items()}
    except Exception as error:                       # pycdlib has many of its own for an image that is none
        sys.exit("autoexec.bin does not open with this key: %s" % error)
    wanted = {rr_name: (iso_path, mode, open(path, "rb").read()) for iso_path, rr_name, mode, path in pack.contents(a.script, a.injector, a.library, look=a.storage_look)}
    if set(found) != set(wanted):
        sys.exit("autoexec.bin holds %s, not %s" % (", ".join(sorted(found)), ", ".join(sorted(wanted))))
    for name in sorted(wanted):
        if found[name] != wanted[name]:
            sys.exit("%s in autoexec.bin is not the one that was built: run build.sh" % name)
    print("autoexec.bin: opened, exactly the %d files that were built" % len(wanted))


if __name__ == "__main__":
    main()
