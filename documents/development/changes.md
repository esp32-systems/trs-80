# Changes

## Since version 1.3

- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.

## 28th December 2026 : version 1.3

- **On the SD card, everything is in `/trs-80`** : the ROMs in `/trs-80/system`, which were in `/roms`. It was `/trs80` for the rest. Move yours, or it won't find them.
- **The menu's lists start in `/trs-80`**, if it is there and nothing has been chosen yet, and not at the top of the card. New tapes and `printer.txt` are put there too.
- **The network code follows a page that has moved on the PC too**, as it does on the board. Nothing here opens pages yet.

## 28th December 2026 : version 1.2

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.

## 1.1

28th December 2026. With the Z80 on Turbo, a restart answers the ROM's questions, and a tape starts from the menu. In 1.0 the Models III and 4 stopped at `Diskette?`.

## 1.0

28th December 2026. The first version. The Models 4, III and I, with tapes, disks, sound, the serial port, the printer and the Model 4's graphics board.
