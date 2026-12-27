# Where it has got to

**It works on the PC, by its own tests. It compiles for the board, but hasn't been run there, and isn't released** (27th December 2026).

For whoever picks this up. Read it first, then `plans.md`.

- `../validation.md` has what was tried. **No DOS, game or other real program has been**, as there are none.
- The ROMs are in `build/roms/trs-80` : `../roms.md`. They came from the owner's `~/Downloads`, `trs80m3.zip`, `trs80l2.zip` and `trs80(1).zip`.
- Next is LDOS and LS-DOS, if the owner wants them fetched, then the board.

## On the board, first

1. `make -C source/trs80 upload`, `control.py roms`, then BASIC on each model.
2. `control.py cores` : how much of core 0 it needs, and turbo.
3. Whether it keeps to 60 frames a second in step with the display, with a screen that scrolls.
4. A tape saved and loaded, and the sound of a loop that plays.

## To compare with MAME

`mame trs80m4` or `trs80l2`, with `-rompath` where the owner's zip files are, and its other directories somewhere else. BREAK has to be held as it starts : a Lua script with `-autoboot_script` can do that.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
