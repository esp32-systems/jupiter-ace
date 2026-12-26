# components/ace : the computer

`ace_machine.c` has the memory, the ports and the frame. The Z80 is built in it. A 1K page is read through a pointer, and one that can't be written goes to a spare one. Before the picture's or shapes' memory is used, the Z80 waits if the picture is being drawn.

`ace_run.c` keeps it in time. While a tape turns it goes as fast as it can.

## The picture : `ace_video.c`

Each line's characters are looked up as it begins, and go in a queue to core 1, which makes them pixels, 3 x 3.

## The sound : `ace_sound.c`

The speaker's changes, and what is written to the AY-3-8910, go in a queue to core 1.

## The keyboard : `ace_keyboard.c`

`plain` and `symbols` have what is on each key, `named` the others. Typing from a script waits after ENTER until Forth is ready for more.

## Tapes : `ace_tape.c`, `ace_wave.c`, `ace_snapshot.c`

- **Fast** : the ROM's two routines are changed to do a block at once, by ports `F9` and `FB`.
- **Real**, or a program with its own routines : waves, both ways. `ace_wave.c` makes blocks of waves.
- **A recording** is heard twice at once (`ways`), one following a tape that sways quickly and the other slowly, and the one that hears more blocks is kept. If neither hears any, its waves are played as they are.
- `_MendBlocks` puts right a file without its check bytes.
- `_StartWord` finds the word that starts a program.
