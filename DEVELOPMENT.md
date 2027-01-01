# Why ExtendRR is built this way

The ideas behind ExtendRR, by Nic Pittman, and what we learned while building it. How the code is laid out is in [ARCHITECTURE.md](ARCHITECTURE.md),
facts about the player are in [HARDWARE.md](HARDWARE.md).

> **Stock simplicity. Professional reliability. Optional depth.**
>
> Someone should be able to use an ExtendRR-equipped player for an entire set without realising it's modified. But when they deliberately explore
> its capabilities, it should feel like an entirely new instrument.

This is a musical instrument, not just a software application.

## Principles

**Performance**

- Audio is sacred. Drop animation frames, defer background tasks and disable nonessential processing before risking audio dropouts.
- Disabled means disabled. Features that are switched off shouldn't consume meaningful CPU, memory or initialise unnecessary hooks.
- Optimise worst-case performance. Average CPU usage means little if occasional spikes interrupt playback.
- Degrade gracefully. Under resource pressure, reduce visualiser quality, waveform refresh rates and background processing.
- Fail independently. A broken visualiser should never take down a deck.
- Preserve reversibility. Keep stock functionality accessible and modifications removable.
- Measure everything. Test combinations, not just features.

**Playing**

- Muscle memory is king. Existing controls behave predictably unless the user deliberately enters another mode.
- One glance should be enough: BPM, playback state, active deck, effects and who has the controls.
- Every mode needs an escape: BACK, SHIFT + BACK, both SHIFT.
- Never silently reassign controls. Especially EQ, crossfader, jog wheels and performance pads.
- Avoid menu diving during performance. Frequently used actions deserve shortcuts.
- Design for darkness, peripheral vision and imperfect attention.
- Make complexity optional. A first-time user should feel comfortable without knowing that another hundred features exist.

**Music**

- Every feature should have a musical purpose. Ask what a DJ can actually achieve with it during a set.
- Expressive controls over excessive parameters. Excellent defaults.
- Allow experimentation without destroying the current mix.

**Product**

- Studio is the place to experiment, the player is the place to perform.
- Separate experimental capability from production readiness.
- Never confuse passing emulator tests with physical hardware validation.

## Decisions, and why

| Decision | Why |
|---|---|
| It runs beside the player's program, in RAM, and replaces nothing on disk | Power off is always the way back. Nothing can be broken for good |
| Every address is checked before it is changed, all of a mod's places or none | A wrong guess about the firmware must end in "this mod is off", never in a crash |
| All screens are drawn on the player's second layer | It lies on top at no cost, and the player's own screen stays whole below it |
| Work happens on a slow turn, four times a second, or in threads of low priority | The sound thread and the screen thread have no time to give away |
| A watchdog looks after that slow turn | It once stood still in a session, and settings had no effect any more. Now a second thread takes over, and the log says where it stood. What caused it is still open |
| Studio runs the same C code as the player | A picture or a menu that is right there is right on the player. There is no second version to keep in step |
| The same source gives the same file, byte for byte | A test result belongs to exactly one library |
| Every claim has a mark: MEASURED, READ or GUESS | It keeps wishes out of the documents |

## What we found out

- **The largest savings were hidden work.** The player draws its own screen under ours: about 25 % of one core. It goes on calculating REVERB after OFF:
  10 to 13 % of the other. Letting both rest gave more than any faster arithmetic.
- **Waiting is more dangerous than work.** The sound is calculated in a third of its time. What can break it is a lock or a slow stick at the wrong moment.
- **The graphics chip works, and the player hardly uses it.** Whole pictures, fills and enlarging pay off. Many small pieces cost more than the processor needs.
- **There is no video decoder to use.** The chip has one, the kernel has it switched off. Films use a format of our own.
- **All eight Beat FX were in the player.** Its switch reaches three.
- **The library of the player is from 2011.** A program built on a newer system asks for functions it does not have and does not load. The build refuses those names.
- **A test can take a computer down.** A failed comparison of whole screens once took more than 6 GB. Now every test has a limit, and pictures are compared by counting.
- **What the DJ says beats what the test says.** Most of the changes to the menu came from watching in the log where somebody turned back.

More about the machine, with proof for each line: [HARDWARE.md](HARDWARE.md#6-what-we-learned-the-hard-way).
