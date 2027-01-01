# Installing the TRS-80 emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. Either way you need two things: the emulator itself, and the ROMs of the TRS-80 that you want. They are not included, because they are copyright. The file `roms.md` says which files they are.

## Installing it on the board

You need the file `trs80-board.bin`. You copy it to the board over USB with a program called esptool.

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `trs80-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 trs80-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 trs80-board.bin
   ```

When it has finished, the board restarts and runs the emulator.

If you build it yourself, the file is `source/trs80/build/board/p4/firmware.factory.bin`.

### Using the launcher

The steps above put this emulator on the board by itself. The launcher is a separate program that keeps up to seven emulators on the board, with a menu to choose one. **If the board has the launcher, don't use esptool for `trs80-board.bin`, as it replaces the launcher.** Do this instead :

1. If the board hasn't got the launcher yet, download `loader-board.bin` from https://github.com/esp32-systems/loader/releases/latest and put it on the board with esptool, at address 0. It replaces what is on the board now. The SD card isn't changed.
2. Get to the launcher's menu : hold Shift while the board is switched on, or press Shift-Pause while an emulator runs.
3. Hold Ctrl and press a number from 1 to 7, for the slot to use.
4. Choose **TRS-80 Model I, III and 4** in the list, and press Return. If it says GitHub, it is fetched from there, which needs a network cable in the board. Without one, first copy `trs80-board.bin` to the folder `/systems/binaries` on the SD card.
5. Press the slot's number to run it. It then starts by itself whenever the board is switched on, until you run another.

What this emulator needs on the SD card is the same either way. To update it, press Tab in the launcher's list : that fetches newer versions, and puts them in their slots. The launcher's own guide is at https://github.com/esp32-systems/loader/blob/main/documents/usage.md

### Adding the ROMs

Put the board's SD card in your PC. Create a folder on it called `systems`, inside that one called `roms`, and inside that one called `trs-80`. Copy the ROM files into the `trs-80` folder, then put the card back in the board and restart it.

If any are missing, the screen lists them, and the emulator starts when they are all there.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use, by putting `--port COM3` (or whichever it is) before `write-flash`. On Windows, Device Manager shows this under "Ports".

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\trs80`. Keep `trs80.exe` and `SDL3.dll` together.
2. In that folder, create a folder called `roms`, and inside that a folder called `trs-80`.
3. Copy the ROM files into it.
4. Double-click `trs80.exe`. BASIC starts, and says READY.

If the window lists ROMs instead, those files are missing or have the wrong names. Check them against `roms.md`.

### Loading a program

Copy your disks (`.dsk`, `.dmk`), tapes (`.cas`) or programs (`.cmd`) into the same folder as `trs80.exe`. Press Ctrl-F11 to open the menu.

- For a disk, choose "Drive 0", choose the disk, then choose "Restart".
- For a tape, choose "Tape", choose the tape, then choose "Restart, and load it".
- For a program, choose "Start a /CMD program", then choose it.

Disks are made for one model. If one doesn't start, try the others, with "Model" in the menu, then "Restart".

## Installing it on Linux

1. Unpack the Linux download, and open a terminal in the folder that it makes.
2. Create a folder in it called `roms`, and inside that a folder called `trs-80`. Copy the ROM files into it.
3. Type `./trs80`.
