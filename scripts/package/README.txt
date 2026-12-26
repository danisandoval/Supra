{port} {version} (build {commit})
==============================

{port} is a native Windows port of the Sega Saturn game Sega Touring Car Championship. No game data ships with it:
it reads everything from your own disc image while it runs, and never copies or unpacks it.

What you need
- Windows 10 or 11, 64-bit, with a Direct3D 12 graphics driver.
- Your own disc image of the game as a .chd file, made from a disc you own.

First start
1. Unzip this folder anywhere you can write to.
2. Tell the port where your disc image is, one of:
   - put the .chd file in this folder (beside supra.exe), or
   - open supra.ini and set its full path under [game], for example
       disc = D:\Saturn\Game.chd
     (quotes around the path are fine; a relative path is read from this folder).
3. Double-click supra.exe. It plays full screen. If something is wrong a message box says what; if no disc image
   is found, it lists every place it looked.
On the first start the settings menu opens by itself, once.

Keys
- Arrows: move. Enter: Start.
- Z X C: A B C.   A S D: X Y Z.   Q W: L R.
- A gamepad works too.
- F1, or the pad's Back / View button: the settings menu (the game pauses while it is open).
- Esc quits.

Original and enhanced
The settings menu chooses how the game is shown and run; supra.ini holds the same settings.
- Original (RESOLUTION set to ORIGINAL, or resolution = original): the Saturn's own 320x240 picture at 4:3, the
  game logic at 30 steps a second, as on the console.
- Enhanced (the default): the HD version, the 3D scene drawn at a high resolution (up to the window's size) with
  a depth buffer and perspective-correct, filtered textures; widescreen with a wider view (Hor+), the HUD kept at
  its 4:3 proportions; the course drawn further ahead, with no pop-in near the car.
- The CRT version (the VERSION row, or display = crt): the picture through a CRT shader, with scanlines, a phosphor mask and glow,
  and at 120 or 240 Hz an optional beam simulation for a CRT's motion clarity.
- Game logic at 60 (the default in the enhanced mode): the game's own step every field instead of every second
  one, for smoother motion. The GAME LOGIC row of the settings menu sets it back to 30.
- The SCREEN row switches between full screen and a window.

Extras
Under GAME in the settings menu, all off until you choose them:
- MUSIC: any of the disc's race songs in every race. The qualifying heat has no music, as in the original.
- BONUS set to ALL: the cars, courses and modes a finished game unlocks. On the Saturn side's car select, X picks the
  Sega Racing Prototype, Z on the Toyota Supra the Celica GT-Four and Z on the Alfa Romeo the Lancia Delta.
- EVENT: the Christmas, Valentine's (Hit & Run) or April Fools event, as GLOBAL NET EVENT on the Saturn side's menu.
The last line of the settings menu, QUIT TO WINDOWS, closes the game.

Where things live (all in this folder)
- supra.ini    your settings, with a comment on each. Edit it while the game is closed; it is made again with its
               defaults if you delete it.
- supra.sav    your saves, written each time the game saves. Delete it to start over.
- supra.pads   written beside supra.sav when a ghost is saved with the game logic at 60; keep the two together.
- local\logs\  a crash report, if the program ever crashes.

Updates
At a start, {port} asks GitHub whether there is a newer release. If there is, it asks you once whether to update.
Yes downloads it from this project's GitHub releases, checks it, puts it in place of supra.exe (with this README,
LICENSE and the notices) and starts again; supra.ini, supra.sav and supra.pads are kept. Not now asks no more
about that release. To turn the check off, set check_updates = false under [game] in supra.ini.

Options for one run
supra.exe takes options on a shortcut's Target line or on a command line, for example:
  supra.exe --fullscreen off --scale 4
  --disc <file.chd>     another disc image       --fullscreen on|off   full screen or a window
  --save <file>         another save file        --scale N             window size (N x 240 lines)
  --tick 30|60          the game logic rate      --mute                no sound
They last for that run only; supra.ini keeps the settings.

Licence
{port} is free software under the GNU General Public License version 3 (LICENSE in this folder).
THIRD_PARTY_NOTICES.txt names the libraries built into supra.exe (SDL, libchdr and the decoders it brings) and
gives their licences. Sega Touring Car Championship is Sega's; this port holds none of its data.
