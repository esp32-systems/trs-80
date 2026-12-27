# The machine : `components/trs80`

| | |
| --- | --- |
| `trs80_machine.c` | Memory, ports, interrupts, reset, and running a frame. The Z80 is built into it |
| `trs80_run.c` | Frames at the right speed, turbo's share, and pausing |
| `trs80_video.c` | Drawing rows of characters. On the board this is on core 1 |
| `trs80_graphics.c` | The graphics board's memory |
| `trs80_sound.c` | The beeper and the tape output, made into samples on core 1 |
| `trs80_keyboard.c` | Keys, the joystick, and typing by itself |
| `trs80_disk.c` | JV1, JV3 and DMK files |
| `trs80_tape.c` | `.cas` files, as the edges that the ROM times |
| `trs80_serial.c` | The serial port and the printer |
| `trs80_program.c` | `/CMD` files |

**Time** is in units of a T-state at 4MHz. At 2MHz each T-state is two. The Model I has units of its own, so that it is two there as well. `TRSNow()` is the time now, even inside a port's function.

**A frame** is 264 lines. `_RunTo()` runs the Z80 in slices, up to the next thing that happens : a row of the picture, a byte of the disk, an edge on the tape, or the clock. A port that brings something nearer sets `z80.stop`.

**Memory** is 64 pages of 1K, each with a pointer to read, to write and to run code from. NULL is the slow way, for the keyboard and what the Model I has in memory instead of ports.

**The disk controller's wait** : bit 6 of port `F4` sets `isWaiting`, and time goes on without the Z80 until there is a byte, an interrupt, or 1024 microseconds.

**Disks** are kept as whole tracks, with their marks, as the controller sees them. Single density tracks use half of the space. Those that were written go back to the file when the drive has been quiet for a second.
