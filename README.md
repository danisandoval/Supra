# Supra

Supra is a native Windows version of **Sega Touring Car Championship** for the Sega Saturn, rebuilt for modern PCs:
the original game, field for field, with a high-resolution widescreen picture, a CRT mode and 60 Hz game logic.

### [Get the latest release here](https://github.com/danisandoval/Supra/releases/latest)

### This repository and its releases contain no game data. You need your own copy of Sega Touring Car Championship (USA) to play.

### How Supra was made

Supra was built with AI coding agents (Anthropic's Claude) working under strict, automated checks. The
game's SH-2 program was decompiled with Ghidra and hand-ported, function by function, to new C++. Every mode and
every screen was compared, frame by frame and by memory, against the original game running in an emulator
(Mednafen's Saturn core in BizHawk), saves included, byte for byte.

## Table of Contents

- [System Requirements](#system-requirements)
- [How to Install](#how-to-install)
- [Features](#features)
  - [Plug and Play](#plug-and-play)
  - [Settings Menu](#settings-menu)
  - [Extras](#extras)
  - [The Original Game, Exactly](#the-original-game-exactly)
  - [HD Version](#hd-version)
  - [CRT Version](#crt-version)
  - [60 Hz Game Logic](#60-hz-game-logic)
  - [Sound](#sound)
  - [Portable](#portable)
- [Known Issues](#known-issues)
- [FAQ](#faq)
- [Building](#building)
- [Libraries Used and Special Thanks](#libraries-used-and-special-thanks)

## System Requirements

- **Operating system:** Windows 10 or 11, 64-bit.
- **Graphics:** a graphics card and driver with Direct3D 12 and Shader Model 6.5.
- **Game:** your Sega Touring Car Championship (USA) disc image as a `.chd` file.

Keep your graphics driver up to date: most startup problems come from old drivers.

## How to Install

1. Make a `.chd` image of your own Sega Touring Car Championship (USA) disc.
2. Download `Supra-<version>-win64.zip` from the [releases](https://github.com/danisandoval/Supra/releases/latest)
   and unzip it anywhere you can write to.
3. Put the `.chd` beside `supra.exe`, or set its path as `disc = ...` under `[game]` in `supra.ini`.
4. Start `supra.exe`. Windows may warn that the program is not signed: choose **More info**, then **Run anyway**.

> **Note:** only the USA release is supported. If no image is found, Supra lists every place it looked.

## Features

#### Plug and Play

Point Supra at your disc image and play. There is no emulator to set up and no BIOS: Supra is a native program that
reads the game's program data, models, textures, courses, sounds and music from your disc while it runs, and never
copies or unpacks it.

#### Settings Menu

Press **F1** on the keyboard or **Back** on the controller, anywhere in the game, to open the settings, drawn in the
game's own style with its fonts. The game pauses while it is open. Each row says what it does and whether it applies
now or after a restart; your changes are saved to `supra.ini`, comments kept. Editing `supra.ini` by hand still works.
The last line, **QUIT TO WINDOWS**, closes Supra.

#### Extras

Under GAME in the settings menu, all off until you choose them:

- **MUSIC**: any of the disc's race songs in every race, changed even while you drive. The qualifying heat has no
  music, as in the original.
- **BONUS = ALL**: everything a finished game unlocks. The setting itself writes nothing to your save; what you
  win and the times you set with it on are saved as usual. On the Saturn side's car select, X
  picks the Sega Racing Prototype, Z on the Toyota Supra the Celica GT-Four and Z on the Alfa Romeo the Lancia Delta;
  the Exhibition race plays the Sega Rally song.
- **EVENT**: the game's three dated events, Christmas, Valentine's Hit & Run and April Fools, as GLOBAL NET EVENT at the
  end of the Saturn side's menu.

#### The Original Game, Exactly

Supra's game code is a function-by-function port of the game's own program. The Championship on the Saturn side and
the Arcade side, Time Attack, the 2-player VS Race, Car Set Up, Records and Options are all there, with the menus, the
attract mode, the replays, the saves and the unlockable extras, and every screen was checked against the original. The
original picture is kept too: the Saturn renderer at the game's own resolution, bit for bit.

#### HD Version

- Any internal resolution up to 8x the Saturn's, or the window's own size: 4K and beyond.
- Widescreen (16:9, 16:10, 21:9) with a Hor+ field of view. The HUD keeps its 4:3 proportions, anchored left, centre
  and right (`hud = race | fixed | stretch`).
- A modern 3D renderer: perspective-correct textures, a real depth buffer, and every model drawn in floating point from
  the game's own model data, in place of the Saturn's integer screen maths.
- The course drawn further ahead with no pop-in near the car (or the whole course), trackside objects and spectators
  across the whole wide picture, and the cars at their best level of detail at every distance (`DETAIL = GAME` brings
  back the original's).
- Crisp car shadows laid on the road under each car, in the shape of the game's own.
- Nearest, bilinear or anisotropic texture filtering.

#### CRT Version

The game at its own resolution (1x, or 2x for less shimmer) shown through Supra's own CRT shader: scanlines, an
aperture-grille, slot or shadow mask and glow. Every picture is presented at a steady moment of the refresh. On a
120 Hz or 240 Hz display, an experimental beam simulation draws the picture like a CRT's beam, for sharper motion.

#### 60 Hz Game Logic

The Saturn game steps its world 30 times a second. With `GAME LOGIC = 60` (the default) the game's own step runs every
field, with its constants converted: real 60 Hz motion, not interpolation. Races, the attract mode, 2-player and every
screen run at it. `GAME LOGIC = 30` is the original rate.

#### Sound

The game's sound driver is reimplemented natively: its commands and its sound data played by Supra's own mixer, with
the console's effects approximated natively. The music plays from your disc's CD audio tracks.

#### Portable

Settings (`supra.ini`) and saves (`supra.sav`, the console's system memory) live beside `supra.exe`, so the folder can
be moved or copied. The only network connection is the update check at a start (GitHub's latest release; turn it off
with `check_updates = false` under `[game]`), and crash reports stay on your machine.

## Known Issues

- The CRT beam simulation is experimental and needs a 120 Hz or faster display.
- A replay or ghost saved with the game logic at one rate and played at the other drifts slightly from its line.
  Played at the rate it was recorded, it is exact.
- Small timing differences from the console's CPU are not modelled: a few transitions can come one field early or late.
- The console's "Check your Segasaturn's internal clock" screen is skipped: Supra goes on as if YES was chosen.
- The program is not code-signed, so Windows SmartScreen warns on the first start. Each release lists the SHA-256 of
  its files.

## FAQ

#### Is this an emulator?

No. Supra emulates no Saturn CPU, video or sound chip. The game's logic is ported to new C++, its pictures are drawn
with Direct3D 12 and its sound by a native mixer; every model, texture, course and sound is read from your disc at run
time. The download contains no game data, no BIOS and no game binary.

#### Which version of the game do I need?

The USA release of Sega Touring Car Championship, as a `.chd` disc image. Other regions are not supported.

#### Does it need the Saturn BIOS?

No.

#### Does it need a backup cartridge?

No. The game saves to the console's system memory, kept in `supra.sav`.

#### The game does not start or reports a problem. What should I do?

Started from `supra.exe`, it says what went wrong in a message box. Update your graphics driver. If it still fails,
open an issue with that message and, if there is one, the crash report from `local\logs`.

## Building

You don't need to build Supra to play it: download a [release](https://github.com/danisandoval/Supra/releases/latest).
To build it yourself, see [BUILDING.md](BUILDING.md). `SOURCE_COMMIT.txt` names the exact commit this source comes
from.

## Libraries Used and Special Thanks

- [SDL3](https://github.com/libsdl-org/SDL) for the window, input and sound.
- [libchdr](https://github.com/rtissera/libchdr) with its decoders ([dr_flac](https://github.com/mackron/dr_libs) and
  others) to read the disc image.
- [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler) to build the shaders.
- [Stratos](https://github.com/danisandoval/Stratos) (Sega Rally Championship) and
  [Kamata](https://github.com/danisandoval/Kamata) (Ridge Racer V), my earlier ports, for the engine, the
  PC features and the Direct3D 12 layer.
- [Ghidra](https://github.com/NationalSecurityAgency/ghidra) to read the game's program, and
  [BizHawk](https://github.com/TASEmulators/BizHawk) with Mednafen's Saturn core as the reference Supra was checked
  against; neither is part of Supra.
- Third-party components and their licences: [third_party/PROVENANCE.md](third_party/PROVENANCE.md).

Supra is free software under the GNU General Public License version 3 (see [LICENSE](LICENSE)). Supra is not
affiliated with or endorsed by Sega. Sega Touring Car Championship is a trademark of SEGA Corporation.
