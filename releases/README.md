# Downloads

**ExtendRR for the Pioneer XDJ-RR with firmware 1.08.** The newest version is the one with the highest number.

| Version | File | |
|---|---|---|
| v0.9.2 (beta) | not out yet | It will stand here as `ExtendRR-v0.9.2.zip`. Until then you can [try ExtendRR in your browser](../README.md) |

## How to use it

1. Click the ZIP, then **Download raw file**, and unzip it.
2. Copy `autoexec.bin` and `ExtendRR.txt` to the top of a FAT32 stick, not into a folder.
3. Switch the player on, wait until it is ready, then insert the stick. [Every step](../docs/QUICKSTART.md)

Nothing is installed on the player. Switch it off and on without the stick, and it is stock again.

## Is it the right file?

`SHA256SUMS.txt` in this folder has the checksum of every ZIP. Compare it with yours: `shasum -a 256 <file>` on a Mac, `Get-FileHash <file>` in PowerShell on Windows, `sha256sum <file>` on Linux.

## For who makes a release

`source/tools/make_release_zip.sh` makes the ZIP. Put it here, add its line to `SHA256SUMS.txt`, and put its link in the table above. Attach the same file to a GitHub release with the tag `v<version>` too.
Then run `npm run releases -- --offline` in `studio/` and commit `js/releases.json`: Studio's list of versions. The site is not packed while the folder, the checksums and that list do not agree.
`source/tools/check_public.py` refuses any other file with a packed name, a wrong checksum, and a ZIP that is not a public package.
