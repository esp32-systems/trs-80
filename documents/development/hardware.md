# The real machines

From the documents in `sources.md`. Where they differ, what the ROM does decided it.

| | 4 | III | I |
| --- | --- | --- | --- |
| Z80 | 2.02752MHz, or 4.05504 | 2.02752MHz | 1.774MHz |
| T-states in a line | 128, or 256 | 128 | 112 |
| Lines, and frames | 264, 60 a second | The same | The same |
| Picture | 64 x 16 in cells of 8 x 12, or 80 x 24 of 8 x 10 | 64 x 16, 8 x 12 | 64 x 16, 6 x 12 |
| Clock interrupt | 30 a second, or 60 at 4MHz | 30 | 40, from the expansion interface |
| ROM | 14K | 14K | 12K, or 4K |
| Disk controller | WD1793, at ports | The same | WD1771, in memory |

## Memory

| | |
| --- | --- |
| `0000-37FF` | ROM. `37E8` is the printer |
| `3800-3BFF` | The keyboard : each low address line is a row |
| `3C00-3FFF` | The picture. Codes 80-BF are blocks of 2 x 3 |
| `4000-FFFF` | RAM |

The Model I has these too :

| | |
| --- | --- |
| `37E0` | Read : bit 7 the clock, 6 the disk controller. It ends the clock's interrupt. Written : the drives, and bit 3 the side |
| `37EC-37EF` | The disk controller |

Its picture has no bit 6, unless small letters were added. It is made from bits 5 and 7, and codes 00-1F are shown as 40-5F.

## Ports : the Models 4 and III

The Model 4's alone are marked. The Model I only has `FF` and the serial port.

| Port | Read | Written |
| --- | --- | --- |
| `80-83` (4) | The graphics board : `trs80_graphics.c` | The same |
| `84` (4) | | Bits 0-1 the map, 2 : 80 columns, 3 reverse video, 4-6 the second 64K, 7 the half of the picture that is seen at `3C00` |
| `88` `89` (4) | | The 68045 : a register, and what goes in it. 12 and 13 are where the picture starts |
| `90` (4) | | Bit 0 : the beeper |
| `E0` | What is interrupting, 0 if it is : 0 the tape's edge up, 1 down, 2 the clock, 4 sent, 5 received | Which can |
| `E4` | 0 if it is so : 7 the disk controller has finished, 6 its motor has stopped | Bits 7 and 6 : those make an NMI |
| `E8-EB` | The serial port : `trs80_serial.c` | The same |
| `EC` | It ends the clock's interrupt | 1 the tape's motor, 2 wide letters, 3 the other characters, 6 : 4MHz (4) |
| `F0-F3` | The WD1793 | The same |
| `F4` | | 0-3 the drive, 4 the side, 6 wait for the controller, 7 double density |
| `F8` | The printer's status | The printer |
| `FF` | 7 : a 500 baud pulse has come. 0 : the 1500 baud input. It ends the tape's interrupts | 0-1 the tape's output. It clears bit 7 |

The Model I's `FF`, written, has the motor in bit 2, and wide letters in bit 3.

## The Model 4's maps (port `84`, bits 0 and 1)

| | |
| --- | --- |
| 0 | As above |
| 1 | RAM where the ROM was. What is written to the keyboard's place is lost |
| 2 | The keyboard at `F400`, and all 2K of the picture at `F800` |
| 3 | RAM only |

With bit 5 set, one of the second 64K's two halves is seen : bit 4 says which, and bit 6 where, `8000` or (if set) `0000`.

## Tapes

`trs80_tape.c` has the formats. At 1500 baud a 0 is 771 T-states up and 765 down, and a 1 is 378 and 381. At 500 baud each half of a bit is 1ms.
