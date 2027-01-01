# The loader: whose work it is, and what is changed

It comes from [RRMODS](https://github.com/DJJohanLi/RRMODS) by Johan Li and contributors, GPL-3.0-or-later. It only starts ExtendRR's
library on the player and knows nothing of what that does.

| File | Whose, and what changed since the source of RRMODS v1.1.0 |
|---|---|
| `rbp_inject.c` | Johan Li's, **changed** by Nic Pittman, December 2026: it works on the player's program of firmware 1.08 and on nothing else, and looks at that itself; it never waits without an end; a crash, a hang and another stop signal are told apart from success, and the player's registers and memory are put back after each of them; it begins only when the thread stands at a system call, where nobody misses the floating point registers that the call uses. The call itself, `dlopen` by ptrace, is as it was |
| `inject_call.h` | the part of it that stops the player, makes the call and lets go, in a file of its own, so that `tests/host_inject_test.c` can try it. The sequence is Johan Li's |
| `sha1.h` | new, by Nic Pittman, December 2026, after the public standard FIPS 180-4 |
| `rbp_inject` (built from it) | up to the private build 0.8.14 it was byte for byte the program RRMODS has carried since v1.0.16 (610,688 bytes, SHA-256 `720d100befb8065ddbeb12cde7d07178ba9d74819958bf05fa90570ee786cc5e`). Now it is a new one |
| `autoexec.in.sh` | Johan Li's, **changed** by Nic Pittman, December 2026: the name ExtendRR in files and folders, with the older names still read; fewer syncs of the stick while loading; more lines of settings, and the minus sign in them; it also sees another loaded version whose name has dots, dashes or capitals; what the player's memory is made of goes into the log, read only; on any player but an XDJ-RR with firmware 1.08 it does nothing at all; one loader at a time; the settings in use are replaced in one step; the log tells "the library is in" from "it is ready" |

`tools/pack_autoexec.py`, which packs the two and the library into `autoexec.bin`, is Johan Li's too, **changed** by Nic Pittman, December 2026 and January 2027: the library's name, a check of which files belong together, and the
library is packed with gzip.

## Building rbp_inject again, also with another C library

It is linked statically, so parts of glibc and of GCC's runtime are inside. Their licences let everybody put in a changed version. All that is
needed for it is here, in this folder, and one command:

```sh
arm-linux-gnueabi-gcc -static -O2 -Wall -o rbp_inject src/loader/rbp_inject.c
```

Another glibc: add `--sysroot` or `-L` with its folder. `build.sh` puts the SHA-1 of whatever comes out into `autoexec.sh`, so a changed one is
accepted by the script. Which versions are in the one we carry, and where their source is: `THIRD_PARTY_NOTICES.md`, "In what is built".
