# Deer Avenger 3D for Apple Silicon and Modern Windows

[![Latest version](https://img.shields.io/github/v/release/PatrickWalshCreates/deer-avenger-3d-mac?label=version&color=ffc72e)](../../releases/latest)

Play your own copy of *Deer Avenger 3D* as a native program on an Apple Silicon Mac or a modern 64-bit Windows PC, rebuilt in C from your disc. No emulator, Wine or Rosetta.

![The launcher's first screen](docs/launcher.png)

This is an unofficial fan project. **It contains no game files.** You need an ISO image of your own English Deer Avenger 3D CD. The launcher translates the original program from that disc into code for your computer and builds the game there.

| | Download |
| --- | --- |
| Apple Silicon Mac, macOS 15 or later | [Deer-Avenger-3D-Mac.dmg](../../releases/latest/download/Deer-Avenger-3D-Mac.dmg) |
| Modern Windows (10 and 11, 64-bit) | [Deer-Avenger-3D-Windows-Setup.exe](../../releases/latest/download/Deer-Avenger-3D-Windows-Setup.exe) |

## About

The original 32-bit Windows game, translated to C and compiled to run natively on Apple Silicon and modern 64-bit Windows.

The translation is made on your computer, from your own disc. C code written for this project then takes the place of the old Windows and DirectX parts the game relied on: picture, sound, text, input and files. The game's own engine and logic stay as they were.

By PatrickWalshCreates. Built with the original [NFS Classics for Apple Silicon](https://github.com/sanyokkua/nfs-classics-pc-recompile) project by Oleksandr Kostenko (sanyokkua), with inspiration from my father and guidance from a very helpful AI.

## Install on a Mac

1. Download **Deer-Avenger-3D-Mac.dmg** from [Releases](../../releases/latest) and drag the app to Applications.
2. Open it. The app isn't notarized by Apple, so macOS blocks it the first time. Open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**.
3. Click **Choose Disc** and select your ISO. If Apple's free Command Line Tools are missing, the launcher offers to install them first.
4. After a minute or two, click **Play**.

You need an Apple Silicon Mac, macOS 15 or later, and 1.5 GB of free space while building. The finished game takes about 290 MB. It has been tested on one Mac so far, so reports from others are welcome.

## Install on Modern Windows

1. Download **Deer-Avenger-3D-Windows-Setup.exe** from [Releases](../../releases/latest) and run it. It needs no administrator. The program isn't signed, so Windows may say it protected your PC: click **More info → Run anyway**.
2. Open **Deer Avenger 3D** from the Start menu, click **Choose Disc** and select your ISO.
3. After a minute or two, click **Play**.

You need 64-bit Windows 10 or 11, a graphics card with a Vulkan driver, and 2 GB of free space while building. Everything needed to build is in the setup program. With both built-in and dedicated graphics, the game takes the dedicated card; **F1 → Display → Graphics Card** changes that. It has been tested on one Windows 11 PC so far.

## Updating

Replace the app with the new one (on Windows, run the new setup program), open it, click **Update from Disc Image…** and select your ISO again. Your saves and settings are kept.

## Controls

| Where | Input | Action |
| --- | --- | --- |
| Cabin | Arrow keys | Walk and turn; Down steps back |
| Cabin | Click | Use the calendar, weapon rack, TV or Hunt door |
| Hunt | Click the crosshair icon | Take aim |
| Hunt | Mouse, click | Aim, fire |
| Hunt | Arrow keys | Run; hold Shift to slow down |
| Hunt | Right-click | While aiming: the scope, if the gun has one, then stop aiming |
| Hunt | C, L | Call, lure |
| Hunt | 1, 2, 3 | Tracking, magnet and atomic fart |
| Hunt | Delete | Back to the cabin, or keep playing |
| Anywhere | F1 | Settings: picture, sound, walking speed, keys, cheats. The game waits while it is open |
| Anywhere | Alt+Enter (Windows) | Full screen or a window |
| Anywhere | Esc | Skip a video, or ask to quit |

## What works, and what doesn't yet

The cabin, changing seasons, hunting, sound, saving, the logo, intro and outro videos and the credits on the TV work. The original engine and game logic run unchanged, except that Bambo runs unless you hold Shift. For the original way, press F1 and set **Controls → Walking Speed** to **Slow**.

The **Cheats** page of the same menu unlocks every gun, keeps Bambo alive, makes any hit a kill and hands out endless farts. All are off at first, and none of them touch your saved trophies. Hunters you shoot with a cheat on still count.

- The picture is the original 640 × 480, scaled up.
- Not every hunt, weapon and season has been played through. If the game stops, the launcher opens again with the reason and keeps the log.

When you report a problem, attach `last-crash.log` from **More → Show Logs**. Please don't post game files.

Saves are in `~/Library/Application Support/Deer Avenger 3D/save`, on Windows in `%LOCALAPPDATA%\Deer Avenger 3D\save`. Removing the app or rebuilding the game keeps them.

## How it works

[`Launcher/build_game.py`](Launcher/build_game.py) checks the disc, translates the game's program and its 26 libraries from x86 to C, and compiles that with [`Static/`](Static), which answers the Windows and DirectX calls the game makes. The translator and base runtime come from [Need for Speed Classics PC for Mac](https://github.com/sanyokkua/nfs-classics-pc-recompile/tree/v0.1.2) by Oleksandr Kostenko and contributors.

To build the launcher, install the Command Line Tools and version 0.1.2 of that project's installer app, then run `Launcher/package.sh`. `Launcher/test.sh <disc.iso>` tests the result from start to finish. To work on the game code, put the disc image next to this file as `Deer Avenger 3.iso`, run `python3 Static/recompile.py` once, then `Static/test.sh` and the other `Static/*-test.sh` scripts.

The Windows version is built from the same code. [`Static/port.h`](Static/port.h) and [`Static/win`](Static/win) hold what differs in the game, [`Launcher/win`](Launcher/win) the launcher, build script and setup program. Its runtime and compiler come from [a fork of that project](https://github.com/PatrickWalshCreates/nfs-classics-pc-recompile): `tools/win_kit.py` there makes the kit. With Git Bash and `KIT` set to that folder, `Static/test.sh` and the others build and check the game, `Launcher/win/package.sh` makes the setup program, and `Launcher/win/test.sh <disc.iso>` tests the launcher.

## License

GPL-3.0-or-later, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The license covers this project's code and not the game. Deer Avenger is a trademark of its owner. This project is not affiliated with or endorsed by the game's developers or publishers.
