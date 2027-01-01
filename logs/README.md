# Logs from players

Here people can leave the logs of their XDJ-RR, without names. They show how different players, sticks and settings behave: how busy
the processors are, how fast the sticks read, what the tests measured, what went wrong. Anyone may read and analyse them.

One folder for each player, named after the code that ExtendRR gives it (`~a1b2`). The code is the same in every log of that player.
It is made from the player's network number, but the number cannot be read from it.

## What is in a log, and what is not

| Stays | Is taken out before it gets here |
|---|---|
| The texts that ExtendRR writes, times and numbers | Names of songs, artists, albums and playlists |
| Keys pressed, features on or off, errors | Names of your files and folders |
| The player: processor, memory, firmware, temperature | Everything ExtendRR did not write itself |
| The stick: maker, model, size, speed | Never written at all: its serial number and its name |

The same song has the same label everywhere in one contribution (`Song_3.mp3`), so a fault can still be followed.

## Leave a log

1. In ExtendRR, set **Log to USB** to ON (`log_usb = on`) and use the player. For numbers to compare, also start **Quick check** in Menu > Advanced > Tests.
2. Put the stick into your computer. The logs are in the folder `ExtendRR_LOG`.
3. In a copy of this repository:

   ```sh
   node studio/tools/add-log.mjs /path/to/the/stick/ExtendRR_LOG
   ```

   It writes cleaned copies into `logs/<your player>/` and changes nothing on the stick. It sends nothing. Give it single files if you want
   to leave only some.
4. **Read the copies**, then open a pull request with them.

Without Git: open `ExtendRR_LOG` in Studio, page **Diagnose**, choose **All logs without names**, and attach the ZIP to an issue.

**Your GitHub name is on the pull request or issue**, so people can see that the player is yours. What was in a pull request also stays in the
history of the repository after it is deleted here.

## Read them

```sh
node studio/tools/compare-players.mjs logs/*/        # the measured numbers of all players, side by side
```

This needs the folder of at least one player here.

The first lines of each log, `FINGERPRINT`, describe the player. [HARDWARE.md](../HARDWARE.md#7-compare-players) explains them.
