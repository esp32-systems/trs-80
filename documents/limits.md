# What it doesn't do

## What it hasn't got

- The Model 4P. Its ROM loads the Model III's from a disk.
- Hard disks, voice, and things that plug into the expansion bus.
- The Model I's double density boards (LDOS calls them PDUBL and RDUBL). Its disks are single density.
- Graphics boards by others, such as the Grafyx Solution. Tandy's is only for the Model 4.
- Tapes as sound (`.wav`), only as `.cas`.

## What differs

- The Z80 never waits for the picture's memory. On a Model 4 it did, for up to about 3 T-states.
- Changes while a row of characters is being drawn are seen in the next frame.
- A track of a disk is either single or double density, not some of each, and a sector can't go past its end.
- A disk controller waits a little longer for the Z80 than it should.
- **The Model I's clock doesn't interrupt until a DOS, or a program, has a routine for it.** BASIC's does nothing, and the interrupt would never end.
- With the Z80 on Turbo, a key that is held repeats very quickly on the Models III and 4, as their ROMs time it by counting.
- A JV1 file can only keep what a JV1 can : ten sectors on each track, in single density, on one side.
- The picture is as wide as the display allows : 80 columns fill it, so letters are wider than they were.
