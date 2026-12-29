# Changes

## 29th December 2026 : version 1.2

- **On the SD card, the ROMs go in `/systems/roms/jupiter-ace`**, which were in `/roms`. **Everything else is in `/jupiter-ace`**, which was `/ace`. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/jupiter-ace`**, if it is there and nothing has been chosen yet, and not at the top of the card. New tapes are put there too.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : joysticks are numbered from 1, `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.
- **The debugger's cycles are those since the frame began**, in decimal.
- **The debugger's names are green and its values cyan**, in columns.

## 26th December 2026 : version 1.0

- **The first version.** A Jupiter Ace with 3K to 51K, its ROM, tapes (`.tap` and `.wav`) and snapshots (`.ace`), ETI's colour board, an AY-3-8910, joysticks, a menu and a debugger.
- **Boldfield Computing's software comes with it**, in `software`, with permission.
