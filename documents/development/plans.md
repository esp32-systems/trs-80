# The plan

The TRS-80 Models 4, III and I, for the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`.

**Started on 27th December 2026.** A box is ticked the moment that part is done.

- [x] The framework from `sam-coupe`, the library from `components`, the Z80, and the WD1793 from `dragon-beta`.
- [x] Memory, ports, interrupts, the picture and the keyboard. The ROMs of all three models start, and BASIC runs.
- [ ] Tapes, at 250, 500 and 1500 baud, and `/CMD` programs.
- [ ] Disks : JV1, JV3 and DMK, read, written and formatted.
- [ ] The menu, settings, sound, turbo, the graphics board, the serial port and the printer.
- [ ] It compiles for the board.
- [ ] Tests that run by themselves.
- [ ] The documents.
- [ ] On the board. (It wasn't allowed yet.)

## Put off till later

| | |
| --- | --- |
| LDOS and LS-DOS | Their owner lets them be given away : `../roms.md`. The owner is to say if they are to be fetched, and then the disks are tried with them |
| The Model 4P | Its ROM is there, but it has to load the Model III's from a disk. So it needs LS-DOS |
| The Z80 waiting for the picture's memory | Up to 3 T-states for each use of it |
| WAV files of tapes | `.cas` is enough to start with |
| A hard disk | |
