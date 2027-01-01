# Helping with ExtendRR

You do not have to write code to help. ExtendRR is made for one player, the Pioneer XDJ-RR with firmware 1.08, and what it needs most
is people who play on one.

- **Something went wrong, or worked?** [SUPPORT.md](SUPPORT.md) says what to send, and how to keep your song names private.
- **You have an XDJ-RR?** [Try a build on it](#try-a-build-on-your-player).
- **You want to change something?** Start with the next section.
- **You are looking for something to do?** [ROADMAP.md](ROADMAP.md#what-you-could-work-on) has a list, from an evening at your player to a new decoder.

## Change one thing and see it in ten minutes

You need Git and [Node](https://nodejs.org) 20 or newer. No player, no key, no firmware, and nothing to install after that. (Only the
Stems page and its tests need `npm ci`.)

1. Fork the repository, clone your fork, and in its folder run:

   ```sh
   cd studio
   npm start
   ```

2. Open <http://127.0.0.1:8080/studio/>. This is Studio, served from your own files.
3. Change some words in `FEATURES.md`, for example in the first paragraph below **Backspin and Rev Roll**. Load the page again and find
   Backspin in **Learn**: your words are there.
4. Change how the player's menu looks: in `source/src/mods/menu/tree_order.h` find `Less work for the player` and write something else.
   In **Emulator** press **Open menu**, open **Advanced** and turn to **Performance**. The emulator runs the real C code, so this is what the player would show.

Step 4 builds the C code for the browser again by itself. That takes about half a minute, and needs Clang with its `wasm32` target and
`wasm-ld` (or Rust's `rust-lld`). Without them Studio uses the build that comes with it, and the terminal says so.

Then run the tests for what you changed ([Tests](#tests)) and [send it](#send-a-pull-request).

| You want to change | Go on here |
|---|---|
| A mod of your own | [EXTENDING.md](EXTENDING.md): one command makes a working one |
| Logs of your player, without names | [logs/README.md](logs/README.md) |
| Know why something is the way it is | [DEVELOPMENT.md](DEVELOPMENT.md) |
| Anything, and you do not know where it is | [ARCHITECTURE.md](ARCHITECTURE.md), the map |
| Studio, the website | [studio/CONTRIBUTING.md](studio/CONTRIBUTING.md) |
| The mod itself, in C | [source/README.md](source/README.md) to build and test, [source/AGENTS.md](source/AGENTS.md) for the rules |

**A build that loads on a player** needs a key and four library files from your own unit. We cannot give them to you or help you get them. You do not
need them to take part: change it, test it and see it in Studio, then send a pull request. We build it and somebody tries it on a player.
For something large, open an issue before you start. It saves you work if somebody is on it already.

## What we hold on to

1. The sound never dies. No feature is worth a gap.
2. RAM only. Nothing is ever written to the player's own storage.
3. A module checks the player's code before it touches it, and stays off if anything is different.
4. Nothing that exists is removed or hidden without asking.
5. New features are off until they have run on a real player.
6. Nothing of Pioneer's or AlphaTheta's goes in: no firmware, keys, code, texts or pictures. No music, samples or clips of other people either.

## Try a build on your player

- At home first, with the amp turned down. Not in a set.
- Everything runs in RAM. Power off and on, and the player is stock again.
- Both SHIFT buttons held for half a second switch all mods off. SHIFT + BACK leaves any screen of ours.
- "It works" helps as well. Say which player features you used and for how long.

## Tests

Three commands, from the root of the repository. Each one ends with `ALL PASS` or `FAILED` and the names of what failed.

| Command | When | What it tests | Takes |
|---|---|---|---|
| `make quick` | while you work, after every change | only what your change touches | seconds to 3 minutes; 6 when most of Studio uses the file |
| `make check` | before you send your change | all player-code tests that this computer can run and all Studio tests, without those of the Stems page | about 11 minutes |
| `make player` | before a build goes on a stick | everything, in Docker, on a frozen copy of the tree | an hour or more on a laptop |

- **`make quick`** asks Git what you changed, or compares with a folder: `make quick BASE=../the-tree-before`. The compiler says which C tests a file
  belongs to, the imports say it for Studio. When that is not certain, it runs more tests and names the file that is the reason. C code that only
  the emulator tests run is named as well: test it with `docker_test.sh modes`, below.
- **`make check`** remembers which player-code tests passed. A test whose program is byte for byte the one that passed is not run again and says
  `unchanged, passed at` with the time. Tests that use the time, threads, files, chance or other programs always run, and so do all Studio tests.
  `make check AGAIN=1` runs all of them. Passed tests are remembered for a month in `~/.cache/extendrr-tests`; you can delete that folder.
- **`make player`** remembers nothing. Only this run is enough for a build that somebody plays on. `quick` and `check` never make a package.
- **Side by side.** The tests run several at once, as many as your computer has room for. A test that fails beside the others runs once more alone, that
  result counts, and the output says so. In a player-code test a memory fault, a data race or a crash counts at once. `HOST_JOBS=1 make check` runs the
  player-code tests one after another.

`make quick` and `make check` need a C compiler, Python 3 and Node 20; `make player` needs Docker as well. On GitHub, each pull request runs the
player-code tests and Studio's tests by itself (`.github/workflows/tests.yml`). The emulator tests run on our own computers.

### One test by name

You need the first two rows for almost everything.

| What | Command | Needs | Takes |
|---|---|---|---|
| Studio | from `studio/`: `node tools/run-tests.mjs menu config` (words from the file names), all of it: `npm run check`, with the Stems tests (once before: `npm ci`) | Node 20, 4 GB of memory | seconds; all of it 2 to 5 minutes |
| C modules | from `source/`: `HOST_ONLY=1 HOST_TESTS="settings guide" sh tools/test_host.sh`. Without `HOST_ONLY` the loader and packing tests run too, without `HOST_TESTS` every module | a C compiler. On a Mac four of them are left out and say so: they need Linux, `docker_test.sh host` runs them | seconds for each |
| Studio in a browser | from `studio/`: `STUDIO_STEPS=configure npm run check:browser`, or all steps without `STUDIO_STEPS` | Chrome and Playwright | seconds for each step |
| C modules with the memory and race checkers | from `source/`: `sh tools/docker_test.sh host settings guide` | Docker with 3 GB | a minute for each |
| Emulator, quick | from `source/`: `sh tools/docker_test.sh modes start home menu` | Docker with 3 GB | minutes |
| Emulator, like the player | from `source/`: `sh tools/docker_test.sh player start home menu` | Docker with 3 GB | minutes |
| Everything the emulator has | from `source/`: `sh tools/docker_test.sh full` | Docker with 6 GB | an hour or more |
| The map names only what exists | from `source/`: `sh tools/check_repo_guide.sh` | nothing | a second |

After a change to C code that Studio runs, build its emulator again: `sh wasm/build-menu.sh` from `studio/`.

Quick or like the player? Use `modes` while you work: it runs many tests side by side and finds faults soonest. Use `player` before you
send your change: every test gets what an XDJ-RR has, 512 MB of memory and a Cortex-A9 processor, and nothing more. Neither shows speed,
gaps in the sound or touch. Only a real player does. The emulator on Linux without Docker: [source/README.md](source/README.md#building).

**Memory.** Every test has a limit, so that a fault cannot take your whole computer:

- Studio's tests stop at 1.5 GB for each file and say `MEMORY`. Look for the cause; do not raise the limit.
- Always start them with `tools/run-tests.mjs` or `npm`. It runs only as many side by side as your computer has room for.
- Do not compare whole screens in a test. A failed comparison of 384,000 pixels once took more than 6 GB. Count the pixels that differ.
- `cdjview.test.js` once took all the memory of a computer. One green run does not prove that this is repaired.
- On a small computer: `STUDIO_TEST_JOBS=1` runs one file at a time, `DOCKER_TEST_MB=1500` keeps the container small.

**On Windows.** Use WSL 2 with Ubuntu, and Docker Desktop with its WSL 2 setting on. Clone the project inside WSL (`~/extendrr`, not `/mnt/c/...`,
which is many times slower), and every command on this page works there as on Linux. To change only Studio, Node 20 in PowerShell is enough:
`node tools/run-tests.mjs menu config` from `studio\`. The two tests that build WebAssembly again (`clips`, `setvideo-vj`) need WSL.
Nobody has run this on Windows yet. If something trips you up, please open an issue: that is a contribution too.

## Tell us how your player performs

Only one XDJ-RR has been measured so far. Numbers from yours are worth as much as code:

1. Menu > Advanced > **Test mode: SUPPORT**, then switch the player off and on. Menu > Advanced > Tests: **Quick check**, then **Full check, hands off**.
2. `node studio/tools/add-log.mjs <the folder ExtendRR_LOG on your stick>` makes copies without names. [logs/README.md](logs/README.md) says what is in them.
3. Send them as a pull request, with the year your player was made if you know it.

For a change that costs or saves time, put the numbers of the same test from before and after into your pull request. The longest block of sound counts, not the average.

## Send a pull request

- One topic for each pull request, as small as it can be.
- Say what you ran and what came out. Say plainly whether it ran on a player: "tests only" is fine, and we will find somebody to try it.
- A change to how something looks needs a picture from Studio, before and after.
- Green before you send it: `sh tools/test_host.sh` in `source/`, `npm run check` in `studio/`
  (once before: `npm ci`, for its Stems tests), and `source/tools/check_no_secrets.sh`. `make check` runs the first two, without the Stems tests.
  For C code that the player runs, `docker_test.sh player` with the modes you touched as well.

**AI coding assistants are welcome.** Much of ExtendRR was written with them. Point yours to [AGENTS.md](AGENTS.md), read what it wrote
before you send it, and say that you used one. You answer for the change, and only a person can say how it sounds.

## Licence and credit

ExtendRR is by Nic Pittman, built on RRMODS by Johan Li and contributors, under [GPL-3.0-or-later](LICENSE). What you send in comes under the same
licence, and you need the right to give it. Code from elsewhere keeps its notice and needs a licence that fits; add it to
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Contributors are named in the credits, under the name they choose.
A fix that helps [RRMODS](https://github.com/DJJohanLi/RRMODS) as well is worth offering there too.
