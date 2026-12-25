# Deer Avenger 3D for Apple Silicon

Play your own copy of *Deer Avenger 3D* natively on an Apple Silicon Mac. No Windows, Wine or Rosetta.

![The launcher's first screen](docs/launcher.png)

This is an unofficial fan project. **It contains no game files.** You need an ISO image of your own English Deer Avenger 3D CD. The launcher translates the original program from that disc into Apple Silicon code and builds the game on your Mac.

## Install

1. Download **Deer-Avenger-3D-Mac.dmg** from [Releases](../../releases/latest) and drag the app to Applications.
2. Open it. The app isn't notarized by Apple, so macOS blocks it the first time. Open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**.
3. Click **Choose Disc** and select your ISO. If Apple's free Command Line Tools are missing, the launcher offers to install them first.
4. After a minute or two, click **Play**.

You need an Apple Silicon Mac, macOS 15 or later, and 1.5 GB of free space while building. The finished game takes about 290 MB. It has been tested on one Mac so far, so reports from others are welcome.

## Controls

| Where | Input | Action |
| --- | --- | --- |
| Cabin | Arrow keys | Walk and turn; Down steps back |
| Cabin | Click | Use the calendar, weapon rack, TV or Hunt door |
| Hunt | Mouse, click | Aim, fire |
| Hunt | Arrow keys | Move |
| Hunt | Right-click | Switch view |
| Hunt | C, L | Call, lure |
| Hunt | 1, 2, 3 | Tracking, magnet and atomic fart |
| Hunt | Delete | Back to the cabin, or keep playing |
| Anywhere | Esc | Skip a video, or ask to quit |

## What works, and what doesn't yet

The cabin, changing seasons, hunting, sound, saving, the logo, intro and outro videos and the credits on the TV work. The original engine and game logic run unchanged.

- The picture is the original 640 × 480, scaled up. Lighting and some blending are incomplete.
- Some on-screen text is missing.
- Not every hunt, weapon and season has been played through. If the game stops, the launcher shows the reason and keeps the log.

When you report a problem, attach `last-crash.log` from **More → Show Logs**. Please don't post game files.

Saves are in `~/Library/Application Support/Deer Avenger 3D/save`. Removing the app or rebuilding the game keeps them.

## How it works

[`Launcher/build_game.py`](Launcher/build_game.py) checks the disc, translates the game's program and its 26 libraries from x86 to C, and compiles that with [`Static/`](Static), which answers the Windows and DirectX calls the game makes. The translator and base runtime come from [Need for Speed Classics PC for Mac](https://github.com/sanyokkua/nfs-classics-pc-recompile/tree/v0.1.2) by Oleksandr Kostenko and contributors.

To build the launcher, install the Command Line Tools and version 0.1.2 of that project's installer app, then run `Launcher/package.sh`. `Launcher/test.sh <disc.iso>` tests the result from start to finish. To work on the game code, put the disc image next to this file as `Deer Avenger 3.iso`, run `python3 Static/recompile.py` once, then `Static/test.sh` and the other `Static/*-test.sh` scripts.

## License

GPL-3.0-or-later, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The license covers this project's code and not the game. Deer Avenger is a trademark of its owner. This project is not affiliated with or endorsed by the game's developers or publishers.
