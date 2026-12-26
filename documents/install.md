# Installing the Jupiter Ace emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. It needs no ROMs, as the Ace's is in it.

## Installing it on the board

You need the file `ace-board.bin`. You copy it to the board over USB with a program called esptool.

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `ace-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 ace-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 ace-board.bin
   ```

When it has finished, the board restarts and runs the emulator.

If you build it yourself, the file is `source/ace/build/board/p4/firmware.factory.bin`.

### Adding software

Put the board's SD card in your PC, and copy the `software` folder onto it. Put the card back in the board and restart it. `usage.md` says how to start something.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use, by putting `--port COM3` (or whichever it is) before `write-flash`. On Windows, Device Manager shows this under "Ports".

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\ace`. Keep `ace.exe` and `SDL3.dll` together.
2. Double-click `ace.exe`. The Ace's screen is black, with a small white square at the bottom left. Type `vlist` and press Enter to see its words.

### Starting a game

Press Print Screen to open the menu, choose "Start a file", then `software`, and then a game. Your own can be copied into the same folder as `ace.exe`. `usage.md` has more.
