# Using it

It is a Jupiter Ace : a Z80 at 3.25MHz, Forth, 32 x 24 characters that can be redefined, a speaker and tapes.

## On a PC

```
make -C source/ace emulator
build/ace -load software/Frogger.tap
```

It needs a C compiler, CMake and SDL3. `build/ace --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | A tape or snapshot on the storage : start it |
| `-load <file>` | The same, from anywhere on the PC |
| `-tape <file>` | A tape, but don't start it |
| `-ram <n>` | `3`, `19`, `35` or `51` : how many K it has |
| `-colour` | With ETI's colour board |
| `-nopsg` | Without the AY-3-8910 |
| `-slow` | Tapes take as long as real ones |
| `-turbo` | The Z80 as fast as there is time for |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type this once it is ready. `\n` is ENTER |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Starting a game

Ctrl-F11 opens the menu. "Start a file" takes a `.tap`, a `.wav` or a `.ace`.

A tape is loaded, and the word that seems to start it is run : `RUN`, `GO`, or the newest one. **If nothing happens**, type `vlist` to see its words, the newest first, and then the likely one. Few say which it is.

A `.wav` is a recording of a real tape. It is listened to first, which takes a few seconds.

By hand, choose "Tape" in the menu, then type `load name`. Any other name lists what is on the tape.

## The emulator's own keys

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | Restart |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## The Ace's keys

Letters, numbers and signs give what is on your own keyboard. These are different :

| PC | Ace | PC | Ace |
| --- | --- | --- | --- |
| Ctrl | SYMBOL SHIFT | Escape | BREAK |
| Arrows | The cursor, SHIFT 5 to 8 | Backspace, Delete | DELETE, SHIFT 0 |
| Caps Lock | CAPS LOCK, SHIFT 2 | Home | DELETE LINE, SHIFT 1 |
| Insert | INVERSE VIDEO, SHIFT 4 | Tab | GRAPHICS, SHIFT 9 |

**A gamepad** is keys, and "Pad" in the menu says which. "Joystick" is no keys : it is Boldfield's joystick, and the one of the AY-3-8910's board.

| | Left, right, up, down | Buttons |
| --- | --- | --- |
| 5 6 7 8 | 5 8 7 6 | Space, ENTER |
| Z X, M | Z X Q A | M, Space |
| A D W S, Z X Q A, A L | Those (A L Q Z) | Space, ENTER |

## The menu

Arrow keys move and change, and RETURN chooses. What you choose is kept in `ace.cfg`, which is in `/software/jupiter-ace` on the board.

- **Memory** needs a restart. 19K suits most.
- **ETI's colour board** : a few programs use it. The others stay black and white.
- **Tapes load** : "Fast" is at once. "Real" is as slow as one, and may help a game that won't load.
- **Z80** : "Turbo" gives it all the time that there is.

## Saving

"New tape, to save on" makes `tape1.tap`, or the next number, and puts it in (on the board, in `/software/jupiter-ace`). Then `save name` keeps your words, and `load name` gets them back. Saving adds to the end of the tape.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
