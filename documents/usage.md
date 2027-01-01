# Using it

It is a TRS-80 Model 4, III or I, with four disk drives and a cassette recorder. It needs ROMs : see `roms.md`.

## On a PC

```
make -C source/trs80 emulator
build/trs80 -load game.cas
```

It needs a C compiler, CMake and SDL3. `build/trs80 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-load <file>` | A disk, a tape (`.cas`) or a program (`.cmd`) from the PC. It is started too |
| `-0` `-1` `-2` `-3` `<path>` | A disk in that drive, on the storage |
| `-tape <path>` | A tape, on the storage |
| `-model <name>` | `4` (as it is without this), `3` or `1` |
| `-basic <name>` | The Model I's : `level2`, `later` or `level1` |
| `-memory <k>` | 128 or 64. For the III and I, 48, 32 or 16. Without it, the most |
| `-lower` | The Model I has small letters |
| `-graphics` | The Model 4 has its graphics board |
| `-real` | Disks and tapes take as long as they did |
| `-ask` | The ROM's questions aren't answered for you |
| `-turbo` | The Z80 as fast as it will go |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is ENTER |
| `-frames <n>` | Run for so long, then close, with any of the next four |
| `-screenshot` `-text` `-dump` `-samples` `<file>` | Save the picture, the characters on the screen, the 128K of memory, or the sound |
| `-debug` | Start in the debugger |
| `-uart` | The serial port is TCP port 6511 |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Keys

Letters, digits and signs are the ones on the PC's keys, but for those over the digits, which are where the TRS-80 has them : `"` is over 2, `&` over 6, `'` over 7, `(` over 8 and `)` over 9.

| | |
| --- | --- |
| Escape | BREAK |
| Home, \ | CLEAR |
| Backspace, left | The left arrow, which deletes |
| Tab, right | The right arrow |
| Ctrl | CTRL on the Model 4. SHIFT and the down arrow on the others, which is the same |
| Caps Lock | CAPS on the Model 4. SHIFT and 0 on the others |
| F1 to F3 | The Model 4's |
| `[` | `@` |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

On the Model I, SHIFT makes small letters, though they are only seen if it has them. The first Model Is didn't.

A gamepad is an Alpha joystick, which many games can use.

## Starting it

A real one with disk drives waits for a disk unless BREAK is held, then asks `Cass?` (how fast tapes are : L or H) and `Memory Size?`. With no disk in drive 0, this is all done for you, and BASIC says READY. "Answer the ROM" in the menu turns that off. With a disk in drive 0, it starts the disk.

## Tapes

"Restart, and load it" does it all, and passes over any disk that is in drive 0. By hand :

| | |
| --- | --- |
| `CLOAD` then `RUN` | A BASIC program |
| `SYSTEM`, its name, then `/` | Machine code |
| `CSAVE "A"` | Save one. Level I has no name |

- **Tapes are 500 or 1500 baud** on the Models 4 and III. "Restart, and load it" knows which. By hand, answer `Cass?` with L for 500, or use `POKE 16913,0`. `POKE 16913,1` is 1500. All of the Model I's are 500, and Level I's are 250.
- What is saved goes at the end of the tape, so nothing is lost. With no tape in, it makes a new one : `tape1.cas`, and so on (on the board, in `/software/trs-80`).
- "Rewind it" goes back to the start. `CLOAD` loads whatever is next.

## Disks

`.dsk` files of the kinds called JV1, JV3 and DMK can be used, whatever their names. What is written is saved about a second after the last of it.

"(make an empty one here)", for a drive in the menu, makes a disk that a DOS has to format. It has room for 80 tracks and two sides, and one of 40 fits too.

**A DOS is needed to use disks**, as the ROM can only start one. There is none here : see `roms.md`.

## The menu

It chooses the model, disks, tape, speeds, the screen's colour and the volume. The model, BASIC and memory change at the next restart. What you choose is kept in `trs80.cfg`, which on the board is in `/software/trs-80` on the SD card.

- **Reset button** : the orange one. Memory is kept.
- **Start a /CMD program** : one that needs no DOS.
- **Disks and tapes** : "Fast" runs everything flat out while something loads. So the clock gains then.
- **Z80** : "Turbo" gives the processor all the time there is. The picture and the clock stay as they were. Tapes are read at the usual speed.
- **Graphics board (4)** : 640 x 240 dots, for programs that use Tandy's.

## The printer and the serial port

What is printed is added to `printer.txt` on the storage (on the board, in `/software/trs-80`). The serial port is the board's UEXT connector.

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F3, then F4 and F6 | The memory is a page of the RAM (16K), and the one before or after |
| F1 | The reset button |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
