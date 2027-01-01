# Security

## What counts

ExtendRR runs inside the player's own program, in RAM, and Studio writes files to a USB stick. Please report privately:

- a file on a stick (song, picture, settings, playlist, sample, film) that makes ExtendRR run code or write outside its folders;
- a way to make the loader accept another player, another firmware or a changed file;
- anything that writes to the memory that the player keeps after power off. ExtendRR never does that on purpose;
- a way to make Studio write or delete anything but the files it shows before you confirm, or send a file or a name anywhere;
- a key, a password or private data that is in the repository, a release or a log.

A crash, a frozen screen or a gap in the sound is a bug, not a secret. Those go into a normal issue: [SUPPORT.md](SUPPORT.md).

## How to report

Open the page **Security** of this repository and choose **Report a vulnerability**. Only the maintainers can read it.
Please do not open a public issue for it. If you do not see that button, open an issue that says only "private report, please contact me", without details.

Say what you did, with which version (Menu > Setup and help > Info) and which firmware. Send no firmware file, no key and nobody's music.
A log can hold names of songs: Studio's page **Diagnose** makes a copy without names.

One person looks after ExtendRR in their free time. You get an answer as soon as possible, but there is no promised time.

## What gets repaired

Only the newest release, for the XDJ-RR with firmware 1.08.

## What a release proves, and what it does not

Each release has SHA-256 sums. They show that your download is the file that was published. They do not show who built it:
releases are **not signed**. Download only from this repository: its folder [releases](releases/README.md) or its release page. Both have the same file.
