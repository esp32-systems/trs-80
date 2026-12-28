# What was tried

27th and 28th December 2026. What is below was on the PC. **On the board its owner tried it, and passed it.** Two faults that they found, in starting a tape from the menu and in programs on the Model I with no DOS, were put right first.

## Programs by others

There are only a few, all on the PC but where it says.

| | |
| --- | --- |
| LDOS 5.3.1, Models I and III | It starts, and `DIR` works. On the III, BASIC runs a program |
| LS-DOS 6.3.1, Model 4 | It starts, `DIR` works, and BASIC saves a program and loads it back. It starts on the board too |
| Space Invaders (TechPrototyper), made into a tape | Its title, on all three |
| Trek14 (voidware), a tape | Its first page, on the Models I and III. The other pages weren't tried |
| Apshai18 (voidware), a tape, which isn't finished | Its map, on all three, and on the board on the Model I. The arrows move it |

## By its own tests, and typing

| | |
| --- | --- |
| BASIC | On the Models 4 and III, and the Model I with both Level IIs and Level I : `PRINT 6*7` is 42, and the pictures were looked at |
| Characters | All 256 on the Models 4, III and I, reverse, the other set, 80 x 24 and wide ones, by eye. The Model 4's 64 x 16 is the same as MAME 0.289's |
| The graphics board | A curve, from BASIC, by eye. Nothing made for it was tried |
| Tapes | Saved and loaded on every model, at 1500, 500 and 250 baud, and a machine code one. Two that were saved here, a Model 4's at 1500 and a Model I's at 500, load in MAME |
| Disks | A program that formats a track, writes a sector and reads it, on each model, in both densities, on DMK and JV3 files, and one that writes to a JV1. The files were then read by the test, by its own rules. Disks made by the test start |
| Memory | All of the Model 4's maps, and its second 64K |
| Interrupts | The clock is 30 a second on the Models 4 and III, 60 on the 4 at 4MHz, and 40 on the I |
| Sound | The pitch of a loop, on the Models 4 and I, is what its T-states make it. Nobody has listened |
| The serial port | Five characters each way, from BASIC, by TCP. Not its interrupts |
| The printer | `LPRINT` |
| The menu, settings, debugger and `control.py` | By hand |

Not tried : a joystick, the Windows version, and turbo beyond BASIC and a tape.
