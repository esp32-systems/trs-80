# The rest

From `/aux/systems/components`, unchanged : `display`, `keyboard`, `hid`, `usb`, `storage`, `sound`, `network`, `roms` and `common`. `source/runtime` is what stands in for the board on the PC, with SDL3.

- What all the emulators share (the display, USB, storage, network and so on) is a submodule, `source/shared`, from https://github.com/esp32-systems/components. Clone with `--recurse-submodules`, or the build fetches it. A part in `source/components` is used before one that is there.
- `source/trs80/main.c` has the options and the main loop, `input.c` the special keys, gamepads, and starting disks, tapes and programs, `menu.c` the menu, and `settings.c` what is kept.
- `control` answers `scripts/control.py`, by USB or by TCP.
- `wd1793` is the disk controller. `is1771` makes it the Model I's, which has four data marks. `isDriveKept` is for a machine whose ready input is a timer.
- A new library part goes in both `source/components/CMakeLists.txt` and `source/runtime/CMakeLists.txt`.
