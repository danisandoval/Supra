# Input scripts

Pad presses for the oracle (`tools/oracle/run_trace.ps1 -InputFile`) and the port (`run --input`), one press per
line, in oracle frames from power-on. They are the game's own recordings: keep them here once made (they hold no
game data, only button names and frame numbers).

```
# '#' starts a comment
1200 P1_Start                 # one frame
1300-1310 P1_A                # held from frame 1300 to 1310
2000-2600/30x2 P1_Right       # from 2000 to 2600, every 30 frames, held 2 frames
2100 P1_A,P1_Up               # several buttons in one frame
```

Button names are the ones the oracle's core accepts (`buttons.txt` in any run's output folder), with `_` for a space.

The port lines a script up with game events, not frame numbers (it has no BIOS boot and loads at once): see
docs/porting.md "Checking a port" and Stratos's `src/app/input_script.h`. Stratos's own scripts
(Stratos's `tools\oracle\inputs\`) are Sega Rally's and are no use for another game except as examples.
